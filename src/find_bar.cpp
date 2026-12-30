#include "find_bar.h"

#include <wx/sizer.h>

FindBar::FindBar(wxWindow* parent, Tabs tabs) : wxPanel(parent), tabs_(std::move(tabs)) {
    const auto field = [this] {
        return new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, FromDIP(wxSize(240, -1)),
                              wxTE_PROCESS_ENTER);
    };
    find_ = field();
    replace_ = field();
    auto* next = new wxButton(this, wxID_ANY, "&Next");
    auto* previous = new wxButton(this, wxID_ANY, "Pre&vious");
    replaceButton_ = new wxButton(this, wxID_ANY, "Replace");
    replaceAllButton_ = new wxButton(this, wxID_ANY, "Replace All");
    auto* close = new wxButton(this, wxID_ANY, "Close");
    matchCase_ = new wxCheckBox(this, wxID_ANY, "Match case");
    wholeWord_ = new wxCheckBox(this, wxID_ANY, "Whole word");
    regex_ = new wxCheckBox(this, wxID_ANY, "Regular expression");
    allTabs_ = new wxCheckBox(this, wxID_ANY, "All open tabs");
    status_ = new wxStaticText(this, wxID_ANY, "");
    auto* findLabel = new wxStaticText(this, wxID_ANY, "Find:");
    replaceLabel_ = new wxStaticText(this, wxID_ANY, "Replace with:");

    const int gap = FromDIP(4);
    auto* grid = new wxFlexGridSizer(4, gap, gap);
    const auto centered = wxSizerFlags().CenterVertical();
    grid->Add(findLabel, centered);
    grid->Add(find_, centered);
    grid->Add(next, centered);
    grid->Add(previous, centered);
    grid->Add(replaceLabel_, centered);
    grid->Add(replace_, centered);
    grid->Add(replaceButton_, centered);
    grid->Add(replaceAllButton_, centered);

    auto* options = new wxBoxSizer(wxHORIZONTAL);
    for (wxCheckBox* box : {matchCase_, wholeWord_, regex_, allTabs_}) {
        options->Add(box, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(12)));
    }
    options->Add(status_, wxSizerFlags(1).CenterVertical());
    options->Add(close, centered);

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(grid, wxSizerFlags().Border(wxALL, gap));
    all->Add(options, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, gap));
    SetSizer(all);

    next->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { FindNext(true); });
    previous->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { FindNext(false); });
    replaceButton_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Replace(); });
    replaceAllButton_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ReplaceAll(); });
    close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });
    find_->Bind(wxEVT_TEXT_ENTER,
                [this](wxCommandEvent&) { FindNext(!wxGetKeyState(WXK_SHIFT)); });
    replace_->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) { Replace(); });
    Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) {
        if (event.GetKeyCode() == WXK_ESCAPE) {
            Close();
        } else {
            event.Skip();
        }
    });
}

void FindBar::Open(bool replace) {
    const wxString selected = Current()->GetSelectedText();
    if (!selected.empty() && selected.find_first_of("\r\n") == wxString::npos) {
        find_->ChangeValue(selected);
    }
    for (wxWindow* window : std::initializer_list<wxWindow*>{replaceLabel_, replace_,
                                                             replaceButton_, replaceAllButton_}) {
        window->Show(replace);
    }
    Report("");
    Show();
    Layout();
    GetParent()->Layout();
    find_->SetFocus();
    find_->SelectAll();
}

void FindBar::Close() {
    Hide();
    GetParent()->Layout();
    Current()->SetFocus();
}

int FindBar::Flags() const {
    int flags = 0;
    if (matchCase_->GetValue()) flags |= wxSTC_FIND_MATCHCASE;
    if (wholeWord_->GetValue()) flags |= wxSTC_FIND_WHOLEWORD;
    if (regex_->GetValue()) flags |= wxSTC_FIND_REGEXP | wxSTC_FIND_CXX11REGEX;
    return flags;
}

int FindBar::Search(wxStyledTextCtrl& editor, int from, int to) const {
    editor.SetSearchFlags(Flags());
    editor.SetTargetStart(from);
    editor.SetTargetEnd(to);  // a target that runs backwards searches backwards
    return editor.SearchInTarget(find_->GetValue());
}

