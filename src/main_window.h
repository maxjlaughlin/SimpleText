// The editor's single window.
#pragma once

#include <wx/frame.h>
#include <wx/stc/stc.h>

#include "file_io.h"

class MainWindow : public wxFrame {
public:
    MainWindow();

    // Replaces the current document with the file, reporting any failure.
    void OpenFile(const wxString& path);

private:
    void BuildMenus();
    void NewDocument();
    void ShowDocument(const simpletext::Document& doc);
    bool Save();
    bool SaveAs();
    bool WriteTo(const wxString& path);
    // Offers to save unsaved changes. False means the user cancelled.
    bool ConfirmDiscard();
    void UpdateTitle();
    void UpdateStatus();
    void UpdateLineNumberWidth();

    void OnClose(wxCloseEvent& event);

    wxStyledTextCtrl* editor_ = nullptr;
    wxString path_;  // empty until the document has a file
    bool hasBom_ = false;
};
