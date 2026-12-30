#include "main_window.h"

#include <wx/dnd.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/iconbndl.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/settings.h>
#include <wx/stdpaths.h>
#include <wx/textdlg.h>

#include <functional>
#include <string>

#include "command_palette.h"
#include "json_tools.h"
#include "xml_check.h"
#include "xml_format.h"
#include "file_argument.h"

namespace {

enum {
    ID_REOPEN = wxID_HIGHEST + 1,
    ID_NEXT_TAB,
    ID_PREVIOUS_TAB,
    ID_CLEAR_RECENT,
    ID_EOL_CRLF,  // the three line ending ids stay together
    ID_EOL_LF,
    ID_EOL_CR,
    ID_THEME_SYSTEM,  // the three theme ids stay together
    ID_THEME_LIGHT,
    ID_THEME_DARK,
    ID_FIND,
    ID_REPLACE,
    ID_FIND_NEXT,
    ID_FIND_PREVIOUS,
    ID_GO_TO_LINE,
    ID_PALETTE,
    ID_DUPLICATE,
    ID_MOVE_UP,
    ID_MOVE_DOWN,
    ID_DELETE_LINE,
    ID_SORT,
    ID_UNIQUE,
    ID_TRIM,
    ID_UPPERCASE,
    ID_LOWERCASE,
    ID_TO_SPACES,
    ID_TO_TABS,
    ID_COMMENT,
    ID_NEXT_OCCURRENCE,
    ID_COMPLETE,
    ID_WORD_WRAP,
    ID_WHITESPACE,
    ID_ZOOM_IN,
    ID_ZOOM_OUT,
    ID_ZOOM_RESET,
    ID_FIND_IN_FILES,
    ID_JSON_FORMAT,  // each group: format, minify, validate
    ID_JSON_MINIFY,
    ID_JSON_VALIDATE,
    ID_XML_FORMAT,
    ID_XML_MINIFY,
    ID_XML_VALIDATE,
    ID_ENCODING,                    // one id per simpletext::Encoding, in order
    ID_LANGUAGE = ID_ENCODING + 100,  // one id per simpletext::Language, in order
};

constexpr const char* kEncodingNames[] = {
    "UTF-8",    "UTF-8 with BOM", "UTF-16 LE with BOM", "UTF-16 BE with BOM",
    "UTF-16 LE", "UTF-16 BE",     "Windows-1252"};
constexpr int kEncodingCount = static_cast<int>(sizeof(kEncodingNames) / sizeof(*kEncodingNames));

constexpr size_t kMaxClosedTabs = 20;
constexpr int kBackupMilliseconds = 3000;

// Opens dropped files, and keeps the editor's own dragging of text working.
class DropTarget : public wxDropTarget {
public:
    DropTarget(wxStyledTextCtrl* editor, std::function<void(const wxArrayString&)> open)
        : editor_(editor), open_(std::move(open)) {
        data_ = new wxDataObjectComposite;
        files_ = new wxFileDataObject;
        text_ = new wxTextDataObject;
        data_->Add(files_, true);
        data_->Add(text_);
        SetDataObject(data_);
    }

    wxDragResult OnEnter(wxCoord x, wxCoord y, wxDragResult def) override {
        return editor_->DoDragEnter(x, y, def);
    }
    wxDragResult OnDragOver(wxCoord x, wxCoord y, wxDragResult def) override {
        return editor_->DoDragOver(x, y, def);
    }
    void OnLeave() override { editor_->DoDragLeave(); }

    wxDragResult OnData(wxCoord x, wxCoord y, wxDragResult def) override {
        if (!GetData()) return wxDragNone;
        if (data_->GetReceivedFormat() == wxDataFormat(wxDF_FILENAME)) {
            editor_->DoDragLeave();
            open_(files_->GetFilenames());
            return wxDragCopy;
        }
        return editor_->DoDropText(x, y, text_->GetText()) ? def : wxDragNone;
    }

private:
    wxStyledTextCtrl* editor_;
    std::function<void(const wxArrayString&)> open_;
    wxDataObjectComposite* data_;
    wxFileDataObject* files_;
    wxTextDataObject* text_;
};

wxString Absolute(const wxString& path) {
    wxFileName name(path);
    name.MakeAbsolute();
    return name.GetFullPath();
}

}  // namespace

