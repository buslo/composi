#pragma once

#include "model.hpp"

#include "composi/composition/component.hpp"

namespace notes {

/// One note. Each change goes into the notebook at once.
extern Component<void(Notebook book, int id)> const note_editor;

} // namespace notes
