#pragma once

#include "composi/composition/chain.hpp"

namespace composi::ui {

enum class Icon { Calendar,
                  Check,
                  ChevronLeft,
                  ChevronRight,
                  Clock,
                  Close,
                  Minus,
                  More,
                  Plus,
                  Search };

/// A square icon in the color of the text. A screen reader does not see it, so the control around it needs a label.
Chain icon(Icon icon, double size = 14);

} // namespace composi::ui
