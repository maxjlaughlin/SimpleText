// The user's preferences, and the window for changing them.
#pragma once

#include <wx/confbase.h>
#include <wx/window.h>

struct Settings {
    wxString font;  // face name; empty means the system's fixed width font
    int fontSize = 11;
    int tabWidth = 4;
    bool useTabs = true;
    bool wordWrap = false;
    bool showWhitespace = false;
    bool restoreSession = true;
    int zoom = 0;

    void Load(const wxConfigBase& config);
    void Save(wxConfigBase& config) const;
};

// Returns false if the user cancelled.
bool EditSettings(wxWindow* parent, Settings& settings);
