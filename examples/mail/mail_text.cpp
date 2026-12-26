#include "mail_text.hpp"

#include <cstddef>
#include <ios>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace mail {
namespace {

constexpr char const *kVersion = "mails-1";

/// The length comes first, so a text can have each character.
void write(std::ostream &stream,
           std::string const &text) {
    stream << ' ' << text.size() << ' ' << text;
}

std::string read(std::istringstream &stream) {
    std::size_t size = 0;
    stream >> size;
    stream.get(); // the space
    if (!stream || size > stream.view().size()) {
        throw std::runtime_error("The text is not complete");
    }
    std::string text(size, ' ');
    stream.read(text.data(), static_cast<std::streamsize>(size));
    return text;
}

} // namespace

std::string text_of(std::vector<Mail> const &mails) {
    std::ostringstream stream;
    stream << kVersion << ' ' << mails.size();
    for (Mail const &mail : mails) {
        stream << ' ' << mail.id << ' ' << static_cast<int>(mail.folder) << ' ' << mail.unread << ' ' << mail.starred;
        for (std::string const *text : {&mail.from, &mail.to, &mail.subject, &mail.time, &mail.body, &mail.attachment}) {
            write(stream, *text);
        }
    }
    return stream.str();
}

std::vector<Mail> mails_of(std::string const &text) {
    std::istringstream stream(text);
    std::string version;
    std::size_t count = 0;
    stream >> version >> count;
    if (version != kVersion) {
        throw std::runtime_error("The text has another version");
    }
    std::vector<Mail> mails;
    for (std::size_t i = 0; i < count; ++i) {
        Mail mail;
        int folder = 0;
        stream >> mail.id >> folder >> mail.unread >> mail.starred;
        mail.folder = static_cast<Folder>(folder);
        for (std::string *part : {&mail.from, &mail.to, &mail.subject, &mail.time, &mail.body, &mail.attachment}) {
            *part = read(stream);
        }
        mails.push_back(mail);
    }
    if (!stream) {
        throw std::runtime_error("The text is not complete");
    }
    return mails;
}

} // namespace mail
