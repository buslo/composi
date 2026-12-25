#include "../rule.hpp"

#include <algorithm>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace lint {

namespace {

/// The packages that each package can use. A test can use more.
std::map<std::string_view, std::vector<std::string_view>> const kLayers{
    {"reactive", {}},
    {"composition", {"reactive"}},
    {"layout", {"composition", "reactive"}},
    {"query", {"composition", "reactive"}},
    {"ui", {"layout", "composition", "reactive"}},
    {"tui", {"composition", "reactive"}},
    {"appkit", {"ui", "layout", "composition", "reactive"}},
    {"win32", {"ui", "layout", "composition", "reactive"}},
};

std::vector<Violation> check(SourceFile const &file) {
    if (!file.is_in("packages/") || file.path.contains("/test/")) {
        return {};
    }
    std::string_view const rest = std::string_view(file.path).substr(9);
    std::string_view const package = rest.substr(0, rest.find('/'));
    auto const layer = kLayers.find(package);
    if (layer == kLayers.end()) {
        return {};
    }
    std::vector<Violation> found;
    for (Token const &token : file.tokens) {
        if (token.kind != TokenKind::Include) {
            continue;
        }
        if (std::size_t const at = token.text.find("\"composi/"); at != std::string_view::npos) {
            std::string_view const after = token.text.substr(at + 9);
            std::string_view const used = after.substr(0, after.find('/'));
            if (used != package && !std::ranges::contains(layer->second, used)) {
                found.push_back(file.violation(package_layers.name, token, "The package " + std::string(package) + " cannot use " + std::string(used) + "."));
            }
        }
        bool const is_apple = token.text.contains("<AppKit/") || token.text.contains("<QuartzCore/") || token.text.contains("<Foundation/");
        bool const is_windows = token.text.contains("<windows.h>") || token.text.contains("<d2d1") || token.text.contains("<dwrite");
        if ((is_apple && package != "appkit") || (is_windows && package != "win32")) {
            found.push_back(file.violation(package_layers.name, token, "Only the package of the platform can use its headers."));
        }
    }
    return found;
}

} // namespace

Rule const package_layers{
    .name = "package-layers",
    .description = "A package uses only the packages below it, and only appkit and win32 use the headers of a platform.",
    .check_file = check,
};

} // namespace lint
