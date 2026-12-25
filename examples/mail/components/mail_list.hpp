#pragma once

#include "mailbox.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/composition/component.hpp"

namespace mail {

using namespace composi;
using namespace composi::ui;

/// The messages of one folder, with the search.
extern Component<void(Mailbox box, Folder folder)> const mail_list;

} // namespace mail
