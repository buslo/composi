// Link. The other controls are the same on each platform, and `ui` draws them.
#include "composi/ui/controls.hpp"

#include "text.hpp"

#include "composi/ui/widgets.hpp"

#include <string>
#include <utility>

namespace composi::ui {

Chain Link(std::string label,
           std::string url) {
    constexpr Color kLink{0.2, 0.5, 0.95};
    auto const open = [=] {
        if (NSURL *address = [NSURL URLWithString:native_string(url)]) {
            [NSWorkspace.sharedWorkspace openURL:address];
        } else {
            NSLog(@"composi: not a URL: %s", url.c_str());
        }
    };
    return Text(std::move(label))
           | Foreground{kLink}
           | OnClick{open}
           | Accessibility{.role = Role::Link}
           | Cursor{CursorShape::Hand};
}

} // namespace composi::ui
