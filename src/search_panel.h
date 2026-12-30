// Find in files: the form, the results and the thread that searches.
#pragma once

#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/listbox.h>
#include <wx/panel.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#include <atomic>
#include <functional>
#include <thread>
#include <vector>

#include "find_in_files.h"

class SearchPanel : public wxPanel {
public:
    // open shows a match; close hides the panel.
    SearchPanel(wxWindow* parent, std::function<void(const simpletext::Match&)> open,
                std::function<void()> close);
    ~SearchPanel() override;

    // Fills in what is empty and takes the keyboard.
    void Open(const wxString& text, const wxString& folder);

private:
    void Start();
    void Stop();  // waits for the thread to finish
    void Add(std::vector<simpletext::Match> batch, int search);
    void Finish(simpletext::SearchStats stats, bool full, int search);

    std::function<void(const simpletext::Match&)> open_;
    wxTextCtrl* text_;
    wxTextCtrl* folder_;
    wxTextCtrl* filters_;
    wxCheckBox* matchCase_;
    wxCheckBox* wholeWord_;
    wxCheckBox* regex_;
    wxButton* search_;
    wxButton* cancel_;
    wxStaticText* status_;
    wxListBox* list_;

    std::vector<simpletext::Match> matches_;  // one per row
    std::filesystem::path root_;
    std::thread thread_;
    std::atomic<bool> stop_{false};
    int current_ = 0;  // results from earlier searches are ignored
};
