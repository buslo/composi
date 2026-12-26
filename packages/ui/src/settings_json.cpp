#include "settings_json.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace composi::ui {
namespace {

using detail::SettingValue;

std::string json_text(std::string_view text) {
    std::string result = "\"";
    for (char const c : text) {
        if (c == '"' || c == '\\') {
            result += '\\';
            result += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            result += std::format("\\u{:04x}", static_cast<int>(c));
        } else {
            result += c;
        }
    }
    return result + "\"";
}

std::string written(SettingValue const &value) {
    if (auto const *text = std::get_if<std::string>(&value)) {
        return json_text(*text);
    }
    if (auto const *flag = std::get_if<bool>(&value)) {
        return *flag ? "true" : "false";
    }
    if (auto const *whole = std::get_if<std::int64_t>(&value)) {
        return std::to_string(*whole);
    }
    auto const *number = std::get_if<double>(&value);
    return number != nullptr && std::isfinite(*number) ? std::format("{}", *number) : "null";
}

void append_utf8(std::string &text,
                 unsigned code) {
    auto const add = [&](unsigned byte) {
        text += static_cast<char>(byte);
    };
    if (code < 0x80) {
        add(code);
    } else if (code < 0x800) {
        add(0xC0 | code >> 6);
        add(0x80 | (code & 0x3F));
    } else if (code < 0x10000) {
        add(0xE0 | code >> 12);
        add(0x80 | (code >> 6 & 0x3F));
        add(0x80 | (code & 0x3F));
    } else {
        add(0xF0 | code >> 18);
        add(0x80 | (code >> 12 & 0x3F));
        add(0x80 | (code >> 6 & 0x3F));
        add(0x80 | (code & 0x3F));
    }
}

/// Reads one part after the other. Each function returns nothing on an error.
class Reader {
public:
    explicit Reader(std::string_view text)
        : rest_(text) {}

    std::optional<SettingValues> object() {
        SettingValues values;
        if (!take("{")) {
            return std::nullopt;
        }
        bool more = !take("}");
        while (more) {
            std::optional<std::string> key = string();
            if (!key || !take(":")) {
                return std::nullopt;
            }
            std::optional<SettingValue> found = value();
            if (!found) {
                return std::nullopt;
            }
            values.insert_or_assign(std::move(*key), std::move(*found));
            more = take(",");
            if (!more && !take("}")) {
                return std::nullopt;
            }
        }
        skip_space();
        return rest_.empty() ? std::optional(std::move(values)) : std::nullopt;
    }

private:
    void skip_space() {
        rest_.remove_prefix(std::min(rest_.find_first_not_of(" \t\r\n"), rest_.size()));
    }

    bool take(std::string_view token) {
        skip_space();
        if (!rest_.starts_with(token)) {
            return false;
        }
        rest_.remove_prefix(token.size());
        return true;
    }

    std::optional<SettingValue> value() {
        skip_space();
        if (rest_.starts_with('"')) {
            return string();
        }
        if (take("true")) {
            return true;
        }
        if (take("false")) {
            return false;
        }
        if (take("null")) {
            return nullptr;
        }
        return number();
    }

    std::optional<SettingValue> number() {
        std::size_t const size = std::min(rest_.find_first_not_of("+-.0123456789eE"), rest_.size());
        std::string const text(rest_.substr(0, size));
        rest_.remove_prefix(size);
        std::int64_t whole = 0;
        char const *const end = text.data() + text.size();
        if (auto const read = std::from_chars(
               text.data(),
               end,
               whole);
            read.ec == std::errc{} && read.ptr == end) {
            return whole;
        }
        std::istringstream stream(text);
        stream.imbue(std::locale::classic()); // a user can have a comma in a number
        double number = 0;
        stream >> number;
        return !stream.fail() && stream.peek() == std::istringstream::traits_type::eof() ? std::optional<SettingValue>(number) : std::nullopt;
    }

    std::optional<unsigned> unit() {
        unsigned code = 0;
        if (rest_.size() < 4) {
            return std::nullopt;
        }
        auto const read = std::from_chars(
           rest_.data(),
           rest_.data() + 4,
           code,
           16);
        if (read.ptr != rest_.data() + 4) {
            return std::nullopt;
        }
        rest_.remove_prefix(4);
        return code;
    }

    bool escape(std::string &text) {
        if (rest_.empty()) {
            return false;
        }
        char const c = rest_.front();
        rest_.remove_prefix(1);
        if (c == 'u') {
            std::optional<unsigned> code = unit();
            if (code && *code >= 0xD800 && *code < 0xDC00 && rest_.starts_with("\\u")) { // the first half of a character
                rest_.remove_prefix(2);
                std::optional<unsigned> const second = unit();
                code = second && *second >= 0xDC00 && *second < 0xE000 ? std::optional(0x10000 + ((*code - 0xD800) << 10) + (*second - 0xDC00)) : std::nullopt;
            }
            if (code) {
                append_utf8(text, *code);
            }
            return code.has_value();
        }
        constexpr std::string_view kNames = "\"\\/bfnrt";
        constexpr std::string_view kValues = "\"\\/\b\f\n\r\t";
        std::size_t const at = kNames.find(c);
        if (at != std::string_view::npos) {
            text += kValues[at];
        }
        return at != std::string_view::npos;
    }

    std::optional<std::string> string() {
        if (!take("\"")) {
            return std::nullopt;
        }
        std::string text;
        while (!rest_.empty()) {
            char const c = rest_.front();
            rest_.remove_prefix(1);
            if (c == '"') {
                return text;
            }
            if (c != '\\') {
                text += c;
            } else if (!escape(text)) {
                return std::nullopt;
            }
        }
        return std::nullopt;
    }

    std::string_view rest_;
};

} // namespace

std::string write_settings(SettingValues const &values) {
    std::string text = "{";
    for (auto const &[key, value] : values) {
        text += text.size() > 1 ? ",\n  " : "\n  ";
        text += json_text(key) + ": " + written(value);
    }
    return text + "\n}\n";
}

std::optional<SettingValues> read_settings(std::string_view text) {
    return Reader(text).object();
}

} // namespace composi::ui
