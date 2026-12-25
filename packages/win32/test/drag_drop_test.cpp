// Drag and drop, with the calls that Windows makes. No test moves the real pointer or changes the clipboard.
#include "fixture.hpp"

#include "clipboard.hpp"
#include "drag_drop.hpp"
#include "file_dialog.hpp"
#include "text_input.hpp"

#include "composi/reactive/state.hpp"

#include <any>
#include <filesystem>
#include <string>

namespace composi::ui {
namespace {

struct Mail {
    int id;
};

struct Dropper {
    com_ptr<WindowDropTarget> target;
    WindowElement &window;
    explicit Dropper(WindowElement &w)
        : target(winrt::make_self<WindowDropTarget>(w)),
          window(w) {}
    DWORD enter(IDataObject &data,
                Point at) {
        DWORD effect = DROPEFFECT_COPY | DROPEFFECT_MOVE;
        target->DragEnter(
           &data,
           MK_LBUTTON,
           screen(at),
           &effect);
        return effect;
    }
    DWORD drop(IDataObject &data,
               Point at) {
        DWORD effect = DROPEFFECT_COPY | DROPEFFECT_MOVE;
        target->Drop(
           &data,
           0,
           screen(at),
           &effect);
        return effect;
    }
    POINTL screen(Point at) const {
        Point const point = window.to_screen(at);
        return {static_cast<LONG>(point.x), static_cast<LONG>(point.y)};
    }
};

} // namespace

TEST(DragDrop, OnlyAValueOfTheTypeGoesToTheTarget) {
    int got = 0;
    State<bool> over{false};
    Fixture f([&] {
        Fill(Rectangle{}, {}) | DropTarget<Mail>{[&](Mail mail) {
                                                     got = mail.id;
                                                 },
                                                 over};
    });
    Dropper dropper(f.window());
    auto const text = drag_data(std::string("a"));
    EXPECT_EQ(dropper.enter(*text, {50, 50}), static_cast<DWORD>(DROPEFFECT_NONE));
    dropper.target->DragLeave();

    auto const data = drag_data(Mail{7});
    DragSession::begin(Mail{7});
    EXPECT_EQ(dropper.enter(*data, {50, 50}), static_cast<DWORD>(DROPEFFECT_MOVE));
    EXPECT_TRUE(over.peek());
    dropper.drop(*data, {50, 50});
    DragSession::end();
    EXPECT_EQ(got, 7);
    EXPECT_FALSE(over.peek());
}

TEST(DragDrop, TakesFilesAndATextFromAnotherApp) {
    std::string text;
    Files files;
    Fixture f([&] {
        Fill(Rectangle{}, {}) | DropTarget<std::string>{[&](std::string s) {
            text = s;
        }} | DropTarget<Files>{[&](Files got) {
            files = got;
        }};
    });
    Dropper dropper(f.window());
    dropper.drop(*drag_data(std::string("one\ntwo \u00E9")), {50, 50});
    EXPECT_EQ(text, "one\ntwo \u00E9");
    Files const wanted{
        {L"C:\\Windows\\win.ini", L"C:\\\u00E9 b.txt"},
    };
    dropper.drop(*drag_data(wanted), {50, 50});
    EXPECT_EQ(files, wanted);
}

TEST(DragDrop, ATextInputKeepsATextAndGivesAFileAway) {
    State<std::string> text{""};
    Files files;
    std::string stolen;
    Fixture f([&] {
        TextField(text) | DropTarget<Files>{[&](Files got) {
            files = got;
        }} | DropTarget<std::string>{[&](std::string s) {
            stolen = s;
        }};
    });
    Dropper dropper(f.window());
    auto const data = drag_data(std::string("word"));
    dropper.enter(*data, {100, 50});
    dropper.drop(*data, {100, 50});
    EXPECT_EQ(text.peek(), "word");
    EXPECT_EQ(stolen, "");
    dropper.drop(*drag_data(Files{
                     {L"C:\\a.txt"},
                 }),
                 {100, 50});
    EXPECT_EQ(files.paths.size(), 1U);
}

TEST(DragDrop, TheStateIsFalseAfterTheTargetIsGone) {
    State<bool> over{false};
    State<bool> visible{true};
    Fixture f([=] {
        if (*visible) {
            Fill(Rectangle{}, {}) | DropTarget<std::string>{[](std::string const &) {}, over};
        }
    });
    Dropper dropper(f.window());
    dropper.enter(*drag_data(std::string("a")), {50, 50});
    EXPECT_TRUE(over.peek());
    visible = false;
    f.app.update();
    dropper.target->DragLeave();
    EXPECT_FALSE(over.peek());
}

TEST(DragDrop, ASmallMoveIsStillAClick) {
    int clicks = 0;
    Fixture f([&] {
        Fill(Rectangle{}, {})
           | OnClick{[&] {
                 ++clicks;
             }}
           | Draggable{Mail{1}};
    });
    f.press_drag_release({{50, 50}, {52, 51}});
    EXPECT_EQ(clicks, 1);
}

TEST(FileDialog, GetsTheOptions) {
    Fixture const f([] {}); // an app starts COM
    auto const dialog = open_dialog({
        .kind = FileDialogKind::Folders,
        .multiple = true,
        .folder = std::filesystem::path("C:/Windows"),
    });
    FILEOPENDIALOGOPTIONS options{};
    dialog->GetOptions(&options);
    EXPECT_TRUE(options & FOS_PICKFOLDERS);
    EXPECT_TRUE(options & FOS_ALLOWMULTISELECT);
    auto const save = save_dialog({
        .name = "Report",
        .extensions = {"pdf"},
    });
    save->GetOptions(&options);
    EXPECT_TRUE(options & FOS_OVERWRITEPROMPT);
    wchar_t *name = nullptr;
    ASSERT_EQ(save->GetFileName(&name), S_OK);
    EXPECT_EQ(std::wstring(name).substr(0, 6), L"Report");
    CoTaskMemFree(name);
}

} // namespace composi::ui
