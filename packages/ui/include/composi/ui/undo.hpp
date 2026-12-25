#pragma once

#include "composi/ui/navigation.hpp"

#include "composi/composition/chain.hpp"
#include "composi/reactive/state.hpp"

#include <functional>
#include <memory>
#include <source_location>
#include <string>
#include <utility>
#include <vector>

namespace composi::ui {

/// A State or a NavigationPath that a step of an UndoHistory changes.
class UndoValue {
public:
    template <class T>
    UndoValue(State<T> state)
        : watch_([state = std::move(state)] {
              return [state, before = state.peek()]() -> Change {
                  T after = state.peek();
                  if (before == after) {
                      return {};
                  }
                  return {
                      [state, before] {
                          state = before;
                      },
                      [state, after] {
                          state = after;
                      }};
              };
          }) {}

    template <class Route>
    UndoValue(NavigationPath<Route> const &path)
        : UndoValue(path.state()) {}

private:
    friend class UndoHistory;

    struct Change { // empty functions if the value is the same
        std::function<void()> undo;
        std::function<void()> redo;
    };

    std::function<std::function<Change()>()> watch_; // keeps the value now, and returns a function that compares it later
};

/// The changes that the user can undo. Keep it in the model, next to the State that it changes:
///   history.run("Delete the note", {notes, path}, [=] { remove(id); });
/// It keeps the values of these States before and after the action, and an undo writes the old ones back.
/// Each change of such a State must thus go through run(), because an undo also removes the changes that the history does not know.
/// If something else writes the State too, such as a server, use the form with a function for the undo.
///
/// It is a State, so the same rules apply: a component keeps it, a copy shares it, and an event handler writes it.
/// It keeps the last 100 steps. A function in a step must not capture the history, because the two then keep each other alive.
class UndoHistory {
public:
    explicit UndoHistory(std::source_location site = std::source_location::current())
        : steps_(
             Steps{},
             site) {}

    /// Runs `action`, and adds a step if it changed one of `values`. `action` must write them at once, and not later.
    void run(std::string name,
             std::vector<UndoValue> const &values,
             std::function<void()> const &action) const;

    /// Runs `action`, and adds a step that runs `undo` to go back, and `action` again to go forward.
    void run(std::string name,
             std::function<void()> action,
             std::function<void()> undo) const;

    void undo() const; // does nothing without a step
    void redo() const;
    void clear() const;

    /// These subscribe, as `*` on a State does. A name is empty without a step.
    bool can_undo() const {
        return !(*steps_).undo.empty();
    }
    bool can_redo() const {
        return !(*steps_).redo.empty();
    }
    std::string undo_name() const;
    std::string redo_name() const;

private:
    struct Step {
        std::string name;
        std::function<void()> undo;
        std::function<void()> redo;
    };
    struct Steps { // the next one is at the end
        std::vector<std::shared_ptr<Step const>> undo;
        std::vector<std::shared_ptr<Step const>> redo;
        bool operator==(Steps const &) const = default;
    };

    void add(Step step) const;

    State<Steps> steps_;
};

/// Connects a history to the keys of its window: `Column(...) | Undoable{history}`. The keys are cmd-Z and shift-cmd-Z on macOS,
/// where the Edit menu also shows the name of the step, and Ctrl+Z, Ctrl+Y, and Ctrl+Shift+Z on Windows.
/// A text input with the focus keeps its own undo. Use one for each window. An open popover or dialog in front has its own one, or none.
struct Undoable {
    UndoHistory history;
};
Chain operator|(Chain chain,
                Undoable undoable);

} // namespace composi::ui
