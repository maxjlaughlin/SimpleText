// The find and replace strip under the tabs.
#pragma once

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/panel.h>
#include <wx/stattext.h>
#include <wx/stc/stc.h>
#include <wx/textctrl.h>

#include <functional>

class FindBar : public wxPanel {
public:
    struct Tabs {
        std::function<size_t()> count;
        std::function<size_t()> current;
        std::function<wxStyledTextCtrl*(size_t)> editor;
        std::function<void(size_t)> select;
    };

    FindBar(wxWindow* parent, Tabs tabs);

    // Shows the bar, taking the search text from a selection on one line.
    void Open(bool replace);
    void Close();
    // Also work while the bar is hidden, using the last search.
    void FindNext(bool forward);

private:
    int Flags() const;
    // Searches from one position towards another. Returns the match start or -1.
    int Search(wxStyledTextCtrl& editor, int from, int to) const;
    void Replace();
    void ReplaceAll();
    int ReplaceAllIn(wxStyledTextCtrl& editor);
    void ReplaceTarget(wxStyledTextCtrl& editor) const;
    wxStyledTextCtrl* Current() const { return tabs_.editor(tabs_.current()); }
    void Report(const wxString& message) { status_->SetLabel(message); }

    Tabs tabs_;
    wxTextCtrl* find_;
    wxTextCtrl* replace_;
    wxCheckBox* matchCase_;
    wxCheckBox* wholeWord_;
    wxCheckBox* regex_;
    wxCheckBox* allTabs_;
    wxStaticText* status_;
    wxStaticText* replaceLabel_;
    wxButton* replaceButton_;
    wxButton* replaceAllButton_;
};
