#include "components/icon.hpp"

namespace chat {

Chain icon(char const *file,
           double size) {
    return Image(file, Fit::Contain) | Frame{size, size};
}

} // namespace chat
