// One open document: the editing control plus what is needed to save it.
#pragma once

#include <wx/stc/stc.h>

#include <functional>

#include "file_io.h"
#include "language.h"
#include "session.h"
#include "settings.h"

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
    void Apply(const Settings& settings);

    // What a later run needs to bring this tab back.
    simpletext::SessionTab Describe();
    // Brings back a tab with unsaved text.
    void Restore(const simpletext::SessionTab& saved);
    // Puts the caret and scroll position back.
    void RestoreView(const simpletext::SessionTab& saved);

    // Whether another program changed the file since it was read or written.
    bool ChangedOnDisk();
    // Takes the file as it is now as known, keeping this tab's text.
    void KeepMine();
    // Replaces the text with what was read from disk. Undo brings it back.
    void Reload(const simpletext::Document& doc);
    const wxString& Path() const { return path_; }  // empty if never named

    wxString DisplayName() const;
    int UntitledNumber() const { return untitledNumber_; }
    void SetUntitledNumber(int number) { untitledNumber_ = number; }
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
    bool differsFromDisk_ = false;  // unsaved in a way Undo cannot clear
    simpletext::FileStamp stamp_;
    wxFont font_;
    bool dark_ = false;
    wxString path_;
    int untitledNumber_;
    simpletext::Encoding encoding_ = simpletext::Encoding::Utf8;
    simpletext::Encoding savedEncoding_ = simpletext::Encoding::Utf8;
};

std::filesystem::path ToPath(const wxString& path);
simpletext::LineEnding PlatformLineEnding();
