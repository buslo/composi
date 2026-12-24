// A chat window with servers, channels, messages, and members. Run it with `pnpm example:chat`.
// It has no server, so nobody answers.
#include "assets.hpp"

#include "compose/appkit/run.hpp"
#include "compose/appkit/widgets.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/remember.hpp"
#include "compose/reactive/state.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace compose;
using namespace compose::appkit;

namespace {

// ---- Colors ----

constexpr Color rgb(unsigned hex, double alpha = 1) {
    return {((hex >> 16) & 255) / 255.0, ((hex >> 8) & 255) / 255.0, (hex & 255) / 255.0, alpha};
}

// These colors are the same in each theme.
constexpr Color kWhite = rgb(0xffffff);
constexpr Color kAccent = rgb(0x5865f2);
constexpr Color kRed = rgb(0xf23f42);
constexpr Color kGreen = rgb(0x23a55a);
constexpr Color kYellow = rgb(0xf0b232);
constexpr Color kOffline = rgb(0x949ba4);

// The defaults are the dark theme.
namespace styles::foreground {
ColorKey const primary{rgb(0xdbdee1)};
ColorKey const strong{kWhite};
ColorKey const muted{rgb(0x949ba4)};
} // namespace styles::foreground

namespace styles::background {
ColorKey const rail{rgb(0x1e1f22)};
PaintKey const sidebar{Material{.kind = MaterialKind::Sidebar, .appearance = Appearance::Dark}};
ColorKey const panel{rgb(0x232428)};
ColorKey const chat{rgb(0x313338)};
PaintKey const bar{Material{.kind = MaterialKind::Header, .blend = Blend::WithinWindow, .appearance = Appearance::Dark}}; // the messages scroll behind it
ColorKey const field{rgb(0x383a40)};
ColorKey const chip{rgb(0x2b2d31)};
ColorKey const selected{rgb(0x7f8590, 0.35)};
ColorKey const hovered{rgb(0x7f8590, 0.18)};
ColorKey const line{rgb(0x3f4147)};
} // namespace styles::background

namespace foreground = styles::foreground;
namespace background = styles::background;

Theme const kDark{};
Theme const kLight{
    {foreground::primary, rgb(0x313338)},
    {foreground::strong, rgb(0x060607)},
    {foreground::muted, rgb(0x5c5e66)},
    {background::rail, rgb(0xe3e5e8)},
    {background::sidebar, Material{.kind = MaterialKind::Sidebar, .appearance = Appearance::Light}},
    {background::panel, rgb(0xebedef)},
    {background::chat, kWhite},
    {background::bar, Material{.kind = MaterialKind::Header, .blend = Blend::WithinWindow, .appearance = Appearance::Light}},
    {background::field, rgb(0xebedef)},
    {background::chip, rgb(0xf2f3f5)},
    {background::line, rgb(0xd4d7dc)},
};

// ---- Model ----

struct Person {
    std::string name;
    std::string initials;
    Color color;
    Color status;
    std::string activity;
};

struct Reaction {
    std::string emoji;
    int count = 0;
    bool mine = false;
    bool operator==(Reaction const &) const = default;
};

struct Message {
    int id = 0;
    std::size_t author = 0;
    std::string time;
    std::string text;
    std::vector<Reaction> reactions = {};
    std::string image = {};
    bool operator==(Message const &) const = default; // State compares its values
};

struct Channel {
    std::string name;
    std::string topic;
    State<std::vector<Message>> messages;
    State<int> unread;
    State<std::string> draft; // each channel keeps the text that the user did not send yet

    void add(std::size_t author, std::string text) {
        std::vector<Message> all = messages.peek();
        all.push_back({.id = static_cast<int>(all.size()), .author = author, .time = "Today at 11:02", .text = std::move(text)});
        messages = std::move(all);
    }

    /// Adds or removes the reaction of the user.
    void react(int id, std::string const &emoji) {
        std::vector<Message> all = messages.peek();
        std::vector<Reaction> &reactions = all[static_cast<std::size_t>(id)].reactions;
        auto const found = std::ranges::find(reactions, emoji, &Reaction::emoji);
        if (found != reactions.end()) {
            toggle(id, static_cast<std::size_t>(found - reactions.begin()));
            return;
        }
        reactions.push_back({emoji, 1, true});
        messages = std::move(all);
    }

