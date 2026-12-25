#include "model.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace mail {

std::string const kMe = "me@heron.example";

std::vector<Mail> sample_mails() {
    std::vector<Mail> mails{
        {
            .from = "Mira Okafor",
            .to = kMe,
            .subject = "Plan for the garden day",
            .time = "09:42",
            .body = "Good morning!\n\nThe garden day is on Saturday. We start at ten, and we need about three hours. I made a list of the plants and put it in the attachment.\n\nCan you bring the small shovel and two pairs of gloves? Tomas has the rest of the tools.\n\nIf it rains, we move to Sunday.\n\nMira",
            .unread = true,
            .starred = true,
            .attachment = "plants.pdf",
        },
        {
            .from = "Tomas Lind",
            .to = kMe,
            .subject = "The build is green again",
            .time = "09:15",
            .body = "Hello,\n\nThe test failed because two tests used the same file. Each test has its own folder now, and the last fifty runs passed.\n\nPlease look at the change when you have time.\n\nTomas",
            .unread = true,
        },
        {
            .from = "Corner Library",
            .to = kMe,
            .subject = "Your book is ready",
            .time = "08:30",
            .body = "The book that you reserved is at the front desk. We keep it for seven days.\n\nWe are open from 9:00 to 18:00.",
            .unread = true,
        },
        {
            .from = "Yuki Arai",
            .to = kMe,
            .subject = "Photos from the lake 日本語 é",
            .time = "Yesterday",
            .body = "I sorted the photos from the lake. The best one shows the heron at sunrise.\n\nTell me which ones you want in full size.",
            .starred = true,
            .attachment = "lake.zip",
        },
        {
            .from = "Priya Nair",
            .to = kMe,
            .subject = "Notes from the design meeting, with a subject that is too long for one line in the list",
            .time = "Yesterday",
            .body = "Hi,\n\nThese are the decisions from today:\n\n1. The list keeps its width when the window grows.\n2. The reader has a maximum width, because a long line is hard to read.\n3. The search looks at the sender, the subject, and the text.\n\nThe next meeting is on Thursday.\n\nPriya",
        },
        {
            .from = "Night Train Office",
            .to = kMe,
            .subject = "Your seat reservation",
            .time = "Monday",
            .body = "Coach 7, seat 42, next to the window.\n\nThe train leaves at 21:10 from platform 3. Please be there ten minutes before.",
        },
        {
            .from = "Me",
            .to = "Mira Okafor",
            .subject = "Seeds",
            .time = "Sunday",
            .body = "I found the tomato seeds from last year. Do you want them?",
            .folder = Folder::Sent,
        },
        {
            .from = "Me",
            .to = "Priya Nair",
            .subject = "Agenda for Thursday",
            .time = "Sunday",
            .body = "My points for Thursday:\n\n- ",
            .folder = Folder::Drafts,
        },
        {
            .from = "Bike Workshop",
            .to = kMe,
            .subject = "The repair is done",
            .time = "Friday",
            .body = "The new brakes are on your bike. You can collect it tomorrow.",
            .folder = Folder::Archive,
        },
    };
    // Enough old messages for more than one page.
    for (int week = 1; week <= 90; ++week) {
        std::string const number = std::to_string(100 - week);
        mails.push_back({
            .from = week % 3 == 0 ? "Corner Library" : "Garden Letter",
            .to = kMe,
            .subject = "Issue " + number,
            .time = std::to_string(week) + (week == 1 ? " week ago" : " weeks ago"),
            .body = "This is issue " + number + ".\n\nIt has news about plants, books, and the weather of the week.",
        });
    }
    for (std::size_t i = 0; i < mails.size(); ++i) {
        mails[i].id = static_cast<int>(mails.size() - i);
    }
    return mails;
}

} // namespace mail
