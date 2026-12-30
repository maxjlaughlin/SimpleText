#include "main_window.h"

#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>

#include <algorithm>
#include <string>

namespace {

simpletext::LineEnding PlatformLineEnding() {
#ifdef __WINDOWS__
    return simpletext::LineEnding::CRLF;
#else
    return simpletext::LineEnding::LF;
#endif
}

int ToStc(simpletext::LineEnding ending) {
    switch (ending) {
        case simpletext::LineEnding::CRLF: return wxSTC_EOL_CRLF;
        case simpletext::LineEnding::CR: return wxSTC_EOL_CR;
        default: return wxSTC_EOL_LF;
    }
}

std::filesystem::path ToPath(const wxString& path) {
#ifdef __WINDOWS__
    return std::filesystem::path(path.ToStdWstring());
#else
    return std::filesystem::path(std::string(path.fn_str()));
#endif
}

}  // namespace

MainWindow::MainWindow() : wxFrame(nullptr, wxID_ANY, "SimpleText") {
    SetClientSize(FromDIP(wxSize(900, 650)));

    editor_ = new wxStyledTextCtrl(this, wxID_ANY);
    editor_->StyleSetFont(wxSTC_STYLE_DEFAULT, wxFont(wxFontInfo(11).Family(wxFONTFAMILY_TELETYPE)));
    editor_->StyleClearAll();
    editor_->SetMarginType(0, wxSTC_MARGIN_NUMBER);
    editor_->SetMarginWidth(1, 0);
    editor_->SetScrollWidth(1);
    editor_->SetScrollWidthTracking(true);
    editor_->SetTabWidth(4);

    BuildMenus();
    CreateStatusBar(3);
    const int widths[] = {-1, FromDIP(120), FromDIP(100)};
    SetStatusWidths(3, widths);

    editor_->Bind(wxEVT_STC_SAVEPOINTREACHED, [this](wxStyledTextEvent&) { UpdateTitle(); });
    editor_->Bind(wxEVT_STC_SAVEPOINTLEFT, [this](wxStyledTextEvent&) { UpdateTitle(); });
    editor_->Bind(wxEVT_STC_UPDATEUI, [this](wxStyledTextEvent&) { UpdateStatus(); });
    editor_->Bind(wxEVT_STC_CHANGE, [this](wxStyledTextEvent&) { UpdateLineNumberWidth(); });
    Bind(wxEVT_CLOSE_WINDOW, &MainWindow::OnClose, this);

    NewDocument();
}

void MainWindow::BuildMenus() {
    auto* file = new wxMenu;
    file->Append(wxID_NEW, "&New\tCtrl+N");
    file->Append(wxID_OPEN, "&Open...\tCtrl+O");
    file->AppendSeparator();
    file->Append(wxID_SAVE, "&Save\tCtrl+S");
    file->Append(wxID_SAVEAS, "Save &As...\tCtrl+Shift+S");
    file->AppendSeparator();
    file->Append(wxID_EXIT, "E&xit\tCtrl+Q");

    auto* edit = new wxMenu;
    edit->Append(wxID_UNDO, "&Undo\tCtrl+Z");
#ifdef __WINDOWS__
    edit->Append(wxID_REDO, "&Redo\tCtrl+Y");
#else
    edit->Append(wxID_REDO, "&Redo\tCtrl+Shift+Z");
#endif
    edit->AppendSeparator();
    edit->Append(wxID_CUT, "Cu&t\tCtrl+X");
    edit->Append(wxID_COPY, "&Copy\tCtrl+C");
    edit->Append(wxID_PASTE, "&Paste\tCtrl+V");
    edit->AppendSeparator();
    edit->Append(wxID_SELECTALL, "Select &All\tCtrl+A");

    auto* bar = new wxMenuBar;
    bar->Append(file, "&File");
    bar->Append(edit, "&Edit");
    SetMenuBar(bar);

    const auto on = [this](int id, auto action) {
        Bind(wxEVT_MENU, [action](wxCommandEvent&) { action(); }, id);
    };
    on(wxID_NEW, [this] { if (ConfirmDiscard()) NewDocument(); });
    on(wxID_OPEN, [this] {
        if (!ConfirmDiscard()) return;
        wxFileDialog dialog(this, "Open", "", "", wxFileSelectorDefaultWildcardStr,
                            wxFD_OPEN | wxFD_FILE_MUST_EXIST);
        if (dialog.ShowModal() == wxID_OK) OpenFile(dialog.GetPath());
    });
    on(wxID_SAVE, [this] { Save(); });
    on(wxID_SAVEAS, [this] { SaveAs(); });
    on(wxID_EXIT, [this] { Close(); });
    on(wxID_UNDO, [this] { editor_->Undo(); });
    on(wxID_REDO, [this] { editor_->Redo(); });
    on(wxID_CUT, [this] { editor_->Cut(); });
    on(wxID_COPY, [this] { editor_->Copy(); });
    on(wxID_PASTE, [this] { editor_->Paste(); });
    on(wxID_SELECTALL, [this] { editor_->SelectAll(); });
}

