// What a screen reader gets through UI Automation.
#include "fixture.hpp"

#include "accessibility.hpp"
#include "click.hpp"
#include "presentation.hpp"

#include "composi/reactive/state.hpp"

#include <string>
#include <vector>

namespace composi::ui {
namespace {

std::string name_of(Visual &visual) {
    VARIANT value{};
    element_provider(visual)->GetPropertyValue(UIA_NamePropertyId, &value);
    std::string const name = value.vt == VT_BSTR ? narrow(value.bstrVal) : "";
    VariantClear(&value);
    return name;
}
long type_of(Visual &visual) {
    VARIANT value{};
    element_provider(visual)->GetPropertyValue(UIA_ControlTypePropertyId, &value);
    return value.lVal;
}
template <class Pattern>
com_ptr<Pattern> pattern_of(Visual &visual,
                            PATTERNID id) {
    com_ptr<IUnknown> found;
    element_provider(visual)->GetPatternProvider(id, found.put());
    return found != nullptr ? found.as<Pattern>() : nullptr;
}

} // namespace

TEST(Accessibility, ListsTheTextsAndTheControls) {
    State<bool> on{true};
    State<std::string> text{"abc"};
    Fixture f(
       [=] {
           Text("Title");
           Button("Save", [] {});
           Toggle("Public", on);
           TextField(text) | Accessibility{.label = "Name"};
           Text("hidden") | Accessibility{.hidden = true};
       },
       {
           .width = 400,
           .height = 400,
       });
    auto const parts = accessibility_children(f.window());
    std::vector<std::string> names;
    for (Visual *part : parts) {
        names.push_back(name_of(*part));
    }
    EXPECT_EQ(names, (std::vector<std::string>{
                         "Title",
                         "Save",
                         "Public",
                         "Public",
                         "Name",
                     })); // the title of the switch is a text too
    EXPECT_EQ(type_of(*parts[0]), UIA_TextControlTypeId);
    EXPECT_EQ(type_of(*parts[1]), UIA_ButtonControlTypeId);
    EXPECT_EQ(type_of(*parts[4]), UIA_EditControlTypeId);
}

TEST(Accessibility, APlaceholderNamesAnInputWithoutALabel) {
    State<std::string> text{"abc"};
    Fixture f([=] {
        TextField(text, {.placeholder = "Find"});
        TextField(text, {.placeholder = "Find"}) | Accessibility{.label = "Name"};
    });
    auto const parts = accessibility_children(f.window());
    EXPECT_EQ(name_of(*parts.at(0)), "Find");
    EXPECT_EQ(name_of(*parts.at(1)), "Name");
}

TEST(Accessibility, TheActionsWork) {
    State<bool> on{false};
    State<std::string> text{""};
    int clicks = 0;
    Fixture f(
       [&] {
           Button("Save", [&] {
               ++clicks;
           });
           Toggle(on);
           TextField(text);
       },
       {
           .width = 400,
           .height = 400,
       });
    auto const parts = accessibility_children(f.window());
    pattern_of<IInvokeProvider>(*parts[0], UIA_InvokePatternId)->Invoke();
    EXPECT_EQ(clicks, 1);
    auto const toggle = pattern_of<IToggleProvider>(*parts[1], UIA_TogglePatternId);
    toggle->Toggle();
    f.app.update();
    EXPECT_TRUE(on.peek());
    ToggleState state{};
    toggle->get_ToggleState(&state);
    EXPECT_EQ(state, ToggleState_On);
    pattern_of<IValueProvider>(*parts[2], UIA_ValuePatternId)->SetValue(L"typed");
    EXPECT_EQ(text.peek(), "typed");
}

TEST(Accessibility, ADialogHidesTheWindowBehindIt) {
    State<bool> open{false};
    Fixture f(
       [=] {
           Text("behind") | Sheet{open, [] {
                                      Text("front");
                                  }};
       },
       {
           .width = 400,
           .height = 400,
       });
    open = true;
    f.app.update();
    auto const root = window_provider(f.window()).as<IRawElementProviderFragment>();
    com_ptr<IRawElementProviderFragment> dialog;
    com_ptr<IRawElementProviderFragment> next;
    root->Navigate(NavigateDirection_FirstChild, dialog.put());
    ASSERT_NE(dialog, nullptr);
    dialog->Navigate(NavigateDirection_NextSibling, next.put());
    EXPECT_EQ(next, nullptr);
    com_ptr<IRawElementProviderFragment> text;
    dialog->Navigate(NavigateDirection_FirstChild, text.put());
    ASSERT_NE(text, nullptr);
    VARIANT value{};
    text.as<IRawElementProviderSimple>()->GetPropertyValue(UIA_NamePropertyId, &value);
    EXPECT_STREQ(value.bstrVal, L"front");
    VariantClear(&value);
}

TEST(Accessibility, AnElementThatIsGoneGivesAnError) {
    State<bool> visible{true};
    Fixture f([=] {
        if (*visible) {
            Text("a");
        }
    });
    auto const provider = element_provider(*accessibility_children(f.window())[0]);
    visible = false;
    f.app.update();
    VARIANT value{};
    EXPECT_EQ(
       provider->GetPropertyValue(UIA_NamePropertyId, &value),
       static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE));
}

} // namespace composi::ui
