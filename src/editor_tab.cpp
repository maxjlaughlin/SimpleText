#include "editor_tab.h"

#include <wx/filename.h>

#include <algorithm>
#include <string>

#include "highlight.h"
#include "line_tools.h"

namespace {
// Highlighting and folding make very large files sluggish.
constexpr int kMaxHighlightedBytes = 10 * 1024 * 1024;
}  // namespace

std::filesystem::path ToPath(const wxString& path) {
#ifdef __WINDOWS__
    return std::filesystem::path(path.ToStdWstring());
#else
    return std::filesystem::path(std::string(path.fn_str()));
#endif
}

simpletext::LineEnding PlatformLineEnding() {
#ifdef __WINDOWS__
    return simpletext::LineEnding::CRLF;
#else
    return simpletext::LineEnding::LF;
#endif
}

EditorTab::EditorTab(wxWindow* parent, int untitledNumber)
    : wxStyledTextCtrl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE),
      untitledNumber_(untitledNumber) {
    SetMarginType(0, wxSTC_MARGIN_NUMBER);
    SetScrollWidth(1);
    SetScrollWidthTracking(true);
    SetTabWidth(4);

    // Ctrl+click adds a cursor; Alt+drag selects a column.
    SetMultipleSelection(true);
    SetAdditionalSelectionTyping(true);
    SetMultiPaste(wxSTC_MULTIPASTE_EACH);
    SetVirtualSpaceOptions(wxSTC_VS_RECTANGULARSELECTION);

    Bind(wxEVT_STC_CHARADDED, [this](wxStyledTextEvent& event) {
        event.Skip();
        AutoIndent(event.GetKey());
    });

    simpletext::Document empty;
    empty.lineEnding = PlatformLineEnding();
    Load(empty);
    Restyle();
}

void EditorTab::SetPath(const wxString& path) {
    path_ = path;
    DetectLanguage();
}

void EditorTab::ChooseLanguage(simpletext::Language language) {
    languageChosen_ = true;
    language_ = language;
    Restyle();
}

void EditorTab::SetDark(bool dark) {
    if (dark == dark_) return;
    dark_ = dark;
    Restyle();
}

void EditorTab::DetectLanguage() {
    if (languageChosen_) return;
    const auto found = simpletext::DetectLanguage(
        wxFileName(path_).GetFullName().utf8_string(), GetLine(0).Left(200).utf8_string());
    if (found == language_) return;
    language_ = found;
    Restyle();
}

void EditorTab::Restyle() {
    const bool tooLarge = GetTextLength() > kMaxHighlightedBytes;
    ApplyHighlighting(*this, tooLarge ? simpletext::Language::PlainText : language_, dark_);
    UpdateLineNumberWidth();
}

void EditorTab::Load(const simpletext::Document& doc) {
    encoding_ = savedEncoding_ = doc.encoding;
    ClearAll();
    SetEOLMode(doc.lineEnding == simpletext::LineEnding::CRLF ? wxSTC_EOL_CRLF
               : doc.lineEnding == simpletext::LineEnding::CR ? wxSTC_EOL_CR
                                                              : wxSTC_EOL_LF);
    AddTextRaw(doc.text.data(), static_cast<int>(doc.text.size()));
    EmptyUndoBuffer();
    SetSavePoint();
    GotoPos(0);
    DetectLanguage();
    UpdateLineNumberWidth();
}

bool EditorTab::SaveTo(const wxString& newPath, std::string& error) {
    simpletext::Document doc;
    const wxCharBuffer text = GetTextRaw();
    doc.text.assign(text.data(), static_cast<size_t>(GetTextLength()));
    doc.encoding = encoding_;
    if (!simpletext::SaveDocument(ToPath(newPath), doc, error)) return false;

    SetPath(newPath);
    savedEncoding_ = encoding_;
    SetSavePoint();
    return true;
}

wxString EditorTab::DisplayName() const {
    if (!path_.empty()) return wxFileName(path_).GetFullName();
    if (untitledNumber_ <= 1) return "Untitled";
    return wxString::Format("Untitled %d", untitledNumber_);
}

bool EditorTab::IsModified() {
    return GetModify() || encoding_ != savedEncoding_;
}

bool EditorTab::IsPristine() {
    return path_.empty() && !IsModified() && GetTextLength() == 0 && !CanUndo();
}

void EditorTab::UpdateLineNumberWidth() {
    const int digits = std::max(3, static_cast<int>(std::to_string(GetLineCount()).size()));
    const int width = TextWidth(wxSTC_STYLE_LINENUMBER, wxString('9', digits + 1));
    if (width != GetMarginWidth(0)) SetMarginWidth(0, width);
}

