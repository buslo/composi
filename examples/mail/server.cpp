#include "server.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

namespace mail {

namespace {

bool contains(std::string const &text, std::string const &wanted) {
    auto const lower = [](char c) { return std::tolower(static_cast<unsigned char>(c)); };
    return !std::ranges::search(text, wanted, {}, lower, lower).empty() || wanted.empty();
}

Mail &find(std::vector<Mail> &mails, int id) {
    auto const found = std::ranges::find(mails, id, &Mail::id);
    if (found == mails.end()) {
        throw std::runtime_error("This message does not exist any more");
    }
    return *found;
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

std::vector<Mail> ListMails::run(Server &server, Input const &input, std::stop_token stop) {
    return server.request(stop, [&](std::vector<Mail> const &mails) {
        std::vector<Mail> page;
        for (Mail const &mail : mails) {
            bool const here = input.folder == Folder::Starred ? mail.starred && mail.folder != Folder::Trash : mail.folder == input.folder;
            bool const found = contains(mail.from == "Me" ? mail.to : mail.from, input.search) || contains(mail.subject, input.search) || contains(mail.body, input.search);
            if (here && found && (!input.after || mail.id < *input.after) && page.size() < page_size) {
                page.push_back(mail);
            }
        }
        return page;
    });
}

std::optional<ListMails::Input> ListMails::next(Input const &input, std::vector<Mail> const &page) {
    if (page.size() < page_size) {
        return std::nullopt;
    }
    return Input{input.folder, input.search, page.back().id};
}

Mail GetMail::run(Server &server, int const &id, std::stop_token stop) {
    return server.request(stop, [&](std::vector<Mail> &mails) { return find(mails, id); });
}

std::array<int, kFolders.size()> CountMails::run(Server &server, std::stop_token stop) {
    return server.request(stop, [](std::vector<Mail> const &mails) {
        std::array<int, kFolders.size()> counts{};
        for (std::size_t i = 0; i < kFolders.size(); ++i) {
            Folder const folder = kFolders[i].folder;
            counts[i] = static_cast<int>(std::ranges::count_if(mails, [=](Mail const &mail) { return mail.folder == folder && (mail.unread || folder == Folder::Drafts); }));
        }
        return counts;
    });
}

void ChangeMail::run(Server &server, Input const &input, std::stop_token stop) {
    server.request(stop, [&](std::vector<Mail> &mails) {
        Mail &mail = find(mails, input.id);
        mail.folder = input.folder.value_or(mail.folder);
        mail.unread = input.unread.value_or(mail.unread);
        mail.starred = input.starred.value_or(mail.starred);
    });
}

void SaveMail::run(Server &server, Input const &input, std::stop_token stop) {
    server.request(stop, [&](std::vector<Mail> &mails) {
        Mail mail = input.mail;
        mail.id = mails.empty() ? 1 : mails.front().id + 1; // a newer message has a higher number
        mails.insert(mails.begin(), mail);
        std::erase_if(mails, [&](Mail const &one) { return input.replaces == one.id; });
    });
}

void DeleteMail::run(Server &server, int const &id, std::stop_token stop) {
    server.request(stop, [&](std::vector<Mail> &mails) { std::erase_if(mails, [&](Mail const &one) { return one.id == id; }); });
}

} // namespace mail
