#pragma once

#include <exception>
#include <optional>
#include <string>
#include <utility>

namespace composi {

/// The exception that a method threw.
class Failure {
public:
    explicit Failure(std::exception_ptr error)
        : error_(std::move(error)) {}

    /// The text of a std::exception, or "Unknown error" for another type.
    std::string message() const {
        try {
            std::rethrow_exception(error_);
        } catch (std::exception const &error) {
            return error.what();
        } catch (...) {
            return "Unknown error";
        }
    }

    /// The exception if it has the type `Error`, or nothing: `if (auto const error = failure.as<HttpError>()) { ... error->status ... }`.
    template <class Error>
    std::optional<Error> as() const {
        try {
            std::rethrow_exception(error_);
        } catch (Error const &error) {
            return error;
        } catch (...) {
            return std::nullopt;
        }
    }

    std::exception_ptr const &error() const {
        return error_;
    }

    /// True for the same exception object.
    bool operator==(Failure const &) const = default;

private:
    std::exception_ptr error_;
};

} // namespace composi
