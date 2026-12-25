#include "program.hpp"
#include "rule.hpp"
#include "source_file.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace lint;

namespace {

std::vector<int> lines_of(std::vector<Violation> const &found) {
    std::vector<int> lines;
    for (Violation const &one : found) {
        lines.push_back(one.line);
    }
    return lines;
}

/// The lines that break a rule without types.
std::vector<int> check(Rule const &rule,
                       std::string const &text,
                       std::string const &path = "examples/app/main.cpp") {
    return lines_of(rule.check_file(SourceFile(path, text)));
}

std::string fixed(Rule const &rule,
                  std::string const &text) {
    return apply_fixes(text, rule.check_file(SourceFile("examples/app/main.cpp", text)));
}

/// The lines that break a rule with types. The first line of `body` is line 1, and it is in a namespace that uses composi::ui.
std::vector<int> check_types(Rule const &rule,
                             std::string const &body) {
    std::string const root = COMPOSI_ROOT;
    std::vector<std::string> arguments{"-std=c++23"};
    for (char const *package : {"reactive", "composition", "layout", "query", "ui"}) {
        arguments.push_back("-I" + root + "/packages/" + package + "/include");
    }
    if (std::string const sdk = COMPOSI_SDK; !sdk.empty()) {
        arguments.insert(arguments.end(), {"-isysroot", sdk});
    }
    std::string const text = "#include \"composi/query/mutation.hpp\"\n#include \"composi/reactive/derived.hpp\"\n#include \"composi/reactive/effect.hpp\"\n#include \"composi/ui/widgets.hpp\"\nusing namespace composi; using namespace composi::ui;\n" + body;
    Program const program(
       root,
       "examples/app/lint_test.cpp",
       arguments,
       [](std::string const &) {
           return false;
       },
       text);
    std::vector<Violation> found;
    rule.check_program(program, found);
    std::vector<int> lines = lines_of(found);
    for (int &line : lines) {
        line -= 5;
    }
    return lines;
}

using Lines = std::vector<int>;

} // namespace

TEST(CaptureByValue,
     WantsNoReferenceInAFunctionThatRunsLater) {
    EXPECT_EQ(check_types(capture_by_value, R"(Component const page([](State<int> count) {
    int local = 0;
    Button("a", [&] { ++local; });
    Column([&local] { Text(std::to_string(local)); });
    Text("b") | OnClick{[&] { ++local; }};
    Button("c", [=] { count = 1; });
    auto const now = [&] { ++local; };
    now();
});)"),
              (Lines{3, 4, 5}));
}

TEST(KeyedLoop,
     WantsAKeyForAComponentInALoop) {
    EXPECT_EQ(check_types(keyed_loop, R"(Component const row([](int id) { Text(std::to_string(id)); });
Component const page([] {
    for (int i = 0; i < 3; ++i) {
        row(i);
        Keyed(i, row, i);
    }
    row(4);
});)"),
              (Lines{4}));
}

TEST(BodyOrder, WantsTheVariablesInTheirOrder) {
    EXPECT_EQ(check_types(body_order, R"(struct Send { static int run(int &, int const &, std::stop_token); };
Local<int> const size{1};
Component const page([] {
    int const local = 1;
    State<int> count{local};
    State<int> other{0};
    Mutation<Send> const send;
    int const width = size.current();
    Text("a");
    int const late = 2;
    Effect([] {});
});)"),
              (Lines{6, 7, 8, 10, 11}));
}

TEST(BodyOrder, LeavesTheRightOrder) {
    EXPECT_EQ(check_types(body_order, R"(struct Send { static int run(int &, int const &, std::stop_token); };
Component const page([](std::optional<int> id) {
    State<int> count{0};
    Derived<int> const twice = derived([=] { return *count * 2; });
    Mutation<Send> const send;
    State<int> after{send.is_loading() ? 1 : 0};
    std::vector<int> all;
    for (int i = 0; i < 3; ++i) {
        all.push_back(i);
    }
    Effect([] {});
    if (!id) {
        return;
    }
    int const local = *id;
    Text(std::to_string(local));
});)"),
              Lines{});
}

TEST(NoWriteInBody,
     WantsWritesInAHandler) {
    EXPECT_EQ(check_types(no_write_in_body, R"(Component const page([](State<int> count) {
    count = 1;
    Button("a", [=] { count = 2; });
    Column([=] {
        count = 3;
    });
});)"),
              (Lines{2, 5}));
}

