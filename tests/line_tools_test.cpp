#include <cstdio>
#include <string>

#include "line_tools.h"

using namespace simpletext;

static int failures = 0;

static void Expect(int at, const std::string& got, const std::string& wanted) {
    if (got == wanted) return;
    ++failures;
    std::printf("line %d: got \"%s\", wanted \"%s\"\n", at, got.c_str(), wanted.c_str());
}
#define EXPECT(got, wanted) Expect(__LINE__, got, wanted)

int main() {
    EXPECT(SortLines("b\r\na\r\nc"), "a\r\nb\r\nc");
    EXPECT(SortLines("b\na\n"), "a\nb\n");
    EXPECT(SortLines(""), "");

    EXPECT(RemoveDuplicateLines("a\nb\na\n"), "a\nb\n");
    EXPECT(RemoveDuplicateLines("a\nb\nb"), "a\nb");
    EXPECT(RemoveDuplicateLines("a\r\na"), "a");

    EXPECT(TrimTrailingWhitespace("a  \r\n\t\nb \t"), "a\r\n\nb");

    EXPECT(IndentWithSpaces("\ta\tb\n  \tc", 4), "    a\tb\n    c");
    EXPECT(IndentWithTabs("      a  b", 4), "\t  a  b");

    EXPECT(ToggleComment("a\n  b\n", "//", ""), "// a\n//   b\n");
    EXPECT(ToggleComment("  a\n\n  b", "#", ""), "  # a\n\n  # b");
    EXPECT(ToggleComment("  # a\n\n  #b", "#", ""), "  a\n\n  b");
    EXPECT(ToggleComment("# a\nb", "#", ""), "# # a\n# b");
    EXPECT(ToggleComment("<p>", "<!--", "-->"), "<!-- <p> -->");
    EXPECT(ToggleComment("  <!-- <p> -->  ", "<!--", "-->"), "  <p>  ");
    EXPECT(ToggleComment("/**/", "/*", "*/"), "");
    EXPECT(ToggleComment("\n  \n", "//", ""), "\n  \n");
    EXPECT(ToggleComment("a", "", ""), "a");

    std::string words;
    for (const auto& word : WordsStartingWith("cat car cart ca Cab car", "ca", 100)) {
        words += word + ",";
    }
    EXPECT(words, "car,cart,cat,");

    return failures == 0 ? 0 : 1;
}
