#include "composi/ui/undo.hpp"

#include "composi/ui/platform/undo_element.hpp"

#include "composi/layout/node.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {
namespace {

constexpr std::size_t kMaxSteps = 100;

struct UndoNode : layout::WrapperNode {
    UndoHistory history;
    UndoNode(NodePtr node,
             UndoHistory h)
        : WrapperNode(std::move(node)),
          history(std::move(h)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<UndoElement>();
    }
    void update(layout::Element &element) const override {
        auto &own = static_cast<UndoElement &>(element);
        own.history.reset(); // a State has no assignment of the handle
        own.history.emplace(history);
    }
};

} // namespace

void UndoHistory::run(std::string name,
                      std::vector<UndoValue> const &values,
                      std::function<void()> const &action) const {
    std::vector<std::function<UndoValue::Change()>> watched;
    for (UndoValue const &value : values) {
        watched.push_back(value.watch_());
    }
    action();
    std::vector<UndoValue::Change> changes;
    for (auto const &compare : watched) {
        if (UndoValue::Change change = compare(); change.undo) {
            changes.push_back(std::move(change));
        }
    }
    if (changes.empty()) {
        return;
    }
    auto const all = std::make_shared<std::vector<UndoValue::Change> const>(std::move(changes));
    add({
        .name = std::move(name),
        .undo = [all] {
            for (auto const &change : *all) {
                change.undo();
            }
        },
        .redo = [all] {
            for (auto const &change : *all) {
                change.redo();
            }
        },
    });
}

void UndoHistory::run(std::string name,
                      std::function<void()> action,
                      std::function<void()> undo) const {
    action();
    add({
        .name = std::move(name),
        .undo = std::move(undo),
        .redo = std::move(action),
    });
}

void UndoHistory::add(Step step) const {
    Steps next = steps_.peek();
    next.undo.push_back(std::make_shared<Step const>(std::move(step)));
    if (next.undo.size() > kMaxSteps) {
        next.undo.erase(next.undo.begin());
    }
    next.redo.clear();
    steps_ = std::move(next);
}

void UndoHistory::undo() const {
    Steps next = steps_.peek();
    if (next.undo.empty()) {
        return;
    }
    auto const step = next.undo.back();
    next.undo.pop_back();
    next.redo.push_back(step);
    steps_ = std::move(next);
    step->undo();
}

void UndoHistory::redo() const {
    Steps next = steps_.peek();
    if (next.redo.empty()) {
        return;
    }
    auto const step = next.redo.back();
    next.redo.pop_back();
    next.undo.push_back(step);
    steps_ = std::move(next);
    step->redo();
}

void UndoHistory::clear() const {
    steps_ = Steps{};
}

std::string UndoHistory::undo_name() const {
    Steps const steps = *steps_;
    return steps.undo.empty() ? "" : steps.undo.back()->name;
}

std::string UndoHistory::redo_name() const {
    Steps const steps = *steps_;
    return steps.redo.empty() ? "" : steps.redo.back()->name;
}

UndoHistory const *UndoElement::find(layout::Element const &root) {
    if (auto const *own = dynamic_cast<UndoElement const *>(&root)) {
        return &*own->history;
    }
    for (layout::Element const *child : root.children()) {
        if (UndoHistory const *found = find(*child)) {
            return found;
        }
    }
    return nullptr;
}

Chain operator|(Chain chain,
                Undoable undoable) {
    return Chain{std::make_shared<UndoNode>(
       std::move(chain).release(),
       std::move(undoable.history))};
}

} // namespace composi::ui
