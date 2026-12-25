// Draft and DraftField.
#include "fixture.hpp"

#include "composi/ui/widgets.hpp"

#include "composi/query/mutation.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/drain.hpp"
#include "composi/reactive/remember.hpp"
#include "composi/reactive/state.hpp"

#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <utility>

namespace composi::ui {
namespace {

struct Contact {
    std::string name;
    std::string mail;
    int age = 0;
    bool operator==(Contact const &) const = default;
};

Contact const kAda{
    .name = "Ada",
    .mail = "ada@x",
    .age = 30,
};

DraftOptions<Contact> const kRules{.rules = {
                                       {&Contact::name, not_empty("Enter a name")},
                                       {&Contact::mail, not_empty("Enter a mail address")},
                                       {
                                           &Contact::mail,
                                           contains("@", "This is not a mail address"),
                                       },
                                       {[](Contact const &all) {
                                           return all.name == all.mail ? std::string("Both are the same") : "";
                                       }},
                                   }};

struct SaveContact {
    static Contact run(int &,
                       Contact const &next,
                       std::stop_token) {
        return next;
    }
};

} // namespace

TEST(Draft, WritesTheStateOnlyOnASave) {
    State contact{kAda};
    Draft const draft{contact};
    draft.field(&Contact::name) = "Eve";
    EXPECT_TRUE(draft.is_changed());
    EXPECT_TRUE(draft.is_changed(&Contact::name));
    EXPECT_FALSE(draft.is_changed(&Contact::mail));
    EXPECT_EQ((*contact).name, "Ada");
    draft.reset();
    EXPECT_FALSE(draft.is_changed());
    EXPECT_EQ(*draft.field(&Contact::name), "Ada");
    draft.field(&Contact::age) = 31;
    EXPECT_TRUE(draft.save());
    EXPECT_EQ(*contact, (Contact{
                            "Ada",
                            "ada@x",
                            31,
                        }));
    EXPECT_FALSE(draft.is_changed());
}

TEST(Draft, OnSaveGetsOnlyAValidValue) {
    Contact saved;
    Draft const draft{
        kAda,
        {
            .rules = kRules.rules,
            .on_save = [&](Contact const &next) {
                saved = next;
            },
        },
    };
    draft.field(&Contact::mail) = "ada";
    EXPECT_FALSE(draft.is_valid());
    EXPECT_EQ(draft.error(&Contact::mail), ""); // the user is not done
    EXPECT_FALSE(draft.save());
    EXPECT_EQ(saved, Contact{});
    EXPECT_EQ(draft.error(&Contact::mail), "This is not a mail address");
    EXPECT_EQ(draft.error(&Contact::name), "");
    draft.field(&Contact::mail) = "";
    EXPECT_EQ(draft.error(&Contact::mail), "Enter a mail address");
    draft.field(&Contact::mail) = "b@x";
    EXPECT_EQ(draft.error(&Contact::mail), "");

    draft.field(&Contact::name) = "b@x";
    EXPECT_FALSE(draft.save());
    EXPECT_EQ(draft.error(), "Both are the same");
    draft.field(&Contact::name) = "Bo";
    EXPECT_TRUE(draft.save());
    EXPECT_EQ(saved.name, "Bo");
    EXPECT_EQ(draft.error(), "");
    EXPECT_THROW((Draft{kAda, {}}), std::logic_error);
}

TEST(Draft, AnErrorOfTheAppGoesAwayWithTheNextChange) {
    State contact{kAda};
    Draft const draft{contact};
    draft.set_error(&Contact::name, "Taken");
    EXPECT_EQ(draft.error(&Contact::name), "Taken");
    draft.field(&Contact::name) = "Bo";
    EXPECT_EQ(draft.error(&Contact::name), "");
    draft.set_error(&Contact::name, "Taken");
    EXPECT_TRUE(draft.save()); // the app can check it again
    EXPECT_EQ(draft.error(&Contact::name), "");
}

TEST(Draft, FollowsItsState) {
    State contact{kAda};
    UndoHistory const history;
    Draft const draft{
        contact,
        {.on_save = [=](Contact const &next) {
            history.run(
               "Edit",
               {contact},
               [=] {
                   contact = next;
               });
        }},
    };
    draft.field(&Contact::name) = "Bo";
    draft.save();
    drain();
    draft.field(&Contact::age) = 5;
    history.undo();
    drain();
    EXPECT_EQ(*draft.field(&Contact::name), "Ada");
    EXPECT_FALSE(draft.is_changed(&Contact::name));
    EXPECT_EQ(*draft.field(&Contact::age), 5); // the user changed it
    EXPECT_TRUE(draft.is_changed());
}

TEST(Draft, WaitsForOnSave) {
    State contact{kAda};
    DraftDone done;
    Draft const draft{
        contact,
        {.on_save = [&](Contact const &, DraftDone end) {
            done = std::move(end);
        }},
    };
    draft.field(&Contact::name) = "Bo";
    EXPECT_TRUE(draft.save());
    EXPECT_TRUE(draft.is_saving());
    EXPECT_FALSE(draft.save()); // no second request
    draft.reset();
    EXPECT_TRUE(draft.is_changed());
    done(std::make_exception_ptr(std::runtime_error("No connection")));
    EXPECT_FALSE(draft.is_saving());
    EXPECT_EQ(draft.error(), "No connection");
    EXPECT_EQ(*draft.field(&Contact::name), "Bo");
    EXPECT_EQ((*contact).name, "Ada");

    EXPECT_TRUE(draft.save());
    EXPECT_EQ(draft.error(), "");
    draft.field(&Contact::age) = 5; // during the save
    done(nullptr);
    drain();
    EXPECT_EQ((*contact).name, "Bo");
    EXPECT_FALSE(draft.is_changed(&Contact::name));
    EXPECT_TRUE(draft.is_changed(&Contact::age));
    EXPECT_EQ(*draft.field(&Contact::age), 5);

    EXPECT_TRUE(draft.save());
    contact = Contact{
        "From the server",
        "bo@x",
        5,
    }; // for example in an on_success
    done(nullptr);
    drain();
    EXPECT_EQ((*contact).name, "From the server");
    EXPECT_EQ(*draft.field(&Contact::name), "From the server");
    EXPECT_FALSE(draft.is_changed());
}

TEST(Draft, SavesWithAMutation) {
    QueryClient const client;
    bool works = false;
    client.mock<SaveContact>([&](Contact const &next) {
        return works ? next : throw std::runtime_error("No connection");
    });
    State contact{kAda};
    std::optional<Draft<Contact>> draft;
    Fixture f([&] {
        ProvideQueries(client, Component([&] {
                           Mutation<SaveContact> const save;
                           draft.emplace(remember([=] {
                               return Draft{contact, {.on_save = save}};
                           }));
                       }));
    });
    draft->field(&Contact::name) = "Bo";
    EXPECT_TRUE(draft->save());
    EXPECT_TRUE(draft->is_saving());
    f.app.update();
    EXPECT_EQ(draft->error(), "No connection");
    works = true;
    EXPECT_TRUE(draft->save());
    f.app.update();
    EXPECT_FALSE(draft->is_saving());
    EXPECT_FALSE(draft->is_changed());
    EXPECT_EQ((*contact).name, "Bo");
}

TEST(DraftField, ShowsTheErrorAndGetsTheFocus) {
    State contact{kAda};
    std::string error;
    std::string changed;
    DraftFieldStyle const style{[&](DraftFieldStyleConfiguration const &configuration) {
        configuration.input();
        error += configuration.error + "|";
    }};
    Draft const draft{contact, kRules};
    Fixture f([&, draft] {
        changed += *draft.field(&Contact::name) + (draft.is_changed() ? "+" : "-"); // reads before the inputs exist
        Column([=] {
            TextField(draft.field(&Contact::name)) | DraftField{draft, &Contact::name};
            TextField(draft.field(&Contact::mail)) | DraftField{draft, &Contact::mail};
        }) | style;
    });
    NSTextField *name = static_cast<NSTextField *>(f.root().subviews[0]);
    NSTextField *mail = static_cast<NSTextField *>(f.root().subviews[1]);
    [f.window() makeFirstResponder:mail];
    [static_cast<NSTextView *>(f.window().firstResponder) insertText:@""
                                                    replacementRange:NSMakeRange(
                                                                        0,
                                                                        5)];
    f.app.update();
    EXPECT_EQ(*draft.field(&Contact::mail), "");
    EXPECT_TRUE(changed.ends_with("Ada+"));
    error = "";
    [f.window() makeFirstResponder:name]; // the user leaves the field
    f.app.update();
    EXPECT_EQ(error, "Enter a mail address|");
    EXPECT_NE(name.currentEditor, nil);

    EXPECT_FALSE(draft.save());
    f.app.update();
    EXPECT_NE(mail.currentEditor, nil); // the same input, with the focus
    EXPECT_EQ(name.currentEditor, nil);
    draft.reset();
    f.app.update();
    EXPECT_EQ(mail.stringValue.UTF8String, std::string("ada@x"));
    EXPECT_TRUE(changed.ends_with("Ada-"));
}

} // namespace composi::ui