MainWindow::MainWindow() : wxFrame(nullptr, wxID_ANY, "SimpleText") {
    SetClientSize(FromDIP(wxSize(900, 650)));
#ifdef __WINDOWS__
    SetIcons(wxIconBundle("appicon", static_cast<WXHINSTANCE>(nullptr)));
#endif

    // Settings live in one plain text file in the user's data folder.
    const wxString dir = wxStandardPaths::Get().GetUserDataDir();
    if (!wxFileName::DirExists(dir)) wxFileName::Mkdir(dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
    config_ = std::make_unique<wxFileConfig>("SimpleText", "",
                                             wxFileName(dir, "settings.ini").GetFullPath(), "",
                                             wxCONFIG_USE_LOCAL_FILE);
    config_->SetExpandEnvVars(false);  // "$" and "%" are legal in file names
    theme_ = config_->ReadLong("/theme", 0);
    if (theme_ < 0 || theme_ > 2) theme_ = 0;

    settings_.Load(*config_);
    sessionFolder_ = ToPath(wxFileName(dir, "session").GetFullPath());
    instance_.Create("SimpleText-" + wxGetUserId());

    CreateStatusBar(4);
    const int widths[] = {-1, FromDIP(100), FromDIP(150), FromDIP(70)};
    SetStatusWidths(4, widths);

    tabs_ = new wxAuiNotebook(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                              wxAUI_NB_TOP | wxAUI_NB_TAB_MOVE | wxAUI_NB_SCROLL_BUTTONS |
                                  wxAUI_NB_CLOSE_ON_ALL_TABS | wxAUI_NB_MIDDLE_CLICK_CLOSE);
    find_ = new FindBar(this, {[this] { return tabs_->GetPageCount(); },
                               [this] { return static_cast<size_t>(tabs_->GetSelection()); },
                               [this](size_t i) { return Tab(i); },
                               [this](size_t i) { tabs_->SetSelection(i); }});
    find_->Hide();
    auto* layout = new wxBoxSizer(wxVERTICAL);
    layout->Add(tabs_, wxSizerFlags(1).Expand());
    layout->Add(find_, wxSizerFlags().Expand());
    search_ = new SearchPanel(this, [this](const simpletext::Match& match) { OpenMatch(match); },
                             [this] { ShowSearch(false); });
    search_->Hide();
    layout->Add(search_, wxSizerFlags().Expand());
    SetSizer(layout);
    BuildMenus();

    tabs_->Bind(wxEVT_AUINOTEBOOK_PAGE_CHANGED, [this](wxAuiNotebookEvent& event) {
        event.Skip();
        UpdateTitle();
        UpdateStatus();
        sessionChanged_ = true;
        CallAfter([this] { CheckDisk(); });
    });
    tabs_->Bind(wxEVT_AUINOTEBOOK_PAGE_CLOSE, [this](wxAuiNotebookEvent& event) {
        // Close it ourselves, after the notebook has finished with the click.
        const int index = event.GetSelection();
        event.Veto();
        if (index == wxNOT_FOUND) return;
        EditorTab* tab = Tab(index);
        CallAfter([this, tab] { CloseTab(tab); });
    });
    Bind(wxEVT_CLOSE_WINDOW, &MainWindow::OnClose, this);
    // Menu shortcuts using Tab are unreliable (GTK moves the focus instead), so
    // catch the key before the focused control sees it.
    Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) {
        if (event.GetKeyCode() == WXK_TAB && event.RawControlDown() && !event.AltDown()) {
            SwitchTab(!event.ShiftDown());
        } else {
            event.Skip();
        }
    });

    AddTab();

    Bind(wxEVT_ACTIVATE, [this](wxActivateEvent& event) {
        event.Skip();
        if (event.GetActive()) CallAfter([this] { CheckDisk(); });
    });
    // Shutting down or logging off does not go through the close button.
    Bind(wxEVT_END_SESSION, [this](wxCloseEvent& event) {
        event.Skip();
        if (KeepsSession()) StoreSession();
    });
    // Unsaved text is copied aside every few seconds, in case of a crash.
    backupTimer_.SetOwner(this);
    Bind(wxEVT_TIMER, [this](wxTimerEvent&) {
        if (sessionChanged_ && KeepsSession()) StoreSession();
    });
    backupTimer_.Start(kBackupMilliseconds);

    Bind(wxEVT_SYS_COLOUR_CHANGED, [this](wxSysColourChangedEvent& event) {
        event.Skip();
        ApplyTheme();
    });
}

bool MainWindow::Dark() const {
    if (theme_ != 0) return theme_ == 2;
    return wxSystemSettings::GetAppearance().AreAppsDark();
}

void MainWindow::ApplyTheme() {
    for (size_t i = 0; i < tabs_->GetPageCount(); ++i) Tab(i)->SetDark(Dark());
}

