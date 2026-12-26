# The query package

This document gives the reasons behind the code in `packages/query`. The headers say what each function does.

The package loads data for a component. It knows nothing about HTTP and nothing about windows, so the app selects its own library, and a terminal app can use it too.

## The parts

| Part | Content |
| --- | --- |
| A method | A type of the app with a static function `run`. It describes one request |
| `Query` | The use of a method that reads data, in a component |
| `PagedQuery` | The same for a list that comes one page at a time |
| `Mutation` | The use of a method that changes data, in a component |
| `Preload` | Loads the data of a `Query` before the user needs it |
| `QueryClient` | The session, the cache, and the threads |

```cpp
struct GetProfile {
    static Profile run(Api &api, int const &id, std::stop_token stop);
};

QueryClient const client{std::make_shared<Api>(token)};
ProvideQueries(client, [=] { ... });

Query<GetProfile> const profile{user_id};
profile.match({
    {when::loading, [] { Spinner(); }},
    {when::value, [](Profile const &value) { Text(value.name); }},
    {when::failure, [=](Failure const &failure) { Button("Try again", profile.reload); }},
});
```

The method is a type and not a value. It is thus the name of the data for the cache, for a key, and for a mock.

## `run` blocks

`run` is a normal function on another thread. Each HTTP library can work this way, and an error is an exception.
The client has up to 8 threads, and starts them when there is work. More requests wait.

The end of the client waits for the requests that still run, because a thread must not use the session after `main` returns. It asks them to stop with the `std::stop_token`.
A `run` that does not look at the token thus needs a time limit, or the app stays alive until the request ends.

Only the UI thread uses the cache. A thread gives its result to `post()`, and it holds no `State`, because a `State` must not die on another thread.

## One entry for each input

The cache has one entry for each method and input. All components with the same ones share the value, the error, and the request.

| Event | Result |
| --- | --- |
| A component appears, and the value is fresh | The value shows, and there is no request |
| It appears, and the value is stale | The old value shows, and a request runs |
| The input changes | The same for the entry of the new input |
| `client.invalidate()` with the key | An entry that a component shows loads again. Another one is stale |
| The same during a request | One more request runs after it, because the first one can have the old data |
| The last component goes away | The request stops. Another component can take over in the same drain |

A value does not load again only because it becomes stale while a component shows it.

A new input shows no value of the old one, because the profile of the wrong user is worse than a `Spinner`. `.keep_previous` changes that, for example for a search.

The cache keeps 200 entries. After that, it removes the oldest one that no component shows.
An app that changes the user makes a new client. The new one has an empty cache, and each `Query` starts again.

## Lists with pages

```cpp
struct ListMails {
    struct Input { Folder folder; std::optional<int> after; bool operator==(Input const &) const = default; };
    static std::vector<Mail> run(Api &api, Input const &input, std::stop_token stop);
    static std::optional<Input> next(Input const &input, std::vector<Mail> const &page);  // nothing after the last page
};

PagedQuery<ListMails> const mails{{.folder = folder}};
List(ids_of(mails.value()), selected, row, {.footer = [=] { LoadMoreRow(mails); }});
```

`next` makes the input of the next page from the last one. An offset, the last id, and a cursor of the server thus all work. For a cursor, `run` returns a type with a vector `items`.

All loaded pages are one entry of the cache, so a component that appears again has the whole list.
A reload, also the one after a mutation, reads all these pages again, one after the other, and then replaces the list one time. The user thus keeps the place, and a moved item is right on each page.
The price is one request for each loaded page. A list with only the first page again is cheaper, but the user then loses the place after each change.

| Event | Result |
| --- | --- |
| An item is on two pages, because the server got a new one | The list has it one time |
| The next page fails | The items stay, and `more_failure()` has the error. `load_more` tries the same page again |
| A reload starts while the next page loads | The page is given up, because its place is old. `LoadMoreRow` asks again after the reload |

`LoadMoreRow` is in `ui`, and does not know this package. It takes any type with the same functions.
It waits for the layout before it asks for a page, because the new rows first push it out of the visible part. Without that, it loads all pages.

## Preload

A `Preload` loads the value of a method into the cache, for example while the pointer is on a row:

```cpp
Preload<GetMail> const preload;
Text(mail.subject) | OnHover{[=] { preload(mail.id); }};
```

`OnHover` is in `ui`. It waits until the pointer rests, so a pointer that crosses many rows does not start many requests.
A `Preload` also works in an `Effect`, for example for the next message. For code outside of a component, there is `client.preload<GetMail>(id)`.

| Event | Result |
| --- | --- |
| The cache has a fresh value, or a component shows the value | Nothing |
| A `Query` with the same input appears during the request | It uses the same request |
| No `Query` appears | The value stays in the cache, as each other one |
| The request fails | The user sees nothing. A `Query` that appears tries again |

