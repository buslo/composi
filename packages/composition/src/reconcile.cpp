#include "composi/composition/reconcile.hpp"

#include "composi/composition/build_context.hpp"
#include "composi/composition/local.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <typeinfo>
#include <utility>
#include <vector>

namespace composi {
namespace {

using InstancePtr = std::unique_ptr<Instance>;

std::size_t hash_combine(std::size_t seed,
                         std::size_t value) {
    return seed ^ (value + 0x9e3779b9 + (seed << 6) + (seed >> 2));
}

/// Hashes the whole modifier chain, because different nodes can have the same outermost modifier.
std::size_t type_of(Node const &node) {
    std::size_t hash = 0;
    for (Node const *link = &node; link != nullptr; link = link->inner.get()) {
        hash = hash_combine(hash, typeid(*link).hash_code());
        hash = hash_combine(hash, link->identity_salt());
    }
    return hash;
}

/// The children from the last run. Each match takes one child out.
class OldChildren {
public:
    explicit OldChildren(std::vector<InstancePtr> children)
        : children_(std::move(children)) {}

    /// Takes the first child with this type and key. Returns null if there is none.
    InstancePtr take(std::size_t type,
                     std::optional<std::size_t> const &key) {
        while (first_ < children_.size() && !children_[first_]) {
            ++first_; // keeps the common case, where the order did not change, linear
        }
        for (std::size_t i = first_; i < children_.size(); ++i) {
            if (children_[i] && children_[i]->type == type && children_[i]->key == key) {
                return std::move(children_[i]);
            }
        }
        return nullptr;
    }