void MainWindow::BuildMenus() {
    auto* recent = new wxMenu;
    recent->Append(ID_CLEAR_RECENT, "&Clear Recent Files");

    auto* file = new wxMenu;
    file->Append(wxID_NEW, "&New\tCtrl+N");
    file->Append(wxID_OPEN, "&Open...\tCtrl+O");
    file->AppendSubMenu(recent, "Open &Recent");
    file->AppendSeparator();
    file->Append(wxID_SAVE, "&Save\tCtrl+S");
    file->Append(wxID_SAVEAS, "Save &As...\tCtrl+Shift+S");
    file->AppendSeparator();
    file->Append(wxID_CLOSE, "&Close Tab\tCtrl+W");
    file->Append(ID_REOPEN, "Reopen Closed &Tab\tCtrl+Shift+T");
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
    edit->AppendSeparator();
    edit->Append(wxID_PREFERENCES, "Se&ttings...\tCtrl+,");
    auto* search = new wxMenu;
    BuildEditCommands(edit, search);

    auto* format = new wxMenu;
    format->AppendRadioItem(ID_EOL_CRLF, "Windows line endings (CRLF)");
    format->AppendRadioItem(ID_EOL_LF, "Unix and Mac line endings (LF)");
    format->AppendRadioItem(ID_EOL_CR, "Classic Mac line endings (CR)");
    format->AppendSeparator();
    for (int i = 0; i < kEncodingCount; ++i) {
        format->AppendRadioItem(ID_ENCODING + i, kEncodingNames[i]);
    }

    auto* language = new wxMenu;
    for (int i = 0; i < simpletext::kLanguageCount; ++i) {
        language->AppendRadioItem(ID_LANGUAGE + i, simpletext::kLanguageNames[i]);
    }
    auto* theme = new wxMenu;
    theme->AppendRadioItem(ID_THEME_SYSTEM, "&Follow System");
    theme->AppendRadioItem(ID_THEME_LIGHT, "&Light");
    theme->AppendRadioItem(ID_THEME_DARK, "&Dark");
    theme->Check(ID_THEME_SYSTEM + static_cast<int>(theme_), true);
    auto* display = new wxMenu;
    display->AppendSubMenu(language, "&Language");
    display->AppendSubMenu(theme, "&Theme");
    BuildViewCommands(display);

    // RawCtrl is the Control key even on a Mac, where Cmd+Tab switches apps.
    auto* view = new wxMenu;
    view->Append(ID_NEXT_TAB, "&Next Tab\tRawCtrl+Tab");
    view->Append(ID_PREVIOUS_TAB, "&Previous Tab\tRawCtrl+Shift+Tab");

    auto* bar = new wxMenuBar;
    bar->Append(file, "&File");
    bar->Append(edit, "&Edit");
    bar->Append(search, "&Search");
    bar->Append(format, "F&ormat");
    bar->Append(display, "&View");
    bar->Append(view, "&Tabs");
    auto* tools = new wxMenu;
    BuildTools(tools);
    bar->Insert(bar->GetMenuCount() - 1, tools, "To&ols");
    SetMenuBar(bar);

    recent_.UseMenu(recent);
    recent_.Load(*config_);

    const auto on = [this](int id, auto action) {
        Bind(wxEVT_MENU, [action](wxCommandEvent&) { action(); }, id);
    };
    on(wxID_NEW, [this] { AddTab(); });
    on(wxID_OPEN, [this] { ChooseFiles(); });
    on(wxID_SAVE, [this] { Save(Current()); });
    on(wxID_SAVEAS, [this] { SaveAs(Current()); });
    on(wxID_CLOSE, [this] { CloseTab(Current()); });
    on(ID_REOPEN, [this] { ReopenClosedTab(); });
    on(wxID_EXIT, [this] { Close(); });
    on(wxID_UNDO, [this] {
        if (wxTextEntry* field = FocusedField()) {
            field->Undo();
        } else {
            Current()->Undo();
        }
    });
    on(wxID_REDO, [this] {
        if (wxTextEntry* field = FocusedField()) {
            field->Redo();
        } else {
            Current()->Redo();
        }
    });
    on(wxID_CUT, [this] {
        if (wxTextEntry* field = FocusedField()) {
            field->Cut();
        } else {
            Current()->Cut();
        }
    });
    on(wxID_COPY, [this] {
        if (wxTextEntry* field = FocusedField()) {
            field->Copy();
        } else {
            Current()->Copy();
        }
    });
    on(wxID_PASTE, [this] {
        if (wxTextEntry* field = FocusedField()) {
            field->Paste();
        } else {
            Current()->Paste();
        }
    });
    on(wxID_SELECTALL, [this] {
        if (wxTextEntry* field = FocusedField()) {
            field->SelectAll();
        } else {
            Current()->SelectAll();
        }
    });
    on(ID_NEXT_TAB, [this] { SwitchTab(true); });
    on(ID_PREVIOUS_TAB, [this] { SwitchTab(false); });
    on(ID_CLEAR_RECENT, [this] {
        while (recent_.GetCount() > 0) recent_.RemoveFileFromHistory(0);
        recent_.Save(*config_);
        config_->Flush();
    });

    const std::pair<int, int> endings[] = {
        {ID_EOL_CRLF, wxSTC_EOL_CRLF}, {ID_EOL_LF, wxSTC_EOL_LF}, {ID_EOL_CR, wxSTC_EOL_CR}};
    for (const auto& [id, mode] : endings) {
        on(id, [this, mode = mode] {
            Current()->SetEOLMode(mode);
            Current()->ConvertEOLs(mode);
            UpdateStatus();
        });
    }
    for (int i = 0; i < kEncodingCount; ++i) {
        on(ID_ENCODING + i, [this, i] {
            Current()->SetEncoding(static_cast<simpletext::Encoding>(i));
            UpdateTab(Current());
            UpdateStatus();
        });
    }

    for (int i = 0; i < simpletext::kLanguageCount; ++i) {
        on(ID_LANGUAGE + i, [this, i] {
            Current()->ChooseLanguage(static_cast<simpletext::Language>(i));
            UpdateStatus();
        });
    }
    for (int i = 0; i < 3; ++i) {
        on(ID_THEME_SYSTEM + i, [this, i] {
            theme_ = i;
            GetMenuBar()->Check(ID_THEME_SYSTEM + i, true);
            config_->Write("/theme", theme_);
            config_->Flush();
            ApplyTheme();
        });
    }

    Bind(
        wxEVT_MENU,
        [this](wxCommandEvent& event) {
            const size_t index = static_cast<size_t>(event.GetId() - recent_.GetBaseId());
            if (index >= recent_.GetCount()) return;
            const wxString path = recent_.GetHistoryFile(index);
            if (!wxFileName::FileExists(path)) {
                recent_.RemoveFileFromHistory(index);
                recent_.Save(*config_);
                config_->Flush();
                wxMessageBox(path + "\n\nThis file no longer exists.", "SimpleText",
                             wxOK | wxICON_INFORMATION, this);
                return;
            }
            OpenFile(path);
        },
        recent_.GetBaseId(), recent_.GetBaseId() + recent_.GetMaxFiles() - 1);
}

