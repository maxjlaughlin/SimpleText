#include <cstdio>

#include "language.h"

using simpletext::DetectLanguage;
using simpletext::Language;

static int failures = 0;

static void Expect(const char* name, const char* firstLine, Language wanted) {
    const Language got = DetectLanguage(name, firstLine);
    if (got == wanted) return;
    ++failures;
    std::printf("\"%s\" / \"%s\": got %s, wanted %s\n", name, firstLine,
                simpletext::kLanguageNames[static_cast<int>(got)],
                simpletext::kLanguageNames[static_cast<int>(wanted)]);
}

int main() {
    Expect("main.cpp", "", Language::Cpp);
    Expect("MAIN.CPP", "", Language::Cpp);
    Expect("a.b.py", "", Language::Python);
    Expect("Gemfile", "", Language::Ruby);
    Expect(".bashrc", "", Language::Shell);
    Expect("notes.txt", "", Language::PlainText);
    Expect("", "", Language::PlainText);
    Expect("py", "", Language::PlainText);  // a name, not an extension

    Expect("run", "#!/bin/sh", Language::Shell);
    Expect("run", "#!/usr/bin/python3.12", Language::Python);
    Expect("run", "#!/usr/bin/env node", Language::JavaScript);
    Expect("run", "#!/usr/bin/env -S ruby -w", Language::Ruby);
    Expect("run", "#!", Language::PlainText);
    Expect("run", "#!/usr/bin/env", Language::PlainText);
    Expect("data", "<?xml version=\"1.0\"?>", Language::Xml);
    Expect("page", "<!DOCTYPE html>", Language::Html);
    Expect("x.json", "#!/bin/sh", Language::Json);  // the name wins

    return failures == 0 ? 0 : 1;
}
