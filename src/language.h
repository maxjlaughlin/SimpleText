// Which programming language a file is written in. No wxWidgets here.
#pragma once

#include <string>

namespace simpletext {

// The order matches kLanguageNames and the View > Language menu.
enum class Language {
    PlainText, Batch, C, CSharp, Cpp, Css, Go, Html, Java, JavaScript, Json, Markdown, Php,
    PowerShell, Python, Ruby, Rust, Shell, Sql, Swift, Toml, TypeScript, Xml, Yaml,
};

inline constexpr const char* kLanguageNames[] = {
    "Plain text", "Batch", "C",  "C#",         "C++",  "CSS",    "Go",   "HTML",
    "Java",       "JavaScript", "JSON",       "Markdown", "PHP", "PowerShell",
    "Python",     "Ruby",       "Rust",       "Shell",    "SQL", "Swift",
    "TOML",       "TypeScript", "XML",        "YAML"};
inline constexpr int kLanguageCount =
    static_cast<int>(sizeof(kLanguageNames) / sizeof(*kLanguageNames));
static_assert(kLanguageCount == static_cast<int>(Language::Yaml) + 1);

// Goes by the file name, then by the first line (a "#!" line or a document
// declaration). fileName has no folder part and may be empty.
Language DetectLanguage(const std::string& fileName, const std::string& firstLine);

// What starts and ends a comment. open is empty if the language has none, and
// close is empty for comments that run to the end of the line.
struct CommentMarks {
    const char* open;
    const char* close;
};
CommentMarks CommentsFor(Language language);

}  // namespace simpletext
