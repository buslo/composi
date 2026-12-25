// The limit of lines of a Text.
#include "../src/text.hpp"
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include <gtest/gtest.h>

#include <string>

namespace composi::ui {
namespace {

std::string const kLong = "one two three four five six seven eight nine ten";

Size size(std::string const &value,
          int max_lines,
          Proposal proposal) {
    TextElement text;
    text.set(
       value,
       {},
       max_lines);
    return text.measure(proposal);
}

double height(std::string const &value,
              int max_lines,
              double width) {
    return size(
              value,
              max_lines,
              {width, std::nullopt})
       .height;
}

} // namespace

TEST(MaxLines, LimitsTheHeight) {
    double const one = height(
       "one",
       1,
       500);
    EXPECT_EQ(height(
                 kLong,
                 1,
                 80),
              one);
    EXPECT_NEAR(
       height(
          kLong,
          2,
          80),
       2 * one,
       1);
    EXPECT_GT(height(
                 kLong,
                 kUnlimited,
                 80),
              3 * one);
    EXPECT_EQ(height(
                 "one",
                 3,
                 500),
              one); // a limit is not a fixed height
    EXPECT_EQ(height(
                 "a\nb\nc",
                 1,
                 500),
              one);
}

TEST(MaxLines, ACutTextStaysInTheOfferedWidth) {
    for (double width = 20; width < 300; width += 7) {
        EXPECT_LE(size(kLong, 1, {width, std::nullopt}).width, std::ceil(width)) << width;
    }
    EXPECT_EQ(size(
                 kLong,
                 1,
                 {}),
              size(
                 kLong,
                 kUnlimited,
                 {}));
    EXPECT_GT(size(
                 "a\nb",
                 1,
                 {})
                 .width,
              size(
                 "a",
                 1,
                 {})
                 .width); // the dots stand for the second line
}

TEST(MaxLines, IsUnlimitedByDefaultAndTheNearestOneWins) {
    Fixture f([] {
        Column([] {
            Text(kLong) | Frame{.width = 80};
            Text(kLong)
               | MaxLines{1}
               | Frame{.width = 80};
        }) | MaxLines{2};
        Text(kLong) | Frame{.width = 80};
    });
    NSArray<CALayer *> *layers = f.root().layer.sublayers;
    ASSERT_EQ(layers.count, 3u);
    double const one = height(
       "one",
       1,
       500);
    EXPECT_NEAR(
       layers[0].frame.size.height,
       2 * one,
       1);
    EXPECT_EQ(layers[1].frame.size.height, one);
    EXPECT_GT(layers[2].frame.size.height, 3 * one);
}

TEST(MaxLines, ARowKeepsTheTextAfterACutOne) {
    Fixture f([] {
        Row([] {
            Text(kLong + kLong) | MaxLines{1};
            Text("end");
        });
    });
    NSArray<CALayer *> *layers = f.root().layer.sublayers;
    EXPECT_EQ(layers[1].frame.size.width, size(
                                             "end",
                                             1,
                                             {})
                                             .width);
    EXPECT_LE(NSMaxX(layers[1].frame), 200);
}

} // namespace composi::ui