void EditorTab::TransformLines(bool wholeFileIfNoSelection,
                               const std::function<std::string(const std::string&)>& change) {
    int start = GetSelectionStart();
    int end = GetSelectionEnd();
    if (start == end && wholeFileIfNoSelection) {
        start = 0;
        end = GetTextLength();
    } else {
        // A selection that stops at the start of a line does not include that line.
        int last = LineFromPosition(end);
        if (last > LineFromPosition(start) && end == PositionFromLine(last)) --last;
        start = PositionFromLine(LineFromPosition(start));
        end = last + 1 < GetLineCount() ? PositionFromLine(last + 1) : GetTextLength();
    }
    if (start == end) return;

    const wxCharBuffer raw = GetTextRangeRaw(start, end);
    const std::string before(raw.data(), static_cast<size_t>(end - start));
    const std::string after = change(before);
    if (after == before) return;  // leave the file unmodified

    const bool hadSelection = GetSelectionStart() != GetSelectionEnd();
    const int caret = GetCurrentPos();
    const int firstVisible = GetFirstVisibleLine();
    SetTargetStart(start);
    SetTargetEnd(end);
    ReplaceTargetRaw(after.data(), static_cast<int>(after.size()));
    if (hadSelection) {
        SetSelection(start, start + static_cast<int>(after.size()));
    } else {
        GotoPos(PositionBefore(PositionAfter(std::min(caret, GetTextLength()))));
    }
    SetFirstVisibleLine(firstVisible);
}

void EditorTab::SortLines() { TransformLines(true, simpletext::SortLines); }

void EditorTab::RemoveDuplicateLines() {
    TransformLines(true, simpletext::RemoveDuplicateLines);
}

void EditorTab::TrimTrailingWhitespace() {
    TransformLines(true, simpletext::TrimTrailingWhitespace);
}

void EditorTab::ConvertIndentation(bool tabs) {
    const int width = GetTabWidth();
    TransformLines(true, [tabs, width](const std::string& text) {
        return tabs ? simpletext::IndentWithTabs(text, width)
                    : simpletext::IndentWithSpaces(text, width);
    });
    SetUseTabs(tabs);  // new indentation should match
}

void EditorTab::ToggleComment() {
    const auto marks = simpletext::CommentsFor(language_);
    TransformLines(false, [marks](const std::string& text) {
        return simpletext::ToggleComment(text, marks.open, marks.close);
    });
}

void EditorTab::AddNextOccurrence() {
    if (GetSelectionEmpty()) {
        const int pos = GetCurrentPos();
        SetSelection(WordStartPosition(pos, true), WordEndPosition(pos, true));
        return;
    }
    SetSearchFlags(wxSTC_FIND_MATCHCASE);
    TargetWholeDocument();
    MultipleSelectAddNext();
    EnsureCaretVisible();
}

void EditorTab::CompleteWord() {
    const int pos = GetCurrentPos();
    const int start = WordStartPosition(pos, true);
    if (start == pos) return;
    const wxCharBuffer text = GetTextRaw();
    const auto words = simpletext::WordsStartingWith(
        std::string(text.data(), static_cast<size_t>(GetTextLength())),
        GetTextRange(start, pos).utf8_string(), 500);
    if (words.empty()) return;

    wxString list;
    for (const std::string& word : words) {
        if (!list.empty()) list += '\n';
        list += wxString::FromUTF8(word);
    }
    AutoCompSetSeparator('\n');
    AutoCompSetOrder(wxSTC_ORDER_PERFORMSORT);
    AutoCompShow(pos - start, list);
}

void EditorTab::HighlightBraces() {
    const auto brace = [this](int at) {
        const int c = at >= 0 && at < GetTextLength() ? GetCharAt(at) : 0;
        return c != 0 && std::string("()[]{}").find(static_cast<char>(c)) != std::string::npos;
    };
    const int pos = GetCurrentPos();
    const int at = brace(pos - 1) ? pos - 1 : brace(pos) ? pos : -1;
    if (at < 0) {
        BraceHighlight(wxSTC_INVALID_POSITION, wxSTC_INVALID_POSITION);
        return;
    }
    const int match = BraceMatch(at);
    if (match == wxSTC_INVALID_POSITION) {
        BraceBadLight(at);
    } else {
        BraceHighlight(at, match);
    }
}

// A new line starts with the same indentation as the one above it.
void EditorTab::AutoIndent(int character) {
    const int newline = GetEOLMode() == wxSTC_EOL_CR ? '\r' : '\n';
    if (character != newline || GetSelections() != 1) return;
    const int line = GetCurrentLine();
    if (line == 0) return;
    const wxString above = GetLine(line - 1);
    size_t length = 0;
    while (length < above.length() && (above[length] == ' ' || above[length] == '\t')) ++length;
    if (length > 0) ReplaceSelection(above.Left(length));
}
