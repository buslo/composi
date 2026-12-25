#include "composi/tui/run.hpp"

#include "composi/tui/screen.hpp"

#include "composi/composition/composition.hpp"
#include "composi/reactive/drain.hpp"

#include <array>
#include <cerrno>
#include <condition_variable>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

namespace composi::tui {
namespace {

void write_all(std::string_view text) {
    while (!text.empty()) {
        ssize_t const count = write(
           STDOUT_FILENO,
           text.data(),
           text.size());
        if (count < 0 && errno != EINTR && errno != EAGAIN) {
            return;
        }
        text.remove_prefix(count > 0 ? static_cast<std::size_t>(count) : 0);
    }
}

/// Gives each key to the program without an echo, on a second screen. The destructor restores the terminal.
class RawTerminal {
public:
    RawTerminal() {
        tcgetattr(STDIN_FILENO, &saved_);
        termios raw = saved_;
        raw.c_iflag &= ~static_cast<tcflag_t>(ICRNL | IXON);
        raw.c_lflag &= ~static_cast<tcflag_t>(ECHO | ICANON | ISIG | IEXTEN);
        tcsetattr(
           STDIN_FILENO,
           TCSAFLUSH,
           &raw);
        write_all("\x1b[?1049h\x1b[?25l");
    }
    ~RawTerminal() {
        write_all("\x1b[?25h\x1b[?1049l");
        tcsetattr(
           STDIN_FILENO,
           TCSAFLUSH,
           &saved_);
    }
    RawTerminal(RawTerminal const &) = delete;
    RawTerminal &operator=(RawTerminal const &) = delete;

private:
    termios saved_{};
};

/// A pipe that ends poll() when a State changes or another thread calls post().
class WakePipe {
public:
    WakePipe() {
        if (pipe(ends_.data()) != 0) {
            std::perror("pipe");
            std::abort();
        }
        for (int const end : ends_) {
            fcntl(
               end,
               F_SETFL,
               O_NONBLOCK);
        }
        set_recompose_listener([end = ends_[1]] {
            (void) !write(
               end,
               "x",
               1);
        });
    }
    ~WakePipe() {
        set_recompose_listener({});
        close(ends_[0]);
        close(ends_[1]);
    }
    WakePipe(WakePipe const &) = delete;
    WakePipe &operator=(WakePipe const &) = delete;

    int fd() const {
        return ends_[0];
    }
    void clear() const {
        std::array<char, 64> buffer;
        while (read(ends_[0], buffer.data(), buffer.size()) > 0) {
        }
    }

private:
    std::array<int, 2> ends_{};
};

/// Takes one key from the front of `input`: an escape sequence, or one UTF-8 character.
std::string take_key(std::string &input) {
    std::size_t length = 1;
    if (input.starts_with("\x1b[")) {
        length = 2;
        while (length < input.size() && (input[length] < '@' || input[length] > '~')) {
            ++length;
        }
        ++length;
    } else {
        while (length < input.size() && (static_cast<unsigned char>(input[length]) & 0xC0U) == 0x80U) {
            ++length;
        }
    }
    std::string key = input.substr(0, length);
    input.erase(0, length);
    return key;
}

/// Handles all keys in `input`. Returns false if the user quits.
bool handle_input(Screen &screen,
                  std::string input) {
    while (!input.empty()) {
        std::string const key = take_key(input);
        if (key == "\x1b" || key == "\x03") {
            return false;
        }
        screen.press(key);
        drain(); // so that the next key sees the result of this one
    }
    return true;
}

} // namespace

int run(NodeBuilder content) {
    if (isatty(STDIN_FILENO) == 0 || isatty(STDOUT_FILENO) == 0) {
        std::fputs("This example needs a terminal.\n", stderr);
        return 1;
    }
    WakePipe const wake;
    RawTerminal const terminal;
    Screen screen;
    Composition composition(std::move(content), screen);
    composition.mount();

    for (;;) {
        wake.clear();
        drain();
        write_all(screen.render());

        std::array<pollfd, 2> sources{{
            {
                STDIN_FILENO,
                POLLIN,
                0,
            },
            {
                wake.fd(),
                POLLIN,
                0,
            },
        }};
        if (poll(sources.data(), sources.size(), -1) < 0 && errno != EINTR) {
            return 1;
        }
        if (sources[0].revents == 0) {
            continue;
        }
        std::array<char, 256> buffer;
        ssize_t const count = read(
           STDIN_FILENO,
           buffer.data(),
           buffer.size());
        if (count <= 0 || !handle_input(screen, {buffer.data(), static_cast<std::size_t>(count)})) {
            return 0;
        }
    }
}

std::function<void()> every(std::chrono::milliseconds interval,
                            std::function<void()> tick) {
    struct Timer {
        std::mutex mutex;
        std::condition_variable stopped;
        bool stop = false;
        std::thread thread;
    };
    auto timer = std::make_shared<Timer>();
    timer->thread = std::thread([&timer = *timer, interval, tick = std::move(tick)] {
        std::unique_lock lock(timer.mutex);
        while (!timer.stopped.wait_for(
           lock,
           interval,
           [&] {
               return timer.stop;
           })) {
            post(tick);
        }
    });
    return [timer] {
        {
            std::lock_guard lock(timer->mutex);
            timer->stop = true;
        }
        timer->stopped.notify_one();
        timer->thread.join();
    };
}

} // namespace composi::tui
