// Style keys, themes, and materials.
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <concepts>
#include <string>

namespace composi::ui {
namespace {

constexpr Color kRed{1, 0, 0};
constexpr Color kBlue{0, 0, 1};
constexpr Pixel kRedPixel{255, 0, 0};
constexpr Pixel kBluePixel{0, 0, 255};

ColorKey const text_key{kRed};
PaintKey const back_key{kRed};

Theme const kBlueTheme{
    {text_key, kBlue},
    {back_key, kBlue},
};

// A text cannot have a material.
static_assert(std::constructible_from<ColorStyle, ColorKey const &>);
static_assert(!std::constructible_from<ColorStyle, PaintKey const &>);

NSVisualEffectView *effect(NSView *parent) {
    NSView *view = parent.subviews.firstObject;
    return [view isKindOfClass:NSVisualEffectView.class] ? static_cast<NSVisualEffectView *>(view) : nil;
}

} // namespace

TEST(Style, AKeyHasItsDefaultWithoutATheme) {
    Fixture f([] {
        Spacer() | Background{back_key};
    });
    EXPECT_EQ(Bitmap(f.root()).at(100, 50), kRedPixel);
}

TEST(Style, AColorIsABackground) {
    Fixture f([] {
        Spacer() | Background{kBlue};
    });
    EXPECT_EQ(Bitmap(f.root()).at(100, 50), kBluePixel);
}

TEST(Style, AChangeOfTheThemeReachesANestedComponent) {
    State blue{false};
    int runs = 0;
    Component const leaf([&runs] {
        ++runs;
        Fill(Rectangle{}, back_key);
    });
    Fixture f([=, &leaf] {
        ProvideTheme(*blue ? kBlueTheme : Theme{}, [&leaf] {
            Box([&leaf] {
                leaf();
            });
        });
    });
    EXPECT_EQ(Bitmap(f.root()).at(100, 50), kRedPixel);
    blue = true;
    f.app.update();
    EXPECT_EQ(Bitmap(f.root()).at(100, 50), kBluePixel);
    EXPECT_EQ(runs, 2);
}

TEST(Style, TheNearestThemeWinsForEachKey) {
    Fixture f([] {
        ProvideTheme(kBlueTheme, [] {
            ProvideTheme(
               {
                   {text_key, Color{0, 1, 0}},
               },
               [] {
                   Row([] {
                       Fill(Rectangle{}, back_key);
                       Fill(Rectangle{}, text_key);
                   });
               });
        });
    });
    Bitmap const bitmap(f.root());
    EXPECT_EQ(bitmap.at(50, 50), kBluePixel);
    EXPECT_EQ(bitmap.at(150, 50), (Pixel{0, 255, 0}));
}

TEST(Style, AForegroundReadsItsKeyAtTheText) {
    Fixture f([] {
        Box([] {
            ProvideTheme(kBlueTheme, [] {
                Text("████████") | Font{.size = 60};
            });
        }) | Foreground{text_key};
    });
    Pixel const pixel = Bitmap(f.root()).at(100, 50);
    EXPECT_GT(pixel[2], 200);
    EXPECT_LT(pixel[0], 50);
}

TEST(Style, ABorderTakesAKey) {
    Fixture f([] {
        ProvideTheme(kBlueTheme, [] {
            Fill(
               Rectangle{},
               kRed,
               Border{text_key, 10});
        });
    });
    Bitmap const bitmap(f.root());
    EXPECT_EQ(bitmap.at(3, 50), kBluePixel);
    EXPECT_EQ(bitmap.at(100, 50), kRedPixel);
}

TEST(Material, SetsTheNativeView) {
    Fixture f([] {
        Spacer() | Background{Material{
            MaterialKind::Sidebar,
            Blend::WithinWindow,
            Appearance::Dark,
        }};
    });
    NSVisualEffectView *view = effect(f.root());
    ASSERT_NE(view, nil);
    EXPECT_EQ(view.material, NSVisualEffectMaterialSidebar);
    EXPECT_EQ(view.blendingMode, NSVisualEffectBlendingModeWithinWindow);
    EXPECT_TRUE([view.appearance.name isEqualToString:NSAppearanceNameDarkAqua]);
    EXPECT_TRUE(NSEqualRects(view.frame, NSMakeRect(0, 0, 200, 100)));
    EXPECT_EQ(view.maskImage, nil);
}

TEST(Material, TheMaskFollowsTheShapeAndTheSize) {
    Fixture f([] {
        Fill(
           RoundedRectangle{20},
           Material{},
           Border{kRed, 2});
    });
    EXPECT_TRUE(NSEqualSizes(effect(f.root()).maskImage.size, NSMakeSize(200, 100)));
    [f.window() setContentSize:NSMakeSize(100, 50)];
    NSImage *mask = effect(f.root()).maskImage;
    ASSERT_TRUE(NSEqualSizes(mask.size, NSMakeSize(100, 50)));
    NSBitmapImageRep *pixels = [[NSBitmapImageRep alloc] initWithData:mask.TIFFRepresentation];
    EXPECT_LT([pixels colorAtX:0 y:0].alphaComponent, 0.1);
    EXPECT_GT([pixels colorAtX:pixels.pixelsWide / 2 y:pixels.pixelsHigh / 2].alphaComponent, 0.9);
}

TEST(Material, AThemeChangesAColorToAMaterialAndBack) {
    State glass{false};
    Theme const theme{
        {back_key, Material{}},
    };
    Fixture f([=] {
        ProvideTheme(*glass ? theme : Theme{}, [] {
            Spacer() | Background{back_key};
        });
    });
    for (int round = 0; round < 2; ++round) {
        glass = true;
        f.app.update();
        [f.window() displayIfNeeded]; // AppKit connects the layer of a new view here
        EXPECT_NE(effect(f.root()), nil);
        EXPECT_EQ(f.own_layers(f.root()), 0u);
        glass = false;
        f.app.update();
        EXPECT_EQ(f.root().subviews.count, 0u);
        EXPECT_EQ(Bitmap(f.root()).at(100, 50), kRedPixel);
    }
}

TEST(Material, LetsAClickThrough) {
    std::string log;
    Fixture f([&log] {
        Text("a")
           | Frame{200, 100}
           | Background{Material{}}
           | OnClick{[&log] {
                 log += "click";
             }};
    });
    click(f.root(), {10, 10});
    EXPECT_EQ(log, "click");
}

} // namespace composi::ui
