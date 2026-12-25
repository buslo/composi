#include "theme.hpp"

#include "composi/ui/widgets.hpp"

namespace chat {

Theme const kDark{};
Theme const kLight{
    {foreground::primary, rgb(0x313338)},
    {foreground::strong, rgb(0x060607)},
    {foreground::muted, rgb(0x5c5e66)},
    {background::rail, rgb(0xe3e5e8)},
    {background::sidebar, Material{
                              .kind = MaterialKind::Sidebar,
                              .appearance = Appearance::Light,
                          }},
    {background::panel, rgb(0xebedef)},
    {background::chat, kWhite},
    {
        background::bar,
        Material{
            .kind = MaterialKind::Header,
            .blend = Blend::WithinWindow,
            .appearance = Appearance::Light,
        },
    },
    {background::field, rgb(0xebedef)},
    {background::chip, rgb(0xf2f3f5)},
    {background::line, rgb(0xd4d7dc)},
};

} // namespace chat
