#include <cstdio>
#include <filesystem>
#include <fstream>

#include "session.h"

using namespace simpletext;
namespace fs = std::filesystem;

static int failures = 0;

static void Expect(int line, bool ok) {
    if (ok) return;
    ++failures;
    std::printf("line %d failed\n", line);
}
#define EXPECT(condition) Expect(__LINE__, (condition))

static void Put(const fs::path& path, const std::string& bytes) {
    std::ofstream(path, std::ios::binary) << bytes;
}

int main() {
    const fs::path root = fs::temp_directory_path() / "simpletext_session_test";
    fs::remove_all(root);
    const fs::path folder = root / "session";
    std::string error;

    Session loaded;
    EXPECT(LoadSession(folder, loaded) && loaded.tabs.empty());

    Session session;
    session.active = 1;
    session.tabs.resize(2);
    session.tabs[0].path = "C:\\dir\\a=b\nc.txt";
    session.tabs[0].caret = 7;
    session.tabs[0].language = 3;
    session.tabs[1].untitled = 2;
    session.tabs[1].unsaved = true;
    session.tabs[1].encoding = Encoding::Utf16Le;
    session.tabs[1].lineEnding = LineEnding::CRLF;
    session.tabs[1].text = std::string("one\r\ntwo\0three", 14);
    session.tabs[1].stamp = {true, 5, -12, 18000000000000000000ull};

    for (int round = 0; round < 2; ++round) {
        EXPECT(SaveSession(folder, session, error));
        EXPECT(LoadSession(folder, loaded));
        EXPECT(loaded.active == 1 && loaded.tabs.size() == 2);
        EXPECT(loaded.tabs[0].path == session.tabs[0].path && !loaded.tabs[0].unsaved);
        EXPECT(loaded.tabs[0].caret == 7 && loaded.tabs[0].language == 3);
        EXPECT(loaded.tabs[1].unsaved && loaded.tabs[1].text == session.tabs[1].text);
        EXPECT(loaded.tabs[1].encoding == Encoding::Utf16Le);
        EXPECT(loaded.tabs[1].lineEnding == LineEnding::CRLF);
        EXPECT(loaded.tabs[1].stamp.hash == session.tabs[1].stamp.hash);
        EXPECT(loaded.tabs[1].stamp.modified == -12);
    }
    // Only the current backup and the manifest remain.
    EXPECT(std::distance(fs::directory_iterator(folder), fs::directory_iterator()) == 2);

    // A lost backup is reported, and the other tabs still come back.
    for (const auto& entry : fs::directory_iterator(folder)) {
        if (entry.path().filename() != "session.txt") fs::remove(entry.path());
    }
    EXPECT(!LoadSession(folder, loaded) && loaded.tabs.size() == 1);

    ClearSession(folder);
    EXPECT(LoadSession(folder, loaded) && loaded.tabs.empty());

    const fs::path file = root / "f.txt";
    FileStamp stamp = ReadStamp(file);
    EXPECT(!stamp.exists && !ChangedOnDisk(file, stamp));
    Put(file, "abc");
    EXPECT(ChangedOnDisk(file, stamp));
    stamp = ReadStamp(file);
    EXPECT(!ChangedOnDisk(file, stamp));
    fs::last_write_time(file, fs::last_write_time(file) + std::chrono::hours(1));
    EXPECT(!ChangedOnDisk(file, stamp));  // touched, same contents
    Put(file, "abd");
    fs::last_write_time(file, fs::last_write_time(file) + std::chrono::hours(2));
    EXPECT(ChangedOnDisk(file, stamp));
    fs::remove(file);
    EXPECT(ChangedOnDisk(file, stamp));

    fs::remove_all(root);
    return failures == 0 ? 0 : 1;
}
