#include "session.h"

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <system_error>

namespace fs = std::filesystem;

namespace simpletext {
namespace {

constexpr const char* kManifest = "session.txt";
constexpr const char* kHeader = "SimpleText session 1";

bool ReadAll(const fs::path& path, std::string& bytes) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return !in.bad();
}

// Raw bytes, written safely.
bool WriteAll(const fs::path& path, const std::string& bytes, std::string& error) {
    Document doc;
    doc.text = bytes;
    doc.encoding = Encoding::Utf8;
    return SaveDocument(path, doc, error);
}

std::uint64_t HashFile(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::uint64_t hash = 14695981039346656037ull;  // FNV-1a
    char block[65536];
    while (in) {
        in.read(block, sizeof(block));
        for (std::streamsize i = 0; i < in.gcount(); ++i) {
            hash = (hash ^ static_cast<unsigned char>(block[i])) * 1099511628211ull;
        }
    }
    return hash;
}

// Size and time only, without reading the file.
FileStamp Glance(const fs::path& path) {
    FileStamp stamp;
    std::error_code ec;
    if (!fs::is_regular_file(path, ec)) return stamp;
    stamp.size = fs::file_size(path, ec);
    if (ec) return FileStamp();
    stamp.modified = fs::last_write_time(path, ec).time_since_epoch().count();
    if (ec) return FileStamp();
    stamp.exists = true;
    return stamp;
}

// Keeps a value on one line.
std::string Escape(const std::string& value) {
    std::string out;
    for (const char c : value) {
        if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else out += c;
    }
    return out;
}

std::string Unescape(const std::string& value) {
    std::string out;
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] != '\\' || i + 1 == value.size()) {
            out += value[i];
            continue;
        }
        const char next = value[++i];
        out += next == 'n' ? '\n' : next == 'r' ? '\r' : next;
    }
    return out;
}

bool IsBackupName(const std::string& name) {
    return name.compare(0, 7, "backup-") == 0 && name.find_first_of("/\\") == std::string::npos;
}

}  // namespace

FileStamp ReadStamp(const fs::path& path) {
    FileStamp stamp = Glance(path);
    if (stamp.exists) stamp.hash = HashFile(path);
    return stamp;
}

bool ChangedOnDisk(const fs::path& path, FileStamp& stamp) {
    const FileStamp now = Glance(path);
    if (now.exists != stamp.exists) return true;
    if (!now.exists || (now.size == stamp.size && now.modified == stamp.modified)) return false;
    if (now.size != stamp.size || HashFile(path) != stamp.hash) return true;
    stamp.modified = now.modified;
    return false;
}

bool SaveSession(const fs::path& folder, const Session& session, std::string& error) {
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (ec) {
        error = ec.message();
        return false;
    }

    // Backups get new names each time, so the old manifest stays valid until
    // the new one has replaced it.
    int generation = 0;
    std::string old;
    if (ReadAll(folder / kManifest, old)) {
        const size_t at = old.find("\ngeneration=");
        if (at != std::string::npos) generation = std::atoi(old.c_str() + at + 12);
    }
    ++generation;

    std::ostringstream out;
    out << kHeader << "\ngeneration=" << generation << "\nactive=" << session.active << "\n";
    std::set<std::string> used;
    for (size_t i = 0; i < session.tabs.size(); ++i) {
        const SessionTab& tab = session.tabs[i];
        out << "tab\npath=" << Escape(tab.path) << "\nuntitled=" << tab.untitled
            << "\ncaret=" << tab.caret << "\nfirstLine=" << tab.firstLine
            << "\nlanguage=" << tab.language << "\n";
        if (tab.unsaved) {
            const std::string name =
                "backup-" + std::to_string(generation) + "-" + std::to_string(i) + ".txt";
            if (!WriteAll(folder / name, tab.text, error)) return false;
            used.insert(name);
            out << "backup=" << name << "\nencoding=" << static_cast<int>(tab.encoding)
                << "\nlineEnding=" << static_cast<int>(tab.lineEnding)
                << "\nexists=" << tab.stamp.exists << "\nsize=" << tab.stamp.size
                << "\nmodified=" << tab.stamp.modified << "\nhash=" << tab.stamp.hash << "\n";
        }
        out << "end\n";
    }
    if (!WriteAll(folder / kManifest, out.str(), error)) return false;

    for (const auto& entry : fs::directory_iterator(folder, ec)) {
        const std::string name = entry.path().filename().string();
        if (IsBackupName(name) && !used.count(name)) fs::remove(entry.path(), ec);
    }
    return true;
}

bool LoadSession(const fs::path& folder, Session& session) {
    session = Session();
    std::error_code ec;
    if (!fs::exists(folder / kManifest, ec)) return true;
    std::string manifest;
    if (!ReadAll(folder / kManifest, manifest)) return false;

    std::istringstream in(manifest);
    std::string line;
    if (!std::getline(in, line) || line != kHeader) return false;

    bool complete = true;
    SessionTab tab;
    std::string backup;
    while (std::getline(in, line)) {
        if (line == "tab") {
            tab = SessionTab();
            backup.clear();
            continue;
        }
        if (line == "end") {
            if (!backup.empty()) {
                tab.unsaved = true;
                if (!IsBackupName(backup) || !ReadAll(folder / backup, tab.text)) {
                    complete = false;
                    continue;
                }
            }
            session.tabs.push_back(tab);
            continue;
        }
        const size_t equals = line.find('=');
        if (equals == std::string::npos) continue;
        const std::string key = line.substr(0, equals);
        const std::string value = line.substr(equals + 1);
        const long long number = std::strtoll(value.c_str(), nullptr, 10);
        const auto big = std::strtoull(value.c_str(), nullptr, 10);
        if (key == "active") session.active = static_cast<int>(number);
        else if (key == "path") tab.path = Unescape(value);
        else if (key == "untitled") tab.untitled = static_cast<int>(number);
        else if (key == "caret") tab.caret = static_cast<int>(number);
        else if (key == "firstLine") tab.firstLine = static_cast<int>(number);
        else if (key == "language") tab.language = static_cast<int>(number);
        else if (key == "backup") backup = value;
        else if (key == "encoding" && number >= 0 && number <= 6)
            tab.encoding = static_cast<Encoding>(number);
        else if (key == "lineEnding" && number >= 0 && number <= 2)
            tab.lineEnding = static_cast<LineEnding>(number);
        else if (key == "exists") tab.stamp.exists = number != 0;
        else if (key == "size") tab.stamp.size = big;
        else if (key == "modified") tab.stamp.modified = number;
        else if (key == "hash") tab.stamp.hash = big;
    }
    return complete;
}

void ClearSession(const fs::path& folder) {
    std::error_code ec;
    fs::remove(folder / kManifest, ec);
    for (const auto& entry : fs::directory_iterator(folder, ec)) {
        if (IsBackupName(entry.path().filename().string())) fs::remove(entry.path(), ec);
    }
}

}  // namespace simpletext
