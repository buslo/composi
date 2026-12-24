#pragma once

#include "compose/composition/chain.hpp"
#include "compose/composition/node_builder.hpp"
#include "compose/reactive/state.hpp"

#include <functional>
#include <string>

/// The widgets of the terminal platform. A real platform supplies the same kind of functions.
namespace term {

compose::Chain Column(compose::NodeBuilder content);
compose::Chain Row(compose::NodeBuilder content);
compose::Chain Text(std::string text);
compose::Chain Button(std::string label, std::function<void()> on_press);

/// Edits `value` in place. `on_submit` runs when the user presses Enter.
compose::Chain TextField(compose::State<std::string> value, std::string placeholder, std::function<void()> on_submit);

/// Modifiers: `Text("Title") | Bold{}`.
struct Bold {};
struct Dim {};
compose::Chain operator|(compose::Chain chain, Bold);
compose::Chain operator|(compose::Chain chain, Dim);

} // namespace term
