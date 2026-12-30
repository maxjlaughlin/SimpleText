#include "file_io.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <system_error>

#ifdef _WIN32
#define NOMINMAX  // windows.h would otherwise break std::min and std::max
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace simpletext {
namespace {

const char* const kUtf8Bom = "\xEF\xBB\xBF";

// What bytes 0x80-0x9F mean in Windows-1252. The five unassigned bytes map to
// themselves, so every byte survives a load and save.
constexpr char32_t kWindows1252[32] = {
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};

void AppendUtf8(std::string& out, char32_t c) {
    if (c < 0x80) {
        out += static_cast<char>(c);
    } else if (c < 0x800) {
        out += static_cast<char>(0xC0 | (c >> 6));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += static_cast<char>(0xE0 | (c >> 12));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (c >> 18));
        out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    }
}

// Reads one character from text already known to be valid UTF-8.
char32_t NextCodePoint(const std::string& text, size_t& i) {
    const auto lead = static_cast<unsigned char>(text[i++]);
    if (lead < 0x80) return lead;
    const int extra = lead >= 0xF0 ? 3 : lead >= 0xE0 ? 2 : 1;
    char32_t c = lead & (0x3F >> extra);
    for (int k = 0; k < extra; ++k) c = (c << 6) | (static_cast<unsigned char>(text[i++]) & 0x3F);
    return c;
}

// Fails on an odd length, an unpaired surrogate or a null character.
bool DecodeUtf16(const std::string& bytes, size_t start, bool bigEndian, std::string& out) {
    if ((bytes.size() - start) % 2 != 0) return false;
    const auto unit = [&](size_t i) {
        const auto a = static_cast<unsigned char>(bytes[i]);
        const auto b = static_cast<unsigned char>(bytes[i + 1]);
        return static_cast<char32_t>(bigEndian ? (a << 8) | b : (b << 8) | a);
    };
    out.clear();
    for (size_t i = start; i < bytes.size(); i += 2) {
        char32_t c = unit(i);
        if (c == 0 || (c >= 0xDC00 && c <= 0xDFFF)) return false;
        if (c >= 0xD800 && c <= 0xDBFF) {
            if (i + 2 >= bytes.size()) return false;
            const char32_t low = unit(i + 2);
            if (low < 0xDC00 || low > 0xDFFF) return false;
            c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
            i += 2;
        }
        AppendUtf8(out, c);
    }
    return true;
}

// Scintilla holds the whole file in memory; larger files wait for proper support.
constexpr std::uintmax_t kMaxFileSize = 512u * 1024u * 1024u;

#ifdef _WIN32

std::string SystemMessage(DWORD code) {
    return std::system_category().message(static_cast<int>(code));
}

bool WriteAndReplace(const fs::path& target, const std::string& bytes, std::string& error) {
    fs::path temp;
    HANDLE file = INVALID_HANDLE_VALUE;
    for (int i = 0; i < 100 && file == INVALID_HANDLE_VALUE; ++i) {
        temp = target;
        temp += L".tmp" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(i);
        file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS) break;
    }
    if (file == INVALID_HANDLE_VALUE) {
        error = SystemMessage(GetLastError());
        return false;
    }

    DWORD written = 0;
    bool ok = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) &&
              written == bytes.size() && FlushFileBuffers(file);
    DWORD code = ok ? 0 : GetLastError();
    CloseHandle(file);

    if (ok) {
        // ReplaceFileW keeps the original's permissions and attributes.
        const bool exists = GetFileAttributesW(target.c_str()) != INVALID_FILE_ATTRIBUTES;
        ok = exists ? ReplaceFileW(target.c_str(), temp.c_str(), nullptr,
                                   REPLACEFILE_IGNORE_MERGE_ERRORS, nullptr, nullptr) != 0
                    : MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH) != 0;
        if (!ok) code = GetLastError();
    }
    if (!ok) {
        error = SystemMessage(code);
        DeleteFileW(temp.c_str());
    }
    return ok;
}

#else

