#include "composi/composition/component.hpp"
#include "composi/composition/composition.hpp"
#include "composi/composition/effect.hpp"
#include "composi/composition/local.hpp"
#include "composi/composition/node.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/state.hpp"

#include "support/recording_applier.hpp"
#include "support/widgets.hpp"

#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

using composi::Component;
using composi::Composition;
using composi::drain;
using composi::Local;
using composi::Node;
using composi::PlatformHandle;
using composi::ProvideLocal;
using composi::State;
using composi::test_support::Box;
using composi::test_support::RecordingApplier;
using composi::test_support::Window;

namespace {

Local<std::string> theme{"light"};
Local<int> depth{0};

/// Records the theme that is current at each create.
struct ThemeApplier : RecordingApplier {
    std::vector<std::string> themes;
    PlatformHandle create(Node const &node,
                          PlatformHandle parent) override {
        themes.push_back(theme.current());
        return RecordingApplier::create(node, parent);
    }
};

} // namespace

TEST(Local, ApplierSeesTheNearestValue) {
    ThemeApplier ap;
    Composition comp(
       [] {
           Box();
           ProvideLocal(
              theme,
              "dark",
              [] {
                  Box();
                  ProvideLocal(
                     theme,
                     "contrast",
                     [] {
                         Box();
                     });
                  Box();
              });
           Box();
       },
       ap);
    comp.mount();
    EXPECT_EQ(ap.themes, (std::vector<std::string>{
                             "light",
                             "dark",
                             "contrast",
                             "dark",
                             "light",
                         }));
}

TEST(Local, PassesThroughContainersAndComponents) {
    ThemeApplier ap;
    Component leaf([] {
        Box();
    });
    Composition comp(
       [&] {
           ProvideLocal(
              theme,
              "dark",
              [&] {
                  Window("w", [&] {
                      leaf();
                  });
              });
       },
       ap);
    comp.mount();
    EXPECT_EQ(ap.themes, (std::vector<std::string>{"dark", "dark"}));
}

TEST(Local, DifferentLocalsDoNotAffectEachOther) {
    RecordingApplier ap;
    std::string seen_theme;
    int seen_depth = -1;
    Composition comp(
       [&] {
           ProvideLocal(
              theme,
              "dark",
              [&] {
                  ProvideLocal(
                     depth,
                     2,
                     [&] {
                         seen_theme = theme.current();
                         seen_depth = depth.current();
                     });
              });
       },
       ap);
    comp.mount();
    EXPECT_EQ(seen_theme, "dark");
    EXPECT_EQ(seen_depth, 2);
}

// The drain runs the inner component alone, so its values must come from the Instance.
TEST(Local, StaysWhenOnlyTheInnerComponentRunsAgain) {
    ThemeApplier ap;
    State<bool> show{false};
    Component inner([&] {
        if (*show) {
            Box();
        }
    });
    Composition comp(
       [&] {
           ProvideLocal(
              theme,
              "dark",
              [&] {
                  inner();
              });
       },
       ap);
    comp.mount();
    ASSERT_TRUE(ap.themes.empty());

    show = true;
    drain();
    EXPECT_EQ(ap.themes, (std::vector<std::string>{"dark"}));
}

// wrap_locals() is the modifier form. The nearest one wins, and an effect can follow it.
TEST(Local, AModifierSetsAValueForItsNode) {
    ThemeApplier ap;
    int runs = 0;
    auto const themed = [](composi::Chain chain, std::string value) {
        return composi::wrap_locals(std::move(chain), {theme.with(std::move(value))});
    };
    Composition comp(
       [&] {
           themed(themed(Box(), "near"), "far") | composi::effect([&] {
               ++runs;
           });
           themed(Box([] {
                      Box();
                  }),
                  "outer");
           Box();
       },
       ap);
    comp.mount();
    EXPECT_EQ(ap.themes, (std::vector<std::string>{
                             "near",
                             "outer",
                             "outer",
                             "light",
                         }));
    EXPECT_EQ(runs, 1);
}

TEST(Local, NewValueReachesTheComponentsBelow) {
    RecordingApplier ap;
    State<std::string> value{"dark"};
    std::vector<std::string> seen;
    Component inner([&] {
        seen.push_back(theme.current());
    });
    Composition comp(
       [&] {
           ProvideLocal(
              theme,
              *value,
              [&] {
                  inner();
              });
       },
       ap);
    comp.mount();

    value = "contrast";
    drain();
    EXPECT_EQ(seen, (std::vector<std::string>{"dark", "contrast"}));
    EXPECT_EQ(theme.current(), "light");
}