TEST(NoPeekInBody,
     WantsAReadThatSubscribes) {
    EXPECT_EQ(check_types(no_peek_in_body, R"(Component const page([](State<int> count) {
    Text(std::to_string(count.peek()));
    Text(std::to_string(*count));
    Button("a", [=] { count = count.peek() + 1; });
});)"),
              (Lines{2}));
}

TEST(OneModifierPerLine,
     WantsALineForEachOfTwoModifiers) {
    EXPECT_EQ(check(one_modifier_per_line, "Text(a) | Padding{8} | Bold{};"), (Lines{1, 1}));
    EXPECT_EQ(check(one_modifier_per_line, "Text(a) | Padding{8};\nint b = c | d | e;"), Lines{});
    EXPECT_EQ(check(one_modifier_per_line, "Text(a)\n | Padding{8}\n | Bold{};"), Lines{});
    EXPECT_EQ(check(one_modifier_per_line, "Row([] {\n}) | Padding{8}\n | Bold{};"), Lines{});
    EXPECT_EQ(fixed(one_modifier_per_line, "Text(a) | Padding{8} | Bold{};"), "Text(a) \n| Padding{8} \n| Bold{};");
}

TEST(SplitArguments,
     WantsALineForEachArgumentIfAFunctionIsNotTheLast) {
    EXPECT_EQ(check(split_arguments, "Button(a, [=] { go(); }, b);"), (Lines{1, 1, 1}));
    EXPECT_EQ(check(split_arguments, "Button(a, [=] { go(); });"), Lines{});
    EXPECT_EQ(check(split_arguments, "Button(\na,\n[=] { go(); },\nb);"), Lines{});
    EXPECT_EQ(fixed(split_arguments, "Button(a, [=] { go(); }, b);"), "Button(\na, \n[=] { go(); }, \nb);");
    EXPECT_EQ(fixed(split_arguments, "x = {a, [=] { go(); }, b};"), "x = {\na, \n[=] { go(); }, \nb,\n};");
}

TEST(LongLine,
     WantsALineForEachArgument) {
    std::string const text(90, 'a');
    EXPECT_EQ(check(long_line, "f(" + text + ", g(b, c), d);"), Lines{1});
    EXPECT_EQ(fixed(long_line, "f(" + text + ", g(b, c), d);"), "f(\n" + text + ", \ng(b, c), \nd);");
    EXPECT_EQ(fixed(long_line, "x = {" + text + ", {b, c}, d};"), "x = {\n" + text + ", \n{b, c}, \nd,\n};");
    EXPECT_EQ(check(long_line, "f(b, c);\nbool " + text + " = b < c && d > e;"), Lines{});
    EXPECT_EQ(check(long_line, "std::map<int, std::vector<int>> " + text + "(b);"), Lines{});
}

TEST(LongLine, LeavesAnExpressionWithOperators) {
    std::string const text(90, 'a');
    EXPECT_EQ(check(long_line, "bool x = " + text + " && f(b, c) && d;"), Lines{});
    EXPECT_EQ(check(long_line, "f(" + text + " ? b : g(b, max(c, d)));"), Lines{});
}

TEST(LongLine, LeavesTheBodyOfANamespace) {
    std::string const text(90, 'a');
    EXPECT_EQ(check(long_line, "namespace a {\nbool b = c, " + text + "() {}\nvoid d() {}\n}"), Lines{});
}

TEST(ManyArguments, WantsALineForEachOfThreeArguments) {
    EXPECT_EQ(check(many_arguments, "make(2, \"a\", \"b\", 3);\nmake(2, \"a\");\nPadding{12, 4, -12, 10};\nx = {a, b, c};"), (Lines{1, 4}));
    EXPECT_EQ(fixed(many_arguments, "make(a, b, c, d);"), "make(\na, \nb, \nc, \nd);");
    EXPECT_EQ(check(many_arguments, "auto [a, b, c, d] = make(\na,\nb,\nc,\nd);"), Lines{});
}

TEST(SplitFields, WantsALineForEachFieldOfAStruct) {
    EXPECT_EQ(check(split_fields, "Frame{.width = 1, .height = 2};\nFrame{.width = 1};\nFrame{1, 2};"), Lines{1});
    EXPECT_EQ(fixed(split_fields, "Frame{.width = 1, .height = 2};"), "Frame{\n.width = 1, \n.height = 2,\n};");
    EXPECT_EQ(check(split_fields, "Frame{\n.width = 1,\n.height = 2,\n};"), Lines{});
}

