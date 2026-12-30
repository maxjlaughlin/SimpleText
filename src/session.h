// What is remembered between runs, and how a file on disk is compared with what
// was last read or written. No wxWidgets here.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "file_io.h"

namespace simpletext {

struct FileStamp {
    bool exists = false;
    std::uintmax_t size = 0;
    std::int64_t modified = 0;  // in the file system's own clock units
    std::uint64_t hash = 0;     // of the contents
};

FileStamp ReadStamp(const std::filesystem::path& path);
// True if the contents differ from what stamp describes, or the file appeared
// or vanished. A file that was only touched is not a change; stamp is updated.
bool ChangedOnDisk(const std::filesystem::path& path, FileStamp& stamp);

struct SessionTab {
    std::string path;  // UTF-8, empty if never named
    int untitled = 0;
    int caret = 0;
    int firstLine = 0;
    int language = -1;  // only if chosen by hand
    bool unsaved = false;
    // The rest matters only for unsaved tabs, whose text is kept.
    Encoding encoding = Encoding::Utf8;
    LineEnding lineEnding = LineEnding::LF;
    FileStamp stamp;
    std::string text;
};

struct Session {
    std::vector<SessionTab> tabs;
    int active = 0;
};

// An interrupted save leaves the previous session intact.
bool SaveSession(const std::filesystem::path& folder, const Session& session, std::string& error);
// No session at all is success with no tabs. False means something that was
// saved could not be read back; the tabs that could be are still returned.
bool LoadSession(const std::filesystem::path& folder, Session& session);
void ClearSession(const std::filesystem::path& folder);

}  // namespace simpletext