bool WriteAll(int fd, const std::string& bytes) {
    size_t done = 0;
    while (done < bytes.size()) {
        const ssize_t n = write(fd, bytes.data() + done, bytes.size() - done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        done += static_cast<size_t>(n);
    }
    return true;
}

bool WriteAndReplace(const fs::path& target, const std::string& bytes, std::string& error) {
    struct stat original {};
    const bool exists = stat(target.c_str(), &original) == 0;
    // Renaming over a file ignores its write permission, so check it here.
    if (exists && access(target.c_str(), W_OK) != 0) {
        error = std::strerror(errno);
        return false;
    }

    std::string temp;
    int fd = -1;
    for (int i = 0; i < 100 && fd < 0; ++i) {
        temp = target.string() + ".tmp" + std::to_string(getpid()) + "-" + std::to_string(i);
        fd = open(temp.c_str(), O_WRONLY | O_CREAT | O_EXCL, exists ? 0600 : 0666);
        if (fd < 0 && errno != EEXIST) break;
    }
    if (fd < 0) {
        error = std::strerror(errno);
        return false;
    }

    bool ok = !exists || fchmod(fd, original.st_mode & 07777) == 0;
    ok = ok && WriteAll(fd, bytes) && fsync(fd) == 0;
    int code = ok ? 0 : errno;
    if (close(fd) != 0 && ok) {
        ok = false;
        code = errno;
    }
    if (ok && std::rename(temp.c_str(), target.c_str()) != 0) {
        ok = false;
        code = errno;
    }
    if (!ok) {
        error = std::strerror(code);
        unlink(temp.c_str());
    }
    return ok;
}

#endif

}  // namespace

bool IsValidUtf8(const std::string& bytes) {
    const auto* p = reinterpret_cast<const unsigned char*>(bytes.data());
    const auto* end = p + bytes.size();
    while (p < end) {
        const unsigned char lead = *p++;
        if (lead < 0x80) continue;

        int extra;
        unsigned char low = 0x80, high = 0xBF;  // allowed range of the second byte
        if (lead >= 0xC2 && lead <= 0xDF) {
            extra = 1;
        } else if (lead >= 0xE0 && lead <= 0xEF) {
            extra = 2;
            if (lead == 0xE0) low = 0xA0;   // overlong
            if (lead == 0xED) high = 0x9F;  // surrogates
        } else if (lead >= 0xF0 && lead <= 0xF4) {
            extra = 3;
            if (lead == 0xF0) low = 0x90;   // overlong
            if (lead == 0xF4) high = 0x8F;  // beyond U+10FFFF
        } else {
            return false;
        }

        if (end - p < extra) return false;
        if (*p < low || *p > high) return false;
        ++p;
        for (int i = 1; i < extra; ++i, ++p) {
            if (*p < 0x80 || *p > 0xBF) return false;
        }
    }
    return true;
}

LineEnding DetectLineEnding(const std::string& text, LineEnding fallback) {
    size_t lf = 0, crlf = 0, cr = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n') {
            ++lf;
        } else if (text[i] == '\r') {
            if (i + 1 < text.size() && text[i + 1] == '\n') {
                ++crlf;
                ++i;
            } else {
                ++cr;
            }
        }
    }
    if (lf == 0 && crlf == 0 && cr == 0) return fallback;
    if (crlf >= lf && crlf >= cr) return LineEnding::CRLF;
    return lf >= cr ? LineEnding::LF : LineEnding::CR;
}

bool Decode(const std::string& bytes, std::string& text, Encoding& encoding, std::string& error) {
    const char* const binary = "This looks like a binary file, so it was not opened.";

    if (bytes.compare(0, 2, "\xFF\xFE") == 0 || bytes.compare(0, 2, "\xFE\xFF") == 0) {
        const bool bigEndian = bytes[0] == '\xFE';
        if (!DecodeUtf16(bytes, 2, bigEndian, text)) {
            error = binary;
            return false;
        }
        encoding = bigEndian ? Encoding::Utf16BeBom : Encoding::Utf16LeBom;
        return true;
    }

    if (bytes.find('\0') != std::string::npos) {
        // UTF-16 without a mark: mostly-Latin text has zeros on one side only.
        size_t zeros[2] = {0, 0};
        for (size_t i = 0; i < bytes.size(); ++i) {
            if (bytes[i] == '\0') ++zeros[i % 2];
        }
        const bool bigEndian = zeros[0] > zeros[1];
        const size_t most = std::max(zeros[0], zeros[1]);
        const size_t least = std::min(zeros[0], zeros[1]);
        if (most >= bytes.size() / 8 && most > 4 * least && DecodeUtf16(bytes, 0, bigEndian, text)) {
            encoding = bigEndian ? Encoding::Utf16Be : Encoding::Utf16Le;
            return true;
        }
        error = binary;
        return false;
    }

    if (IsValidUtf8(bytes)) {
        const bool bom = bytes.compare(0, 3, kUtf8Bom) == 0;
        text = bom ? bytes.substr(3) : bytes;
        encoding = bom ? Encoding::Utf8Bom : Encoding::Utf8;
        return true;
    }

    text.clear();
    text.reserve(bytes.size());
    for (const char ch : bytes) {
        const auto b = static_cast<unsigned char>(ch);
        AppendUtf8(text, b >= 0x80 && b <= 0x9F ? kWindows1252[b - 0x80] : b);
    }
    encoding = Encoding::Windows1252;
    return true;
}

