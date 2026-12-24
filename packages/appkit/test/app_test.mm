// The layers and the views of real widgets, in a window that is not on the screen.
#include "../src/app.hpp"
#include "../src/text.hpp"
#include "../src/window.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/composition/composition.hpp"
#include "compose/reactive/state.hpp"

#include <gtest/gtest.h>

#include <array>
#include <stdexcept>
#include <string>
#include <vector>

namespace compose::appkit {
namespace {

constexpr Frame kWindow{.width = kInfinity, .height = kInfinity, .align = {Align::Start, Align::Start}};

/// An app with one window of 200 x 100. The window does not show, because NSApp does not run.
struct Fixture {
  App app;
  explicit Fixture(NodeBuilder content) : app([content] { Window({.width = 200, .height = 100}, content); }) {
    [NSApplication sharedApplication];
    app.update();
    [window() displayIfNeeded];
  }
  NSWindow *window() { return app.windows().at(0)->window(); }
  NSView *root() { return window().contentView; }
  NSUInteger own_layers(NSView *view) const { return view.layer.sublayers.count - view.subviews.count; }
};

NSEvent *mouse(NSEventType type, NSPoint point) {
  return [NSEvent mouseEventWithType:type location:point modifierFlags:0 timestamp:0 windowNumber:0 context:nil eventNumber:0 clickCount:1 pressure:1];
}

/// Clicks at a point from the top left corner, through the AppKit hit test.
void click(NSView *root, NSPoint point) {
  NSView *target = [root hitTest:[root.superview convertPoint:point fromView:root]];
  NSPoint const in_window = [root convertPoint:point toView:nil];
  [target mouseDown:mouse(NSEventTypeLeftMouseDown, in_window)];
  [target mouseUp:mouse(NSEventTypeLeftMouseUp, in_window)];
}

using Pixel = std::array<int, 3>;

/// Draws the layers into a bitmap, and reads one pixel from the top left corner.
struct Bitmap {
  static constexpr int kWidth = 200;
  static constexpr int kHeight = 100;
  std::vector<unsigned char> bytes = std::vector<unsigned char>(static_cast<std::size_t>(kWidth * kHeight * 4), 255);

  explicit Bitmap(NSView *view) {
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef context = CGBitmapContextCreate(bytes.data(), kWidth, kHeight, 8, static_cast<std::size_t>(kWidth) * 4, space, static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedLast));
    CGContextTranslateCTM(context, 0, kHeight);
    CGContextScaleCTM(context, 1, -1);
    [view.window displayIfNeeded];
    [CATransaction flush];
    [view.layer renderInContext:context];
    CGContextRelease(context);
    CGColorSpaceRelease(space);
  }
  Pixel at(int x, int y) const {
    auto const i = static_cast<std::size_t>((y * kWidth + x) * 4);
    return {bytes[i], bytes[i + 1], bytes[i + 2]};
  }
  /// The number of dark pixels in rows [from, to).
  int dark(int from, int to) const {
    int count = 0;
    for (int y = from; y < to; ++y) {
      for (int x = 0; x < kWidth; ++x) {
        count += at(x, y)[0] < 128 ? 1 : 0;
      }
    }
    return count;
  }
};

} // namespace

TEST(Window, AnElementIsALayerUntilItHasAnEvent) {
  Fixture f([] {
    Column([] {
      Text("a") | Padding{4} | Background{[] { Rectangle({}); }};
      Text("b") | OnClick{[] {}};
    });
  });
  EXPECT_EQ(f.root().subviews.count, 1u);
  EXPECT_EQ(f.own_layers(f.root()), 2u); // the rectangle and the text "a"
  EXPECT_EQ(f.own_layers(f.root().subviews[0]), 1u);
}

TEST(Window, TheLayoutSetsTheFrames) {
  Fixture f([] {
    Row([] {
      Rectangle({}) | Frame{.width = 30};
      Rectangle({}) | Padding{5} | OnClick{[] {}};
    });
  });
  EXPECT_TRUE(NSEqualRects(f.root().layer.sublayers[0].frame, NSMakeRect(0, 0, 30, 100)) || NSEqualRects(f.root().layer.sublayers[1].frame, NSMakeRect(0, 0, 30, 100)));
  NSView *view = f.root().subviews[0];
  EXPECT_TRUE(NSEqualRects(view.frame, NSMakeRect(30, 0, 170, 100)));
  EXPECT_TRUE(NSEqualRects(view.layer.sublayers[0].frame, NSMakeRect(5, 5, 160, 90))); // relative to the view

  [f.window() setContentSize:NSMakeSize(100, 50)];
  EXPECT_TRUE(NSEqualRects(view.frame, NSMakeRect(30, 0, 70, 50)));
}

TEST(Window, AClickChangesTheStateAndTheText) {
  State count{0};
  Fixture f([=] { Text("clicks " + std::to_string(*count)) | Frame{.width = 200, .height = 100} | OnClick{[=] { count = *count + 1; }}; });
  click(f.root(), {100, 50});
  EXPECT_EQ(*count, 1);
  f.app.update();
  EXPECT_STREQ(f.root().subviews[0].accessibilityLabel.UTF8String, "clicks 1");
}

