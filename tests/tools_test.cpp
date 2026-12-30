#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

#include "find_in_files.h"
#include "json_tools.h"
#include "xml_format.h"

using namespace simpletext;
namespace fs = std::filesystem;

static int failures = 0;

static void Expect(int line, bool ok) {
    if (ok) return;
    ++failures;
    std::printf("line %d failed\n", line);
}
#define EXPECT(condition) Expect(__LINE__, (condition))

static std::string Json(const std::string& text, const std::string& indent = "  ") {
    std::string out;
    TextError error;
    return FormatJson(text, indent, "\n", out, error) ? out : "ERROR " + error.message;
}

static std::string Xml(const std::string& text, const std::string& indent = "  ") {
    std::string out;
    return FormatXml(text, indent, "\n", out) ? out : "ERROR";
}

static size_t BadAt(const std::string& text) {
    TextError error;
    return ValidateJson(text, error) ? std::string::npos : error.offset;
}

int main() {
    // Key order, number text and escapes come through untouched.
    EXPECT(Json("{\"b\":1.50,\"a\":[1E400,-0,\"\\u00e9\\/\"],\"c\":{},\"d\":[]}") ==
           "{\n  \"b\": 1.50,\n  \"a\": [\n    1E400,\n    -0,\n    \"\\u00e9\\/\"\n  ],\n"
           "  \"c\": {},\n  \"d\": []\n}");
    EXPECT(Json(" { \"a\" : [ true , null ] } \n", "") == "{\"a\":[true,null]}");
    EXPECT(Json("3") == "3");
    EXPECT(BadAt("") == 0);
    EXPECT(BadAt("[1,]") == 3);
    EXPECT(BadAt("{\"a\" 1}") == 5);
    EXPECT(BadAt("{a:1}") == 1);
    EXPECT(BadAt("[01]") == 2);
    EXPECT(BadAt("\"abc") == 0);
    EXPECT(BadAt("\"a\nb\"") == 2);
    EXPECT(BadAt("1 2") == 2);
    EXPECT(BadAt("[1] // no") == 4);
    EXPECT(BadAt(std::string(100000, '[')) == 100000);  // no stack overflow

    EXPECT(Xml("<?xml version=\"1.0\"?><a x='>'><b/><!-- c --><d>  text </d></a>") ==
           "<?xml version=\"1.0\"?>\n<a x='>'>\n  <b/>\n  <!-- c -->\n  <d>  text </d>\n</a>");
    EXPECT(Xml("<a>\n  <b> </b>\n  <p>one <i>two</i></p>\n</a>\n") ==
           "<a>\n  <b> </b>\n  <p>one <i>two</i></p>\n</a>\n");
    EXPECT(Xml("<a>\n  <b/>\n</a>", "") == "<a><b/></a>");
    EXPECT(Xml("<a xml:space=\"preserve\"> <b/> </a>") == "<a xml:space=\"preserve\"> <b/> </a>");
    EXPECT(Xml("<!DOCTYPE a [<!ELEMENT a EMPTY>]><a></a>") ==
           "<!DOCTYPE a [<!ELEMENT a EMPTY>]>\n<a></a>");
    EXPECT(Xml("<a><![CDATA[ <x> ]]></a>") == "<a><![CDATA[ <x> ]]></a>");

    EXPECT(MatchesFilters("a.CPP", "*.h; *.cpp"));
    EXPECT(!MatchesFilters("a.txt", "*.h;*.cpp"));
    EXPECT(MatchesFilters("anything", " "));
    EXPECT(MatchesFilters("a1.log", "a?.*"));

    size_t start = 0, length = 0;
    SearchQuery query;
    query.text = "cat";
    EXPECT(LineMatcher(query).Find("\xC3\xA9 CAT", start, length) && start == 3 && length == 3);
    query.wholeWord = true;
    EXPECT(LineMatcher(query).Find("concat cat", start, length) && start == 7);
    query.matchCase = true;
    EXPECT(!LineMatcher(query).Find("CAT", start, length));
    query.regex = true;
    query.text = "c.t+";
    EXPECT(LineMatcher(query).Find("a cutt", start, length) && start == 2 && length == 4);
    query.text = "(";
    EXPECT(!LineMatcher(query).Valid());

    const fs::path root = fs::temp_directory_path() / "simpletext_search_test";
    fs::remove_all(root);
    fs::create_directories(root / "sub");
    fs::create_directories(root / ".hidden");
    std::ofstream(root / "a.txt", std::ios::binary) << "one\r\nneedle two\r\n";
    std::ofstream(root / "sub" / "b.txt", std::ios::binary) << "needle\rneedle";
    std::ofstream(root / "c.bin", std::ios::binary) << std::string("needle\0\0\x01", 9);
    std::ofstream(root / ".hidden" / "d.txt", std::ios::binary) << "needle";

    SearchQuery find;
    find.text = "needle";
    std::atomic<bool> cancel{false};
    SearchStats stats;
    std::vector<int> lines;
    SearchFolder(root, find, cancel, [&](const Match& match) {
        lines.push_back(match.line);
        return true;
    }, stats);
    EXPECT(lines.size() == 3 && stats.searched == 2 && stats.skipped == 1);
    cancel = true;
    lines.clear();
    SearchFolder(root, find, cancel, [&](const Match&) { return true; }, stats);
    EXPECT(lines.empty());
    fs::remove_all(root);

    return failures == 0 ? 0 : 1;
}
