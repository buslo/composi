#include "screens/new_note.hpp"

#include "style.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace notes {

namespace {

/// The real folders. "All notes" and "Starred" only find notes of the others.
constexpr std::array kChoices{
    Folder::Ideas,
    Folder::Recipes,
    Folder::Trips,
};

/// A capsule for each folder, in the color of the folder. The labels come in the order of kChoices.
PickerStyle const folder_picker{[](PickerStyleConfiguration const &configuration) {
    Row({.spacing = 8}, [=] {
        for (std::size_t i = 0; i < configuration.labels.size(); ++i) {
            FolderInfo const &folder = folder_info(kChoices[i]);
            bool const selected = configuration.selected_index == i;
            configuration.choice(i, [=] {
                Row({.spacing = 6}, [=] {
                    Image(folder.icon, Fit::Contain)
                       | Frame{14, 14};
                    Text(configuration.labels[i])
                       | Font{
                           .size = 12,
                           .weight = Weight::Medium,
                       };
                }) | Foreground{selected ? background::page : *folder.color}
                   | Padding{11, 6}
                   | Background{[=] {
                         Fill(
                            Capsule{},
                            selected ? *folder.color : background::card,
                            Border{selected ? *folder.color : background::line});
                     }};
            });
        }
    });
}};

} // namespace

Component const new_note([](Notebook book,
                            Folder folder) {
    State title{""};
    State body{""};
    State focused{true};
    State target{std::ranges::contains(kChoices, folder) ? folder : kChoices.front()};

    std::vector<Choice<Folder>> choices;
    for (Folder const choice : kChoices) {
        choices.push_back({choice, folder_info(choice).name});
    }

    Column({.spacing = 12}, [=] {
        TextField(title, {.placeholder = "Title"})
           | Focused{focused}
           | Font{
               .size = 28,
               .weight = Weight::Bold,
           };
        Picker(target, choices)
           | folder_picker
           | kLeft;
        TextEditor(body, {.placeholder = "Write something"})
           | Font{.size = 15};
    }) | Padding{24, 8, 24, 16}
       | Frame{
           .width = kInfinity,
           .height = kInfinity,
           .max_width = 680,
       }
       | Frame{kInfinity, kInfinity}
       | NavigationTitle{"New note"}
       | NavigationActions{[=] {
             Button(
                "Save",
                [=] {
                    book.add(
                       *target,
                       *title,
                       *body);
                },
                ink_button)
                | Shortcut{"s"}
                | Disabled{(*title).empty()};
         }}
       | NavigationTransition::SlideUp; // the other screens use the one of the style
});

} // namespace notes
