// Searching the files under a folder. No wxWidgets here.
#pragma once

#include <atomic>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

namespace simpletext {

struct SearchQuery {
    std::string text;  // UTF-8
    bool matchCase = false;
    bool wholeWord = false;
    bool regex = false;
    std::string filters;  // "*.cpp; *.h"; empty means every file
};

struct Match {
    std::filesystem::path file;
    int line = 0;  // from 1
    std::size_t start = 0, length = 0;  // bytes within the line
    std::string text;                   // the whole line
};

struct SearchStats {
    int searched = 0;
    int skipped = 0;  // binary, too large, unreadable, or too long a line
};

// True if the file name matches one of the filters, ignoring case.
bool MatchesFilters(const std::string& name, const std::string& filters);

class LineMatcher {
public:
    explicit LineMatcher(const SearchQuery& query);
    ~LineMatcher();
    bool Valid() const;  // false for an empty search or a bad expression
    // The first match in a line of UTF-8.
    bool Find(const std::string& line, std::size_t& start, std::size_t& length) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Reports the first match of every matching line. Folders whose names start
// with a dot are not entered, and links to folders are not followed. Stops when
// cancel is set or found returns false.
void SearchFolder(const std::filesystem::path& root, const SearchQuery& query,
                  const std::atomic<bool>& cancel,
                  const std::function<bool(const Match&)>& found, SearchStats& stats);

}  // namespace simpletext