void MainWindow::BuildEditCommands(wxMenu* edit, wxMenu* search) {
    // Cmd+H hides the app on a Mac, and Cmd+G means "find next" there.
#ifdef __WXOSX__
    const char* const replaceKey = "\tCtrl+Alt+F";
    const char* const nextKey = "\tCtrl+G";
    const char* const previousKey = "\tCtrl+Shift+G";
    const char* const lineKey = "\tCtrl+L";
#else
    const char* const replaceKey = "\tCtrl+H";
    const char* const nextKey = "\tF3";
    const char* const previousKey = "\tShift+F3";
    const char* const lineKey = "\tCtrl+G";
#endif
    search->Append(ID_FIND, "&Find...\tCtrl+F");
    search->Append(ID_REPLACE, wxString("&Replace...") + replaceKey);
    search->Append(ID_FIND_NEXT, wxString("Find &Next") + nextKey);
    search->Append(ID_FIND_PREVIOUS, wxString("Find &Previous") + previousKey);
    search->AppendSeparator();
    search->Append(ID_GO_TO_LINE, wxString("&Go to Line...") + lineKey);
    search->Append(ID_PALETTE, "&Command Palette...\tCtrl+Shift+P");

    auto* lines = new wxMenu;
    lines->Append(ID_DUPLICATE, "&Duplicate\tCtrl+D");
    lines->Append(ID_MOVE_UP, "Move &Up\tAlt+Up");
    lines->Append(ID_MOVE_DOWN, "Move Do&wn\tAlt+Down");
    lines->Append(ID_DELETE_LINE, "De&lete\tCtrl+Shift+K");
    lines->AppendSeparator();
    lines->Append(ID_SORT, "&Sort");
    lines->Append(ID_UNIQUE, "&Remove Duplicates");
    lines->Append(ID_TRIM, "&Trim Trailing Whitespace");
    lines->AppendSeparator();
    lines->Append(ID_TO_SPACES, "Indent with S&paces");
    lines->Append(ID_TO_TABS, "Indent with T&abs");

    edit->AppendSeparator();
    edit->AppendSubMenu(lines, "&Lines");
    edit->Append(ID_UPPERCASE, "UPPERCASE\tCtrl+Shift+U");
    edit->Append(ID_LOWERCASE, "lowercase\tCtrl+U");
    edit->Append(ID_COMMENT, "Toggle Co&mment\tCtrl+/");
    edit->Append(ID_NEXT_OCCURRENCE, "Add Next &Occurrence\tCtrl+Shift+D");
    edit->Append(ID_COMPLETE, "Complete &Word\tRawCtrl+Space");

    const auto on = [this](int id, auto action) {
        Bind(wxEVT_MENU, [action](wxCommandEvent&) { action(); }, id);
    };
    on(ID_FIND, [this] { find_->Open(false); });
    on(ID_REPLACE, [this] { find_->Open(true); });
    on(ID_FIND_NEXT, [this] { find_->FindNext(true); });
    on(ID_FIND_PREVIOUS, [this] { find_->FindNext(false); });
    on(ID_GO_TO_LINE, [this] { GoToLine(); });
    on(ID_PALETTE, [this] { ShowCommandPalette(); });
    // These change the text, so they must not fire while typing in the find bar.
    const auto onText = [this, on](int id, auto action) {
        on(id, [this, action] {
            if (!FocusedField()) action(Current());
        });
    };
    onText(ID_DUPLICATE, [](EditorTab* tab) { tab->SelectionDuplicate(); });
    onText(ID_MOVE_UP, [](EditorTab* tab) { tab->MoveSelectedLinesUp(); });
    onText(ID_MOVE_DOWN, [](EditorTab* tab) { tab->MoveSelectedLinesDown(); });
    onText(ID_DELETE_LINE, [](EditorTab* tab) { tab->LineDelete(); });
    onText(ID_SORT, [](EditorTab* tab) { tab->SortLines(); });
    onText(ID_UNIQUE, [](EditorTab* tab) { tab->RemoveDuplicateLines(); });
    onText(ID_TRIM, [](EditorTab* tab) { tab->TrimTrailingWhitespace(); });
    onText(ID_TO_SPACES, [](EditorTab* tab) { tab->ConvertIndentation(false); });
    onText(ID_TO_TABS, [](EditorTab* tab) { tab->ConvertIndentation(true); });
    onText(ID_UPPERCASE, [](EditorTab* tab) { tab->UpperCase(); });
    onText(ID_LOWERCASE, [](EditorTab* tab) { tab->LowerCase(); });
    onText(ID_COMMENT, [](EditorTab* tab) { tab->ToggleComment(); });
    onText(ID_NEXT_OCCURRENCE, [](EditorTab* tab) { tab->AddNextOccurrence(); });
    onText(ID_COMPLETE, [](EditorTab* tab) { tab->CompleteWord(); });
}

wxTextEntry* MainWindow::FocusedField() const {
    return dynamic_cast<wxTextCtrl*>(wxWindow::FindFocus());
}

void MainWindow::GoToLine() {
    EditorTab* tab = Current();
    wxTextEntryDialog dialog(
        this, wxString::Format("Line number (1 to %d), or line:column", tab->GetLineCount()),
        "Go to Line");
    if (dialog.ShowModal() != wxID_OK) return;
    long line = 0, column = 1;
    const wxString value = dialog.GetValue();
    if (!value.BeforeFirst(':').ToLong(&line) || line < 1) return;
    if (value.Contains(":") && (!value.AfterFirst(':').ToLong(&column) || column < 1)) return;
    const int target = static_cast<int>(std::min<long>(line, tab->GetLineCount())) - 1;
    tab->EnsureVisibleEnforcePolicy(target);
    tab->GotoPos(tab->FindColumn(target, static_cast<int>(std::min<long>(column - 1, 1000000))));
    tab->SetFirstVisibleLine(
        std::max(0, tab->VisibleFromDocLine(target) - tab->LinesOnScreen() / 2));
    tab->SetFocus();
}

void MainWindow::ShowCommandPalette() {
    const int id = ChooseCommand(this);
    if (id == wxID_NONE) return;
    Current()->SetFocus();
    wxPostEvent(this, wxCommandEvent(wxEVT_MENU, id));
}

EditorTab* MainWindow::Tab(size_t index) const {
    return static_cast<EditorTab*>(tabs_->GetPage(index));
}

EditorTab* MainWindow::Current() const {
    return Tab(static_cast<size_t>(tabs_->GetSelection()));
}

