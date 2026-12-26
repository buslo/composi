// composi_lint: checks how the code of this repository uses composi. Run it with `pnpm lint`.
#include "program.hpp"
#include "rule.hpp"
#include "source_file.hpp"

#include <clang-c/CXCompilationDatabase.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <mutex>
#include <print>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <vector>

namespace {

using namespace lint;

/// The output of a command, without the last line break.
std::string output_of(char const *command) {
#ifdef _WIN32
    auto const open = _popen;
    auto const close = _pclose;
#else
    auto const open = popen;
    auto const close = pclose;
#endif
    std::string result;
    if (std::FILE *const pipe = open(command, "r")) {
        std::array<char, 4096> buffer{};
        while (std::size_t const count = std::fread(buffer.data(), 1, buffer.size(), pipe)) {
            result.append(buffer.data(), count);
        }
        close(pipe);
    }
    while (result.ends_with('\n')) {
        result.pop_back();
    }
    return result;
}

std::string read(std::string const &path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), {}};
}

/// The text of a file with only `\n`, because Git can write `\r\n` on Windows.
std::string read_lines(std::string const &path) {
    std::string text = read(path);
    std::erase(text, '\r');
    return text;
}

/// The text with `\r\n` for each line break.
std::string with_returns(std::string const &text) {
    std::string result;
    for (char const c : text) {
        result += c == '\n' ? "\r\n" : std::string(1, c);
    }
    return result;
}

/// The arguments of the compiler for each file of the last build.
std::map<std::string,
         std::vector<std::string>>
build_commands(std::string const &folder) {
    std::map<std::string, std::vector<std::string>> all;
    CXCompilationDatabase_Error error = CXCompilationDatabase_NoError;
    CXCompilationDatabase const database = clang_CompilationDatabase_fromDirectory(folder.c_str(), &error);
    if (error != CXCompilationDatabase_NoError) {
        return all;
    }
#ifdef __APPLE__
    std::string const sdk = output_of("xcrun --show-sdk-path 2>/dev/null");
#else
    std::string const sdk;
#endif
    CXCompileCommands const commands = clang_CompilationDatabase_getAllCompileCommands(database);
    for (unsigned i = 0; i < clang_CompileCommands_getSize(commands); ++i) {
        CXCompileCommand const command = clang_CompileCommands_getCommand(commands, i);
        std::string const file = with_slashes(text_of(clang_CompileCommand_getFilename(command)));
        std::vector<std::string> arguments;
        for (unsigned j = 1; j < clang_CompileCommand_getNumArgs(command); ++j) {
            std::string const argument = text_of(clang_CompileCommand_getArg(command, j));
            if (argument == "-o") {
                ++j;
            } else if (argument != "-c" && argument != "--" && with_slashes(argument) != file) {
                arguments.push_back(argument);
            }
        }
        if (!sdk.empty()) {
            arguments.insert(arguments.end(), {"-isysroot", sdk});
        }
        all[file] = std::move(arguments);
    }
    clang_CompileCommands_dispose(commands);
    clang_CompilationDatabase_dispose(database);
    return all;
}

/// Runs `body` for each index, on all processors but one.
void in_parallel(std::size_t count,
                 std::function<void(std::size_t)> const &body) {
    std::atomic<std::size_t> next = 0;
    std::vector<std::jthread> threads;
    for (unsigned i = 1; i < std::max(2U, std::thread::hardware_concurrency()); ++i) {
        threads.emplace_back([&] {
            for (std::size_t at = next++; at < count; at = next++) {
                body(at);
            }
        });
    }
}

