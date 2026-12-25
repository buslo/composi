#include "components/icon.hpp"

namespace mail {

Chain icon(char const *file,
           double size) {
    return Image(file, Fit::Contain) | Frame{size, size};
}

} // namespace mail
