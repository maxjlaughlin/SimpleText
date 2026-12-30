// One open document: the editing control plus what is needed to save it.
#pragma once

#include <wx/stc/stc.h>

#include <functional>

#include "file_io.h"
#include "language.h"

class EditorTab : public wxStyledTextCtrl {
public:
    EditorTab(wxWindow* parent, int untitledNumber);

    void Load(const simpletext::Document& doc);
    // Writes to newPath and, on success, adopts it.
    bool SaveTo(const wxString& newPath, std::string& error);

    void SetEncoding(simpletext::Encoding encoding) { encoding_ = encoding; }
    simpletext::Encoding Encoding() const { return encoding_; }
    void SetPath(const wxString& path);

    // A language chosen by hand stays; otherwise it follows the file.
    void ChooseLanguage(simpletext::Language language);
    simpletext::Language Language() const { return language_; }
    void SetDark(bool dark);
    const wxString& Path() const { return path_; }  // empty if never named

    wxString DisplayName() const;
    int UntitledNumber() const { return untitledNumber_; }
    bool IsModified();
    // An untouched Untitled tab, which opening a file may take over.
    bool IsPristine();

    void UpdateLineNumberWidth();

    // These act on the selected lines, or the whole file if nothing is selected.
    void SortLines();
    void RemoveDuplicateLines();
    void TrimTrailingWhitespace();
    void ConvertIndentation(bool tabs);
    // Acts on the selected lines, or the line with the caret.
    void ToggleComment();
    void AddNextOccurrence();
    // Offers words from this file that complete the one before the caret.
    void CompleteWord();
    void HighlightBraces();

private:
    void DetectLanguage();
    void TransformLines(bool wholeFileIfNoSelection,
                        const std::function<std::string(const std::string&)>& change);
    void AutoIndent(int character);
    void Restyle();

    simpletext::Language language_ = simpletext::Language::PlainText;
    bool languageChosen_ = false;
    bool dark_ = false;
    wxString path_;
    int untitledNumber_;
    simpletext::Encoding encoding_ = simpletext::Encoding::Utf8;
    simpletext::Encoding savedEncoding_ = simpletext::Encoding::Utf8;
};

std::filesystem::path ToPath(const wxString& path);
simpletext::LineEnding PlatformLineEnding();