EditorTab* MainWindow::AddTab() {
    // Give a new Untitled tab the lowest number not already on screen.
    int number = 1;
    for (size_t i = 0; i < tabs_->GetPageCount(); ++i) {
        if (Tab(i)->Path().empty() && Tab(i)->UntitledNumber() == number) {
            ++number;
            i = static_cast<size_t>(-1);  // start over with the next number
        }
    }
    auto* tab = new EditorTab(tabs_, number);
    tab->SetDropTarget(new DropTarget(tab, [this](const wxArrayString& paths) {
        CallAfter([this, paths] { OpenFiles(paths); });
    }));

    const auto changed = [this, tab](wxStyledTextEvent&) {
        sessionChanged_ = true;
        UpdateTab(tab);
    };
    tab->Bind(wxEVT_STC_SAVEPOINTREACHED, changed);
    tab->Bind(wxEVT_STC_SAVEPOINTLEFT, changed);
    tab->Bind(wxEVT_STC_CHANGE, [this, tab](wxStyledTextEvent&) {
        sessionChanged_ = true;
        tab->UpdateLineNumberWidth();
    });
    // Ctrl+wheel zooms one editor; the others follow.
    tab->Bind(wxEVT_STC_ZOOM, [this, tab](wxStyledTextEvent&) {
        tab->UpdateLineNumberWidth();
        if (tab->GetZoom() == settings_.zoom) return;
        settings_.zoom = tab->GetZoom();
        for (size_t i = 0; i < tabs_->GetPageCount(); ++i) Tab(i)->SetZoom(settings_.zoom);
        SaveSettings();
    });
    tab->Bind(wxEVT_STC_UPDATEUI, [this, tab](wxStyledTextEvent&) {
        tab->HighlightBraces();
        UpdateStatus();
    });

    tab->SetDark(Dark());
    tab->Apply(settings_);
    tabs_->AddPage(tab, tab->DisplayName(), true);
    tab->SetFocus();
    UpdateTitle();
    UpdateStatus();
    return tab;
}

int MainWindow::FindTab(const wxString& path) const {
    const wxFileName wanted(path);
    for (size_t i = 0; i < tabs_->GetPageCount(); ++i) {
        const wxString& open = Tab(i)->Path();
        if (!open.empty() && (open == path || wanted.SameAs(wxFileName(open)))) {
            return static_cast<int>(i);
        }
    }
    return wxNOT_FOUND;
}

EditorTab* MainWindow::OpenFile(const wxString& path) {
    const wxString full = Absolute(path);
    const int existing = FindTab(full);
    if (existing != wxNOT_FOUND) {
        tabs_->SetSelection(existing);
        Current()->SetFocus();
        return Current();
    }

    simpletext::Document doc;
    doc.lineEnding = PlatformLineEnding();
    std::string error;
    if (!simpletext::LoadDocument(ToPath(full), doc, error)) {
        wxMessageBox("Could not open " + wxFileName(full).GetFullName() + ".\n\n" +
                         wxString(error.c_str(), wxConvLocal),
                     "SimpleText", wxOK | wxICON_ERROR, this);
        return nullptr;
    }
    EditorTab* tab = Current()->IsPristine() ? Current() : AddTab();
    tab->SetPath(full);
    tab->Load(doc);
    UpdateTab(tab);
    UpdateStatus();
    Remember(full);
    return tab;
}

void MainWindow::OpenFiles(const wxArrayString& paths) {
    for (const wxString& path : paths) OpenFile(path);
}

void MainWindow::OpenArgument(const wxString& argument) {
    const auto parsed = simpletext::ParseFileArgument(
        argument.utf8_string(),
        [](const std::string& path) { return wxFileName::Exists(wxString::FromUTF8(path)); });
    const wxString path = Absolute(wxString::FromUTF8(parsed.path));

    EditorTab* tab = nullptr;
    if (wxFileName::Exists(path)) {
        tab = OpenFile(path);
    } else if (wxFileName(path).DirExists()) {
        const int existing = FindTab(path);
        if (existing != wxNOT_FOUND) {
            tabs_->SetSelection(existing);
            tab = Current();
        } else {
            tab = Current()->IsPristine() ? Current() : AddTab();
            tab->SetPath(path);
            UpdateTab(tab);
        }
    } else {
        wxMessageBox(path + "\n\nThe folder does not exist.", "SimpleText", wxOK | wxICON_ERROR,
                     this);
    }
    if (!tab || parsed.line == 0) return;

    // Scroll once the window has its size.
    CallAfter([this, tab, line = parsed.line, column = parsed.column] {
        if (tabs_->GetPageIndex(tab) == wxNOT_FOUND) return;
        const int target = std::min(line, tab->GetLineCount()) - 1;
        tab->GotoPos(tab->FindColumn(target, column > 0 ? column - 1 : 0));
        tab->SetFirstVisibleLine(std::max(0, tab->VisibleFromDocLine(target) - tab->LinesOnScreen() / 2));
    });
}

void MainWindow::ChooseFiles() {
    const wxString folder =
        Current()->Path().empty() ? wxString() : wxFileName(Current()->Path()).GetPath();
    wxFileDialog dialog(this, "Open", folder, "", wxFileSelectorDefaultWildcardStr,
                        wxFD_OPEN | wxFD_FILE_MUST_EXIST | wxFD_MULTIPLE);
    if (dialog.ShowModal() != wxID_OK) return;
    wxArrayString paths;
    dialog.GetPaths(paths);
    OpenFiles(paths);
}

bool MainWindow::Save(EditorTab* tab) {
    return tab->Path().empty() ? SaveAs(tab) : WriteTo(tab, tab->Path());
}

