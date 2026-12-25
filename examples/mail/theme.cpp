#include "theme.hpp"

#include "compose/appkit/widgets.hpp"

namespace mail {

Theme const kLight{};
Theme const kDark{
    {foreground::primary, rgb(0xdde7e3)},
    {foreground::muted, rgb(0x8b9c97)},
    {foreground::accent, rgb(0x5cc9b8)},
    {background::sidebar, rgb(0x17211f)},
    {background::list, rgb(0x1c2725)},
    {background::paper, rgb(0x24302d)},
    {background::field, rgb(0x2b3835)},
    {background::selected, rgb(0x5cc9b8, 0.22)},
    {background::hovered, rgb(0x5cc9b8, 0.1)},
    {background::line, rgb(0x34433f)},
};

} // namespace mail
