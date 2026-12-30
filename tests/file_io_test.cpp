#include "file_argument.h"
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
                                   "mixed\r\nendings\n", "\xEF\xBB\xBF\xE2\x82\xAC\n",
                                   std::string("\xFF\xFE" "a\0\n\0", 6),
                                   std::string("\xFE\xFF" "\0a\xD8\x3D\xDE\x00", 8),
                                   std::string("h\0i\0\r\0\n\0", 8), std::string("\0h\0i", 4),
                                   "caf\xE9 \x93quoted\x94 \x80\x81"};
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
    CHECK(doc.encoding == Encoding::Utf8Bom && doc.text == "x\r\n" && doc.lineEnding == LineEnding::CRLF);

    CHECK(DetectLineEnding("none", LineEnding::CRLF) == LineEnding::CRLF);
    CHECK(DetectLineEnding("a\nb\nc\r\n", LineEnding::CRLF) == LineEnding::LF);
    CHECK(DetectLineEnding("a\rb", LineEnding::LF) == LineEnding::CR);

    CHECK(IsValidUtf8("\xF0\x9F\x98\x80"));
    CHECK(!IsValidUtf8("\xC0\xAF"));      // overlong
    CHECK(!IsValidUtf8("\xED\xA0\x80"));  // surrogate
    CHECK(!IsValidUtf8("\xE2\x82"));      // cut short
    CHECK(!IsValidUtf8("caf\xE9"));       // Latin-1

    // Encodings are detected.
    std::string text, bytes;
    Encoding encoding;
    CHECK(Decode("\x93hi\x94", text, encoding, error));
    CHECK(encoding == Encoding::Windows1252 && text == "\xE2\x80\x9Chi\xE2\x80\x9D");
    CHECK(Decode(std::string("h\0i\0", 4), text, encoding, error));
    CHECK(encoding == Encoding::Utf16Le && text == "hi");

    // Every byte value survives the Windows-1252 fallback.
    std::string all;
    for (int b = 1; b < 256; ++b) all += static_cast<char>(b);
    CHECK(Decode(all, text, encoding, error) && encoding == Encoding::Windows1252);
    CHECK(Encode(text, encoding, bytes, error) && bytes == all);

    // Saving refuses to drop characters.
    CHECK(!Encode("\xE2\x98\x83", Encoding::Windows1252, bytes, error));

    // Binary files and broken UTF-16 are refused.
    Write(file, std::string("\x7F" "ELF\0\0\0\1\2\0\0", 11));
    CHECK(!LoadDocument(file, doc, error));
    CHECK(!Decode(std::string("\xFF\xFE" "a", 3), text, encoding, error));
    CHECK(!Decode(std::string("\xFF\xFE\x00\xD8", 4), text, encoding, error));

    // File arguments may end in :line or :line:column.
    const auto none = [](const std::string&) { return false; };
    const auto parse = [&](const std::string& arg) { return ParseFileArgument(arg, none); };
    CHECK(parse("a.py:42").path == "a.py" && parse("a.py:42").line == 42);
    CHECK(parse("a.py:42:7").column == 7 && parse("a.py:42:7").line == 42);
    CHECK(parse("C:\\x\\a.py:3").path == "C:\\x\\a.py");
    CHECK(parse("C:\\x\\a.py").line == 0);
    CHECK(parse("C:5").path == "C:5");
    CHECK(parse("a:").path == "a:");
    CHECK(parse(":5").path == ":5");
    CHECK(ParseFileArgument("odd:5", [](const std::string&) { return true; }).path == "odd:5");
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