bool MainWindow::SaveAs(EditorTab* tab) {
    const wxFileName current(tab->Path());
    wxFileDialog dialog(this, "Save As", current.GetPath(),
                        tab->Path().empty() ? wxString("untitled.txt") : current.GetFullName(),
                        wxFileSelectorDefaultWildcardStr, wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    return dialog.ShowModal() == wxID_OK && WriteTo(tab, dialog.GetPath());
}

bool MainWindow::WriteTo(EditorTab* tab, const wxString& path) {
    // Two tabs on one file would silently overwrite each other.
    const int other = FindTab(path);
    if (other != wxNOT_FOUND && Tab(other) != tab && Tab(other)->IsModified()) {
        wxMessageBox("That file has unsaved changes in another tab.", "SimpleText",
                     wxOK | wxICON_ERROR, this);
        return false;
    }

    std::string error;
    if (path == tab->Path() && tab->ChangedOnDisk() && wxFileName::FileExists(path) &&
        wxMessageBox(path + "\n\nAnother program changed this file. Save over its changes?",
                     "SimpleText", wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES) {
        return false;
    }
    if (!tab->SaveTo(path, error)) {
        wxMessageBox("Could not save " + wxFileName(path).GetFullName() + ".\n\n" +
                         wxString(error.c_str(), wxConvLocal),
                     "SimpleText", wxOK | wxICON_ERROR, this);
        return false;
    }
    if (other != wxNOT_FOUND && Tab(other) != tab) tabs_->DeletePage(other);
    UpdateTab(tab);
    Remember(path);
    return true;
}

bool MainWindow::ConfirmDiscard(EditorTab* tab) {
    if (!tab->IsModified()) return true;

    tabs_->SetSelection(tabs_->GetPageIndex(tab));
    wxMessageDialog dialog(this, "Save changes to " + tab->DisplayName() + "?", "SimpleText",
                           wxYES_NO | wxCANCEL | wxICON_WARNING);
    dialog.SetYesNoCancelLabels("&Save", "&Don't Save", "Cancel");
    switch (dialog.ShowModal()) {
        case wxID_YES: return Save(tab);
        case wxID_NO: return true;
        default: return false;
    }
}

void MainWindow::CloseTab(EditorTab* tab) {
    if (tabs_->GetPageIndex(tab) == wxNOT_FOUND || !ConfirmDiscard(tab)) return;

    if (!tab->Path().empty() && wxFileName::FileExists(tab->Path())) {
        closed_.push_back({tab->Path(), tab->GetCurrentPos()});
        if (closed_.size() > kMaxClosedTabs) closed_.erase(closed_.begin());
    }
    // The window always has at least one tab.
    if (tabs_->GetPageCount() == 1) {
        AddTab();
    }
    tabs_->DeletePage(tabs_->GetPageIndex(tab));
    Current()->SetFocus();
    UpdateTitle();
    UpdateStatus();
}

void MainWindow::ReopenClosedTab() {
    while (!closed_.empty()) {
        const ClosedTab last = closed_.back();
        closed_.pop_back();
        if (!wxFileName::FileExists(last.path)) continue;
        if (EditorTab* tab = OpenFile(last.path)) {
            tab->GotoPos(std::min(last.position, tab->GetTextLength()));
        }
        return;
    }
}

void MainWindow::SwitchTab(bool forward) {
    const size_t count = tabs_->GetPageCount();
    const size_t step = forward ? 1 : count - 1;
    tabs_->SetSelection((static_cast<size_t>(tabs_->GetSelection()) + step) % count);
    Current()->SetFocus();
}

void MainWindow::Remember(const wxString& path) {
    recent_.AddFileToHistory(path);
    recent_.Save(*config_);
    config_->Flush();
}

void MainWindow::UpdateTab(EditorTab* tab) {
    const int index = tabs_->GetPageIndex(tab);
    if (index == wxNOT_FOUND) return;
    const wxString label = (tab->IsModified() ? "*" : "") + tab->DisplayName();
    if (tabs_->GetPageText(index) != label) tabs_->SetPageText(index, label);
    if (index == tabs_->GetSelection()) UpdateTitle();
}

void MainWindow::UpdateTitle() {
    if (tabs_->GetSelection() == wxNOT_FOUND) return;
    EditorTab* tab = Current();
#ifdef __WXOSX__
    OSXSetModified(tab->IsModified());  // the dot in the close button
    SetTitle(tab->DisplayName());
#else
    SetTitle((tab->IsModified() ? "*" : "") + tab->DisplayName() + " - SimpleText");
#endif
}

void MainWindow::UpdateStatus() {
    if (tabs_->GetSelection() == wxNOT_FOUND) return;
    EditorTab* tab = Current();
    const int pos = tab->GetCurrentPos();
    SetStatusText(wxString::Format("Line %d, Column %d", tab->LineFromPosition(pos) + 1,
                                   tab->GetColumn(pos) + 1),
                  0);
    const int encoding = static_cast<int>(tab->Encoding());
    const int language = static_cast<int>(tab->Language());
    SetStatusText(simpletext::kLanguageNames[language], 1);
    SetStatusText(kEncodingNames[encoding], 2);
    const int eol = tab->GetEOLMode();
    SetStatusText(eol == wxSTC_EOL_CRLF ? "CRLF" : eol == wxSTC_EOL_CR ? "CR" : "LF", 3);

    wxMenuBar* bar = GetMenuBar();
    bar->Check(ID_ENCODING + encoding, true);
    bar->Check(ID_LANGUAGE + language, true);
    bar->Check(eol == wxSTC_EOL_CRLF ? ID_EOL_CRLF : eol == wxSTC_EOL_CR ? ID_EOL_CR : ID_EOL_LF,
               true);
}

void MainWindow::OnClose(wxCloseEvent& event) {
    // With the tabs safely stored there is nothing to ask about.
    const bool stored = KeepsSession() && StoreSession();
    if (!stored && event.CanVeto()) {
        for (size_t i = 0; i < tabs_->GetPageCount(); ++i) {
            if (!ConfirmDiscard(Tab(i))) {
                event.Veto();
                return;
            }
        }
    }
    backupTimer_.Stop();
    Destroy();
}

void MainWindow::BuildViewCommands(wxMenu* view) {
    view->AppendSeparator();
    view->AppendCheckItem(ID_WORD_WRAP, "&Word Wrap");
    view->AppendCheckItem(ID_WHITESPACE, "Show W&hitespace");
    view->AppendSeparator();
    view->Append(ID_ZOOM_IN, "Zoom &In\tCtrl++");
    view->Append(ID_ZOOM_OUT, "Zoom &Out\tCtrl+-");
    view->Append(ID_ZOOM_RESET, "&Reset Zoom\tCtrl+0");
    view->Check(ID_WORD_WRAP, settings_.wordWrap);
    view->Check(ID_WHITESPACE, settings_.showWhitespace);

    const auto on = [this](int id, auto action) {
        Bind(wxEVT_MENU, [this, action](wxCommandEvent&) {
            action();
            ApplySettings();
        }, id);
    };
    // Flip the setting itself: the command palette does not toggle menu marks.
    on(ID_WORD_WRAP, [this] { settings_.wordWrap = !settings_.wordWrap; });
    on(ID_WHITESPACE, [this] { settings_.showWhitespace = !settings_.showWhitespace; });
    on(ID_ZOOM_IN, [this] { settings_.zoom = std::min(settings_.zoom + 1, 20); });
    on(ID_ZOOM_OUT, [this] { settings_.zoom = std::max(settings_.zoom - 1, -10); });
    on(ID_ZOOM_RESET, [this] { settings_.zoom = 0; });
    Bind(wxEVT_MENU, [this](wxCommandEvent&) {
        if (!EditSettings(this, settings_)) return;
        ApplySettings();
        sessionChanged_ = true;
        // Turned off: forget what was stored.
        if (!settings_.restoreSession && instance_.IsAnotherRunning() == false) {
            simpletext::ClearSession(sessionFolder_);
        }
    }, wxID_PREFERENCES);
}

void MainWindow::ApplySettings() {
    for (size_t i = 0; i < tabs_->GetPageCount(); ++i) Tab(i)->Apply(settings_);
    GetMenuBar()->Check(ID_WORD_WRAP, settings_.wordWrap);
    GetMenuBar()->Check(ID_WHITESPACE, settings_.showWhitespace);
    SaveSettings();
}

void MainWindow::SaveSettings() {
    settings_.Save(*config_);
    config_->Flush();
}

bool MainWindow::KeepsSession() const {
    return settings_.restoreSession && !instance_.IsAnotherRunning();
}

bool MainWindow::StoreSession() {
    simpletext::Session session;
    for (size_t i = 0; i < tabs_->GetPageCount(); ++i) {
        if (Tab(i)->IsPristine()) continue;
        if (static_cast<int>(i) == tabs_->GetSelection()) {
            session.active = static_cast<int>(session.tabs.size());
        }
        session.tabs.push_back(Tab(i)->Describe());
    }
    std::string error;
    if (!simpletext::SaveSession(sessionFolder_, session, error)) return false;
    sessionChanged_ = false;
    return true;
}

void MainWindow::RestoreSession() {
    if (!KeepsSession()) return;
    simpletext::Session session;
    const bool complete = simpletext::LoadSession(sessionFolder_, session);
    if (!complete) {
        // Set the folder aside so the next backup cannot delete anything in it.
        std::error_code ec;
        std::filesystem::path aside = sessionFolder_;
        aside += "-recovered-" + std::to_string(wxGetUTCTime());
        std::filesystem::copy(sessionFolder_, aside, ec);
    }

    EditorTab* active = nullptr;
    for (size_t i = 0; i < session.tabs.size(); ++i) {
        const simpletext::SessionTab& saved = session.tabs[i];
        const wxString path = wxString::FromUTF8(saved.path);
        EditorTab* tab = nullptr;
        if (saved.unsaved) {
            tab = Current()->IsPristine() ? Current() : AddTab();
            tab->Restore(saved);
        } else if (wxFileName::FileExists(path)) {
            tab = OpenFile(path);
        }
        if (!tab) continue;
        if (path.empty()) tab->SetUntitledNumber(saved.untitled);
        tab->RestoreView(saved);
        UpdateTab(tab);
        if (static_cast<int>(i) == session.active) active = tab;
    }
    if (active) tabs_->SetSelection(tabs_->GetPageIndex(active));
    UpdateStatus();
    if (!complete) {
        wxMessageBox("Some unsaved text from last time could not be read back. A copy of what "
                     "was stored is in the SimpleText settings folder.",
                     "SimpleText", wxOK | wxICON_WARNING, this);
    }
}

void MainWindow::CheckDisk() {
    // The question itself deactivates and reactivates the window.
    if (askingAboutDisk_ || tabs_->GetSelection() == wxNOT_FOUND || !IsShown()) return;
    EditorTab* tab = Current();
    if (!tab->ChangedOnDisk()) return;
    askingAboutDisk_ = true;

    const wxString path = tab->Path();
    if (!wxFileName::FileExists(path)) {
        tab->KeepMine();
        wxMessageBox(path + "\n\nThis file was moved or deleted. Save to write it again.",
                     "SimpleText", wxOK | wxICON_WARNING, this);
    } else {
        wxString question = path + "\n\nAnother program changed this file.";
        if (tab->IsModified()) question += " Reloading replaces your unsaved changes.";
        wxMessageDialog dialog(this, question, "SimpleText", wxYES_NO | wxICON_WARNING);
        dialog.SetYesNoLabels("&Reload", "&Keep My Version");
        if (dialog.ShowModal() == wxID_YES) {
            simpletext::Document doc;
            doc.lineEnding = PlatformLineEnding();
            std::string error;
            if (simpletext::LoadDocument(ToPath(path), doc, error)) {
                tab->Reload(doc);
            } else {
                tab->KeepMine();
                wxMessageBox("Could not reload the file.\n\n" +
                                 wxString(error.c_str(), wxConvLocal),
                             "SimpleText", wxOK | wxICON_ERROR, this);
            }
        } else {
            tab->KeepMine();
        }
    }
    sessionChanged_ = true;
    UpdateTab(tab);
    UpdateStatus();
    askingAboutDisk_ = false;
}

void MainWindow::BuildTools(wxMenu* tools) {
    tools->Append(ID_FIND_IN_FILES, "Find in &Files...\tCtrl+Shift+F");
    tools->AppendSeparator();
    const auto group = [tools](int first, const char* name) {
        auto* menu = new wxMenu;
        menu->Append(first, "&Format");
        menu->Append(first + 1, "&Minify");
        menu->Append(first + 2, "&Validate");
        tools->AppendSubMenu(menu, name);
    };
    group(ID_JSON_FORMAT, "&JSON");
    group(ID_XML_FORMAT, "&XML");

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { ShowSearch(true); }, ID_FIND_IN_FILES);
    for (int i = 0; i < 6; ++i) {
        Bind(wxEVT_MENU, [this, i](wxCommandEvent&) {
            if (!FocusedField()) RunTool(static_cast<Markup>(i / 3), static_cast<Tool>(i % 3));
        }, ID_JSON_FORMAT + i);
    }
}

void MainWindow::ShowSearch(bool show) {
    if (show) {
        const wxString selected = Current()->GetSelectedText();
        const bool oneLine = selected.find_first_of("\r\n") == wxString::npos;
        const wxString folder = Current()->Path().empty()
                                    ? wxGetCwd()
                                    : wxFileName(Current()->Path()).GetPath();
        search_->Show();
        Layout();
        search_->Open(oneLine ? selected : wxString(), folder);
    } else {
        search_->Hide();
        Layout();
        Current()->SetFocus();
    }
}

void MainWindow::OpenMatch(const simpletext::Match& match) {
#ifdef __WINDOWS__
    const wxString path(match.file.wstring());
#else
    const wxString path = wxString::FromUTF8(match.file.string());
#endif
    EditorTab* tab = OpenFile(path);
    if (!tab) return;
    // The file may have changed, or have unsaved edits, since it was searched.
    const int line = std::min(match.line, tab->GetLineCount()) - 1;
    const int begin = tab->PositionFromLine(line);
    const int end = tab->GetLineEndPosition(line);
    const int from = std::min(end, begin + static_cast<int>(match.start));
    const int to = std::min(end, from + static_cast<int>(match.length));
    tab->EnsureVisibleEnforcePolicy(line);
    tab->SetSelection(from, to);
    tab->EnsureCaretVisible();
    tab->SetFocus();
}

void MainWindow::RunTool(Markup markup, Tool tool) {
    EditorTab* tab = Current();
    int start = tab->GetSelectionStart();
    int end = tab->GetSelectionEnd();
    if (start == end) {
        start = 0;
        end = tab->GetTextLength();
    }
    const wxCharBuffer raw = tab->GetTextRangeRaw(start, end);
    const std::string text(raw.data(), static_cast<size_t>(end - start));
    const bool json = markup == Markup::Json;
    const wxString name = json ? "JSON" : "XML";

    const std::string indent =
        tool == Tool::Minify ? ""
        : tab->GetUseTabs()  ? "\t"
                             : std::string(static_cast<size_t>(tab->GetTabWidth()), ' ');
    const int mode = tab->GetEOLMode();
    const std::string eol = mode == wxSTC_EOL_CRLF ? "\r\n" : mode == wxSTC_EOL_CR ? "\r" : "\n";

    simpletext::TextError error;
    const bool valid =
        json ? simpletext::ValidateJson(text, error) : ValidateXml(text, error);
    if (!valid) {
        const int at = start + static_cast<int>(error.offset);
        tab->EnsureVisibleEnforcePolicy(tab->LineFromPosition(at));
        tab->GotoPos(at);
        wxMessageBox(wxString::Format("Line %d, column %d:\n", tab->LineFromPosition(at) + 1,
                                      tab->GetColumn(at) + 1) +
                         wxString::FromUTF8(error.message),
                     "Not valid " + name, wxOK | wxICON_WARNING, this);
        tab->SetFocus();
        return;
    }
    if (tool == Tool::Validate) {
        wxMessageBox("This is valid " + name + ".", "SimpleText", wxOK | wxICON_INFORMATION, this);
        return;
    }

    std::string result;
    if (json) {
        simpletext::FormatJson(text, indent, eol, result, error);
        // Formatting a whole file keeps its final line ending.
        if (!text.empty() && (text.back() == '\n' || text.back() == '\r')) result += eol;
    } else if (!simpletext::FormatXml(text, indent, eol, result)) {
        wxMessageBox("This XML is nested too deeply to format.", "SimpleText",
                     wxOK | wxICON_WARNING, this);
        return;
    }
    if (result == text) return;
    const bool selected = tab->GetSelectionStart() != tab->GetSelectionEnd();
    tab->SetTargetStart(start);
    tab->SetTargetEnd(end);
    tab->ReplaceTargetRaw(result.data(), static_cast<int>(result.size()));
    if (selected) {
        tab->SetSelection(start, start + static_cast<int>(result.size()));
    } else {
        tab->GotoPos(0);
    }
}
