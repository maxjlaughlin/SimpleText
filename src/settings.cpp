#include "settings.h"

#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dialog.h>
#include <wx/fontenum.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>

#include <algorithm>

void Settings::Load(const wxConfigBase& config) {
    const auto number = [&config](const char* key, int fallback, int low, int high) {
        const long value = config.ReadLong(key, fallback);
        return static_cast<int>(std::min<long>(std::max<long>(value, low), high));
    };
    font = config.Read("/editor/font", "");
    fontSize = number("/editor/fontSize", 11, 6, 72);
    tabWidth = number("/editor/tabWidth", 4, 1, 16);
    zoom = number("/editor/zoom", 0, -10, 20);
    config.Read("/editor/useTabs", &useTabs);
    config.Read("/editor/wordWrap", &wordWrap);
    config.Read("/editor/showWhitespace", &showWhitespace);
    config.Read("/restoreSession", &restoreSession);
}

void Settings::Save(wxConfigBase& config) const {
    config.Write("/editor/font", font);
    config.Write("/editor/fontSize", static_cast<long>(fontSize));
    config.Write("/editor/tabWidth", static_cast<long>(tabWidth));
    config.Write("/editor/zoom", static_cast<long>(zoom));
    config.Write("/editor/useTabs", useTabs);
    config.Write("/editor/wordWrap", wordWrap);
    config.Write("/editor/showWhitespace", showWhitespace);
    config.Write("/restoreSession", restoreSession);
}

bool EditSettings(wxWindow* parent, Settings& settings) {
    wxDialog dialog(parent, wxID_ANY, "Settings");

    wxArrayString fonts = wxFontEnumerator::GetFacenames(wxFONTENCODING_SYSTEM, true);
    for (size_t i = fonts.size(); i-- > 0;) {
        if (fonts[i].StartsWith("@")) fonts.RemoveAt(i);  // vertical writing variants
    }
    fonts.Sort();
    fonts.Insert("System default", 0);
    auto* font = new wxChoice(&dialog, wxID_ANY, wxDefaultPosition, wxDefaultSize, fonts);
    if (!font->SetStringSelection(settings.font)) font->SetSelection(0);

    const auto spin = [&dialog](int value, int low, int high) {
        return new wxSpinCtrl(&dialog, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                              wxSP_ARROW_KEYS, low, high, value);
    };
    auto* size = spin(settings.fontSize, 6, 72);
    auto* width = spin(settings.tabWidth, 1, 16);
    auto* spaces = new wxCheckBox(&dialog, wxID_ANY, "Indent with spaces");
    spaces->SetValue(!settings.useTabs);
    auto* restore = new wxCheckBox(&dialog, wxID_ANY,
                                   "Reopen tabs, including unsaved ones, at next start");
    restore->SetValue(settings.restoreSession);

    auto* grid = new wxFlexGridSizer(2, dialog.FromDIP(8), dialog.FromDIP(8));
    const auto label = [&](const char* text, wxWindow* control) {
        grid->Add(new wxStaticText(&dialog, wxID_ANY, text), wxSizerFlags().CenterVertical());
        grid->Add(control);
    };
    label("Font:", font);
    label("Font size:", size);
    label("Tab width:", width);

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(grid, wxSizerFlags().Border(wxALL));
    all->Add(spaces, wxSizerFlags().Border(wxALL));
    all->Add(restore, wxSizerFlags().Border(wxALL));
    all->Add(dialog.CreateButtonSizer(wxOK | wxCANCEL), wxSizerFlags().Expand().Border(wxALL));
    dialog.SetSizerAndFit(all);
    dialog.CentreOnParent();

    if (dialog.ShowModal() != wxID_OK) return false;
    settings.font = font->GetSelection() > 0 ? font->GetStringSelection() : wxString();
    settings.fontSize = size->GetValue();
    settings.tabWidth = width->GetValue();
    settings.useTabs = !spaces->GetValue();
    settings.restoreSession = restore->GetValue();
    return true;
}
