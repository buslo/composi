// The native controls, and the containers of a form.
#include "fixture.hpp"

#include "compose/appkit/widgets.hpp"

#include "compose/reactive/state.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <string>

namespace compose::appkit {
namespace {

/// Runs the action of a control, as after a change of the user.
void send(NSControl *control) { [control sendAction:control.action to:control.target]; }

} // namespace

TEST(Button, TakesItsOwnContent) {
    int clicks = 0;
    Fixture f([&clicks] {
        Button([] {
            Text("a");
            Text("b");
        },
               [&clicks] { ++clicks; }) |
            kWindow;
    });
    click(f.root(), NSMakePoint(15, 10));
    EXPECT_EQ(clicks, 1);
    EXPECT_STREQ(f.root().subviews[0].accessibilityLabel.UTF8String, "a b");
}

TEST(Toggle, TheStateAndTheKnobAreTheSame) {
    State on{false};
    int runs = 0;
    Fixture f([=, &runs] {
        ++runs;
        Toggle("Wi-Fi", on);
    });
    NSView *toggle = button(f.root());
    auto const knob = [&] { return toggle.subviews[0].layer.sublayers[1].frame.origin.x; };
    EXPECT_STREQ(toggle.accessibilityLabel.UTF8String, "Wi-Fi");
    EXPECT_EQ(knob(), 2);
    click(f.root(), toggle);
    EXPECT_TRUE(*on);
    f.app.update();
    EXPECT_EQ(knob(), 38 - 2 - 18);
    on = false;
    f.app.update();
    EXPECT_EQ(knob(), 2);
    EXPECT_EQ(runs, 1);
}

TEST(Toggle, GoesToTheRightEdgeOnlyInASection) {
    State on{false};
    Fixture plain([=] { Toggle("a", on) | kWindow; });
    auto const right = [](Fixture &f) { return NSMaxX([f.root() convertRect:button(f.root()).bounds fromView:button(f.root())]); };
    EXPECT_LT(right(plain), 100);
    Fixture f([=] { Section([=] { Toggle("a", on); }); });
    EXPECT_NEAR(right(f), 200 - 12, 1);
}

namespace {

/// Presses the slider at x, moves to `to`, and releases.
void drag(Fixture &f, double x, double to) {
    NSView *view = find_named(f.root(), "ComposeDragSourceView");
    auto const at = [&](NSEventType type, double place) { return mouse(type, [f.root() convertPoint:NSMakePoint(place, 50) toView:nil]); };
    [view mouseDown:at(NSEventTypeLeftMouseDown, x)];
    [view mouseDragged:at(NSEventTypeLeftMouseDragged, to)];
    [view mouseUp:at(NSEventTypeLeftMouseUp, to)];
    f.app.update();
}

/// The left edge of the knob.
double knob(Fixture &f) { return find_named(f.root(), "ComposeDragSourceView").layer.sublayers[2].frame.origin.x; }

void press_key(NSView *view, unichar code) { [view keyDown:key([NSString stringWithCharacters:&code length:1])]; }

} // namespace

TEST(Slider, TheStateAndTheKnobAreTheSame) {
    State value{20.0};
    Fixture f([=] { Slider(value, {.min = 10, .max = 30}); });
    EXPECT_EQ(knob(f), (200 - 18) / 2.0);
    drag(f, 100, 9);
    EXPECT_EQ(*value, 10);
    EXPECT_EQ(knob(f), 0);
    drag(f, 100, 500); // outside of the window
    EXPECT_EQ(*value, 30);
    EXPECT_EQ(knob(f), 200 - 18);
    value = 99; // more than the maximum
    f.app.update();
    EXPECT_EQ(knob(f), 200 - 18);
}

TEST(Slider, AStepLimitsTheValues) {
    State value{0.0};
    Fixture f([=] { Slider(value, {.max = 10, .step = 4}); });
    drag(f, 10, 100);
    EXPECT_EQ(*value, 4);
    NSView *keys = find_named(f.root(), "ComposeKeyView");
    press_key(keys, NSRightArrowFunctionKey);
    EXPECT_EQ(*value, 8);
    press_key(keys, NSDownArrowFunctionKey);
    EXPECT_EQ(*value, 4);
}

TEST(Slider, DoesNotTakeTheFocusOnAClick) {
    State value{0.0};
    Fixture f([=] { Slider(value); });
    [f.window() makeFirstResponder:nil];
    drag(f, 10, 100);
    EXPECT_EQ(f.window().firstResponder, f.window());
}

TEST(ProgressView, ShowsAFractionOrMoves) {
    State<std::optional<double>> done{0.25};
    Fixture f([=] { ProgressView(*done); });
    auto const filled = [&] { return f.root().subviews[0].layer.sublayers[0].sublayers[1]; };
    EXPECT_EQ(filled().superlayer.frame.size.width, 200);
    EXPECT_EQ(filled().frame.size.width, 50);
    EXPECT_EQ(filled().animationKeys.count, 0u);
    done = 7;
    f.app.update();
    EXPECT_EQ(filled().frame.size.width, 200);

    done = std::nullopt;
    f.app.update();
    auto *animation = static_cast<CABasicAnimation *>([filled() animationForKey:@"motion"]);
    ASSERT_NE(animation, nil);
    EXPECT_EQ([animation.fromValue doubleValue], -80); // it starts and ends outside of the bar
    EXPECT_EQ([animation.toValue doubleValue], 200);
    f.app.update();
    EXPECT_EQ([filled() animationForKey:@"motion"], animation); // an update does not start it again
    done = 0.5;
    f.app.update();
    EXPECT_EQ(filled().animationKeys.count, 0u);
}

TEST(Spinner, HasTwoSizesAndTurns) {
    State size{SpinnerSize::Small};
    Fixture f([=] { Spinner(*size); });
    auto const wheel = [&] { return f.root().subviews[0].layer.sublayers[0]; };
    EXPECT_EQ(wheel().frame.size.width, 16);
    EXPECT_EQ(wheel().sublayers.count, 8u);
    auto *animation = static_cast<CAKeyframeAnimation *>([wheel() animationForKey:@"motion"]);
    ASSERT_NE(animation, nil);
    EXPECT_EQ(animation.values.count, 8u);
    size = SpinnerSize::Regular;
    f.app.update();
    EXPECT_EQ(wheel().frame.size.width, 32);
    EXPECT_EQ([wheel() animationForKey:@"motion"], animation); // an update does not start it again
}

TEST(LabeledContent, NamesItsControlAndAlignsItToTheRight) {
    State name{"a"};
    Fixture f([=] { LabeledContent("Name", [=] { TextField(name); }); });
    NSTextField *field = find<NSTextField>(f.root());
    EXPECT_STREQ(field.accessibilityLabel.UTF8String, "Name");
    EXPECT_EQ(field.alignment, NSTextAlignmentRight);
    EXPECT_NEAR(NSMaxX(field.frame), 200, 3);
    EXPECT_GT(NSMinX(field.frame), 20);
}

TEST(GroupBox, IsAsLargeAsItsContent) {
    Fixture f([] { GroupBox([] { Fill(Rectangle{}, {1, 0, 0}) | Frame{20, 20}; }) | kWindow; });
    Bitmap const picture(f.root());
    EXPECT_EQ(picture.at(22, 22), (Pixel{255, 0, 0}));
    EXPECT_NE(picture.at(5, 22), (Pixel{255, 255, 255}));
    EXPECT_EQ(picture.at(50, 22), (Pixel{255, 255, 255}));
}

TEST(Section, HasALineBetweenTwoRows) {
    State more{false};
    Fixture f([=] {
        Section([=] {
            Fill(Rectangle{}, {1, 0, 0}) | Frame{20, 20};
            if (*more) {
                Fill(Rectangle{}, {1, 0, 0}) | Frame{20, 20};
            }
        }) | kWindow;
    });
    auto const lines = [&] {
        Bitmap const picture(f.root());
        int const box = picture.at(100, 4)[0];
        int count = 0;
        for (int y = 8; y < 64; ++y) {
            count += picture.at(100, y)[0] < box - 10 ? 1 : 0;
        }
        return count;
    };
    EXPECT_EQ(lines(), 0);
    more = true;
    f.app.update();
    EXPECT_EQ(lines(), 1);
}

TEST(Section, HasAHeaderAndAFooterWithContent) {
    int clicks = 0;
    Fixture f([&clicks] {
        Section({.header = [&clicks] {
                     Text("a");
                     Spacer();
                     Button("Reset", [&clicks] { ++clicks; });
                 },
                 .footer = "b"},
                [] { Text("row"); }) |
            kWindow;
    });
    NSView *button = f.root().subviews[0];
    EXPECT_NEAR(NSMaxX(button.frame), 200 - 12, 1);
    click(f.root(), NSMakePoint(NSMidX(button.frame), NSMidY(button.frame)));
    EXPECT_EQ(clicks, 1);
    EXPECT_EQ(f.own_layers(f.root()), 5u); // the box, its lines, and three texts
}

TEST(Stepper, ChangesTheStateInSteps) {
    State value{5.0};
    Fixture f([=] { Stepper(value, {.min = 0, .max = 10, .step = 4}); });
    click(f.root(), button(f.root(), 0));
    EXPECT_EQ(*value, 9);
    click(f.root(), button(f.root(), 0));
    EXPECT_EQ(*value, 10);
    f.app.update();
    EXPECT_FALSE(button(f.root(), 0).accessibilityEnabled);
    click(f.root(), button(f.root(), 1));
    EXPECT_EQ(*value, 6);
    press_key(button(f.root(), 1), NSDownArrowFunctionKey); // from the button to the keys around it
    EXPECT_EQ(*value, 2);
}

TEST(DatePicker, TheStateAndTheDateAreTheSame) {
    using namespace std::chrono;
    State date{sys_seconds{sys_days{2026y / December / 24}}};
    Fixture f([=] { DatePicker(date, {.parts = DateParts::DateAndTime}); });
    NSDatePicker *picker = find<NSDatePicker>(f.root());
    EXPECT_EQ(picker.dateValue.timeIntervalSince1970, static_cast<double>((*date).time_since_epoch().count()));
    picker.dateValue = [picker.dateValue dateByAddingTimeInterval:3600];
    send(picker);
    EXPECT_EQ(*date, sys_days{2026y / December / 24} + 1h);
}

TEST(Picker, SelectsASegment) {
    State value{1};
    Fixture f([=] { Picker("Plan", value, {{0, "Free"}, {1, "Pro"}, {2, "Team"}}, {.style = PickerStyle::Segments}); });
    click(f.root(), button(f.root(), 0));
    EXPECT_EQ(*value, 0);
    f.app.update();
    press_key(button(f.root(), 0), NSRightArrowFunctionKey);
    EXPECT_EQ(*value, 1);
    f.app.update();
    press_key(button(f.root(), 0), NSRightArrowFunctionKey);
    f.app.update();
    press_key(button(f.root(), 0), NSRightArrowFunctionKey); // it stops at the end
    EXPECT_EQ(*value, 2);
}

TEST(Picker, SelectsFromAMenu) {
    State value{1};
    Fixture f([=] { Picker(value, {{0, "Free"}, {1, "A long name"}, {2, "Team"}}) | kWindow; });
    NSView *face = button(f.root());
    double const width = face.frame.size.width;
    EXPECT_STREQ(face.accessibilityLabel.UTF8String, "A long name");
    click(f.root(), face);
    f.app.update();
    NSView *menu = f.root().subviews.lastObject;
    EXPECT_STREQ(button(menu, 2).accessibilityLabel.UTF8String, "Team");
    click(f.root(), button(menu, 2));
    EXPECT_EQ(*value, 2);
    f.app.update();
    EXPECT_EQ(f.root().subviews.count, 1u); // the menu is gone
    EXPECT_STREQ(face.accessibilityLabel.UTF8String, "Team");
    EXPECT_EQ(face.frame.size.width, width);
}

TEST(SecureField, HidesTheTextAndWritesTheState) {
    State text{"a"};
    Fixture f([=] { SecureField(text); });
    NSSecureTextField *field = find<NSSecureTextField>(f.root());
    ASSERT_NE(field, nil);
    [f.window() makeFirstResponder:field];
    [static_cast<NSTextView *>(f.window().firstResponder) insertText:@"xyz" replacementRange:NSMakeRange(0, 1)];
    EXPECT_EQ(*text, "xyz");
}

TEST(Disabled, TurnsOffEverythingInside) {
    State off{true};
    State on{false};
    State text{""};
    int clicks = 0;
    Fixture f([=, &clicks] {
        Column([=, &clicks] {
            Button("a", [&clicks] { ++clicks; });
            Toggle(on) | Disabled{false};
            TextField(text);
        }) | Disabled{*off} |
            kWindow;
    });
    NSView *button = f.root().subviews[0];
    auto const click_button = [&] { click(f.root(), NSMakePoint(NSMidX(button.frame), NSMidY(button.frame))); };
    click_button();
    EXPECT_EQ(clicks, 0);
    EXPECT_FALSE(button.accessibilityEnabled);
    EXPECT_FALSE(compose::appkit::button(f.root(), 1).accessibilityEnabled); // the outer one wins
    EXPECT_FALSE(find<NSTextField>(f.root()).enabled);
    off = false;
    f.app.update();
    click_button();
    EXPECT_EQ(clicks, 1);
    EXPECT_EQ(button.alphaValue, 1);
    EXPECT_TRUE(compose::appkit::button(f.root(), 1).accessibilityEnabled);
    EXPECT_TRUE(find<NSTextField>(f.root()).enabled);
}

TEST(Divider, GoesAcrossTheStack) {
    Fixture f([] {
        Row([] {
            Spacer();
            Divider(Axis::Vertical);
            Spacer();
        });
    });
    CGRect const line = f.root().layer.sublayers[0].frame;
    EXPECT_EQ(line.size.width, 1);
    EXPECT_EQ(line.size.height, 100);
}

TEST(Effects, SetTheView) {
    Fixture f([] {
        Text("a") | Tooltip{"help"} | Opacity{0.5} | Shadow{.radius = 3, .offset = {0, 2}} | Cursor{CursorShape::Hand};
    });
    NSView *cursor = f.root().subviews[0];
    NSView *shadow = cursor.subviews[0];
    NSView *opacity = shadow.subviews[0];
    EXPECT_EQ(shadow.shadow.shadowBlurRadius, 3);
    EXPECT_EQ(shadow.shadow.shadowOffset.height, 2); // down
    EXPECT_EQ(opacity.alphaValue, 0.5);
    EXPECT_STREQ(opacity.subviews[0].toolTip.UTF8String, "help");
}

} // namespace compose::appkit
