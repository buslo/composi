#include "composi/ui/platform/platform.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/effect.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"

#include <functional>
#include <memory>
#include <utility>

namespace composi::ui {

/// Its own component has the State, so the caller does not run again when the pointer moves.
Chain operator|(Chain chain,
                OnHover hover) {
    NodePtr wrapped = std::move(chain).release();
    auto const key = wrapped->key;
    auto node = std::make_shared<ComponentNode>(
       [wrapped, hover] {
           State hovered{false};
           auto const latest = remember([=] {
               return std::make_shared<OnHover>(hover);
           });
           *latest = hover; // the effect does not run again for a new function

           Effect([=]() -> std::function<void()> {
               auto const alive = std::make_shared<bool>(*hovered);
               if (*alive) {
                   run_after(latest->options.delay, [=] {
                       if (*alive) {
                           std::function<void()> const action = latest->action; // a copy, because the action can replace the original
                           action();
                       }
                   });
               }
               return [=] {
                   *alive = false;
               };
           });

           Chain{wrapped} | Hovered{hovered};
       },
       0);
    node->key = key;
    return Chain{std::move(node)};
}

} // namespace composi::ui
