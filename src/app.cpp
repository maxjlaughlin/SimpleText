#include <wx/app.h>

#include "main_window.h"

class SimpleTextApp : public wxApp {
public:
    bool OnInit() override {
        SetAppName("SimpleText");
        window_ = new MainWindow();
        window_->Show();
        if (argc > 1) window_->OpenFile(argv[1]);
        return true;
    }

private:
    MainWindow* window_ = nullptr;
};

wxIMPLEMENT_APP(SimpleTextApp);
