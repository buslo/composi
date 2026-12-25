#pragma once

#include "composi/composition/chain.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/state.hpp"

#include <functional>
#include <string>

/// The widgets of the terminal platform.
namespace composi::tui {

Chain Column(NodeBuilder content);
Chain Row(NodeBuilder content);
Chain Text(std::string text);
Chain Button(std::string label,
             std::function<void()> on_press);

/// Edits `value` in place. `on_submit` runs when the user presses Enter.
Chain TextField(State<std::string> value,
                std::string placeholder,
                std::function<void()> on_submit);

/// Modifiers: `Text("Title") | Bold{}`.
struct Bold {};
/// The modifier for a text with less contrast.
struct Dim {};
Chain operator|(Chain chain,
                Bold);
Chain operator|(Chain chain,
                Dim);

} // namespace composi::tui
