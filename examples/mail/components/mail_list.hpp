#pragma once

#include "model.hpp"

#include "compose/ui/widgets.hpp"

#include "compose/composition/component.hpp"

namespace mail {

using namespace compose;
using namespace compose::ui;

/// The messages of the open folder, with the search.
extern Component<void(Mailbox box)> const mail_list;

} // namespace mail
