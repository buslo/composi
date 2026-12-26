#include "server.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

namespace mail {

namespace {

bool contains(std::string const &text,
              std::string const &wanted) {
    auto const lower = [](char c) {
        return std::tolower(static_cast<unsigned char>(c));
    };
    return !std::ranges::search(text, wanted, {}, lower, lower).empty() || wanted.empty();
}

Mail &find(std::vector<Mail> &mails,
           int id) {
    auto const found = std::ranges::find(
       mails,
       id,
       &Mail::id);
    if (found == mails.end()) {
        throw std::runtime_error("This message does not exist any more");
    }
    return *found;
}

/// Starred shows the messages with a star from all folders.
bool belongs_to(Mail const &mail,
                Folder folder) {
    return folder == Folder::Starred ? mail.starred && mail.folder != Folder::Trash : mail.folder == folder;
}

void apply(Mail &mail,
           ChangeMail::Input const &change) {
    mail.folder = change.folder.value_or(mail.folder);
    mail.unread = change.unread.value_or(mail.unread);
    mail.starred = change.starred.value_or(mail.starred);
}

} // namespace

void Server::wait(std::stop_token const &stop) const {
    using namespace std::chrono_literals;
    for (int i = 0; i < 25 && !stop.stop_requested(); ++i) {
        std::this_thread::sleep_for(10ms);
    }
    if (offline) {
        throw std::runtime_error("The server does not answer");
    }
}

std::vector<Mail> ListMails::run(Server &server,
                                 Input const &input,
                                 std::stop_token stop) {
    return server.request(stop, [&](std::vector<Mail> const &mails) {
        std::vector<Mail> page;
        for (Mail const &mail : mails) {
            bool const found = contains(mail.from == "Me" ? mail.to : mail.from, input.search) || contains(mail.subject, input.search) || contains(mail.body, input.search);
            if (belongs_to(mail, input.folder) && found && (!input.after || mail.id < *input.after) && page.size() < page_size) {
                page.push_back(mail);
            }
        }
        return page;
    });
}

std::optional<ListMails::Input> ListMails::next(Input const &input,
                                                std::vector<Mail> const &page) {
    if (page.size() < page_size) {
        return std::nullopt;
    }
    return Input{
        input.folder,
        input.search,
        page.back().id,
    };
}

Mail GetMail::run(Server &server,
                  int const &id,
                  std::stop_token stop) {
    return server.request(stop, [&](std::vector<Mail> &mails) {
        return find(mails, id);
    });
}

std::array<int, kFolders.size()> CountMails::run(Server &server,
                                                 std::stop_token stop) {
    return server.request(stop, [](std::vector<Mail> const &mails) {
        std::array<int, kFolders.size()> counts{};
        for (std::size_t i = 0; i < kFolders.size(); ++i) {
            Folder const folder = kFolders[i].folder;
            counts[i] = static_cast<int>(std::ranges::count_if(mails, [=](Mail const &mail) {
                return mail.folder == folder && (mail.unread || folder == Folder::Drafts);
            }));
        }
        return counts;
    });
}

std::string CountMails::save(std::array<int, kFolders.size()> const &counts) {
    std::string text;
    for (int const count : counts) {
        text += std::to_string(count) + " ";
    }
    return text;
}

std::array<int, kFolders.size()> CountMails::restore(std::string const &text) {
    std::istringstream stream(text);
    std::array<int, kFolders.size()> counts{};
    for (int &count : counts) {
        stream >> count;
    }
    if (!stream) {
        throw std::runtime_error("The text is not complete");
    }
    return counts;
}

void ChangeMail::run(Server &server,
                     Input const &input,
                     std::stop_token stop) {
    server.request(stop, [&](std::vector<Mail> &mails) {
        apply(find(mails, input.id), input);
    });
}

void ChangeMail::optimistic(QueryPatch &patch,
                            Input const &input) {
    patch.update<GetMail>(input.id, [=](Mail &mail) {
        apply(mail, input);
    });
    patch.update<ListMails>([=](ListMails::Input const &list, std::vector<Mail> &mails) {
        auto const mail = std::ranges::find(
           mails,
           input.id,
           &Mail::id);
        if (mail != mails.end()) {
            apply(*mail, input);
            if (!belongs_to(*mail, list.folder)) {
                mails.erase(mail);
            }
        }
    });
}

void SaveMail::run(Server &server,
                   Input const &input,
                   std::stop_token stop) {
    server.request(stop, [&](std::vector<Mail> &mails) {
        Mail mail = input.mail;
        mail.id = mails.empty() ? 1 : mails.front().id + 1; // a newer message has a higher number
        mails.insert(mails.begin(), mail);
        std::erase_if(mails, [&](Mail const &one) {
            return input.replaces == one.id;
        });
    });
}

Mail ReceiveMail::run(Server &server,
                      std::stop_token stop) {
    return server.request(stop, [](std::vector<Mail> &mails) {
        Mail const mail{
            .id = mails.empty() ? 1 : mails.front().id + 1,
            .from = "Ana Reyes",
            .to = "Me",
            .subject = "Lunch on Friday?",
            .time = "Now",
            .body = "Hi,\n\nthe new place at the corner opens on Friday. Do you have time at noon?\n\nAna",
            .unread = true,
        };
        mails.insert(mails.begin(), mail);
        return mail;
    });
}

void DeleteMail::run(Server &server,
                     int const &id,
                     std::stop_token stop) {
    server.request(stop, [&](std::vector<Mail> &mails) {
        std::erase_if(mails, [&](Mail const &one) {
            return one.id == id;
        });
    });
}

void DeleteMail::optimistic(QueryPatch &patch,
                            int const &id) {
    patch.update<ListMails>([=](std::vector<Mail> &mails) {
        std::erase_if(mails, [=](Mail const &one) {
            return one.id == id;
        });
    });
}

} // namespace mail
