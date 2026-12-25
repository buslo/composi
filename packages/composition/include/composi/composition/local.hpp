#pragma once

#include <memory>
#include <span>
#include <utility>

namespace composi {

/// One value for one Local. The address of the Local is the key.
struct LocalValue {
    void const *local;
    std::shared_ptr<void const> value;
};

namespace detail {

/// The values that are set at one place in the tree: a linked list, innermost first.
struct LocalEntry;
using Locals = std::shared_ptr<LocalEntry const>;
struct LocalEntry {
    LocalValue binding;
    Locals outer;
};

/// The values that apply to the component that runs on this thread.
Locals const &current_locals();

/// Returns `outer` with the new values in front.
Locals extend_locals(Locals outer,
                     std::span<LocalValue const> values);

/// Returns the innermost value for `local`, or null.
void const *find_local(void const *local);

/// Sets current_locals() for the lifetime of this object.
class LocalsScope {
public:
    explicit LocalsScope(Locals locals);
    ~LocalsScope();
    LocalsScope(LocalsScope const &) = delete;
    LocalsScope &operator=(LocalsScope const &) = delete;

private:
    Locals previous_;
};

} // namespace detail

/// A value that a component gives to all nodes below it, without a parameter on each one.
/// Declare it at namespace scope, set it with ProvideLocal(), and read it with current().
template <class T>
class Local {
public:
    explicit Local(T default_value)
        : default_(std::move(default_value)) {}

    Local(Local const &) = delete;
    Local &operator=(Local const &) = delete;

    /// Returns the nearest provided value, or the default.
    /// Call it in a component body or in Applier::create(). An effect must capture the value instead.
    T const &current() const {
        if (void const *value = detail::find_local(this)) {
            return *static_cast<T const *>(value);
        }
        return default_;
    }

    /// Pairs this Local with a value, for Node::provided_locals().
    LocalValue with(T value) const {
        return {this, std::make_shared<T const>(std::move(value))};
    }

private:
    T default_;
};

} // namespace composi
