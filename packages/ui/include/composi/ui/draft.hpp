#pragma once

#include "composi/ui/control_style.hpp"
#include "composi/ui/state_flag.hpp"

#include "composi/composition/chain.hpp"
#include "composi/reactive/scope.hpp"
#include "composi/reactive/state.hpp"

#include <concepts>
#include <cstddef>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/// A copy of a value that the user edits in a form, with rules for its members.
namespace composi::ui {

/// Rules for a Draft. Each one returns the error, or an empty text.
inline auto not_empty(std::string error) {
    return [error = std::move(error)](auto const &value)
        requires requires { value.empty(); }
    {
        return value.empty() ? error : std::string{};
    };
}
inline auto contains(std::string part,
                     std::string error) {
    return [part = std::move(part), error = std::move(error)](std::string const &value) {
        return value.contains(part) ? std::string{} : error;
    };
}

namespace detail {

/// The place of a member in its struct. It names a field without the type of the member.
template <class T, class F>
std::size_t place_of(T const &value,
                     F T::*member) {
    return static_cast<std::size_t>(reinterpret_cast<char const *>(std::addressof(value.*member)) - reinterpret_cast<char const *>(std::addressof(value)));
}

/// One member of a draft.
template <class T>
struct DraftRecord {
    std::size_t place = 0;
    State<bool> visited{false};
    DraftRecord() = default;
    DraftRecord(DraftRecord const &) = delete;
    DraftRecord &operator=(DraftRecord const &) = delete;
    virtual ~DraftRecord() = default;
    virtual void write_to(T &value) const = 0;
    virtual void read_from(T const &value) const = 0;
    virtual bool differs_from(T const &value) const = 0;
    virtual void set_error(std::string error) const = 0; // from the app, until the next change of the field
    virtual std::string app_error() const = 0;
};

template <class T, class F>
struct DraftMember : DraftRecord<T> {
    struct AppError {
        std::string text;
        F value; // the one with the error
        bool operator==(AppError const &) const = default;
    };
    F T::*member;
    State<F> value;
    State<std::optional<AppError>> rejected{std::nullopt};

    DraftMember(T const &original,
                F T::*m)
        : member(m),
          value(original.*m) {
        this->place = place_of(original, m);
    }
    void write_to(T &all) const override {
        all.*member = *value;
    }
    void read_from(T const &all) const override {
        value = all.*member;
    }
    bool differs_from(T const &all) const override {
        return !(*value == all.*member);
    }
    void set_error(std::string error) const override {
        rejected = error.empty() ? std::nullopt : std::optional(AppError{std::move(error), *value});
    }
    std::string app_error() const override {
        auto const error = *rejected;
        return error && error->value == *value ? error->text : "";
    }
};

template <class T>
class DraftCore;

/// The text of an exception.
std::string text_of(std::exception_ptr const &error);

} // namespace detail

/// A rule for one member, `{&Contact::name, not_empty("Enter a name")}`, or for the whole value, `{check_dates}`.
/// It is a function that gets the value and returns the error, or an empty text.
template <class T>
class DraftRule {
public:
    template <class F, class Check>
        requires std::is_invocable_r_v<std::string, Check const &, F const &>
    DraftRule(F T::*member,
              Check check)
        : check_([=](T const &value) -> std::string {
              return check(value.*member);
          }),
          add_([=](detail::DraftCore<T> &core) {
              return core.record(member).place;
          }) {}

    template <class Check>
        requires std::is_invocable_r_v<std::string, Check const &, T const &>
    DraftRule(Check check)
        : check_(std::move(check)) {}

private:
    friend class detail::DraftCore<T>;
    std::function<std::string(T const &)> check_;
    std::function<std::size_t(detail::DraftCore<T> &)> add_; // empty for the whole value
};

/// Ends a save that waits, for example for a server. The parameter is the error, or null after a success.
using DraftDone = std::function<void(std::exception_ptr error)>;

/// The `on_save` of a draft: a function that gets the new value. With a DraftDone as the second parameter, the draft waits for it.
template <class T>
class DraftSaver {
public:
    DraftSaver() = default;

