#include <wx/app.h>

#include "main_window.h"

class SimpleTextApp : public wxApp {
public:
    bool OnInit() override {
        SetAppName("SimpleText");
#ifdef __WXMSW__
        MSWEnableDarkMode();  // menus and dialogs follow the system setting
#endif
        window_ = new MainWindow();
        window_->Show();
        window_->RestoreSession();
        for (int i = 1; i < argc; ++i) window_->OpenArgument(argv[i]);
        return true;
    }

#ifdef __WXOSX__
    // Finder's double-click, "Open With" and drops on the Dock icon.
    void MacOpenFiles(const wxArrayString& files) override {
        if (!window_) return;
        for (const wxString& file : files) window_->OpenArgument(file);
    }
#endif

private:
    MainWindow* window_ = nullptr;
};

wxIMPLEMENT_APP(SimpleTextApp);
