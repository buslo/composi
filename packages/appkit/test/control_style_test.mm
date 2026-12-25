// The looks of Button and Toggle.
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <string>

namespace composi::ui {
namespace {

constexpr Pixel kRed{255, 0, 0};
constexpr Pixel kGreen{0, 255, 0};
constexpr Pixel kBlue{0, 0, 255};

/// A button of 40 x 20 in one color.
ButtonStyle flat(Color color) {
    return ButtonStyle{[=](ButtonStyleConfiguration const &configuration) {
        configuration.label()
           | Frame{40, 20}
           | Background{color};
    }};
}

/// The color of the window at a corner of the first control.
Pixel corner(Fixture &f,
             int y = 2) {
    return Bitmap(f.root()).at(2, y);
}

} // namespace

TEST(ButtonStyle, TheNearestOneWinsAndTheCallWinsOverIt) {
    Fixture f([] {
        Column({.align = Align::Start}, [] {
            Button("", [] {});
            Button("", [] {}) | flat({0, 1, 0});
            Button(
               "",
               [] {},
               flat({0, 0, 1}))
               | flat({0, 1, 0});
        }) | flat({1, 0, 0})
           | kWindow;
    });
    EXPECT_EQ(corner(f, 2), kRed);
    EXPECT_EQ(corner(f, 22), kGreen);
    EXPECT_EQ(corner(f, 42), kBlue);
}

TEST(ButtonStyle, DrawsThePressAndTheDisabledState) {
    State off{false};
    int clicks = 0;
    ButtonStyle const style{[](ButtonStyleConfiguration const &configuration) {
        configuration.label()
           | Frame{
               40,
               20,
           }
           | Background{!configuration.is_enabled ? Color{0, 0, 1} : configuration.is_pressed ? Color{0, 1, 0}
                                                                                              : Color{
                                                                                                    1,
                                                                                                    0,
                                                                                                    0,
                                                                                                }};
    }};
    Fixture f([=, &clicks] {
        Button("a", [&clicks] {
            ++clicks;
        }) | style
           | Disabled{*off}
           | kWindow;
    });
    NSView *view = button(f.root());
    auto const at = [&](NSEventType type, double x) {
        return mouse(type, [f.root() convertPoint:NSMakePoint(x, 10) toView:nil]);
    };
    EXPECT_EQ(corner(f), kRed);
    [view mouseDown:at(NSEventTypeLeftMouseDown, 10)];
    f.app.update();
    EXPECT_EQ(corner(f), kGreen);
    EXPECT_EQ(view.alphaValue, 1); // only the style draws the press
    [view mouseDragged:at(NSEventTypeLeftMouseDragged, 90)];
    f.app.update();
    EXPECT_EQ(corner(f), kRed);
    [view mouseDragged:at(NSEventTypeLeftMouseDragged, 10)];
    [view mouseUp:at(NSEventTypeLeftMouseUp, 10)];
    f.app.update();
    EXPECT_EQ(corner(f), kRed);
    EXPECT_EQ(clicks, 1);

    // The button turns off during a press.
    [view mouseDown:at(NSEventTypeLeftMouseDown, 10)];
    off = true;
    f.app.update();
    EXPECT_EQ(corner(f), kBlue);
    EXPECT_EQ(view.alphaValue, 1);
    [view mouseUp:at(NSEventTypeLeftMouseUp, 10)];
    off = false;
    f.app.update();
    EXPECT_EQ(corner(f), kRed);
    EXPECT_EQ(clicks, 1);
}

TEST(ButtonStyle, TheBuiltInStylesArePaleWhileDisabled) {
    State off{true};
    Fixture f([=] {
        Button("a", [] {})
           | Disabled{*off}
           | kWindow;
    });
    EXPECT_NEAR(
       button(f.root()).subviews[0].alphaValue,
       0.4,
       0.01);
    off = false;
    f.app.update();
    EXPECT_EQ(button(f.root()).subviews[0].alphaValue, 1);
}

TEST(ButtonStyle, HasItsOwnStateAndANewStyleStartsAgain) {
    State second{false};
    ButtonStyle const one{[](ButtonStyleConfiguration const &configuration) {
        State width{20.0};
        configuration.label()
           | Frame{*width, 20}
           | OnClick{[=] {
                 width = 30;
             }};
    }};
    ButtonStyle const two{[](ButtonStyleConfiguration const &configuration) {
        State<std::string> const name{"x"}; // another type in the same place
        configuration.label() | Frame{(*name).size() * 50.0, 20};
    }};
    Fixture f([=] {
        Button("a", [] {}) | (*second ? two : one) | kWindow;
    });
    auto const width = [&] {
        return button(f.root()).frame.size.width;
    };
    EXPECT_EQ(width(), 20);
    click(f.root(), button(f.root(), 1)); // the one in the style
    f.app.update();
    EXPECT_EQ(width(), 30);
    second = true;
    f.app.update();
    EXPECT_EQ(width(), 50);
    second = false;
    f.app.update();
    EXPECT_EQ(width(), 20);
}

TEST(ButtonStyle, KeepsTheNameForVoiceOver) {
    ButtonStyle const empty{[](ButtonStyleConfiguration const &) {
        Fill(Rectangle{}, {1, 0, 0}) | Frame{20, 20};
    }};
    Fixture f([=] {
        Column([=] {
            Button("Save", [] {});
            Button("x", [] {}) | Accessibility{.label = "Close"};
            Button("a", [] {})
               | empty
               | Accessibility{.label = "Add"};
        }) | flat({1, 0, 0});
    });
    EXPECT_STREQ(button(f.root(), 0).accessibilityLabel.UTF8String, "Save");
    EXPECT_STREQ(button(f.root(), 1).accessibilityLabel.UTF8String, "Close");
    EXPECT_STREQ(button(f.root(), 2).accessibilityLabel.UTF8String, "Add");
}

TEST(ToggleStyle, DrawsTheValueAndKeepsTheClickAndTheRole) {
    State on{false};
    ToggleStyle const square{[](ToggleStyleConfiguration const &configuration) {
        Fill(Rectangle{}, configuration.is_on ? Color{0, 1, 0} : Color{1, 0, 0}) | Frame{20, 20};
    }};
    Fixture f([=] {
        Toggle(on) | square | kWindow;
    });
    EXPECT_EQ(corner(f), kRed);
    click(f.root(), NSMakePoint(10, 10));
    f.app.update();
    EXPECT_TRUE(*on);
    EXPECT_EQ(corner(f), kGreen);
    id const element = f.root().accessibilityChildren.firstObject;
    EXPECT_STREQ([element accessibilityRole].UTF8String, "AXCheckBox");
    EXPECT_EQ([[element accessibilityValue] intValue], 1);
}

namespace {

SliderStyle const kThick{[](SliderStyleConfiguration const &configuration) {
    configuration.place_parts({
        .track = [] {
            Fill(Rectangle{}, {1, 0, 0}) | Frame{.height = 10};
        },
        .filled = [] {
            Fill(Rectangle{}, {0, 1, 0});
        },
        .knob = [=] {
            Fill(
               Rectangle{},
               configuration.is_dragging ? Color{0, 0, 0} : Color{0, 0, 1})
               | Frame{40, 30};
        },
    }) | Padding{10, 0};
}};

} // namespace

TEST(SliderStyle, PlacesThePartsAndTheDragKnowsTheKnob) {
    State value{0.5};
    State off{false};
    Fixture f([=] {
        Slider(value)
           | kThick
           | Disabled{*off}
           | kWindow;
    });
    auto const at = [&](int x, int y) {
        return Bitmap(f.root()).at(x, y);
    };
    EXPECT_EQ(at(12, 15), kGreen);
    EXPECT_EQ(at(188, 15), kRed);
    EXPECT_EQ(at(188, 5), (Pixel{255, 255, 255})); // the track is in the center
    EXPECT_EQ(at(81, 2), kBlue);
    EXPECT_EQ(at(118, 28), kBlue);

    NSView *view = find_named(f.root(), "ComposiDragSourceView");
    auto const event = [&](NSEventType type, double x) {
        return mouse(type, [f.root() convertPoint:NSMakePoint(x, 15) toView:nil]);
    };
    [view mouseDown:event(NSEventTypeLeftMouseDown, 10 + 20)]; // the center of the knob at the minimum
    f.app.update();
    EXPECT_EQ(*value, 0);
    EXPECT_EQ(at(30, 2), (Pixel{0, 0, 0}));
    [view mouseDragged:event(NSEventTypeLeftMouseDragged, 190 - 20)];
    f.app.update();
    EXPECT_EQ(*value, 1);

    off = true; // during the drag
    f.app.update();
    off = false;
    f.app.update();
    EXPECT_EQ(at(170, 2), kBlue);
}

TEST(SliderStyle, WorksWithoutAKnob) {
    State value{0.25};
    SliderStyle const bar{[](SliderStyleConfiguration const &configuration) {
        configuration.place_parts({
            .track = [] {
                Fill(Rectangle{}, {1, 0, 0}) | Frame{.height = 10};
            },
            .filled = [] {
                Fill(Rectangle{}, {0, 1, 0});
            },
        });
    }};
    Fixture f([=] {
        Slider(value) | bar | kWindow;
    });
    EXPECT_EQ(Bitmap(f.root()).at(48, 5), kGreen);
    EXPECT_EQ(Bitmap(f.root()).at(52, 5), kRed);
}

TEST(PickerStyle, DrawsTheChoicesAndKeepsTheClickTheKeysAndTheRole) {
    State value{1};
    PickerStyle const list{[](PickerStyleConfiguration const &configuration) {
        Column([=] {
            for (std::size_t i = 0; i < configuration.labels.size(); ++i) {
                configuration.choice(i, [=] {
                    Fill(
                       Rectangle{},
                       configuration.selected_index == i ? Color{0, 1, 0} : Color{1, 0, 0})
                       | Frame{20, 20};
                });
            }
        });
    }};
    Fixture f([=] {
        Column({.align = Align::Start}, [=] {
            Picker(
               value,
               {
                   {0, "Free"},
                   {1, "Pro"},
               });
            Picker(
               value,
               {
                   {0, "Free"},
                   {1, "Pro"},
               })
               | PickerStyle::Menu;
        }) | list
           | kWindow;
    });
    EXPECT_EQ(corner(f, 2), kRed);
    EXPECT_EQ(corner(f, 22), kGreen);
    click(f.root(), NSMakePoint(10, 10));
    f.app.update();
    EXPECT_EQ(*value, 0);
    EXPECT_EQ(corner(f, 2), kGreen);
    unichar const down = NSDownArrowFunctionKey;
    [button(f.root()) keyDown:key([NSString stringWithCharacters:&down length:1])];
    EXPECT_EQ(*value, 1);

    NSArray *all = f.root().accessibilityChildren;
    ASSERT_EQ(all.count, 2u);
    id const first = [all[0] accessibilityChildren].firstObject;
    EXPECT_STREQ([first accessibilityRole].UTF8String, "AXRadioButton");
    EXPECT_STREQ([first accessibilityLabel].UTF8String, "Free");
    EXPECT_STREQ([all[1] accessibilityRole].UTF8String, "AXPopUpButton"); // the nearest style wins
}

TEST(ProgressViewStyle, DrawsABarOrSomethingElse) {
    State<std::optional<double>> done{0.5};
    ProgressViewStyle const flat{[](ProgressViewStyleConfiguration const &configuration) {
        configuration.place_parts({
            .track = [] {
                Fill(Rectangle{}, {1, 0, 0}) | Frame{.height = 10};
            },
            .filled = [] {
                Fill(Rectangle{}, {0, 1, 0});
            },
        });
    }};
    ProgressViewStyle const dot{[](ProgressViewStyleConfiguration const &configuration) {
        Fill(
           Rectangle{},
           configuration.fraction == 1 ? Color{0, 1, 0} : Color{0, 0, 1})
           | Frame{20, 20};
    }};
    Fixture f([=] {
        Column({.align = Align::Start}, [=] {
            ProgressView(*done) | flat;
            ProgressView(*done) | dot;
        }) | kWindow;
    });
    EXPECT_EQ(Bitmap(f.root()).at(98, 5), kGreen);
    EXPECT_EQ(Bitmap(f.root()).at(102, 5), kRed);
    EXPECT_EQ(corner(f, 12), kBlue);
    done = 5; // more than the whole
    f.app.update();
    EXPECT_EQ(Bitmap(f.root()).at(198, 5), kGreen);
    EXPECT_EQ(corner(f, 12), kGreen);
    done = std::nullopt;
    f.app.update();
    EXPECT_EQ(corner(f, 12), kBlue);
}

} // namespace composi::ui