    template <class F>
        requires(!std::same_as<std::remove_cvref_t<F>, DraftSaver> && (std::invocable<F &, T const &, DraftDone> || std::invocable<F &, T const &>) )
    DraftSaver(F function) {
        if constexpr (std::invocable<F &, T const &, DraftDone>) {
            waits_ = std::move(function);
        } else {
            now_ = std::move(function);
        }
    }

    explicit operator bool() const {
        return now_ || waits_;
    }

private:
    friend class detail::DraftCore<T>;
    std::function<void(T const &)> now_;
    std::function<void(T const &, DraftDone)> waits_;
};

/// The rules and the save action of a Draft.
template <class T>
struct DraftOptions {
    /// The first rule that fails gives the error of its member.
    std::vector<DraftRule<T>> rules = {};

    /// Gets the new value on a save, if each rule passes. Without it, the new value goes to the State of the Draft.
    /// It can wait for a server: a Mutation with the value as its input, or `[=](Contact const &next, DraftDone done) { ... }`.
    /// After a success, the State of the Draft then gets the new value, except if something else wrote it during the save.
    DraftSaver<T> on_save = {};
};

namespace detail {

/// Has no `type` for a State, so that `Draft{state, {...}}` can only be the draft of its value.
template <class T>
struct PlainOptions {
    using type = DraftOptions<T>;
};
template <class T>
struct PlainOptions<State<T>> {};

template <class T>
class DraftCore : public std::enable_shared_from_this<DraftCore<T>> {
public:
    DraftCore(T value,
              std::optional<State<T>> source,
              DraftOptions<T> options)
        : original_(std::move(value)),
          source_(std::move(source)),
          on_save_(std::move(options.on_save)) {
        for (DraftRule<T> &rule : options.rules) {
            std::optional<std::size_t> place = rule.add_ ? std::optional(rule.add_(*this)) : std::nullopt;
            rules_.push_back({place, std::move(rule.check_)});
        }
        if (source_) {
            follow_.emplace([this] {
                source_changed(**source_);
            });
            follow_->run();
        }
    }

    template <class F>
    DraftMember<T, F> &record(F T::*member) {
        ::composi::detail::CurrentScope const none(nullptr); // the State belongs to the draft, and not to the component that asks first
        T const original = original_.peek();
        std::size_t const place = place_of(original, member);
        for (auto const &found : records_) {
            if (found->place == place) {
                return static_cast<DraftMember<T, F> &>(*found);
            }
        }
        auto made = std::make_unique<DraftMember<T, F>>(original, member);
        auto &result = *made;
        records_.push_back(std::move(made));
        count_ = records_.size();
        return result;
    }

    T value() const {
        T all = *original_;
        for_each([&](DraftRecord<T> const &one) {
            one.write_to(all);
        });
        return all;
    }

    bool is_changed() const {
        T const original = *original_;
        bool changed = false;
        for_each([&](DraftRecord<T> const &one) {
            changed = one.differs_from(original) || changed;
        });
        return changed;
    }
    bool is_changed(DraftRecord<T> const &one) const {
        return one.differs_from(*original_);
    }

    /// The first rule that fails for a member, or for the whole value.
    std::string failure(std::optional<std::size_t> place) const {
        T const now = value();
        for (Rule const &rule : rules_) {
            if (rule.place == place) {
                if (std::string error = rule.check(now); !error.empty()) {
                    return error;
                }
            }
        }
        return "";
    }
    bool is_valid() const {
        T const now = value();
        for (Rule const &rule : rules_) {
            if (!rule.check(now).empty()) {
                return false;
            }
        }
        return true;
    }

    std::string error(DraftRecord<T> const &one) const {
        std::string const from_app = one.app_error();
        return !from_app.empty() ? from_app : *one.visited ? failure(one.place)
                                                           : "";
    }
    std::string error() const {
        std::string const from_save = *save_error_;
        return !from_save.empty() ? from_save : *tried ? failure(std::nullopt)
                                                       : "";
    }