TEST(LongLine, WantsALineForEachArgumentNextToAListWithLines) {
    EXPECT_EQ(check(long_line, "Row({\n.a = 1,\n}, b);"), Lines{1});
    EXPECT_EQ(check(long_line, "match({\n.a = 1,\n});"), Lines{});
}

TEST(SplitLists, WantsALineForEachListInAList) {
    EXPECT_EQ(check(split_lists, "std::map<int, Text> a{{1, \"a\"}, {2, \"b\"}};"), Lines{1});
    EXPECT_EQ(check(split_lists, "x = {{1}, {2}};\nTheme b{{key, kBlue}, {other, kRed}};\ny = {{0, 1}, {1, 2}, {2, 3}};"), (Lines{1, 2, 3}));
    EXPECT_EQ(fixed(split_lists, "a{{1, \"a\"}};"), "a{\n{1, \"a\"},\n};");
    EXPECT_EQ(check(split_lists, "Toolbar{{\n{.title = a},\n{.title = b},\n}};"), Lines{});
}

TEST(SplitLists, LeavesPointsAndColors) {
    EXPECT_EQ(check(split_lists, "Rect{{0, 0}, {20, 10}};\nForeground{{0, 0, 1}};\nBorder{{0, 0, 1}, 2};\nx = {{left, top}, {max(a, b), c}};"), Lines{});
}

TEST(SplitParameters, WantsALineForEachParameterOfAFunction) {
    EXPECT_EQ(check(split_parameters, "Chain Slider(State<double> value, SliderOptions options = {});"), Lines{1});
    EXPECT_EQ(check(split_parameters, "void place(Proposal, Size) override;"), Lines{1});
    EXPECT_EQ(check(split_parameters, "Component const row([](Mail mail, State<bool> on) {});"), Lines{1});
    EXPECT_EQ(check(split_parameters, "x = f(std::map<int, int> const &a,\nint b);"), Lines{});
    EXPECT_EQ(check(split_parameters, "bool x = f(a, *b);\nsort(all, [](int a, int b) {});\ng(a ? b : c, d);\nh(a * b, c);\nFoo f(a, b);"), Lines{});
}

TEST(PackageLayers,
     WantsNoUseOfAPackageAbove) {
    std::string const text = "#include \"composi/ui/run.hpp\"\n#include \"composi/reactive/state.hpp\"\n#include <AppKit/AppKit.h>\n";
    EXPECT_EQ(check(package_layers, text, "packages/layout/src/a.cpp"), (Lines{1, 3}));
    EXPECT_EQ(check(package_layers, text, "packages/appkit/src/a.mm"), Lines{});
}

TEST(ThemeColors,
     WantsTheColorsInAThemeFile) {
    std::string const text = "Foreground{rgb(0xff0000)};\nColor{0.5, 0.5, 0.5};\nForeground{kRed};";
    EXPECT_EQ(check(theme_colors, text), (Lines{1, 2}));
    EXPECT_EQ(check(theme_colors, text, "examples/app/theme.hpp"), Lines{});
}

TEST(PublicDoc,
     WantsACommentForAPublicType) {
    std::string const text = "namespace composi {\nstruct A {};\n/// Says it.\nstruct B {\n    struct Inside {};\n};\nclass C;\n}\nnamespace composi::detail {\nstruct D {};\n}\n";
    EXPECT_EQ(check(public_doc, text, "packages/ui/include/composi/ui/a.hpp"), Lines{2});
    EXPECT_EQ(check(public_doc, text, "packages/ui/src/a.hpp"), Lines{});
}

TEST(ConstAfterType,
     WantsConstOnTheRight) {
    EXPECT_EQ(check(const_after_type, "void f(const int a);\nvoid g(int const a) const;"), Lines{1});
}

TEST(Allow,
     NeedsTheNameOfTheRuleAndAReason) {
    SourceFile const file("examples/app/main.cpp", R"(a; // composi-lint: allow(theme-colors) the color of a person
b; // composi-lint: allow(theme-colors)
// composi-lint: allow(theme-colors) the next line
c;
d;)");
    EXPECT_TRUE(file.allows("theme-colors", 1));
    EXPECT_FALSE(file.allows("public-doc", 1));
    EXPECT_FALSE(file.allows("theme-colors", 2));
    EXPECT_TRUE(file.allows("theme-colors", 4));
    EXPECT_FALSE(file.allows("theme-colors", 5));
}
