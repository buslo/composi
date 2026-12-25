#include "screens/password_sheet.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

namespace controls {

Component const password_sheet([](State<bool> open) {
    State password{""};

    Form([=] {
        Section(
           {
               .header = "New password",
               .footer = "Use 8 characters or more.",
           },
           [=] {
               LabeledContent("Password", [=] {
                   SecureField(password, {.placeholder = "Required"});
               });
           });
        Row({.spacing = 8}, [=] {
            Spacer();
            Button("Cancel", [=] {
                open = false;
            }) | Shortcut{
                .key = kEscapeKey,
                .command = false,
            };
            Button(
               "Save",
               [=] {
                   open = false;
               },
               ButtonStyle::Primary)
               | Shortcut{
                   .key = kReturnKey,
                   .command = false,
               }
               | Disabled{(*password).size() < 8};
        });
    }) | Frame{.width = 340};
});

} // namespace controls