    bool save() {
        ::composi::detail::CurrentScope const none(nullptr);
        if (saving.peek()) {
            return false;
        }
        T const next = value();
        for (Rule const &rule : rules_) {
            if (rule.check(next).empty()) {
                continue;
            }
            show_errors(true);
            for (Rule const &first : rules_) { // a rule for the whole value has no field
                if (first.place && !first.check(next).empty()) {
                    focus = first.place;
                    break;
                }
            }
            return false;
        }
        if (on_save_.waits_) {
            saving = true;
            save_error_ = "";
            std::optional<T> const before = source_ ? std::optional(source_->peek()) : std::nullopt;
            on_save_.waits_(
               next,
               [self = this->shared_from_this(), next, before, run = ++run_](std::exception_ptr const &error) {
                   if (self->saving.peek() && self->run_ == run) {
                       self->end_save(
                          next,
                          before,
                          error);
                   }
               });
            return true;
        }
        original_ = next;
        clean();
        if (on_save_.now_) {
            on_save_.now_(next); // it can call set_error()
        } else {
            *source_ = next;
        }
        return true;
    }

    void reset() {
        ::composi::detail::CurrentScope const none(nullptr);
        if (saving.peek()) {
            return; // the server can have the new value already
        }
        T const original = original_.peek();
        for (auto const &one : records_) {
            one->read_from(original);
        }
        clean();
    }

    State<std::optional<std::size_t>> focus{std::nullopt}; // the place of the member with the focus
    State<bool> tried{false};                              // to save, since the last clean value
    State<bool> saving{false};                             // the draft waits for `on_save`

private:
    struct Rule {
        std::optional<std::size_t> place;
        std::function<std::string(T const &)> check;
    };

    /// Subscribes to a new record too, because an input can appear after a reader.
    template <class Body>
    void for_each(Body body) const {
        *count_;
        for (auto const &one : records_) {
            body(*one);
        }
    }

    void end_save(T const &next,
                  std::optional<T> const &before,
                  std::exception_ptr const &error) {
        ::composi::detail::CurrentScope const none(nullptr);
        saving = false;
        if (error) {
            save_error_ = text_of(error);
            return;
        }
        original_ = next; // a member that the user changed during the save is still changed
        clean();
        if (source_ && source_->peek() == *before) {
            *source_ = next;
        }
    }

    void show_errors(bool on) {
        tried = on;
        for (auto const &one : records_) {
            one->visited = on;
        }
    }
    void clean() {
        show_errors(false);
        save_error_ = "";
        for (auto const &one : records_) {
            one->set_error("");
        }
    }

    /// Another part of the app wrote the State, for example an undo. The fields that the user did not change take the new value.
    void source_changed(T const &next) {
        ::composi::detail::CurrentScope const none(nullptr);
        T const old = original_.peek();
        if (old == next) {
            return;
        }
        for (auto const &one : records_) {
            if (!one->differs_from(old)) {
                one->read_from(next);
            }
        }
        original_ = next;
    }

    State<T> original_;
    std::optional<State<T>> source_;
    DraftSaver<T> on_save_;
    State<std::string> save_error_{std::string{}};
    std::size_t run_ = 0; // the number of the last save
    std::vector<Rule> rules_;
    std::vector<std::unique_ptr<DraftRecord<T>>> records_;
    State<std::size_t> count_{0};
    std::optional<Scope> follow_;
};

} // namespace detail

/// A copy of a value that the user edits, so that nothing changes before the save. Make it in remember(), because it is a model:
///   Draft const draft = remember([=] {
///       return Draft{contact, {
///           .rules = {
///               {&Contact::name, not_empty("Enter a name")},
///               {&Contact::mail, contains("@", "This is not a mail address")},
///           },
///           .on_save = [=](Contact const &next) { history.run("Edit the contact", {contact}, [=] { contact = next; }); },
///       }};
///   });
///   TextField(draft.field(&Contact::name)) | DraftField{draft, &Contact::name};
///   Button("Save", draft.save);
///   Button("Cancel", draft.reset) | Disabled{!draft.is_changed()};
/// A copy shares the same draft. Each function that returns a value subscribes, as `*` on a State does.
/// If something else writes the State, the fields that the user did not change take the new value.
template <class T>
class Draft {
    using Core = detail::DraftCore<T>;

public:
    /// An action for a Button, a MenuItem, a ToolbarItem, or an `on_submit`.
    /// If a rule fails, it shows the errors, gives the focus to the first DraftField with an error, and returns false.
    /// Else the new value goes to `on_save`, and the draft has no changes. If `on_save` waits, the changes stay until the success.
    /// It does nothing and returns false during a save.
    struct Save {
        std::shared_ptr<Core> core;
        bool operator()() const {
            return core->save();
        }
    };
    /// An action that brings the original value back, and removes the errors. It does nothing during a save.
    struct Reset {
        std::shared_ptr<Core> core;
        void operator()() const {
            core->reset();
        }
    };