void FindBar::FindNext(bool forward) {
    if (find_->GetValue().empty()) {
        Open(false);
        return;
    }
    Report("");
    const size_t count = tabs_.count();
    const size_t first = tabs_.current();
    const bool allTabs = allTabs_->GetValue();
    const size_t tabsToTry = allTabs ? count : 1;

    // The rest of this tab, then the other tabs, then this tab from the far end.
    for (size_t step = 0; step <= tabsToTry; ++step) {
        const size_t index = allTabs ? (first + (forward ? step : count - step % count)) % count
                                     : first;
        wxStyledTextCtrl& editor = *tabs_.editor(index);
        const int length = editor.GetTextLength();
        int from = forward ? 0 : length;
        if (step == 0) from = forward ? editor.GetSelectionEnd() : editor.GetSelectionStart();
        const int to = forward ? length : 0;

        editor.SetStatus(0);
        int found = Search(editor, from, to);
        // An empty match at the caret would be found again and again.
        if (found >= 0 && step == 0 && editor.GetTargetStart() == editor.GetTargetEnd() &&
            found == editor.GetCurrentPos()) {
            const int beyond = forward ? editor.PositionAfter(from) : editor.PositionBefore(from);
            found = beyond == from ? -1 : Search(editor, beyond, to);
        }
        if (regex_->GetValue() && editor.GetStatus() != 0) {
            Report("That regular expression is not valid.");
            return;
        }
        if (found < 0) continue;

        if (index != first) tabs_.select(index);
        const int start = editor.GetTargetStart();
        const int end = editor.GetTargetEnd();
        editor.EnsureVisibleEnforcePolicy(editor.LineFromPosition(start));
        editor.SetSelection(start, end);
        editor.EnsureCaretVisible();
        if (step == tabsToTry) Report("Wrapped around.");
        return;
    }
    Report("Not found.");
}

void FindBar::ReplaceTarget(wxStyledTextCtrl& editor) const {
    if (regex_->GetValue()) {
        editor.ReplaceTargetRE(replace_->GetValue());  // understands \1 to \9
    } else {
        editor.ReplaceTarget(replace_->GetValue());
    }
}

void FindBar::Replace() {
    if (find_->GetValue().empty()) return;
    wxStyledTextCtrl& editor = *Current();
    const int start = editor.GetSelectionStart();
    const int end = editor.GetSelectionEnd();
    // Replace only a selection that is itself a match; otherwise just find one.
    if (Search(editor, start, editor.GetTextLength()) == start && editor.GetTargetEnd() == end) {
        ReplaceTarget(editor);
        editor.GotoPos(editor.GetTargetEnd());
    }
    FindNext(true);
}

int FindBar::ReplaceAllIn(wxStyledTextCtrl& editor) {
    int replaced = 0;
    int from = 0;
    editor.BeginUndoAction();  // one Undo brings everything back
    while (from <= editor.GetTextLength()) {
        if (Search(editor, from, editor.GetTextLength()) < 0) break;
        const bool empty = editor.GetTargetStart() == editor.GetTargetEnd();
        ReplaceTarget(editor);
        ++replaced;
        from = editor.GetTargetEnd();
        if (empty) {  // step over a character, or the same place matches forever
            const int beyond = editor.PositionAfter(from);
            if (beyond == from) break;
            from = beyond;
        }
    }
    editor.EndUndoAction();
    return replaced;
}

void FindBar::ReplaceAll() {
    if (find_->GetValue().empty()) return;
    Report("");
    int replaced = 0, files = 0;
    const size_t first = allTabs_->GetValue() ? 0 : tabs_.current();
    const size_t last = allTabs_->GetValue() ? tabs_.count() : first + 1;
    for (size_t i = first; i < last; ++i) {
        wxStyledTextCtrl& editor = *tabs_.editor(i);
        editor.SetStatus(0);
        const int here = ReplaceAllIn(editor);
        if (regex_->GetValue() && editor.GetStatus() != 0) {
            Report("That regular expression is not valid.");
            return;
        }
        replaced += here;
        if (here > 0) ++files;
    }
    wxString message = wxString::Format("Replaced %d", replaced);
    if (allTabs_->GetValue()) message += wxString::Format(files == 1 ? " in %d tab" : " in %d tabs", files);
    Report(message + ".");
}
