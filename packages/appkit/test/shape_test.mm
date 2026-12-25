// Shapes, images, and clips.
#include "../src/image.hpp"
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <string>

namespace composi::ui {
namespace {

constexpr Color kRed{1, 0, 0};
constexpr Pixel kRedPixel{255, 0, 0};
constexpr Pixel kWhitePixel{255, 255, 255};

/// A triangle with its corner at the top left.
Path corner() {
    return Path{[](Outline &line, Size size) {
        line.move_to({0, 0}).line_to({size.width, 0}).line_to({0, size.height}).close();
    }};
}

/// Writes a PNG of 40 x 20 with a red top half and a blue bottom half.
std::string test_image() {
    NSBitmapImageRep *bitmap = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:40 pixelsHigh:20 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    for (NSInteger y = 0; y < 20; ++y) {
        for (NSInteger x = 0; x < 40; ++x) {
            NSUInteger pixel[] = {
                y < 10 ? 255u : 0u,
                0,
                y < 10 ? 0u : 255u,
                255,
            };
            [bitmap setPixel:pixel atX:x y:y];
        }
    }
    NSString *path = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingString:@".png"]];
    [[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:path atomically:YES];
    return path.UTF8String;
}

std::string write_svg(char const *source) {
    NSString *path = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingString:@".svg"]];
    [@(source) writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:nil];
    return path.UTF8String;
}

} // namespace

TEST(Fill, ACircleTakesACenteredSquare) {
    Fixture f([] {
        Fill(Circle{}, kRed);
    });
    CALayer *layer = f.root().layer.sublayers[0];
    EXPECT_TRUE(NSEqualRects(layer.frame, NSMakeRect(50, 0, 100, 100)));
    EXPECT_EQ(layer.cornerRadius, 50);
}

TEST(Fill, TheRadiusFollowsTheSize) {
    Fixture f([] {
        Column([] {
            Fill(Capsule{}, kRed) | Frame{.height = 30};
            Fill(RoundedRectangle{500}, kRed) | Frame{.height = 20};
            Fill(
               RoundedRectangle{4},
               kRed,
               Border{{}, 2})
               | Frame{.height = 20};
        });
    });
    NSArray<CALayer *> *layers = f.root().layer.sublayers;
    EXPECT_EQ(layers[0].cornerRadius, 15);
    EXPECT_EQ(layers[1].cornerRadius, 10);
    EXPECT_EQ(layers[2].cornerRadius, 4);
    EXPECT_EQ(layers[2].borderWidth, 2);
}

TEST(Fill, APathStartsAtTheTopLeftAndFollowsTheSize) {
    Fixture f([] {
        Fill(corner(), kRed);
    });
    Bitmap const bitmap(f.root());
    EXPECT_EQ(bitmap.at(10, 10), kRedPixel);
    EXPECT_EQ(bitmap.at(190, 90), kWhitePixel);

    [f.window() setContentSize:NSMakeSize(100, 50)];
    auto *layer = static_cast<CAShapeLayer *>(f.root().layer.sublayers[0]);
    EXPECT_TRUE(CGRectEqualToRect(CGPathGetBoundingBox(layer.path), CGRectMake(0, 0, 100, 50)));
}

TEST(Fill, AStateChangesTheShapeAndTheColor) {
    State round{true};
    Fixture f([=] {
        Fill(*round ? Shape{corner()} : Shape{Rectangle{}}, *round ? Color{} : kRed);
    });
    round = false;
    f.app.update();
    auto *layer = static_cast<CAShapeLayer *>(f.root().layer.sublayers[0]);
    EXPECT_EQ(layer.path, nullptr);
    EXPECT_EQ(Bitmap(f.root()).at(100, 50), kRedPixel);
}

TEST(Image, TheFitDecidesTheSize) {
    std::string const file = test_image();
    auto const size = [&](Fit fit, Proposal proposal) {
        ImageElement image;
        image.set(
           file,
           fit,
           {});
        return image.measure(proposal);
    };
    EXPECT_EQ(size(Fit::ScaleDown, {}), (Size{40, 20}));
    EXPECT_EQ(size(Fit::ScaleDown, {200, 100}), (Size{40, 20}));
    EXPECT_EQ(size(Fit::ScaleDown, {20, 100}), (Size{20, 10}));
    EXPECT_EQ(size(Fit::Contain, {200, 60}), (Size{120, 60}));
    EXPECT_EQ(size(Fit::Contain, {80, std::nullopt}), (Size{80, 40}));
    EXPECT_EQ(size(Fit::Cover, {30, 30}), (Size{30, 30}));
    EXPECT_EQ(size(Fit::Stretch, {30, std::nullopt}), (Size{30, 15}));
}