    std::vector<InstancePtr> const &rest() const {
        return children_;
    }

private:
    std::vector<InstancePtr> children_;
    std::size_t first_ = 0;
};

/// Runs the body of a component, and reconciles the nodes that it declares.
void recompose(Instance &instance,
               Applier &applier) {
    BuildHandleScope handle(instance.child_handle);
    detail::LocalsScope locals(instance.locals);
    reconcile(
       collect_nodes(instance.component_body),
       instance,
       applier,
       instance.child_handle);
}

/// Stores what the children of this instance inherit.
void set_inherited(Instance &instance,
                   Node const &node,
                   PlatformHandle parent_handle) {
    instance.child_handle = parent_handle;
    if (instance.handle != nullptr) {
        instance.child_handle = instance.handle;
    }
    instance.locals = detail::extend_locals(detail::current_locals(), node.provided_locals());
}

void run_component(Instance &instance,
                   Node const &node,
                   Applier &applier) {
    auto const *body = node.recompose_body();
    if (body == nullptr) {
        return;
    }
    instance.component_body = *body;
    if (!instance.scope) {
        instance.scope = std::make_unique<Scope>([&instance, &applier] {
            recompose(instance, applier);
        });
    }
    instance.scope->run();
}

void reconcile_content(Instance &instance,
                       Node const &node,
                       Applier &applier) {
    if (node.recompose_body() != nullptr) {
        return; // run_component() reconciled the children
    }
    NodeList const content = node.build_content();
    if (!content.empty() || !instance.children.empty()) {
        reconcile(
           content,
           instance,
           applier,
           instance.child_handle);
    }
}

std::unique_ptr<Scope> run_sink(std::function<void()> body) {
    auto scope = std::make_unique<Scope>(std::move(body));
    scope->run();
    return scope;
}

void create_sinks(Instance &instance,
                  Node const &node) {
    std::size_t position = 0;
    for (Node const *link = &node; link != nullptr; link = link->inner.get(), ++position) {
        if (auto body = link->make_sink(instance.handle)) {
            instance.sinks.push_back({
                position,
                link->sink_deps(),
                run_sink(std::move(body)),
            });
        }
    }
}

/// Makes a sink again if its deps changed. The other sinks stay, so that they do not write each value again.
void update_sinks(Instance &instance,
                  Node const &node) {
    auto sink = instance.sinks.begin();
    std::size_t position = 0;
    for (Node const *link = &node; link != nullptr && sink != instance.sinks.end(); link = link->inner.get(), ++position) {
        if (sink->link != position) {
            continue;
        }
        if (Deps next = link->sink_deps(); next != sink->deps) {
            sink->scope.reset(); // the old cleanup runs before the new body
            sink->scope = run_sink(link->make_sink(instance.handle));
            sink->deps = std::move(next);
        }
        ++sink;
    }
}

InstancePtr create_instance(Node const &node,
                            std::size_t type,
                            Instance &host,
                            Applier &applier,
                            PlatformHandle parent_handle) {
    auto instance = std::make_unique<Instance>(type);
    instance->host = &host;
    instance->key = node.key;
    if (!node.is_grouping()) {
        instance->handle = applier.create(node, parent_handle);
    }
    set_inherited(
       *instance,
       node,
       parent_handle);
    run_component(
       *instance,
       node,
       applier);
    create_sinks(*instance, node);
    reconcile_content(
       *instance,
       node,
       applier);
    return instance;
}

void update_instance(Instance &instance,
                     Node const &node,
                     Applier &applier,
                     PlatformHandle parent_handle) {
    if (instance.handle != nullptr) {
        applier.update(instance.handle, node);
    }
    set_inherited(
       instance,
       node,
       parent_handle);
    run_component(
       instance,
       node,
       applier);
    update_sinks(instance, node);
    reconcile_content(
       instance,
       node,
       applier);
}

void destroy_instance(Instance &instance,
                      Applier &applier) {
    for (InstancePtr const &child : instance.children) {
        destroy_instance(*child, applier);
    }
    instance.sinks.clear();
    instance.scope.reset();
    if (instance.handle != nullptr) {
        applier.destroy(instance.handle);
    }
}

/// The same for an instance that goes away while its parent stays. It announces each outermost platform object first.
void remove_instance(Instance &instance,
                     Applier &applier) {
    if (instance.handle != nullptr) {
        applier.will_remove(instance.handle);
        destroy_instance(instance, applier);
        return;
    }
    for (InstancePtr const &child : instance.children) {
        remove_instance(*child, applier);
    }
    instance.sinks.clear();
    instance.scope.reset();
}

/// Adds the platform objects directly below `instance`, in declaration order. A grouping node has none, so its children count.
void collect_handles(Instance const &instance,
                     std::vector<PlatformHandle> &handles) {
    for (InstancePtr const &child : instance.children) {
        if (child->handle != nullptr) {
            handles.push_back(child->handle);
        } else {
            collect_handles(*child, handles);
        }
    }
}

void arrange_children(Instance &host,
                      Applier &applier,
                      PlatformHandle handle) {
    std::vector<PlatformHandle> handles;
    collect_handles(host, handles);
    if (handles != host.arranged) {
        host.arranged = std::move(handles);
        applier.arrange(handle, host.arranged);
    }
}

/// Marks a host while its children change. Only the outermost reconcile below a host arranges them,
/// because the tree is not complete before that one ends.
class HostGuard {
public:
    explicit HostGuard(Instance &host)
        : host_(host),
          outermost_(!std::exchange(
             host.reconciling,
             true)) {}
    ~HostGuard() {
        if (outermost_) {
            host_.reconciling = false;
        }
    }
    HostGuard(HostGuard const &) = delete;
    HostGuard &operator=(HostGuard const &) = delete;

    bool outermost() const {
        return outermost_;
    }

private:
    Instance &host_;
    bool outermost_;
};

/// Returns `parent` if it has a platform object or is the root, or else the host above it.
Instance &host_of(Instance &parent) {
    if (parent.handle != nullptr || parent.host == nullptr) {
        return parent;
    }
    return *parent.host;
}

} // namespace

void reconcile(NodeList const &next,
               Instance &parent,
               Applier &applier,
               PlatformHandle parent_handle) {
    Instance &host = host_of(parent);
    HostGuard const guard(host);
    OldChildren old(std::exchange(parent.children, {}));
    std::vector<std::size_t> types;
    std::vector<InstancePtr> children;
    types.reserve(next.size());
    children.reserve(next.size());
    for (NodePtr const &node : next) {
        types.push_back(type_of(*node));
        children.push_back(old.take(types.back(), node->key));
    }

    // Before the new children start, so that an old effect releases its resource first.
    for (InstancePtr const &unmatched : old.rest()) {
        if (unmatched) {
            remove_instance(*unmatched, applier);
        }
    }

    for (std::size_t i = 0; i < next.size(); ++i) {
        if (children[i]) {
            update_instance(
               *children[i],
               *next[i],
               applier,
               parent_handle);
        } else {
            children[i] = create_instance(
               *next[i],
               types[i],
               host,
               applier,
               parent_handle);
        }
    }
    parent.children = std::move(children);
    if (guard.outermost()) {
        arrange_children(
           host,
           applier,
           parent_handle);
    }
}

} // namespace composi
