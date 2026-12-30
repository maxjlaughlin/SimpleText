#include "file_io.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace simpletext {
namespace {

const char* const kBom = "\xEF\xBB\xBF";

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

    // Refuse anything that could not be saved back byte for byte.
    if (bytes.find('\0') != std::string::npos) {
        error = "This looks like a binary or UTF-16 file, which is not supported yet.";
        return false;
    }
    if (!IsValidUtf8(bytes)) {
        error = "This file is not UTF-8. Other encodings are not supported yet.";
        return false;
    }

    doc.hasBom = bytes.compare(0, 3, kBom) == 0;
    if (doc.hasBom) bytes.erase(0, 3);
    doc.lineEnding = DetectLineEnding(bytes, doc.lineEnding);
    doc.text = std::move(bytes);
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
    return WriteAndReplace(target, doc.hasBom ? kBom + doc.text : doc.text, error);
}

}  // namespace simpletext
