#include "composi/composition/build_context.hpp"

#include <functional>
#include <utility>

namespace composi {
namespace {

thread_local BuildContext *t_context = nullptr;
thread_local PlatformHandle t_handle = nullptr;

} // namespace

BuildContext *BuildContext::current() {
    return t_context;
}

void BuildContext::emit(NodePtr node) {
    if (t_context != nullptr) {
        t_context->add(std::move(node));
    }
}

void BuildContext::add(NodePtr node) {
    nodes_.push_back(std::move(node));
}

NodeList BuildContext::take() {
    return std::exchange(nodes_, {});
}

BuildScope::BuildScope(BuildContext &context)
    : previous_(std::exchange(t_context, &context)) {}
BuildScope::~BuildScope() {
    t_context = previous_;
}

NodeList collect_nodes(std::function<void()> const &body) {
    BuildContext context;
    BuildScope scope(context);
    if (body) {
        body();
    }
    return context.take();
}

PlatformHandle current_build_handle() {
    return t_handle;
}

BuildHandleScope::BuildHandleScope(PlatformHandle handle)
    : previous_(std::exchange(
         t_handle,
         handle)) {}
BuildHandleScope::~BuildHandleScope() {
    t_handle = previous_;
}

} // namespace composi
