#include "../rule.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>
#include <vector>

namespace lint {

namespace {

std::vector<Violation> check(SourceFile const &file) {
    std::string_view const name = std::string_view(file.path).substr(file.path.rfind('/') + 1);
    constexpr std::array<std::string_view, 6> places{"theme.hpp", "theme.cpp", "style.hpp", "style.cpp", "styles.hpp", "styles.cpp"};
    if (!file.is_in("examples/") || std::ranges::contains(places, name)) {
        return {};
    }
    std::vector<Violation> found;
    for (std::size_t i = 0; i + 2 < file.tokens.size(); ++i) {
        bool const makes_color = (file.tokens[i].text == "rgb" && file.tokens[i + 1].text == "(") || (file.tokens[i].text == "Color" && file.tokens[i + 1].text == "{");
        if (makes_color && std::isdigit(static_cast<unsigned char>(file.tokens[i + 2].text[0])) != 0) {
            found.push_back(file.violation(theme_colors.name, file.tokens[i], "Give this color a name in the theme, so it can change with the appearance."));
        }
    }
    return found;
}

} // namespace

Rule const theme_colors{
    .name = "theme-colors",
    .description = "In an example, the colors are in theme or style files.",
    .check_file = check,
};

} // namespace lint