For a list with pages, it loads the first page.

A value is fresh for only 5 seconds by default. A `Query` that appears later still shows the value at once, and loads it again behind it.

## Files

With a folder, an app shows its last data at once after a start, also without a network:

```cpp
QueryClient const client{api, {.folder = app_data_folder() / "com.example.heron" / "cache" / user_id}};

struct GetMail {
    static Mail run(Api &api, int const &id, std::stop_token stop);
    static std::string save(Mail const &mail);
    static Mail restore(std::string const &text);
};
```

Only a method with `save` and `restore` has files. The app selects the format, so this package needs no JSON library.
The components do not change. The value from the file is always old, so a `Query` loads the new one behind it.

| Case | Result |
| --- | --- |
| The load fails | `value()` has the value of the file, and `failure()` has the error. `match` shows the error, so look at `value()` first |
| `restore` throws, for example after an update of the app | The file goes away, and the app loads the value as without a file |
| A list with pages | The file has the first page |
| A mutation | The file changes with the next load of the value, and not with the optimistic change |
| The input is a struct | The method needs `file_name(input)`. An empty name keeps the value in memory, for example for a search |
| The files have more than 50 MB | The next start of a client removes the oldest ones. `.max_bytes` changes the size |

`client.clear()` removes the values and the files, for example when the user signs out. The client then writes no file, because a request that still runs could bring the data back.
Make a new client after it, and give each user an own folder.

The UI thread reads a file, because the value must be there for the first frame. Another thread calls `save` and writes the file.
A file is not encrypted, so do not save a password or a token.

## Mutations

```cpp
struct MoveMail {
    static Mail run(Api &api, Move const &input, std::stop_token stop);
    static std::vector<QueryKey> invalidates(Move const &, Mail const &) { return {QueryKey::of<ListMails>()}; }
};

Mutation<MoveMail> const move;
Button("Archive", [=] { move({id, Folder::Archive}, {.on_success = close, .on_error = show_error}); })
    | Disabled{move.is_loading()};
```

The method names the queries that it changes, so no component can forget one. They start to load before `on_success` runs, and `on_success` does not wait for them.

A mutation is not a query, because a lost write is worse than a lost read:

| Event | `Query` | `Mutation` |
| --- | --- | --- |
| The component goes away | The request stops | It continues, and `on_success` or `on_error` still runs |
| The client ends | The request stops | The client sends also the ones that wait, and `on_success` does not run |
| Two uses with the same input | One request | Two requests. The second one starts after the first one |
| An error that nobody shows | A line in the log | A line in the log, if there is no `on_error` and no component reads `failure()` |

The calls of one method run one after the other. Two fast clicks on a star thus reach the server in the right order. Different methods run at the same time.

### Optimistic update

`invalidates` waits for the server two times: for the change, and for the new data. `optimistic` shows the change at once:

```cpp
struct MoveMail {
    static void optimistic(QueryPatch &patch, Move const &input) {
        patch.update<GetMail>(input.id, [=](Mail &mail) { mail.folder = input.folder; });
        patch.update<ListMails>([=](ListMails::Input const &list, std::vector<Mail> &mails) {
            if (list.folder != input.folder) {
                std::erase_if(mails, [=](Mail const &mail) { return mail.id == input.id; });
            }
        });
    }
    ...
};
```

An entry of the cache keeps the value of the server, and a list of patches above it. The visible value is the first one with all patches.

| Event | Result |
| --- | --- |
| The mutation fails | Its patch goes away. The patches of the others stay, so an error never brings back a value that is too old |
| It succeeds | The patch stays until a load that started after it brings the real value, so the old value does not appear for a moment |
| A load arrives during the mutation | The patch goes above the new value |

A patch can thus run more than one time, and also on a value that has the change already. It must set a value: `starred = true` is right, and `starred = !starred` is wrong.
It can only change what the cache has. For example, a moved mail leaves the old folder at once, and the new folder shows it after its load.

A mutation is also the `on_save` of a `Draft`: `Draft{contact, {.on_save = save}}`. The two packages do not know each other.
The draft gives any function a `done` as the second parameter, and `Mutation` has a call with that form.

## `match`

The name of a case is its key, so the order is free. The name also has the type of the function, so the compiler finds a function with a wrong parameter.
The compiler does not find a missing case. An error without `when::failure` thus writes a line to the log.

## Examples

The mail example uses all parts: pages, a search, counts, a preload of the message or the folder below the pointer, files for the next start, moves with an undo, and an editor that keeps its text after an error. Its server is in memory, and the menu "Server" turns it off. It stays off after the next start, so you can see the values of the files.
The chat example reads and sends messages, and the form in the controls example saves a `Draft`.

## Tests

`client.mock<GetProfile>(function)` replaces the request. The function runs in the next `drain()` on the UI thread, so a test does not wait. A client that has only mocks needs no session.
