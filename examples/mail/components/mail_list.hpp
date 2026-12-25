#pragma once

#include "model.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace mail {

using namespace composi;
using namespace composi::ui;

/// The messages of the open folder, with the search.
extern Component<void(Mailbox box)> const mail_list;

} // namespace mail