bool Encode(const std::string& text, Encoding encoding, std::string& bytes, std::string& error) {
    if (encoding == Encoding::Utf8) {
        bytes = text;
        return true;
    }
    if (encoding == Encoding::Utf8Bom) {
        bytes = kUtf8Bom + text;
        return true;
    }
    if (!IsValidUtf8(text)) {
        error = "The text contains invalid characters. Choose UTF-8 in the Format menu.";
        return false;
    }

    bytes.clear();
    if (encoding == Encoding::Windows1252) {
        for (size_t i = 0; i < text.size();) {
            const char32_t c = NextCodePoint(text, i);
            if (c < 0x80 || (c >= 0xA0 && c <= 0xFF)) {
                bytes += static_cast<char>(c);
                continue;
            }
            const auto* found = std::find(std::begin(kWindows1252), std::end(kWindows1252), c);
            if (found == std::end(kWindows1252)) {
                error = "Some characters cannot be saved as Windows-1252. "
                        "Choose UTF-8 in the Format menu.";
                return false;
            }
            bytes += static_cast<char>(0x80 + (found - std::begin(kWindows1252)));
        }
        return true;
    }

    const bool bigEndian = encoding == Encoding::Utf16Be || encoding == Encoding::Utf16BeBom;
    const auto put = [&](char32_t unit) {
        const char high = static_cast<char>((unit >> 8) & 0xFF);
        const char low = static_cast<char>(unit & 0xFF);
        bytes += bigEndian ? high : low;
        bytes += bigEndian ? low : high;
    };
    if (encoding == Encoding::Utf16LeBom || encoding == Encoding::Utf16BeBom) put(0xFEFF);
    for (size_t i = 0; i < text.size();) {
        char32_t c = NextCodePoint(text, i);
        if (c < 0x10000) {
            put(c);
        } else {
            c -= 0x10000;
            put(0xD800 + (c >> 10));
            put(0xDC00 + (c & 0x3FF));
        }
    }
    return true;
}

bool LoadDocument(const fs::path& path, Document& doc, std::string& error) {
    std::error_code ec;
    if (!fs::is_regular_file(path, ec)) {
        error = ec ? ec.message() : "This is not a file.";
        return false;
    }
    const std::uintmax_t size = fs::file_size(path, ec);
    if (ec) {
        error = ec.message();
        return false;
    }
    if (size > kMaxFileSize) {
        error = "Files over 512 MB are not supported yet.";
        return false;
    }

    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "The file could not be opened. Check its permissions.";
        return false;
    }
    std::string bytes(static_cast<size_t>(size), '\0');
    if (size > 0 && !in.read(&bytes[0], static_cast<std::streamsize>(size))) {
        error = "The file could not be read completely.";
        return false;
    }

    std::string text;
    if (!Decode(bytes, text, doc.encoding, error)) return false;
    doc.lineEnding = DetectLineEnding(text, doc.lineEnding);
    doc.text = std::move(text);
    return true;
}

bool SaveDocument(const fs::path& path, const Document& doc, std::string& error) {
    // Write through a symbolic link instead of replacing the link itself.
    std::error_code ec;
    fs::path target = path;
    if (fs::is_symlink(path, ec)) {
        target = fs::canonical(path, ec);
        if (ec) {
            error = ec.message();
            return false;
        }
    }
    std::string bytes;
    if (!Encode(doc.text, doc.encoding, bytes, error)) return false;
    return WriteAndReplace(target, bytes, error);
}

}  // namespace simpletext
