#include "language.h"

#include <cctype>

namespace simpletext {
namespace {

struct Match {
    const char* text;
    Language language;
};

constexpr Match kExtensions[] = {
    {"bat", Language::Batch},      {"cmd", Language::Batch},
    {"c", Language::C},            {"cs", Language::CSharp},
    {"cc", Language::Cpp},         {"cpp", Language::Cpp},
    {"cxx", Language::Cpp},        {"h", Language::Cpp},
    {"hh", Language::Cpp},         {"hpp", Language::Cpp},
    {"hxx", Language::Cpp},        {"css", Language::Css},
    {"go", Language::Go},          {"htm", Language::Html},
    {"html", Language::Html},      {"java", Language::Java},
    {"js", Language::JavaScript},  {"cjs", Language::JavaScript},
    {"mjs", Language::JavaScript}, {"jsx", Language::JavaScript},
    {"json", Language::Json},      {"jsonc", Language::Json},
    {"md", Language::Markdown},    {"markdown", Language::Markdown},
    {"php", Language::Php},        {"ps1", Language::PowerShell},
    {"psm1", Language::PowerShell}, {"psd1", Language::PowerShell},
    {"py", Language::Python},      {"pyw", Language::Python},
    {"rb", Language::Ruby},        {"rs", Language::Rust},
    {"sh", Language::Shell},       {"bash", Language::Shell},
    {"zsh", Language::Shell},      {"sql", Language::Sql},
    {"swift", Language::Swift},    {"toml", Language::Toml},
    {"ts", Language::TypeScript},  {"tsx", Language::TypeScript},
    {"xml", Language::Xml},        {"xsd", Language::Xml},
    {"xsl", Language::Xml},        {"svg", Language::Xml},
    {"plist", Language::Xml},      {"vcxproj", Language::Xml},
    {"yaml", Language::Yaml},      {"yml", Language::Yaml},
};

constexpr Match kFileNames[] = {
    {"gemfile", Language::Ruby},   {"rakefile", Language::Ruby},
    {".bashrc", Language::Shell},  {".bash_profile", Language::Shell},
    {".profile", Language::Shell}, {".zshrc", Language::Shell},
};

// The program named on a "#!" line, without any version number.
constexpr Match kInterpreters[] = {
    {"sh", Language::Shell},        {"bash", Language::Shell},
    {"zsh", Language::Shell},       {"dash", Language::Shell},
    {"python", Language::Python},   {"ruby", Language::Ruby},
    {"node", Language::JavaScript}, {"php", Language::Php},
    {"pwsh", Language::PowerShell},
};

std::string Lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

template <size_t N>
Language Find(const Match (&table)[N], const std::string& text) {
    for (const Match& match : table) {
        if (text == match.text) return match.language;
    }
    return Language::PlainText;
}

std::string Interpreter(const std::string& line) {
    // "#!/usr/bin/python3" or "#!/usr/bin/env -S node --flag"
    size_t at = 2;
    const auto word = [&] {
        while (at < line.size() && std::isspace(static_cast<unsigned char>(line[at]))) ++at;
        const size_t start = at;
        while (at < line.size() && !std::isspace(static_cast<unsigned char>(line[at]))) ++at;
        return line.substr(start, at - start);
    };
    const auto base = [](const std::string& path) { return path.substr(path.rfind('/') + 1); };

    std::string name = base(word());
    if (name == "env") {
        do {
            name = word();
        } while (!name.empty() && (name[0] == '-' || name.find('=') != std::string::npos));
        name = base(name);
    }
    while (!name.empty() &&
           (std::isdigit(static_cast<unsigned char>(name.back())) || name.back() == '.')) {
        name.pop_back();
    }
    return name;
}

}  // namespace

CommentMarks CommentsFor(Language language) {
    switch (language) {
        case Language::PlainText:
        case Language::Json: return {"", ""};
        case Language::Batch: return {"REM", ""};
        case Language::Css: return {"/*", "*/"};
        case Language::Html:
        case Language::Markdown:
        case Language::Xml: return {"<!--", "-->"};
        case Language::PowerShell:
        case Language::Python:
        case Language::Ruby:
        case Language::Shell:
        case Language::Toml:
        case Language::Yaml: return {"#", ""};
        case Language::Sql: return {"--", ""};
        default: return {"//", ""};
    }
}

Language DetectLanguage(const std::string& fileName, const std::string& firstLine) {
    const std::string name = Lower(fileName);
    Language language = Find(kFileNames, name);
    if (language != Language::PlainText) return language;

    const size_t dot = name.rfind('.');
    if (dot != std::string::npos) {
        language = Find(kExtensions, name.substr(dot + 1));
        if (language != Language::PlainText) return language;
    }

    if (firstLine.compare(0, 2, "#!") == 0) return Find(kInterpreters, Interpreter(firstLine));
    const std::string start = Lower(firstLine.substr(0, 14));
    if (start.compare(0, 5, "<?xml") == 0) return Language::Xml;
    if (start.compare(0, 5, "<?php") == 0) return Language::Php;
    if (start == "<!doctype html" || start.compare(0, 5, "<html") == 0) return Language::Html;
    return Language::PlainText;
}

}  // namespace simpletext