    explicit Draft(State<T> source,
                   DraftOptions<T> options = {})
        : Draft(make(source.peek(), source, std::move(options))) {}

    /// For a value without a State. It needs `on_save`.
    Draft(T value,
          typename detail::PlainOptions<T>::type options)
        : Draft(make(std::move(value), std::nullopt, std::move(options))) {}

    /// The value of a member, for an input: `TextField(draft.field(&Contact::name))`.
    template <class F>
    State<F> field(F T::*member) const {
        return save.core->record(member).value;
    }

    /// The value with the changes of the user.
    T value() const {
        return save.core->value();
    }

    bool is_changed() const {
        return save.core->is_changed();
    }
    template <class F>
    bool is_changed(F T::*member) const {
        return save.core->is_changed(save.core->record(member));
    }

    /// True if each rule passes, also the ones without a visible error.
    bool is_valid() const {
        return save.core->is_valid();
    }

    /// The error of a member, or an empty text. A rule counts only after the user left the DraftField, or tried to save.
    template <class F>
    std::string error(F T::*member) const {
        return save.core->error(save.core->record(member));
    }

    /// True while the draft waits for `on_save`: `Button("Save", draft.save) | Disabled{draft.is_saving()}`.
    bool is_saving() const {
        return *save.core->saving;
    }

    /// The error of the last save that waited, or else of the rules for the whole value, after the user tried to save.
    std::string error() const {
        return save.core->error();
    }

    /// Shows an error that the app found itself, for example "This name is taken". It goes away when the user changes the field.
    template <class F>
    void set_error(F T::*member,
                   std::string error) const {
        ::composi::detail::CurrentScope const none(nullptr);
        save.core->record(member).set_error(std::move(error));
    }

    Save save;
    Reset reset;

private:
    friend struct DraftField;
    explicit Draft(std::shared_ptr<Core> core)
        : save{core},
          reset{core} {}

    static std::shared_ptr<Core> make(T value,
                                      std::optional<State<T>> source,
                                      DraftOptions<T> options) {
        if (!source && !options.on_save) {
            throw std::logic_error("composi: a Draft of a value without a State needs an on_save");
        }
        ::composi::detail::CurrentScope const none(nullptr);
        return std::make_shared<Core>(
           std::move(value),
           std::move(source),
           std::move(options));
    }
};

template <class T>
Draft(State<T>) -> Draft<T>;
template <class T>
Draft(State<T>, DraftOptions<T>) -> Draft<T>;

/// The state of a DraftField.
struct DraftFieldStyleConfiguration {
    /// Declares the input. Call it once, and at the same place with and without an error, or the input loses the focus.
    std::function<Chain()> input;
    std::string error; // empty without one
    bool is_changed = false;
    bool is_enabled = true;
};

/// Sets the look of each DraftField inside the element. The nearest one wins.
class DraftFieldStyle : public ControlStyle<DraftFieldStyleConfiguration> {
public:
    using ControlStyle::ControlStyle;

    static DraftFieldStyle const Below; // the default: a red text below the input
};
Chain operator|(Chain chain,
                DraftFieldStyle style);

/// Shows the error of a member at its input: `TextField(draft.field(&Contact::name)) | DraftField{draft, &Contact::name}`.
/// The error appears when the user leaves the input, or tries to save. After a save that fails, the first input with an error gets the focus.
/// VoiceOver reads the error as the hint of the input.
struct DraftField {
    StateFlag focus;
    std::function<std::string()> error;
    std::function<bool()> is_changed;

    template <class T, class F>
    DraftField(Draft<T> const &draft,
               F T::*member)
        : focus(draft.save.core->focus, draft.save.core->record(member).place),
          error([=] {
              return draft.error(member);
          }),
          is_changed([=] {
              return draft.is_changed(member);
          }) {
        focus.write = [write = focus.write, visited = draft.save.core->record(member).visited](bool on) {
            if (!on) {
                visited = true;
            }
            write(on);
        };
    }
};
Chain operator|(Chain chain,
                DraftField field);

} // namespace composi::ui
