#include "composi/ui/load_more_row.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/platform.hpp"
#include "composi/ui/widgets.hpp"

#include "composi/reactive/effect.hpp"

#include <functional>
#include <memory>
#include <utility>

namespace composi::ui {

Chain detail::load_more_row(LoadMoreData data) {
    return component([data = std::move(data)] {
        // The new rows can push this one out of the visible part. It thus waits for the layout, or it loads all pages at once.
        Effect([=]() -> std::function<void()> {
            bool const idle = data.has_more() && !data.is_loading() && !data.error();
            auto const alive = std::make_shared<bool>(idle);
            if (idle) {
                after_layout([=] {
                    if (*alive) {
                        data.load();
                    }
                });
            }
            return [=] {
                *alive = false;
            };
        });

        if (!data.has_more()) {
            return;
        }
        auto const error = data.error();
        Column({.spacing = 6}, [=] {
            if (error) {
                Text(*error);
                Button("Try again", data.load);
            } else {
                Spinner();
            }
        }) | Frame{.width = kInfinity}
           | Padding{0, 10};
    });
}

} // namespace composi::ui
