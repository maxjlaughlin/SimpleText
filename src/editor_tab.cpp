#include "editor_tab.h"

#include <wx/filename.h>

#include <algorithm>
#include <string>

#include "highlight.h"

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