int run(std::vector<std::string> const &arguments) {
    bool fix = false;
    std::string build = "build/debug";
    std::vector<std::string> wanted;
    for (std::string const &argument : arguments) {
        if (argument == "--rules") {
            for (Rule const &rule : all_rules()) {
                std::println("{:<22} {}", rule.name, rule.description);
            }
            return 0;
        }
        if (argument == "--fix") {
            fix = true;
        } else if (argument.starts_with("--build=")) {
            build = argument.substr(8);
        } else {
            wanted.push_back(argument);
        }
    }

    std::string const root = output_of("git rev-parse --show-toplevel");
    std::vector<std::string> paths;
    std::string const listed = output_of("git ls-files --cached --others --exclude-standard --full-name -- \":/packages\" \":/examples\"");
    for (std::size_t start = 0; start < listed.size();) {
        std::size_t const end = std::min(listed.size(), listed.find('\n', start));
        std::string const path = listed.substr(start, end - start);
        start = end + 1;
        bool const is_code = path.ends_with(".cpp") || path.ends_with(".hpp") || path.ends_with(".mm");
        bool const is_wanted = wanted.empty() || std::ranges::any_of(wanted, [&](std::string const &one) {
                                   return path.starts_with(one);
                               });
        if (is_code && is_wanted && std::ifstream(root + "/" + path)) {
            paths.push_back(path);
        }
    }

    std::mutex mutex;
    std::vector<Violation> found;
    std::vector<std::string> failures;
    auto const keep = [&](std::vector<Violation> const &all, auto const &file_of) {
        std::lock_guard const lock(mutex);
        for (Violation const &one : all) {
            SourceFile const *const file = file_of(one);
            if (file == nullptr || !file->allows(one.rule, one.line)) {
                found.push_back(one);
            }
        }
    };

    in_parallel(paths.size(), [&](std::size_t i) {
        SourceFile const file(paths[i], read_lines(root + "/" + paths[i]));
        std::vector<Violation> all;
        for (Rule const &rule : all_rules()) {
            if (rule.check_file != nullptr) {
                all.append_range(rule.check_file(file));
            }
        }
        keep(all, [&](Violation const &) {
            return &file;
        });
    });

    // The tests run their functions at once, and break the rules on purpose.
    auto const commands = build_commands(root + "/" + build);
    std::vector<std::string> programs;
    for (std::string const &path : paths) {
        if (!fix && commands.contains(root + "/" + path) && !path.contains("/test/")) {
            programs.push_back(path);
        }
    }
    if (commands.empty()) {
        failures.push_back("There is no " + build + "/compile_commands.json, so the rules that need types did not run. Run `pnpm run configure`.");
    }
    std::set<std::string> headers;
    in_parallel(programs.size(), [&](std::size_t i) {
        try {
            Program const program(root, programs[i], commands.at(root + "/" + programs[i]), [&](std::string const &path) {
                std::lock_guard const lock(mutex);
                return (wanted.empty() || std::ranges::contains(paths, path)) && headers.insert(path).second;
            });
            std::vector<Violation> all;
            for (Rule const &rule : all_rules()) {
                if (rule.check_program != nullptr) {
                    rule.check_program(program, all);
                }
            }
            keep(all, [&](Violation const &one) -> SourceFile const * {
                auto const file = std::ranges::find(program.files(), one.path, [](auto const &each) {
                    return each->path;
                });
                return file != program.files().end() ? file->get() : nullptr;
            });
        } catch (std::exception const &error) {
            std::lock_guard const lock(mutex);
            failures.push_back(programs[i] + ": " + error.what());
        }
    });

    std::size_t fixed = 0;
    if (fix) {
        for (std::string const &path : paths) {
            std::vector<Violation> here;
            std::ranges::copy_if(found, std::back_inserter(here), [&](Violation const &one) {
                return one.path == path && !one.fix.empty();
            });
            if (!here.empty()) {
                std::string const text = apply_fixes(read_lines(root + "/" + path), here);
                bool const has_returns = read(root + "/" + path).contains("\r\n");
                std::ofstream(root + "/" + path, std::ios::binary) << (has_returns ? with_returns(text) : text);
                fixed += here.size();
            }
        }
        std::erase_if(found, [](Violation const &one) {
            return !one.fix.empty();
        });
    }

    std::ranges::sort(found, {}, [](Violation const &one) {
        return std::tie(one.path, one.line, one.column, one.rule);
    });
    for (Violation const &one : found) {
        std::println("{}:{}:{}: {} [{}]", one.path, one.line, one.column, one.message, one.rule);
    }
    for (std::string const &failure : failures) {
        std::println("{}", failure);
    }
    if (fixed > 0) {
        std::println("Fixed {}. Run clang-format now, because the fix does not indent.", fixed);
    }
    std::println("{} problems in {} files, {} with types.", found.size() + failures.size(), paths.size(), programs.size());
    return found.empty() && failures.empty() ? 0 : 1;
}

} // namespace

int main(int count,
         char **arguments) {
    return run({arguments + 1, arguments + count});
}