void MainWindow::NewDocument() {
    simpletext::Document doc;
    doc.lineEnding = PlatformLineEnding();
    path_.clear();
    ShowDocument(doc);
}

void MainWindow::OpenFile(const wxString& path) {
    wxFileName name(path);
    name.MakeAbsolute();

    simpletext::Document doc;
    doc.lineEnding = PlatformLineEnding();
    std::string error;
    if (!simpletext::LoadDocument(ToPath(name.GetFullPath()), doc, error)) {
        wxMessageBox("Could not open " + name.GetFullName() + ".\n\n" + wxString(error.c_str(), wxConvLocal),
                     "SimpleText", wxOK | wxICON_ERROR, this);
        return;
    }
    path_ = name.GetFullPath();
    ShowDocument(doc);
}

void MainWindow::ShowDocument(const simpletext::Document& doc) {
    hasBom_ = doc.hasBom;
    editor_->ClearAll();
    editor_->SetEOLMode(ToStc(doc.lineEnding));
    editor_->AddTextRaw(doc.text.data(), static_cast<int>(doc.text.size()));
    editor_->EmptyUndoBuffer();
    editor_->SetSavePoint();
    editor_->GotoPos(0);
    UpdateLineNumberWidth();
    UpdateTitle();
    UpdateStatus();
}

bool MainWindow::Save() {
    return path_.empty() ? SaveAs() : WriteTo(path_);
}

bool MainWindow::SaveAs() {
    wxFileName current(path_);
    wxFileDialog dialog(this, "Save As", current.GetPath(),
                        path_.empty() ? wxString("untitled.txt") : current.GetFullName(),
                        wxFileSelectorDefaultWildcardStr, wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    return dialog.ShowModal() == wxID_OK && WriteTo(dialog.GetPath());
}

bool MainWindow::WriteTo(const wxString& path) {
    simpletext::Document doc;
    const wxCharBuffer text = editor_->GetTextRaw();
    doc.text.assign(text.data(), static_cast<size_t>(editor_->GetTextLength()));
    doc.hasBom = hasBom_;

    std::string error;
    if (!simpletext::SaveDocument(ToPath(path), doc, error)) {
        wxMessageBox("Could not save " + wxFileName(path).GetFullName() + ".\n\n" +
                         wxString(error.c_str(), wxConvLocal),
                     "SimpleText", wxOK | wxICON_ERROR, this);
        return false;
    }
    path_ = path;
    editor_->SetSavePoint();
    UpdateTitle();
    return true;
}

bool MainWindow::ConfirmDiscard() {
    if (!editor_->GetModify()) return true;

    const wxString name = path_.empty() ? wxString("Untitled") : wxFileName(path_).GetFullName();
    wxMessageDialog dialog(this, "Save changes to " + name + "?", "SimpleText",
                           wxYES_NO | wxCANCEL | wxICON_WARNING);
    dialog.SetYesNoCancelLabels("&Save", "&Don't Save", "Cancel");
    switch (dialog.ShowModal()) {
        case wxID_YES: return Save();
        case wxID_NO: return true;
        default: return false;
    }
}

void MainWindow::UpdateTitle() {
    const wxString name = path_.empty() ? wxString("Untitled") : wxFileName(path_).GetFullName();
    const bool modified = editor_->GetModify();
#ifdef __WXOSX__
    OSXSetModified(modified);  // the dot in the close button
    SetTitle(name);
#else
    SetTitle((modified ? "*" : "") + name + " - SimpleText");
#endif
}

void MainWindow::UpdateStatus() {
    const int pos = editor_->GetCurrentPos();
    const int line = editor_->LineFromPosition(pos);
    const int column = editor_->GetColumn(pos);
    SetStatusText(wxString::Format("Line %d, Column %d", line + 1, column + 1), 0);
    SetStatusText(hasBom_ ? "UTF-8 with BOM" : "UTF-8", 1);
    const int eol = editor_->GetEOLMode();
    SetStatusText(eol == wxSTC_EOL_CRLF ? "CRLF" : eol == wxSTC_EOL_CR ? "CR" : "LF", 2);
}

void MainWindow::UpdateLineNumberWidth() {
    const int digits = std::max(3, static_cast<int>(std::to_string(editor_->GetLineCount()).size()));
    const int width = editor_->TextWidth(wxSTC_STYLE_LINENUMBER, wxString('9', digits + 1));
    if (width != editor_->GetMarginWidth(0)) editor_->SetMarginWidth(0, width);
}

void MainWindow::OnClose(wxCloseEvent& event) {
    if (event.CanVeto() && !ConfirmDiscard()) {
        event.Veto();
        return;
    }
    Destroy();
}
