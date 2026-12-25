# The query package

This document gives the reasons behind the code in `packages/query`. The headers say what each function does.

The package loads data for a component. It knows nothing about HTTP and nothing about windows, so the app selects its own library, and a terminal app can use it too.

## The parts

| Part | Content |
| --- | --- |
| A method | A type of the app with a static function `run`. It describes one request |
| `Query` | The use of a method in a component |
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

## `match`

The name of a case is its key, so the order is free. The name also has the type of the function, so the compiler finds a function with a wrong parameter.
The compiler does not find a missing case. An error without `when::failure` thus writes a line to the log.

## Tests

`client.mock<GetProfile>(function)` replaces the request. The function runs in the next `drain()` on the UI thread, so a test does not wait. A client that has only mocks needs no session.
