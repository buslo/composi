#pragma once

#include "composi/query/method.hpp"

#include <concepts>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>

namespace composi {

/// Where a QueryClient keeps values for the next start of the app.
struct QueryClientOptions {
    /// The folder of one user. Without a folder, the values are only in memory. Only the methods with `save` and `restore` use it.
    /// Other programs of the same user can read the files, so do not save a password or a token.
    std::filesystem::path folder = {};

    /// The start of a client removes the oldest files above this size.
    std::uintmax_t max_bytes = 50'000'000;
};

namespace detail {

/// A method whose values go into the folder of the client.
template <class M>
concept SavedMethod = QueryMethod<M> && requires(OutputOf<M> const &value, std::string const &text) {
    { M::save(value) } -> std::convertible_to<std::string>;
    { M::restore(text) } -> std::convertible_to<OutputOf<M>>;
};

/// The input as a text, or nothing if its value must stay in memory.
template <SavedMethod M>
std::optional<std::string> file_name_of(InputOf<M> const &input) {
    if constexpr (requires { M::file_name(input); }) {
        std::string name = M::file_name(input);
        return name.empty() ? std::nullopt : std::optional(std::move(name));
    } else if constexpr (std::same_as<InputOf<M>, NoInput>) {
        return "";
    } else if constexpr (std::same_as<InputOf<M>, std::string>) {
        return input;
    } else if constexpr (std::is_enum_v<InputOf<M>>) {
        return std::to_string(std::to_underlying(input));
    } else {
        static_assert(
           std::integral<InputOf<M>>,
           "composi: this input needs a function `static std::string file_name(Input const &input)` in the method");
        return std::to_string(input);
    }
}

/// The files of a QueryClient, one for each value. More than one thread can use it.
class QueryFiles {
public:
    explicit QueryFiles(QueryClientOptions options);

    /// `id` is the name of the method and of the input.
    std::optional<std::string> read(std::string const &id);
    void write(std::string const &id,
               std::string const &text);
    void remove(std::string const &id);

    /// Removes the oldest files above the size of the options.
    void remove_oldest() const;

    /// Removes all files, and writes no new ones.
    void close();

private:
    std::filesystem::path path_of(std::string const &id) const;

    QueryClientOptions const options_;
    std::mutex mutex_;
    bool closed_ = false;
};

} // namespace detail
} // namespace composi
