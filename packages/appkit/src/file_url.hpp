#pragma once

#import <Foundation/Foundation.h>

#include <filesystem>
#include <vector>

namespace compose::ui {

inline NSURL *file_url(std::filesystem::path const &path) {
    return [NSURL fileURLWithFileSystemRepresentation:path.c_str() isDirectory:std::filesystem::is_directory(path) relativeToURL:nil];
}

inline std::vector<std::filesystem::path> paths(NSArray<NSURL *> *urls) {
    std::vector<std::filesystem::path> found;
    for (NSURL *url in urls) {
        // The Finder can give a URL with a number in place of the path. It has no path after the file is gone.
        // `fileSystemRepresentation` would split "ü" into two characters.
        if (NSString *path = url.filePathURL.path) {
            found.emplace_back(path.UTF8String);
        }
    }
    return found;
}

} // namespace compose::ui
