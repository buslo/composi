#pragma once

#include "model.hpp"

#include "composi/composition/component.hpp"

namespace notes {

/// The notes of one folder.
extern Component<void(Notebook book, Folder folder)> const note_list;

} // namespace notes
