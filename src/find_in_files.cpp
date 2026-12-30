#include "find_in_files.h"

#include <algorithm>
#include <cwctype>
#include <regex>
#include <system_error>
#include <vector>

#include "file_io.h"

namespace fs = std::filesystem;

namespace simpletext {
namespace {

constexpr std::uintmax_t kMaxSearchedSize = 32u * 1024u * 1024u;
// Longer lines can make a regular expression run out of stack.
constexpr size_t kMaxRegexLine = 20000;

// UTF-8 to wide text, noting the byte where each unit came from.
std::wstring Widen(const std::string& text, std::vector<size_t>* offsets) {
    std::wstring wide;
    for (size_t i = 0; i < text.size();) {
        const size_t start = i;
        const auto lead = static_cast<unsigned char>(text[i++]);
        char32_t c = lead;
        if (lead >= 0xC0) {
            const int extra = lead >= 0xF0 ? 3 : lead >= 0xE0 ? 2 : 1;
            c = lead & (0x3F >> extra);
            for (int k = 0; k < extra && i < text.size(); ++k) {
                c = (c << 6) | (static_cast<unsigned char>(text[i++]) & 0x3F);
            }
        }
        if (sizeof(wchar_t) == 2 && c >= 0x10000) {
            c -= 0x10000;
            wide += static_cast<wchar_t>(0xD800 + (c >> 10));
            if (offsets) offsets->push_back(start);
            c = 0xDC00 + (c & 0x3FF);
        }
        wide += static_cast<wchar_t>(c);
        if (offsets) offsets->push_back(start);
    }
    if (offsets) offsets->push_back(text.size());
    return wide;
}

std::wstring Lower(std::wstring text) {
    for (wchar_t& c : text) c = static_cast<wchar_t>(std::towlower(c));
    return text;
}

bool IsWord(wchar_t c) { return c == L'_' || std::iswalnum(c) || c >= 0x80; }

bool Wildcard(const std::string& pattern, const std::string& name) {
    size_t p = 0, n = 0, star = std::string::npos, resume = 0;
    while (n < name.size()) {
        if (p < pattern.size() && pattern[p] == '*') {
            star = p++;
            resume = n;
        } else if (p < pattern.size() &&
                   (pattern[p] == '?' ||
                    std::tolower(static_cast<unsigned char>(pattern[p])) ==
                        std::tolower(static_cast<unsigned char>(name[n])))) {
            ++p;
            ++n;
        } else if (star != std::string::npos) {
            p = star + 1;
            n = ++resume;
        } else {
            return false;
        }
    }
    while (p < pattern.size() && pattern[p] == '*') ++p;
    return p == pattern.size();
}

}  // namespace

bool MatchesFilters(const std::string& name, const std::string& filters) {
    bool any = false;
    for (size_t start = 0; start <= filters.size();) {
        size_t end = filters.find_first_of(";,", start);
        if (end == std::string::npos) end = filters.size();
        const size_t first = filters.find_first_not_of(' ', start);
        if (first < end) {
            const size_t last = filters.find_last_not_of(' ', end - 1);
            any = true;
            if (Wildcard(filters.substr(first, last + 1 - first), name)) return true;
        }
        start = end + 1;
    }
    return !any;
}

struct LineMatcher::Impl {
    SearchQuery query;
    std::wstring needle;
    std::wregex pattern;
    bool valid = false;
};

LineMatcher::LineMatcher(const SearchQuery& query) : impl_(new Impl) {
    impl_->query = query;
    impl_->needle = Widen(query.text, nullptr);
    if (!query.matchCase) impl_->needle = Lower(impl_->needle);
    impl_->valid = !query.text.empty();
    if (!query.regex || !impl_->valid) return;
    try {
        auto flags = std::regex::ECMAScript;
        if (!query.matchCase) flags |= std::regex::icase;
        impl_->pattern.assign(Widen(query.text, nullptr), flags);
    } catch (const std::regex_error&) {
        impl_->valid = false;
    }
}

LineMatcher::~LineMatcher() = default;

bool LineMatcher::Valid() const { return impl_->valid; }

bool LineMatcher::Find(const std::string& line, size_t& start, size_t& length) const {
    if (!impl_->valid) return false;
    std::vector<size_t> offsets;
    const std::wstring wide = Widen(line, &offsets);
    const auto whole = [&](size_t from, size_t to) {
        return !impl_->query.wholeWord ||
               ((from == 0 || !IsWord(wide[from - 1])) && (to == wide.size() || !IsWord(wide[to])));
    };
    const auto accept = [&](size_t from, size_t to) {
        start = offsets[from];
        length = offsets[to] - offsets[from];
        return true;
    };

    if (impl_->query.regex) {
        if (line.size() > kMaxRegexLine) return false;
        try {
            for (std::wsregex_iterator it(wide.begin(), wide.end(), impl_->pattern), end; it != end;
                 ++it) {
                const size_t from = static_cast<size_t>(it->position());
                const size_t to = from + static_cast<size_t>(it->length());
                if (whole(from, to)) return accept(from, to);
            }
        } catch (const std::regex_error&) {
            return false;  // too complex for this line
        }
        return false;
    }

    const std::wstring hay = impl_->query.matchCase ? wide : Lower(wide);
    for (size_t at = hay.find(impl_->needle); at != std::wstring::npos;
         at = hay.find(impl_->needle, at + 1)) {
        if (whole(at, at + impl_->needle.size())) return accept(at, at + impl_->needle.size());
    }
    return false;
}

void SearchFolder(const fs::path& root, const SearchQuery& query, const std::atomic<bool>& cancel,
                  const std::function<bool(const Match&)>& found, SearchStats& stats) {
    const LineMatcher matcher(query);
    if (!matcher.Valid()) return;

    std::error_code ec;
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec);
    for (const fs::recursive_directory_iterator end; !ec && it != end && !cancel;
         it.increment(ec)) {
        const fs::path& path = it->path();
        const std::string name = path.filename().u8string();
        std::error_code entry;
        if (it->is_directory(entry)) {
            if (!name.empty() && name[0] == '.') it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file(entry) || !MatchesFilters(name, query.filters)) continue;

        Document doc;
        std::string error;
        if (it->file_size(entry) > kMaxSearchedSize || entry || !LoadDocument(path, doc, error)) {
            ++stats.skipped;
            continue;
        }
        ++stats.searched;

        const std::string& text = doc.text;
        bool tooLong = false;
        int number = 1;
        for (size_t from = 0; from < text.size() && !cancel; ++number) {
            size_t to = text.find_first_of("\r\n", from);
            if (to == std::string::npos) to = text.size();
            Match match;
            match.text = text.substr(from, to - from);
            tooLong = tooLong || (query.regex && match.text.size() > kMaxRegexLine);
            if (matcher.Find(match.text, match.start, match.length)) {
                match.file = path;
                match.line = number;
                if (!found(match)) return;
            }
            from = to + (text.compare(to, 2, "\r\n") == 0 ? 2 : 1);
        }
        if (tooLong) ++stats.skipped;
    }
}

}  // namespace simpletext
