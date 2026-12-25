#pragma once

#include "composi/composition/node_builder.hpp"
#include "composi/reactive/state.hpp"
#include "composi/ui/style.hpp"

namespace composi::ui {

/// The values of the system that the App of a platform gives to its whole content.
class SystemValues {
public:
    SystemValues();

    /// Declares `content` with the values.
    NodeBuilder around(NodeBuilder content) const;

    /// Reads the values again. Call it after a change of the system settings.
    void refresh() const;

private:
    State<Appearance> appearance_;
};

} // namespace composi::ui
