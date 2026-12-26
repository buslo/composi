#include "components/problem_page.hpp"

#include "theme.hpp"

#include "composi/ui/widgets.hpp"

namespace mail {

Component const problem_page([](std::string text,
                                std::function<void()> retry) {
    Column({.spacing = 12}, [=] {
        Text(text)
           | Foreground{foreground::muted};
        Button("Try again", retry);
    }) | Frame{kInfinity, kInfinity};
});

Component const problem_bar([](std::string text,
                               std::function<void()> retry) {
    Row({.spacing = 8}, [=] {
        Text(text)
           | Font{.size = 12}
           | Foreground{foreground::muted}
           | MaxLines{2};
        Spacer();
        Button("Try again", retry);
    }) | Padding{12, 6};
});

} // namespace mail
