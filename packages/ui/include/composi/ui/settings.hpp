#pragma once

#include "composi/reactive/scope.hpp"
#include "composi/reactive/state.hpp"

#include <any>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

/// The settings of the user, which the app has again after the next start.
namespace composi::ui {
namespace detail {

/// What the file can hold.
using SettingValue = std::variant<std::nullptr_t, bool, std::int64_t, double, std::string>;

template <class T>
inline constexpr bool is_optional = false;
template <class T>
inline constexpr bool is_optional<std::optional<T>> = true;

template <class T>
concept PlainSetting = std::is_arithmetic_v<T> || std::is_enum_v<T> || std::same_as<T, std::string>;

template <PlainSetting T>
SettingValue to_setting(T const &value) {
    if constexpr (std::same_as<T, bool> || std::same_as<T, std::string>) {
        return value;
    } else if constexpr (std::floating_point<T>) {
        return static_cast<double>(value);
    } else {
        return static_cast<std::int64_t>(value);
    }
}
template <PlainSetting T>
SettingValue to_setting(std::optional<T> const &value) {
    return value ? to_setting(*value) : SettingValue{nullptr};
}

/// Returns nothing if the file has a value of another type.
template <class T>
std::optional<T> from_setting(SettingValue const &value) {
    if constexpr (is_optional<T>) {
        if (std::holds_alternative<std::nullptr_t>(value)) {
            return T{};
        }
        return from_setting<typename T::value_type>(value);
    } else if constexpr (std::same_as<T, bool> || std::same_as<T, std::string>) {
        auto const *found = std::get_if<T>(&value);
        return found != nullptr ? std::optional<T>(*found) : std::nullopt;
    } else {
        auto const *whole = std::get_if<std::int64_t>(&value);
        if (whole != nullptr && static_cast<std::int64_t>(static_cast<T>(*whole)) == *whole) {
            return static_cast<T>(*whole);
        }
        if constexpr (std::floating_point<T>) {
            auto const *number = std::get_if<double>(&value);
            return number != nullptr ? std::optional(static_cast<T>(*number)) : std::nullopt;
        }
        return std::nullopt;
    }
}

/// One file with its States. It lives as long as the process.
class SettingsFile {
public:
    explicit SettingsFile(std::filesystem::path path);

    /// All stores of one path share the file.
    static SettingsFile &open(std::filesystem::path const &path);

    template <class T>
    State<T> state(std::string const &key,
                   T initial) {
        if (auto const found = entries_.find(key); found != entries_.end()) {
            auto const *state = std::any_cast<State<T>>(&found->second.state);
            if (state == nullptr) {
                throw std::logic_error("composi: the setting \"" + key + "\" has two types");
            }
            return *state;
        }
        composi::detail::CurrentScope const none(nullptr); // the State belongs to the file, and not to the component that asks for it
        auto const stored = values_.find(key);
        State<T> const state{stored != values_.end() ? from_setting<T>(stored->second).value_or(initial) : initial};
        add(
           key,
           state,
           [state] {
               return to_setting(*state);
           });
        return state;
    }

    void save();

private:
    struct Entry {
        std::any state;
        std::function<SettingValue()> read;
        SettingValue saved; // the value at the start, or in the file
        std::unique_ptr<Scope> watch;
    };

    void add(std::string const &key,
             std::any state,
             std::function<SettingValue()> read);
    void save_later();

    std::filesystem::path path_;
    std::map<std::string, SettingValue> values_; // also the ones that no State has asked for
    std::map<std::string, Entry> entries_;
    bool must_write_ = false;
    bool waits_ = false;
    bool is_locked_ = false; // the file is there, but it is not readable and cannot move
};

} // namespace detail

/// A type that a SettingsStore can keep: a bool, a number, an enum, a text, or a std::optional of one of them.
template <class T>
concept Setting = detail::PlainSetting<T> || (detail::is_optional<T> && detail::PlainSetting<typename T::value_type>);

/// The settings of an app, in a file of the user. Each one is a normal State, and a change of it goes to the file:
///   SettingsStore const store{"com.example.heron"};
///   State<double> const width = store.state("sidebar_width", 210.0);
/// The name is a folder in the folder for app data: ~/Library/Application Support on macOS, and %LOCALAPPDATA% on Windows.
/// The file is settings.json. The app writes it one second after a change, and at the end of run().
/// A file with an error in it gets another name, so that the user does not lose it, and the app starts with the initial values.
///
/// Everyone who can read the files of the user can read it, so it is not for a password. A second process does not see a change.
class SettingsStore {
public:
    explicit SettingsStore(std::string const &name);

    /// The same with your own place for the file, for example in a test.
    static SettingsStore at(std::filesystem::path const &file);

    /// Returns the State of a key. A second call with the same key returns the same State, also in another copy of the store.
    /// The file does not get `initial`, so a later version of the app can change it for each user who did not pick a value.
    /// It keeps the number of an enum, so do not change the order of the enum.
    template <Setting T>
    State<T> state(std::string const &key,
                   T initial) const {
        return file_->state(key, std::move(initial));
    }
    State<std::string> state(std::string const &key,
                             char const *initial) const {
        return state(key, std::string(initial));
    }

    /// Writes the changes now.
    void save() const {
        file_->save();
    }

private:
    explicit SettingsStore(detail::SettingsFile &file)
        : file_(&file) {}

    detail::SettingsFile *file_;
};

/// The folder of the user where each app keeps its data. Make a folder in it with the name of your app.
std::filesystem::path app_data_folder();

} // namespace composi::ui
