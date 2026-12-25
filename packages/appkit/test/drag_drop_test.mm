// Draggable and DropTarget. A test cannot run a real drag, so it sends the messages of AppKit to the views.
#include "../src/clipboard.hpp"
#include "../src/drag_drop.hpp"
#include "fixture.hpp"

#include "composi/reactive/state.hpp"
#include "composi/ui/widgets.hpp"

#include <gtest/gtest.h>

#include <any>
#include <string>
#include <vector>

/// The parts of NSDraggingInfo that a target reads.
@interface FakeDrag : NSObject
@property(nonatomic, strong) NSPasteboard *draggingPasteboard;
@end
@implementation FakeDrag
@end

namespace composi::ui {
namespace {

struct Card {
    int id = 0;
};

struct DragDrop : testing::Test {
    FakeDrag *fake = [[FakeDrag alloc] init];
    id<NSDraggingInfo> info = static_cast<id<NSDraggingInfo>>(static_cast<id>(fake));
    DragDrop() {
        fake.draggingPasteboard = [NSPasteboard pasteboardWithUniqueName];
    }
    ~DragDrop() override {
        DragSession::end();
        [fake.draggingPasteboard releaseGlobally];
    }
};

NSView *target(Fixture &f,
               int n = 0) {
    return find_named(
       f.root(),
       "ComposiDropView",
       n);
}

void box() {
    Fill(Rectangle{}, {1, 0, 0}) | Frame{40, 40};
}

} // namespace

TEST_F(DragDrop, OnlyAValueOfTheTypeGoesToTheTarget) {
    State over{false};
    std::vector<int> dropped;
    Fixture f([=, &dropped] {
        Box([] {
            box();
        }) | DropTarget<Card>{[&dropped](Card card) {
                                  dropped.push_back(card.id);
                              },
                              over};
    });
    DragSession::begin(std::any(std::string("text")));
    EXPECT_EQ([target(f) draggingEntered:info], NSDragOperationNone);
    EXPECT_FALSE(*over);
    DragSession::begin(std::any(Card{7}));
    EXPECT_EQ([target(f) draggingEntered:info], NSDragOperationMove);
    EXPECT_TRUE(*over);
    [target(f) draggingExited:info];
    EXPECT_FALSE(*over);
    [target(f) draggingEntered:info];
    EXPECT_TRUE([target(f) performDragOperation:info]);
    EXPECT_FALSE(*over);
    EXPECT_EQ(dropped, std::vector<int>{7});
}

TEST_F(DragDrop, TakesFilesAndATextFromAnotherApp) {
    Files files;
    std::string text;
    Fixture f([&] {
        Box([] {
            box();
        }) | DropTarget<Files>{[&files](Files dropped) {
            files = std::move(dropped);
        }};
        Box([] {
            box();
        }) | DropTarget<std::string>{[&text](std::string dropped) {
            text = std::move(dropped);
        }};
    });
    write_files(fake.draggingPasteboard, {"/usr/bin", "/usr/lib"});
    EXPECT_EQ([target(f, 0) draggingEntered:info], NSDragOperationCopy);
    EXPECT_EQ([target(f, 1) draggingEntered:info], NSDragOperationNone); // a file is not a text
    [target(f, 0) performDragOperation:info];
    EXPECT_EQ(files, (Files{
                         {"/usr/bin", "/usr/lib"},
                     }));
    write_text(fake.draggingPasteboard, "a");
    EXPECT_EQ([target(f, 0) draggingEntered:info], NSDragOperationNone);
    [target(f, 1) performDragOperation:info];
    EXPECT_EQ(text, "a");
}

TEST_F(DragDrop, TheNearestTargetWithTheTypeWins) {
    State outer{false};
    State inner{false};
    State off{false};
    Fixture f([=] {
        Box([=] {
            Box([] {
                box();
            }) | DropTarget<Files>{[](Files const &) {}, inner}
               | Disabled{*off};
        }) | DropTarget<Card>{[](Card) {}, outer};
    });
    NSView *inside = target(f, 1);
    DragSession::begin(std::any(Card{1}));
    [inside draggingEntered:info];
    EXPECT_TRUE(*outer);
    DragSession::end(); // also without an exit
    EXPECT_FALSE(*outer);
    write_files(fake.draggingPasteboard, {"/usr/bin"});
    [inside draggingEntered:info];
    EXPECT_TRUE(*inner);
    [inside draggingExited:info];
    off = true;
    f.app.update();
    EXPECT_EQ([inside draggingEntered:info], NSDragOperationNone);
}

TEST_F(DragDrop, ATextInputKeepsATextAndGivesAFileAway) {
    State name{""};
    State body{""};
    int files = 0;
    Fixture f([=, &files] {
        Column([=] {
            TextField(name);
            TextEditor(body);
        }) | DropTarget<Files>{[&files](Files const &) {
            ++files;
        }} | DropTarget<std::string>{[](std::string const &) {
            FAIL();
        }};
    });
    [f.window() makeFirstResponder:find<NSTextField>(f.root())];
    auto *field = static_cast<NSTextView *>(f.window().firstResponder);
    auto *editor = static_cast<NSTextView *>(find_named(f.root(), "ComposiTextView"));
    for (NSTextView *input : {field, editor}) {
        write_files(fake.draggingPasteboard, {"/usr/bin"});
        EXPECT_EQ([input draggingEntered:info], NSDragOperationCopy);
        EXPECT_TRUE([input performDragOperation:info]);
        write_text(fake.draggingPasteboard, "a");
        EXPECT_EQ(DropElement::enter(
                     input,
                     info,
                     true),
                  NSDragOperationNone);
    }
    EXPECT_EQ(files, 2);
    EXPECT_EQ(*name + *body, "");
}

TEST_F(DragDrop, TheStateIsFalseAfterTheTargetIsGone) {
    State over{false};
    State shown{true};
    Fixture f([=] {
        if (*shown) {
            Box([] {
                box();
            }) | DropTarget<Card>{[](Card) {}, over};
        }
    });
    DragSession::begin(std::any(Card{1}));
    [target(f) draggingEntered:info];
    shown = false;
    f.app.update();
    DragSession::end();
    EXPECT_FALSE(*over);
}

TEST_F(DragDrop, ASmallMoveIsStillAClick) {
    int clicks = 0;
    Fixture f([&clicks] {
        Box([] {
            box();
        })
           | OnClick{[&clicks] {
                 ++clicks;
             }}
           | Draggable{Card{1}}
           | kWindow;
    });
    NSView *view = button(f.root());
    [view mouseDown:mouse(NSEventTypeLeftMouseDown, NSMakePoint(10, 90))];
    [view mouseDragged:mouse(NSEventTypeLeftMouseDragged, NSMakePoint(11, 90))];
    [view mouseDragged:mouse(NSEventTypeLeftMouseDragged, NSMakePoint(13, 90))];
    EXPECT_FALSE(DragSession::is_active());
    [view mouseUp:mouse(NSEventTypeLeftMouseUp, NSMakePoint(13, 90))];
    EXPECT_EQ(clicks, 1);
}

TEST_F(DragDrop, ANewPressEndsADragWithoutAnEnd) {
    Fixture f([] {
        Box([] {
            box();
        }) | Draggable{Card{1}}
           | kWindow;
    });
    DragSession::begin(std::any(Card{2}));
    NSEvent *move = [NSEvent mouseEventWithType:NSEventTypeLeftMouseDragged
                                       location:NSMakePoint(
                                                   10,
                                                   90)
                                  modifierFlags:0
                                      timestamp:0
                                   windowNumber:0
                                        context:nil
                                    eventNumber:42
                                     clickCount:1
                                       pressure:1];
    [find_named(f.root(), "ComposiDraggableView") mouseDragged:move];
    EXPECT_FALSE(DragSession::is_active());
}

TEST_F(DragDrop, OnlyFilesAndATextLeaveTheApp) {
    NSPasteboard *board = fake.draggingPasteboard;
    auto const write = [=](std::any const &value) {
        [board clearContents];
        [board writeObjects:drag_items(value)];
    };
    write(Files{
        {"/usr/bin", "/usr/lib"},
    });
    EXPECT_EQ(read_files(board).size(), 2u);
    write(Draggable{"text"}.value);
    EXPECT_EQ(read_text(board), "text");
    write(Card{1});
    EXPECT_EQ(read_text(board), std::nullopt);
    EXPECT_TRUE(read_files(board).empty());
}

} // namespace composi::ui