TEST(Window, TheInnerClickWinsAndTheRestGoesToTheOuterOne) {
  std::string log;
  Fixture f([&log] {
    Row([&log] {
      Rectangle({}) | Frame{.width = 50} | OnClick{[&log] { log += "inner "; }};
      Rectangle({});
    }) | OnClick{[&log] { log += "outer "; }};
  });
  click(f.root(), {10, 50});
  click(f.root(), {150, 50});
  EXPECT_EQ(log, "inner outer ");
}

TEST(Window, TheFrontViewGetsTheClickAfterItAppears) {
  std::string log;
  State show{false};
  Fixture f([&log, show] {
    Box([&log, show] {
      if (*show) {
        Rectangle({}) | OnClick{[&log] { log += "back "; }};
      }
      Rectangle({}) | OnClick{[&log] { log += "front "; }};
    });
  });
  show = true;
  f.app.update();
  ASSERT_EQ(f.root().subviews.count, 2u);
  click(f.root(), {100, 50});
  EXPECT_EQ(log, "front ");
}

TEST(App, TheStateDecidesWhichWindowsAreOpen) {
  State open{true};
  State title{"a"};
  App app([=] {
    Window({.title = *title}, [] { Text("main"); });
    if (*open) {
      Window({.on_close = [=] { open = false; }}, [] { Text("second"); });
    }
  });
  ASSERT_EQ(app.windows().size(), 2u);
  NSWindow *first = app.windows()[0]->window();

  // The close button asks the app, and the window goes away with the next update.
  EXPECT_FALSE([app.windows()[1]->window().delegate windowShouldClose:app.windows()[1]->window()]);
  EXPECT_EQ(app.windows().size(), 2u);
  title = "b";
  app.update();
  ASSERT_EQ(app.windows().size(), 1u);
  EXPECT_EQ(app.windows()[0]->window(), first);
  EXPECT_STREQ(first.title.UTF8String, "b");

  // Without on_close, the native window closes immediately.
  EXPECT_TRUE([first.delegate windowShouldClose:first]);
  EXPECT_FALSE(app.windows()[0]->is_open());
}

TEST(App, AFontOnAWindowAppliesToItsContent) {
  App app([] { Window({}, [] { Text("x"); }) | Font{.size = 60}; });
  app.update();
  EXPECT_GT(app.windows().at(0)->window().contentView.layer.sublayers[0].frame.size.height, 60);
}

TEST(App, AMisplacedWindowGivesAnError) {
  EXPECT_THROW(App([] { Text("no window"); }), std::logic_error);
  EXPECT_THROW(App([] { Window({}, [] { Window({}, [] {}); }); }), std::logic_error);
}

TEST(Style, TheNearestFontWinsForEachMember) {
  Fixture f([] {
    Column([] {
      Text("x") | Font{.size = 40};
      Text("x");
    }) | Font{.size = 10, .weight = Weight::Bold};
  });
  std::vector<double> heights;
  for (CALayer *layer in f.root().layer.sublayers) {
    heights.push_back(layer.frame.size.height);
  }
  ASSERT_EQ(heights.size(), 2u);
  EXPECT_GT(heights[0], 40);
  EXPECT_LT(heights[1], 20);
}

TEST(Text, WrapsAtTheOfferedWidth) {
  TextElement text;
  text.set("one two three four", {});
  Size const ideal = text.measure({});
  Size const narrow = text.measure({ideal.width / 2, std::nullopt});
  EXPECT_LE(narrow.width, ideal.width / 2);
  EXPECT_GE(narrow.height, ideal.height * 2 - 1);
}

// AppKit keeps its own order of the subviews, so zPosition gives the paint order. A bitmap from renderInContext ignores it.
TEST(Window, LayersAndViewsShareOnePaintOrder) {
  Fixture f([] {
    Rectangle({.radius = 2}) | OnClick{[] {}} | Background{[] { Rectangle({.radius = 1}); }} | Overlay{[] { Rectangle({.radius = 3}); }};
  });
  NSArray<CALayer *> *layers = [f.root().layer.sublayers sortedArrayUsingDescriptors:@[ [NSSortDescriptor sortDescriptorWithKey:@"zPosition" ascending:YES] ]];
  ASSERT_EQ(layers.count, 3u);
  EXPECT_EQ(layers[0].cornerRadius, 1);
  EXPECT_EQ(layers[1], f.root().subviews[0].layer);
  EXPECT_EQ(layers[2].cornerRadius, 3);
}

TEST(Pixels, ATextIsUprightAndAtTheTop) {
  // An "L" has its long line at the bottom.
  Fixture f([] { Text("L") | Font{.size = 60, .weight = Weight::Bold} | TextColor{{0, 0, 0}} | kWindow; });
  Bitmap const bitmap(f.root());
  int first = 0;
  while (first < Bitmap::kHeight && bitmap.dark(first, first + 1) == 0) {
    ++first;
  }
  int last = Bitmap::kHeight - 1;
  while (last > first && bitmap.dark(last, last + 1) == 0) {
    --last;
  }
  ASSERT_GT(last - first, 30);
  EXPECT_LT(last, 75);
  EXPECT_GT(bitmap.dark(last - 5, last), 2 * bitmap.dark(first, first + 5));
}

} // namespace compose::appkit
