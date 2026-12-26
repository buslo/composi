#pragma once

#include "model.hpp"

#include <string>
#include <vector>

/// Messages as a text, for the files of the QueryClient. A real app can use its JSON library here.
namespace mail {

std::string text_of(std::vector<Mail> const &mails);

/// Throws if the text is not from text_of(), for example because an older version of the app wrote it.
std::vector<Mail> mails_of(std::string const &text);

} // namespace mail
