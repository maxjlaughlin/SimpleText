// The editor's single window: menus, tabs and status bar.
#pragma once

#include <wx/aui/auibook.h>
#include <wx/fileconf.h>
#include <wx/filehistory.h>
#include <wx/frame.h>
#include <wx/snglinst.h>
#include <wx/timer.h>

#include <memory>
#include <vector>

#include "editor_tab.h"
#include "find_bar.h"
#include "search_panel.h"

class MainWindow : public wxFrame {
public:
    MainWindow();

    // Opens a command line argument: a path, optionally with :line:column.
    // A file that does not exist yet gets an empty tab under that name.
    void OpenArgument(const wxString& argument);
    void OpenFiles(const wxArrayString& paths);
    // Reopens what was open last time. Call once, before opening arguments.
    void RestoreSession();

private:
    struct ClosedTab {
        wxString path;
        int position;
    };

    void BuildMenus();
    void BuildTools(wxMenu* tools);
    void ShowSearch(bool show);
    void OpenMatch(const simpletext::Match& match);
    enum class Markup { Json, Xml };
    enum class Tool { Format, Minify, Validate };
    // Works on the selection, or the whole file if nothing is selected.
    void RunTool(Markup markup, Tool tool);
    void BuildEditCommands(wxMenu* edit, wxMenu* search);
    // The text field with the keyboard, if the editor does not have it.
    wxTextEntry* FocusedField() const;
    void GoToLine();
    void ShowCommandPalette();
    EditorTab* AddTab();
    EditorTab* Tab(size_t index) const;
    EditorTab* Current() const;
    int FindTab(const wxString& path) const;  // index, or wxNOT_FOUND

    // Shows the file, switching to its tab if it is already open.
    EditorTab* OpenFile(const wxString& path);
    void ChooseFiles();
    bool Save(EditorTab* tab);
    bool SaveAs(EditorTab* tab);
    bool WriteTo(EditorTab* tab, const wxString& path);
    // Offers to save unsaved changes. False means the user cancelled.
    bool ConfirmDiscard(EditorTab* tab);
    void CloseTab(EditorTab* tab);
    void ReopenClosedTab();
    void SwitchTab(bool forward);
    void Remember(const wxString& path);

    void UpdateTab(EditorTab* tab);  // tab label, and title if it is current
    void UpdateTitle();
    void UpdateStatus();

    bool Dark() const;  // whether the editor should use the dark theme
    void ApplyTheme();

    void OnClose(wxCloseEvent& event);

    // Only one running copy remembers its tabs, so copies cannot overwrite
    // each other's unsaved text.
    bool KeepsSession() const;
    // Writes the tabs out. False if the unsaved text is not safely stored.
    bool StoreSession();
    // Offers to reload the current tab if its file changed.
    void CheckDisk();
    void ApplySettings();
    void SaveSettings();
    void BuildViewCommands(wxMenu* view);

    wxAuiNotebook* tabs_ = nullptr;
    FindBar* find_ = nullptr;
    SearchPanel* search_ = nullptr;
    std::unique_ptr<wxFileConfig> config_;
    wxFileHistory recent_;
    Settings settings_;
    wxSingleInstanceChecker instance_;
    std::filesystem::path sessionFolder_;
    wxTimer backupTimer_;
    bool sessionChanged_ = false;
    bool askingAboutDisk_ = false;
    std::vector<ClosedTab> closed_;
    long theme_ = 0;  // 0 follows the system, 1 light, 2 dark
};