    void toggle(int id, std::size_t reaction) {
        std::vector<Message> all = messages.peek();
        Reaction &changed = all[static_cast<std::size_t>(id)].reactions[reaction];
        changed.mine = !changed.mine;
        changed.count += changed.mine ? 1 : -1;
        messages = std::move(all);
    }
};

using ChannelPtr = std::shared_ptr<Channel>;

ChannelPtr make_channel(std::string name, std::string topic, int unread = 0, std::vector<Message> messages = {}) {
    for (std::size_t i = 0; i < messages.size(); ++i) {
        messages[i].id = static_cast<int>(i);
    }
    return std::make_shared<Channel>(std::move(name), std::move(topic), State<std::vector<Message>>{std::move(messages)}, State<int>{unread}, State<std::string>{""});
}

struct Section {
    std::string name;
    std::vector<ChannelPtr> channels;
};

struct Server {
    std::string name;
    std::string initials;
    Color color;
    std::vector<Section> sections;
    State<ChannelPtr> open; // the channel that the user sees
};

using ServerPtr = std::shared_ptr<Server>;

ServerPtr make_server(std::string name, std::string initials, Color color, std::vector<Section> sections) {
    ChannelPtr const first = sections[0].channels[0];
    return std::make_shared<Server>(std::move(name), std::move(initials), color, std::move(sections), State<ChannelPtr>{first});
}

std::vector<Person> const people{
    {"You", "ME", kAccent, kGreen, "Online"},
    {"Ada", "AD", rgb(0xeb459e), kGreen, "Reads a very long paper about the layout of flexible boxes"},
    {"Linus", "LI", rgb(0xe67e22), kYellow, "Away"},
    {"Grace", "GR", rgb(0x1abc9c), kGreen, "Finds a bug"},
    {"Dennis", "DE", rgb(0x3498db), kRed, "Do not disturb"},
    {"Barbara", "BA", rgb(0x9b59b6), kOffline, ""},
    {"Ken", "KE", rgb(0x95a5a6), kOffline, ""},
};

std::vector<ServerPtr> make_servers() {
    return {
        make_server("compose-cpp", "C++", kAccent, {
                                                       {"TEXT CHANNELS", {
                                                                             make_channel("general", "Talk about anything. The topic is long, so the header must cut it and keep its buttons on the right.", 0, {
                                                                                                                                                                                                                    {.author = 1, .time = "Today at 10:12", .text = "Good morning! The layout package has rows, columns, and boxes now."},
                                                                                                                                                                                                                    {.author = 1, .time = "Today at 10:12", .text = "A second message from the same person has no picture and no name."},
                                                                                                                                                                                                                    {.author = 2, .time = "Today at 10:20", .text = "Does a long message wrap correctly next to a picture? This one has enough words for more than one line, even in a wide window, and it changes its height when you change the width of the window or hide the list of members.", .reactions = {{"👍", 3, true}, {"🎉", 12}, {"👀", 1}}},
                                                                                                                                                                                                                    {.author = 3, .time = "Today at 10:31", .text = "An image, cut to a shape:", .reactions = {{"🌅", 4}}, .image = assets::sunset},
                                                                                                                                                                                                                    {.author = 4, .time = "Today at 10:45", .text = "Line one\nLine two\nLine three 日本語 العربية é"},
                                                                                                                                                                                                                    {.author = 0, .time = "Today at 11:01", .text = "Write a message and press Enter, or press +10,000 to add many."},
                                                                                                                                                                                                                }),
                                                                             make_channel("layout", "Offers and sizes", 3, {{.author = 3, .time = "Yesterday at 17:40", .text = "The parent offers, and the child picks."}}),
                                                                             make_channel("a-channel-with-a-name-that-is-too-long", "", 120),
                                                                         }},
                                                       {"VOICE CHANNELS", {make_channel("standup", "Every day at 10:00")}},
                                                   }),
        make_server("Terminal fans", "TF", kGreen, {{"TEXT CHANNELS", {make_channel("vt100", "80 x 24", 7, {{.author = 6, .time = "1978", .text = "It has a real bell."}})}}}),
        make_server("Photos", "📷", rgb(0xe67e22), {{"TEXT CHANNELS", {make_channel("sunsets", "Only sunsets", 0, {{.author = 1, .time = "Today at 06:10", .text = "", .image = assets::sunset}})}}}),
    };
}

std::vector<std::string> const kSamples{
    "Looks good to me.",
    "This message is long enough for a second line when the window is narrow or when the list of members is open.",
    "🚀",
};

// ---- Small parts ----

constexpr Frame kLeft{.width = kInfinity, .align = {Align::Start, Align::Center}};

Component const avatar([](std::size_t person, double size, ColorStyle around) {
    Person const &who = people[person];
    Text(who.initials)
       | Font{.size = size * 0.36, .weight = Weight::Semibold}
       | Foreground{kWhite}
       | Frame{size, size}
       | Background{[=] {
             Fill(Circle{}, who.color);
         }}
       | Overlay{{Align::End, Align::End}, [=] {
                     Fill(Circle{}, who.status, Border{around, 2})
                        | Frame{12, 12};
                 }};
});

/// An icon from Lucide. It has the color of the text.
Chain icon(char const *file, double size) { return Image(file, Fit::Contain) | Frame{size, size}; }

Component const badge([](int count) {
    Text(count > 99 ? "99+" : std::to_string(count))
       | Font{.size = 11, .weight = Weight::Bold}
       | Foreground{kWhite}
       | Padding{6, 1}
       | Background{[] {
             Fill(Capsule{}, kRed);
         }};
});

// ---- Servers ----

Component const server_button([](ServerPtr server, State<ServerPtr> open) {
    State hovered{false};
    bool const selected = *open == server;
    bool const active = selected || *hovered;
    int unread = 0;
    for (Section const &section : server->sections) {
        for (ChannelPtr const &channel : section.channels) {
            unread += *channel->unread;
        }
    }

    Text(server->initials)
       | Font{.size = 15, .weight = Weight::Semibold}
       | Foreground{active ? ColorStyle(kWhite) : foreground::strong}
       | Frame{48, 48}
       | Background{[=] {
             Fill(active ? Shape{RoundedRectangle{15}} : Shape{Circle{}}, active ? PaintStyle(server->color) : background::chat);
         }}
       | OnClick{[=] {
             open = server;
         }}
       | Hovered{hovered}
       | Overlay{{Align::End, Align::End}, [=] {
                     if (unread > 0) {
                         badge(unread);
                     }
                 }}
       | Padding{12, 0} | Overlay{{Align::Start, Align::Center}, [=] {
                                      if (active || unread > 0) {
                                          Fill(RoundedRectangle{2}, foreground::strong)
                                             | Frame{4, selected ? 36.0 : *hovered ? 20.0
                                                                                   : 8.0};
                                      }
                                  }};
});

Component const server_rail([](std::vector<ServerPtr> servers, State<ServerPtr> open) {
    Column({.spacing = 8}, [=] {
        WindowDragBox({.window_buttons = Alignment{Align::Center, Align::Center}})
           | Frame{72, 48};
        for (ServerPtr const &server : servers) {
            Keyed(server->name, server_button, server, open);
        }
        Fill(Rectangle{}, background::line)
           | Frame{32, 2};
        Spacer();
    }) | Background{background::rail};
});

// ---- Channels ----

Component const channel_row([](ChannelPtr channel, State<ChannelPtr> open) {
    State hovered{false};
    bool const selected = *open == channel;
    int const unread = *channel->unread;

    Row({.spacing = 6}, [=] {
        icon(assets::icons::hash, 16)
           | Foreground{foreground::muted};
        Text(channel->name)
           | Font{.weight = unread > 0 ? Weight::Semibold : Weight::Medium}
           | Foreground{selected || unread > 0 ? foreground::strong : foreground::muted}
           | MaxLines{1};
        Spacer();
        if (unread > 0) {
            badge(unread);
        }
    }) | Padding{8, 6}
       | Background{[=] {
             if (selected || *hovered) {
                 Fill(RoundedRectangle{4}, selected ? background::selected : background::hovered);
             }
         }}
       | OnClick{[=] {
             channel->unread = 0;
             open = channel;
         }}
       | Hovered{hovered};
});

Component const section_list([](Section section, State<ChannelPtr> open) {
    State folded{false};

    Column({.spacing = 2}, [=] {
        Row({.spacing = 4}, [=] {
            icon(*folded ? assets::icons::chevron_right : assets::icons::chevron_down, 12);
            Text(section.name)
               | Font{.size = 11, .weight = Weight::Semibold};
        }) | Foreground{foreground::muted}
           | kLeft | Padding{4, 4} | OnClick{[=] {
                 folded = !*folded;
             }};
        for (ChannelPtr const &channel : section.channels) {
            // A folded section still shows the open channel and the unread ones.
            if (!*folded || *open == channel || *channel->unread > 0) {
                Keyed(channel->name, channel_row, channel, open);
            }
        }
    });
});

Component const user_panel([] {
    State muted{false};

    Row({.spacing = 8}, [=] {
        avatar(0, 32, background::panel);
        Column({.align = Align::Start}, [] {
            Text(people[0].name)
               | Font{.weight = Weight::Semibold};
            Text(people[0].activity)
               | Font{.size = 11}
               | Foreground{foreground::muted};
        });
        Spacer();
        icon(*muted ? assets::icons::mic_off : assets::icons::mic, 18)
           | Foreground{*muted ? ColorStyle(kRed) : foreground::muted}
           | Frame{28, 28}
           | Background{[=] {
                 if (*muted) {
                     Fill(RoundedRectangle{4}, rgb(0xf23f42, 0.25));
                 }
             }}
           | OnClick{[=] {
                 muted = !*muted;
             }}
           | Accessibility{.role = Role::Toggle, .label = "Mute", .selected = *muted};
    }) | Padding{8}
       | Background{background::panel};
});

Component const sidebar([](ServerPtr server) {
    Column([=] {
        WindowDragBox({.window_buttons = std::nullopt}, [=] {
            Text(server->name)
               | Font{.size = 15, .weight = Weight::Bold}
               | MaxLines{1}
               | Foreground{foreground::strong}
               | kLeft
               | Padding{16, 0};
        }) | Frame{.height = 48};
        Fill(Rectangle{}, background::rail)
           | Frame{.height = 1};
        Scroll([=] {
            Column({.spacing = 12}, [=] {
                for (Section const &section : server->sections) {
                    Keyed(section.name, section_list, section, server->open);
                }
            }) | Padding{8, 12};
        });
        user_panel();
    }) | Frame{.width = 232}
       | Background{background::sidebar};
});

// ---- Messages ----

Component const reaction_button([](ChannelPtr channel, int message, std::size_t index, Reaction reaction) {
    Row({.spacing = 5}, [=] {
        Text(reaction.emoji);
        Text(std::to_string(reaction.count))
           | Font{.size = 12, .weight = Weight::Semibold}
           | Foreground{reaction.mine ? foreground::strong : foreground::muted};
    }) | Padding{8, 3}
       | Background{[=] {
             Fill(RoundedRectangle{8}, reaction.mine ? PaintStyle(rgb(0x5865f2, 0.3)) : background::chip, Border{reaction.mine ? ColorStyle(kAccent) : background::chip});
         }}
       | OnClick{[=] {
             channel->toggle(message, index);
         }};
});

Component const quick_reaction([](ChannelPtr channel, int message, std::string emoji) {
    State hovered{false};

    Text(emoji)
       | Padding{6, 3}
       | Background{[=] {
             if (*hovered) {
                 Fill(RoundedRectangle{6}, background::selected);
             }
         }}
       | OnClick{[=] {
             channel->react(message, emoji);
         }}
       | Hovered{hovered};
});

/// `first` is true if the message before it is from another person.
Component const message_row([](ChannelPtr channel, Message message, bool first) {
    State hovered{false};

    Row({.spacing = 14, .align = Align::Start}, [=] {
        if (first) {
            avatar(message.author, 40, background::chat);
        } else {
            Spacer()
               | Frame{40, 1};
        }
        Column({.spacing = 4, .align = Align::Start}, [=] {
            if (first) {
                Row({.spacing = 8, .align = Align::End}, [=] {
                    Text(people[message.author].name)
                       | Font{.size = 14, .weight = Weight::Semibold}
                       | Foreground{people[message.author].color};
                    Text(message.time)
                       | Font{.size = 11}
                       | Foreground{foreground::muted};
                });
            }
            if (!message.text.empty()) {
                Text(message.text)
                   | Font{.size = 14};
            }
            if (!message.image.empty()) {
                Image(message.image, Fit::Cover)
                   | Frame{320, 180}
                   | Clip{RoundedRectangle{8}};
            }
            if (!message.reactions.empty()) {
                Row({.spacing = 4}, [=] {
                    for (std::size_t i = 0; i < message.reactions.size(); ++i) {
                        Keyed(i, reaction_button, channel, message.id, i, message.reactions[i]);
                    }
                });
            }
        });
    }) | kLeft
       | Padding{16, 2} | Background{[=] {
             if (*hovered) {
                 Fill(Rectangle{}, background::hovered);
             }
         }}
       | Overlay{{Align::End, Align::Start}, [=] {
                     if (*hovered) {
                         Row([=] {
                             for (std::string const emoji : {"👍", "🎉", "👀"}) {
                                 Keyed(emoji, quick_reaction, channel, message.id, emoji);
                             }
                         })
                            | Background{[] {
                                  Fill(RoundedRectangle{6}, background::chip, Border{background::line});
                              }}
                            | Padding{0, 0, 16, 0};
                     }
                 }}
       | Hovered{hovered} | Padding{0, first ? 10.0 : 0.0, 0, 0};
});

Component const composer([](ChannelPtr channel, State<bool> focused) {
    auto const send = [=] {
        std::string const text = *channel->draft;
        if (!text.empty()) {
            channel->add(0, text);
            channel->draft = "";
        }
    };

    Row({.spacing = 12}, [=] {
        icon(assets::icons::smile, 20)
           | Foreground{foreground::muted}
           | OnClick{[=] {
                 channel->draft = *channel->draft + "🙂";
                 focused = true;
             }}
           | Accessibility{.label = "Add a smile"};
        TextEditor(channel->draft, {.placeholder = "Message #" + channel->name, .on_submit = send, .max_lines = 8})
           | Font{.size = 14}
           | Focused{focused};
        Text("Send")
           | Font{.weight = Weight::Semibold}
           | Foreground{(*channel->draft).empty() ? foreground::muted : ColorStyle(kWhite)}
           | Padding{14, 6}
           | Background{[=] {
                 Fill(Capsule{}, (*channel->draft).empty() ? background::selected : PaintStyle(kAccent));
             }}
           | OnClick{send};
    }) | Padding{12, 10}
       | Background{[] {
             Fill(RoundedRectangle{8}, background::field);
         }}
       | Padding{16, 0, 16, 20} | Background{background::bar};
});

Component const chat_header([](ChannelPtr channel, State<bool> members, State<bool> light) {
    Column([=] {
        WindowDragBox({.window_buttons = std::nullopt}, [=] {
            Row({.spacing = 10}, [=] {
                Text("# " + channel->name)
                   | Font{.size = 15, .weight = Weight::Bold}
                   | MaxLines{1}
                   | Foreground{foreground::strong};
                Fill(Rectangle{}, background::line)
                   | Frame{1, 24};
                Text(channel->topic)
                   | Font{.size = 12}
                   | MaxLines{1}
                   | Foreground{foreground::muted}
                   | kLeft;
                Button("+10,000", [=] {
                    std::vector<Message> all = channel->messages.peek();
                    for (int i = 0; i < 10'000; ++i) {
                        int const id = static_cast<int>(all.size());
                        all.push_back({.id = id, .author = static_cast<std::size_t>(id / 3) % people.size(), .time = "Today at 11:03", .text = "Message " + std::to_string(id) + ". " + kSamples[static_cast<std::size_t>(id) % kSamples.size()]});
                    }
                    channel->messages = std::move(all);
                });
                Button(*light ? "Dark" : "Light", [=] {
                    light = !*light;
                });
                Button(*members ? "Hide members" : "Members", [=] {
                    members = !*members;
                });
            }) | Padding{16, 0};
        }) | Frame{.height = 48};
        Fill(Rectangle{}, background::rail)
           | Frame{.height = 1};
    }) | Background{background::bar};
});

Component const message_list([](ChannelPtr channel, State<bool> members, State<bool> light, State<bool> writing) {
    auto const messages = std::make_shared<std::vector<Message> const>(*channel->messages); // the rows share one copy

    Scroll({.start = Align::End}, [=] {
        Column({.spacing = 6, .align = Align::Start}, [=] {
            Text("#")
               | Font{.size = 32, .weight = Weight::Bold}
               | Foreground{foreground::strong}
               | Frame{60, 60}
               | Background{[] {
                     Fill(Circle{}, background::selected);
                 }};
            Text("Welcome to #" + channel->name)
               | Font{.size = 24, .weight = Weight::Bold}
               | Foreground{foreground::strong};
            Text("This is the start of the channel.")
               | Foreground{foreground::muted};
        }) | kLeft
           | Padding{16};
        LazyColumn(
            messages->size(),
            [=](std::size_t i) { return static_cast<std::size_t>((*messages)[i].id); },
            [=](std::size_t i) {
                bool const first = i == 0 || (*messages)[i - 1].author != (*messages)[i].author;
                message_row(channel, (*messages)[i], first);
            });
        Spacer()
           | Frame{.height = 16};
    }) | SafeAreaInset{Edge::Top, [=] {
                           chat_header(channel, members, light);
                       }}
       | SafeAreaInset{Edge::Bottom, [=] {
                           composer(channel, writing);
                       }}
       | Background{background::chat};
});

// ---- Members ----

Component const member_row([](std::size_t person) {
    Person const &who = people[person];
    State hovered{false};
    bool const online = who.status != kOffline;

    Row({.spacing = 10}, [=] {
        avatar(person, 32, background::panel);
        Column({.align = Align::Start}, [=] {
            Text(who.name)
               | Font{.size = 14, .weight = Weight::Medium}
               | Foreground{online ? ColorStyle(who.color) : foreground::muted};
            if (!who.activity.empty()) {
                Text(who.activity)
                   | Font{.size = 11}
                   | MaxLines{1}
                   | Foreground{foreground::muted};
            }
        });
    }) | kLeft
       | Padding{8, 4} | Background{[=] {
             if (*hovered) {
                 Fill(RoundedRectangle{4}, background::hovered);
             }
         }}
       | Hovered{hovered};
});

Component const member_list([] {
    State search{""};
    std::string const wanted = *search;

    auto const group = [=](std::string const &name, bool online) {
        std::vector<std::size_t> found;
        for (std::size_t i = 0; i < people.size(); ++i) {
            if ((people[i].status != kOffline) == online && people[i].name.contains(wanted)) {
                found.push_back(i);
            }
        }
        Text(name + " — " + std::to_string(found.size()))
           | Font{.size = 11, .weight = Weight::Semibold}
           | Foreground{foreground::muted}
           | kLeft
           | Padding{8, 12, 8, 4};
        for (std::size_t const person : found) {
            Keyed(person, member_row, person);
        }
    };

    Column([=] {
        Row({.spacing = 6}, [=] {
            icon(assets::icons::search, 14)
               | Foreground{foreground::muted};
            TextField(search, {.placeholder = "Find a member"});
        }) | Padding{8, 5}
           | Background{[] {
                 Fill(RoundedRectangle{4}, background::rail);
             }}
           | Padding{12, 12, 12, 0};
        Scroll([=] {
            Column([=] {
                group("ONLINE", true);
                group("OFFLINE", false);
            }) | Padding{8};
        });
    })
       | Frame{.width = 220}
       | Background{background::sidebar};
});

// ---- Window ----

Component const chat([] {
    std::vector<ServerPtr> const &servers = remember(make_servers);
    State server{servers[0]};
    State members{true};
    State light{false};
    State writing{true}; // the message input has the focus, also after a change of the channel
    ChannelPtr const channel = *(*server)->open;

    ProvideTheme(*light ? kLight : kDark, [=] {
        Row([=] {
            server_rail(servers, server);
            sidebar(*server);
            Keyed(channel->name, message_list, channel, members, light, writing); // each channel starts at its end
            if (*members) {
                member_list();
            }
        }) | Foreground{foreground::primary};
    });
});

} // namespace

int main() {
    return run([] {
        Window({
                   .title = "Chat",
                   .width = 1100,
                   .height = 720,
                   .min_width = 1000,
                   .min_height = 500,
                   .title_bar = false,
               },
               [] {
                   chat();
               });
    });
}
