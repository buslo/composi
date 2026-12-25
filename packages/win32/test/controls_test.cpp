// The controls that `ui` draws, with the pointer and the keyboard of this package, and the images.
#include "fixture.hpp"

#include "click.hpp"
#include "fill.hpp"
#include "image.hpp"
#include "input.hpp"

#include "composi/reactive/state.hpp"

#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

namespace composi::ui {
namespace {

struct TemporaryFile {
    std::filesystem::path path;
    TemporaryFile(std::string const &name,
                  std::string const &content)
        : path(std::filesystem::temp_directory_path() / ("composi_" + std::to_string(GetCurrentProcessId()) + name)) {
        std::ofstream(path, std::ios::binary) << content;
    }
    ~TemporaryFile() {
        std::filesystem::remove(path);
    }
};

} // namespace

TEST(Toggle, AClickAndAKeyWriteTheState) {
    State<bool> on{false};
    Fixture f([=] {
        Toggle(on);
    });
    f.click({100, 50});
    EXPECT_TRUE(on.peek());
    f.key({.key = kTabKey});
    f.key({.key = kSpaceKey});
    EXPECT_FALSE(on.peek());
}

TEST(Slider, ADragAndTheKeysChangeTheValue) {
    State<double> value{0};
    Fixture f([=] {
        Slider(value, {.step = 0.1});
    });
    f.press_drag_release({{10, 50}, {100, 50}});
    EXPECT_NEAR(
       value.peek(),
       0.5,
       0.11);
    double const before = value.peek();
    f.key({.key = kTabKey});
    f.key({.key = kRightKey});
    EXPECT_NEAR(
       value.peek(),
       before + 0.1,
       1e-6);
}

TEST(SplitView, ADragChangesTheLength) {
    State<double> length{80};
    Fixture f([=] {
        SplitView(
           length,
           {
               .min = 50,
               .max = 120,
               .min_rest = 40,
           },
           [] {
               Fill(Rectangle{}, {1, 0, 0});
           },
           [] {
               Fill(Rectangle{}, {0, 1, 0});
           });
    });
    f.press_drag_release({{80, 50}, {100, 50}});
    EXPECT_NEAR(
       length.peek(),
       100,
       2);
    f.press_drag_release({{100, 50}, {190, 50}});
    EXPECT_NEAR(
       length.peek(),
       120,
       2);
}

TEST(Image, TheFitDecidesTheSize) {
    TemporaryFile const file(
       ".svg",
       R"(<svg xmlns="http://www.w3.org/2000/svg" width="40" height="20" viewBox="0 0 40 20"><rect width="40" height="20" fill="currentColor"/></svg>)");
    std::string const path = narrow(file.path.wstring());
    Fixture f([=] {
        Box([=] {
            Image(path);
            Image(path, Fit::Contain);
            Image("no such file.png");
        });
    });
    auto const images = f.all<ImageElement>();
    EXPECT_NEAR(
       images[0]->rect().size.width,
       40,
       1);
    EXPECT_NEAR(
       images[1]->rect().size.width,
       200,
       1);
    EXPECT_NEAR(
       images[1]->rect().size.height,
       100,
       1);
    EXPECT_NEAR(
       images[2]->rect().size.width,
       0,
       0.1);
}

TEST(Fill, EachPaintAndShapeCanFollowAnother) {
    State<int> step{0};
    Fixture f([=] {
        switch (*step) {
        case 0:
            Fill(Rectangle{}, {1, 0, 0});
            break;
        case 1:
            Fill(
               RoundedRectangle{8},
               {1, 0, 0},
               Border{{0, 0, 1}, 2});
            break;
        default:
            Fill(Circle{}, *step == 2 ? PaintStyle(Material{}) : PaintStyle(Color{0, 1, 0}));
        }
        Fill(Path{[](Outline &line, Size size) {
                 line.move_to({0, 0}).line_to({size.width, 0}).line_to({0, size.height}).close();
             }},
             {0, 0, 1})
           | Animated{*step};
    });
    for (int i = 1; i < 4; ++i) {
        step = i;
        f.app.update();
        EXPECT_EQ(f.all<FillElement>().size(), 2U);
    }
}

TEST(Effects, AcceptEachModifier) {
    State<bool> on{false};
    Fixture f([=] {
        Text("a")
           | Opacity{*on ? 1.0 : 0.5}
           | Shadow{}
           | Tooltip{"help"}
           | Cursor{CursorShape::Hand}
           | Clip{RoundedRectangle{4}}
           | Animated{*on};
        ProgressView();
        Spinner();
    });
    on = true;
    f.app.update();
    f.move({100, 20});
}

} // namespace composi::ui
