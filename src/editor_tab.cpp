#include "editor_tab.h"

#include <wx/filename.h>

#include <algorithm>
#include <string>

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
    StyleSetFont(wxSTC_STYLE_DEFAULT, wxFont(wxFontInfo(11).Family(wxFONTFAMILY_TELETYPE)));
    StyleClearAll();
    SetMarginType(0, wxSTC_MARGIN_NUMBER);
    SetMarginWidth(1, 0);
    SetScrollWidth(1);
    SetScrollWidthTracking(true);
    SetTabWidth(4);

    simpletext::Document empty;
    empty.lineEnding = PlatformLineEnding();
    Load(empty);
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
    UpdateLineNumberWidth();
}

bool EditorTab::SaveTo(const wxString& newPath, std::string& error) {
    simpletext::Document doc;
    const wxCharBuffer text = GetTextRaw();
    doc.text.assign(text.data(), static_cast<size_t>(GetTextLength()));
    doc.encoding = encoding_;
    if (!simpletext::SaveDocument(ToPath(newPath), doc, error)) return false;

    path_ = newPath;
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
