#include "line_tools.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <unordered_set>

namespace simpletext {
namespace {

struct Line {
    std::string text;
    std::string ending;  // empty only on a last line without one
};

std::vector<Line> Split(const std::string& text) {
    std::vector<Line> lines;
    size_t start = 0;
    while (start < text.size()) {
        const size_t at = text.find_first_of("\r\n", start);
        if (at == std::string::npos) {
            lines.push_back({text.substr(start), ""});
            break;
        }
        const size_t length = text.compare(at, 2, "\r\n") == 0 ? 2 : 1;
        lines.push_back({text.substr(start, at - start), text.substr(at, length)});
        start = at + length;
    }
    return lines;
}

std::string Join(const std::vector<Line>& lines) {
    std::string text;
    for (const Line& line : lines) text += line.text + line.ending;
    return text;
}

bool IsBlank(char c) { return c == ' ' || c == '\t'; }

// The width of the indentation in columns, and where the text after it begins.
std::pair<size_t, size_t> Indentation(const std::string& line, size_t tabWidth) {
    size_t column = 0, at = 0;
    for (; at < line.size() && IsBlank(line[at]); ++at) {
        column = line[at] == '\t' ? (column / tabWidth + 1) * tabWidth : column + 1;
    }
    return {column, at};
}

std::string Reindent(const std::string& text, int tabWidth, bool tabs) {
    const size_t width = static_cast<size_t>(std::max(1, tabWidth));
    std::vector<Line> lines = Split(text);
    for (Line& line : lines) {
        const auto [column, at] = Indentation(line.text, width);
        const std::string indent =
            tabs ? std::string(column / width, '\t') + std::string(column % width, ' ')
                 : std::string(column, ' ');
        line.text.replace(0, at, indent);
    }
    return Join(lines);
}

// Letters, digits, underscore, and any byte of a non-ASCII character.
bool IsWordByte(char c) {
    const auto b = static_cast<unsigned char>(c);
    return b >= 0x80 || std::isalnum(b) || b == '_';
}

}  // namespace

std::string SortLines(const std::string& text) {
    std::vector<Line> lines = Split(text);
    std::vector<std::string> contents;
    for (const Line& line : lines) contents.push_back(line.text);
    std::stable_sort(contents.begin(), contents.end());
    for (size_t i = 0; i < lines.size(); ++i) lines[i].text = contents[i];
    return Join(lines);
}

std::string RemoveDuplicateLines(const std::string& text) {
    const std::vector<Line> lines = Split(text);
    std::vector<Line> kept;
    std::unordered_set<std::string> seen;
    for (const Line& line : lines) {
        if (seen.insert(line.text).second) kept.push_back(line);
    }
    // Whether the block ends with a line ending must not change.
    if (!kept.empty()) kept.back().ending = lines.back().ending;
    return Join(kept);
}

std::string TrimTrailingWhitespace(const std::string& text) {
    std::vector<Line> lines = Split(text);
    for (Line& line : lines) {
        while (!line.text.empty() && IsBlank(line.text.back())) line.text.pop_back();
    }
    return Join(lines);
}

std::string IndentWithSpaces(const std::string& text, int tabWidth) {
    return Reindent(text, tabWidth, false);
}

std::string IndentWithTabs(const std::string& text, int tabWidth) {
    return Reindent(text, tabWidth, true);
}

std::string ToggleComment(const std::string& text, const std::string& open,
                          const std::string& close) {
    if (open.empty()) return text;
    std::vector<Line> lines = Split(text);

    bool commented = true;
    size_t indent = std::string::npos;  // the shallowest, so the marks line up
    for (const Line& line : lines) {
        const size_t at = line.text.find_first_not_of(" \t");
        if (at == std::string::npos) continue;
        indent = std::min(indent, at);
        const size_t end = line.text.find_last_not_of(" \t") + 1;
        commented = commented && line.text.compare(at, open.size(), open) == 0 &&
                    (close.empty() || (end >= at + open.size() + close.size() &&
                                       line.text.compare(end - close.size(), close.size(),
                                                         close) == 0));
    }
    if (indent == std::string::npos) return text;  // only blank lines

    for (Line& line : lines) {
        const size_t at = line.text.find_first_not_of(" \t");
        if (at == std::string::npos) continue;
        if (!commented) {
            line.text.insert(indent, open + " ");
            if (!close.empty()) line.text += " " + close;
            continue;
        }
        if (!close.empty()) {
            size_t end = line.text.find_last_not_of(" \t") + 1 - close.size();
            const size_t from = end > at + open.size() && line.text[end - 1] == ' ' ? end - 1 : end;
            line.text.erase(from, end + close.size() - from);
        }
        size_t length = open.size();
        if (at + length < line.text.size() && line.text[at + length] == ' ') ++length;
        line.text.erase(at, length);
    }
    return Join(lines);
}

std::vector<std::string> WordsStartingWith(const std::string& text, const std::string& prefix,
                                           size_t limit) {
    std::set<std::string> found;
    for (size_t i = 0; i < text.size() && found.size() < limit;) {
        if (!IsWordByte(text[i])) {
            ++i;
            continue;
        }
        const size_t start = i;
        while (i < text.size() && IsWordByte(text[i])) ++i;
        if (i - start > prefix.size() && text.compare(start, prefix.size(), prefix) == 0) {
            found.insert(text.substr(start, i - start));
        }
    }
    return {found.begin(), found.end()};
}

}  // namespace simpletext
