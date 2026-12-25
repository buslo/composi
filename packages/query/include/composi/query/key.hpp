#pragma once

#include <concepts>
#include <cstddef>
#include <memory>
#include <string>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

namespace composi {

/// Names the data of a query, as a list of parts. A flag on a key also applies to each longer key that starts with it:
///   QueryKey::of<ListMails>()          // the default key of a method
///   QueryKey::of<ListMails>(folder)    // the same with more parts
///   QueryKey{"mails", folder}          // your own key, for example for two methods that read the same data
/// Each part needs ==. All number types are the same, and a character array is a std::string.
class QueryKey {
public:
    template <class First, class... Rest>
        requires(!std::same_as<std::remove_cvref_t<First>, QueryKey>)
    explicit QueryKey(First first,
                      Rest... rest)
        : parts_{part(std::move(first)), part(std::move(rest))...} {}

    template <class Method, class... Rest>
    static QueryKey of(Rest... rest) {
        return QueryKey(std::type_index(typeid(Method)), std::move(rest)...);
    }

    bool starts_with(QueryKey const &prefix) const {
        if (prefix.parts_.size() > parts_.size()) {
            return false;
        }
        for (std::size_t i = 0; i < prefix.parts_.size(); ++i) {
            if (!parts_[i]->equals(*prefix.parts_[i])) {
                return false;
            }
        }
        return true;
    }

    bool operator==(QueryKey const &other) const {
        return parts_.size() == other.parts_.size() && starts_with(other);
    }

private:
    struct Part {
        virtual ~Part() = default;
        virtual bool equals(Part const &other) const = 0;
    };
    template <class T>
    struct Value : Part {
        T value;
        explicit Value(T v)
            : value(std::move(v)) {}
        bool equals(Part const &other) const override {
            auto const *same = dynamic_cast<Value const *>(&other);
            return same != nullptr && same->value == value;
        }
    };

    template <class T>
    static std::shared_ptr<Part const> part(T value) {
        if constexpr (std::same_as<T, char const *> || std::same_as<T, char *>) {
            return std::make_shared<Value<std::string>>(value);
        } else if constexpr (std::integral<T> && !std::same_as<T, bool>) {
            return std::make_shared<Value<long long>>(static_cast<long long>(value));
        } else {
            return std::make_shared<Value<T>>(std::move(value));
        }
    }

    std::vector<std::shared_ptr<Part const>> parts_;
};

} // namespace composi
