#include "file_io.h"

#include <cstdio>
#include <fstream>
#include <iterator>

namespace fs = std::filesystem;
using namespace simpletext;

static int failures = 0;

#define CHECK(cond)                                                   \
    do {                                                              \
        if (!(cond)) {                                                \
            std::printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                               \
        }                                                             \
    } while (0)

static void Write(const fs::path& path, const std::string& bytes) {
    std::ofstream(path, std::ios::binary) << bytes;
}

static std::string Read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

int main() {
    const fs::path dir = fs::temp_directory_path() / "simpletext_file_io_test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const fs::path file = dir / fs::u8path("caf\xC3\xA9.txt");
    std::string error;

    // Loading and saving again reproduces the file exactly.
    const std::string samples[] = {"", "one\ntwo\n", "one\r\ntwo", "a\rb\r",
                                   "mixed\r\nendings\n", "\xEF\xBB\xBF\xE2\x82\xAC\n"};
    for (const std::string& sample : samples) {
        Write(file, sample);
        Document doc;
        CHECK(LoadDocument(file, doc, error));
        CHECK(SaveDocument(file, doc, error));
        CHECK(Read(file) == sample);
    }

    Write(file, "\xEF\xBB\xBFx\r\n");
    Document doc;
    CHECK(LoadDocument(file, doc, error));
    CHECK(doc.hasBom && doc.text == "x\r\n" && doc.lineEnding == LineEnding::CRLF);

    CHECK(DetectLineEnding("none", LineEnding::CRLF) == LineEnding::CRLF);
    CHECK(DetectLineEnding("a\nb\nc\r\n", LineEnding::CRLF) == LineEnding::LF);
    CHECK(DetectLineEnding("a\rb", LineEnding::LF) == LineEnding::CR);

    CHECK(IsValidUtf8("\xF0\x9F\x98\x80"));
    CHECK(!IsValidUtf8("\xC0\xAF"));      // overlong
    CHECK(!IsValidUtf8("\xED\xA0\x80"));  // surrogate
    CHECK(!IsValidUtf8("\xE2\x82"));      // cut short
    CHECK(!IsValidUtf8("caf\xE9"));       // Latin-1

    // Files that could not be saved back unchanged are refused.
    Write(file, std::string("a\0b", 3));
    CHECK(!LoadDocument(file, doc, error));
    Write(file, "caf\xE9");
    CHECK(!LoadDocument(file, doc, error));
    CHECK(!LoadDocument(dir / "missing", doc, error));
    CHECK(!LoadDocument(dir, doc, error));

    // A failed save reports an error.
    CHECK(!SaveDocument(dir / "no-such-folder" / "x", doc, error));
    CHECK(!error.empty());

#ifndef _WIN32
    // Permissions and symbolic links survive saving.
    Write(file, "old");
    fs::permissions(file, fs::perms::owner_all);
    const fs::path link = dir / "link";
    fs::create_symlink(file, link);
    doc = Document{};
    doc.text = "new";
    CHECK(SaveDocument(link, doc, error));
    CHECK(fs::is_symlink(link));
    CHECK(Read(file) == "new");
    CHECK(fs::status(file).permissions() == fs::perms::owner_all);
    fs::remove(link);
#endif

    // No temporary files are left behind.
    CHECK(std::distance(fs::directory_iterator(dir), fs::directory_iterator{}) == 1);

    fs::remove_all(dir);
    if (failures == 0) std::printf("All file I/O tests passed.\n");
    return failures == 0 ? 0 : 1;
}
