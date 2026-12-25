// A counter, a clock, and a todo list in the terminal. Run it with `pnpm example`.
#include "composi/tui/run.hpp"
#include "composi/tui/widgets.hpp"

#include "composi/composition/component.hpp"
#include "composi/composition/node_builder.hpp"
#include "composi/reactive/effect.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <chrono>
#include <string>
#include <utility>
#include <vector>

using namespace composi;
using namespace composi::tui;

namespace {

/// A component that takes children, as in React.
Component const section([](std::string title,
                           NodeBuilder content) {
    Text(title) | Bold{};
    Column([=] {
        content();
    });
    Text("");
});

Component const counter([] {
    State count{0};

    Row([=] {
        Button("-", [=] {
            count = *count - 1;
        });
        Text(std::to_string(*count));
        Button("+", [=] {
            count = *count + 1;
        });
    });
    if (*count >= 10) {
        Text("That is a large number.") | Dim{};
    }
});

/// The effect starts a timer. `fast` is its key: when it changes, the old timer stops and a new one starts.
Component const ticks([](bool fast) {
    State count{0};
    Effect(fast, [=] {
        return every(std::chrono::milliseconds(fast ? 100 : 1000), [=] {
            count = *count + 1;
        });
    });

    Text(std::to_string(*count) + " ticks");
});

Component const clock_panel([] {
    State visible{true};
    State fast{false};

    Row([=] {
        Button(*visible ? "Hide" : "Show", [=] {
            visible = !*visible;
        });
        Button(*fast ? "Slower" : "Faster", [=] {
            fast = !*fast;
        });
        if (*visible) {
            ticks(*fast);
        }
    });
});

struct Todo {
    int id;
    std::string title;
    bool done = false;
    bool operator==(Todo const &) const = default;
};

/// A plain type. To change the list, read it from its State, change the copy, and write it back.
struct TodoList {
    std::vector<Todo> items;
    int next_id = 1;
    bool operator==(TodoList const &) const = default;

    void add(std::string title) {
        items.push_back({next_id++, std::move(title)});
    }
    void remove(int id) {
        std::erase_if(items, [=](Todo const &todo) {
            return todo.id == id;
        });
    }
    void toggle(int id) {
        auto const todo = std::ranges::find(
           items,
           id,
           &Todo::id);
        todo->done = !todo->done;
    }
};

/// The parent owns the list. The row gets the State and writes to it, as with a SwiftUI binding.
Component const todo_row([](Todo todo,
                            State<TodoList> todos) {
    Row([=] {
        Button(todo.done ? "x" : " ", [=] {
            auto next = *todos;
            next.toggle(todo.id);
            todos = next;
        });
        if (todo.done) {
            Text(todo.title) | Dim{};
        } else {
            Text(todo.title);
        }
        Button("Delete", [=] {
            auto next = *todos;
            next.remove(todo.id);
            todos = next;
        });
    });
});

Component const todo_list([] {
    State todos{TodoList{
        .items = {
            {1, "Read the example"},
            {2, "Write a component"},
        },
        .next_id = 3,
    }};
    State draft{""};
    auto const items = (*todos).items;

    TextField(
       draft,
       "Type a task, then press Enter",
       [=] {
           if ((*draft).empty()) {
               return;
           }
           auto next = *todos;
           next.add(*draft);
           todos = next;
           draft = "";
       });
    for (Todo const &todo : items) {
        Keyed(
           todo.id,
           todo_row,
           todo,
           todos);
    }
    Text(std::to_string(std::ranges::count(items, false, &Todo::done)) + " open") | Dim{};
});

} // namespace

int main() {
    return run([] {
        section("Counter", [] {
            counter();
        });
        section("Clock", [] {
            clock_panel();
        });
        section("Todo", [] {
            todo_list();
        });
        Text("Tab: move   Enter: press   Esc: quit") | Dim{};
    });
}
