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

} // namespace mail