TEST(Image, IsUprightInAWindowAndInAClip) {
    std::string const file = test_image();
    for (bool const clip : {false, true}) {
        Fixture f([=] {
            Chain image = Image(file, Fit::Stretch);
            if (clip) {
                std::move(image) | Clip{RoundedRectangle{10}};
            }
        });
        Bitmap const bitmap(f.root());
        EXPECT_GT(bitmap.at(100, 20)[0], 200) << clip;
        EXPECT_GT(bitmap.at(100, 80)[2], 200) << clip;
        EXPECT_LT(bitmap.at(100, 80)[0], 60) << clip;
    }
}

TEST(Image, AnSvgHasTheColorOfTheText) {
    // `currentColor` at the left, and blue at the right.
    std::string const file = write_svg(R"(<svg xmlns="http://www.w3.org/2000/svg" width="20" height="10"><path fill="currentColor" d="M0 0h10v10H0z"/><path fill="#0000ff" d="M10 0h10v10H10z"/></svg>)");
    State color{kRed};
    Fixture f([=] {
        Image(file, Fit::Contain) | Foreground{*color};
    }); // 200 x 100
    EXPECT_EQ(Bitmap(f.root()).at(50, 50), kRedPixel);
    Pixel const blue{0, 0, 255};
    EXPECT_EQ(Bitmap(f.root()).at(150, 50), blue);
    color = Color{0, 0, 0, 0.5};
    f.app.update();
    EXPECT_NEAR(
       Bitmap(f.root()).at(50, 50)[0],
       128,
       2);
}

TEST(Image, TheNearestForegroundWins) {
    std::string const icon = write_svg(R"(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="100"><path fill="currentColor" d="M0 0h100v100H0z"/></svg>)");
    std::string const photo = test_image();
    Fixture f([=] {
        Row([=] {
            Image(icon) | Foreground{kRed};
            Image(icon);
        }) | Foreground{{0, 0, 1}};
    });
    EXPECT_EQ(Bitmap(f.root()).at(50, 50), kRedPixel);
    EXPECT_EQ(Bitmap(f.root()).at(150, 50), (Pixel{0, 0, 255}));

    Fixture g([=] {
        Image(photo, Fit::Contain) | Foreground{{0, 0, 0}};
    }); // an image without currentColor keeps its colors
    EXPECT_GT(Bitmap(g.root()).at(100, 20)[0], 200);
}

TEST(Image, AnSvgStaysSharpAtANewSize) {
    // Black at the left. A bitmap of 4 x 2 has a wide gray edge at 200 x 100.
    std::string const file = write_svg(R"(<svg xmlns="http://www.w3.org/2000/svg" width="4" height="2"><path d="M0 0h2v2H0z"/></svg>)");
    State width{4};
    Fixture f([=] {
        Image(file, Fit::Contain) | Frame{.width = static_cast<double>(*width)};
    });
    width = 200;
    f.app.update();
    Bitmap const bitmap(f.root());
    EXPECT_LT(bitmap.at(97, 50)[0], 20);
    EXPECT_GT(bitmap.at(103, 50)[0], 235);
}

TEST(Image, AMissingFileTakesNoSpace) {
    ImageElement image;
    image.set(
       "no such file.png",
       Fit::Cover,
       {});
    EXPECT_EQ(image.measure({30, 30}), (Size{}));
}

TEST(Clip, IsALayerUntilItsContentHasAView) {
    State button{false};
    Fixture f([=] {
        Box([=] {
            Fill(Rectangle{}, kRed);
            if (*button) {
                Text("x") | OnClick{[] {}};
            }
        }) | Clip{Circle{}};
    });
    for (int round = 0; round < 2; ++round) {
        button = false;
        f.app.update();
        EXPECT_EQ(f.root().subviews.count, 0u);
        ASSERT_EQ(f.root().layer.sublayers.count, 1u);
        EXPECT_EQ(f.root().layer.sublayers[0].sublayers.count, 1u);

        button = true;
        f.app.update();
        [f.window() displayIfNeeded]; // AppKit connects the layer of a new view here
        ASSERT_EQ(f.root().subviews.count, 1u);
        EXPECT_EQ(f.own_layers(f.root()), 0u);
        EXPECT_EQ(f.root().subviews[0].subviews.count, 1u);
        EXPECT_EQ(f.own_layers(f.root().subviews[0]), 1u);
    }
}

TEST(Clip, CutsThePicture) {
    Fixture f([] {
        Fill(Rectangle{}, kRed) | Clip{RoundedRectangle{40}};
    });
    Bitmap const bitmap(f.root());
    EXPECT_EQ(bitmap.at(1, 1), kWhitePixel);
    EXPECT_EQ(bitmap.at(100, 50), kRedPixel);
}

TEST(Clip, CutsTheClicks) {
    std::string log;
    Fixture f([&log] {
        Fill(Rectangle{}, kRed)
           | OnClick{[&log] {
                 log += "inner ";
             }}
           | Clip{corner()}
           | OnClick{[&log] {
                 log += "outer ";
             }};
    });
    click(f.root(), {10, 10});
    click(f.root(), {190, 90});
    EXPECT_EQ(log, "inner outer ");
}

} // namespace composi::ui
