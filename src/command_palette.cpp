#include "command_palette.h"

#include <wx/dialog.h>
#include <wx/listbox.h>
#include <wx/menu.h>
#include <wx/sizer.h>
#include <wx/textctrl.h>
#include <wx/tokenzr.h>

#include <vector>

namespace {

struct Command {
    int id;
    wxString label;
};

void Collect(const wxMenu& menu, const wxString& path, std::vector<Command>& commands) {
    for (const wxMenuItem* item : menu.GetMenuItems()) {
        if (item->IsSeparator()) continue;
        const wxString name = path + " > " + item->GetItemLabelText();
        if (item->GetSubMenu()) {
            Collect(*item->GetSubMenu(), name, commands);
        } else if (item->IsEnabled()) {
            const wxString shortcut = item->GetItemLabel().AfterFirst('\t');
            commands.push_back(
                {item->GetId(), shortcut.empty() ? name : name + "    (" + shortcut + ")"});
        }
    }
}

// Every word typed must appear somewhere, in any order.
bool Matches(const wxString& label, const wxString& typed) {
    const wxString haystack = label.Lower();
    wxStringTokenizer words(typed.Lower(), " ");
    while (words.HasMoreTokens()) {
        if (!haystack.Contains(words.GetNextToken())) return false;
    }
    return true;
}

}  // namespace

int ChooseCommand(wxFrame* parent) {
    std::vector<Command> commands;
    const wxMenuBar* bar = parent->GetMenuBar();
    for (size_t i = 0; i < bar->GetMenuCount(); ++i) {
        Collect(*bar->GetMenu(i), bar->GetMenuLabelText(i), commands);
    }

    wxDialog dialog(parent, wxID_ANY, "Command Palette");
    auto* typed = new wxTextCtrl(&dialog, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                                 wxTE_PROCESS_ENTER);
    auto* list = new wxListBox(&dialog, wxID_ANY, wxDefaultPosition,
                               dialog.FromDIP(wxSize(520, 340)));
    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(typed, wxSizerFlags().Expand().Border(wxALL));
    sizer->Add(list, wxSizerFlags(1).Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM));
    dialog.SetSizerAndFit(sizer);
    dialog.CentreOnParent();

    std::vector<int> shown;  // the id behind each row
    const auto filter = [&] {
        wxArrayString labels;
        shown.clear();
        for (const Command& command : commands) {
            if (!Matches(command.label, typed->GetValue())) continue;
            labels.Add(command.label);
            shown.push_back(command.id);
        }
        list->Set(labels);
        if (!labels.empty()) list->SetSelection(0);
    };
    int chosen = wxID_NONE;
    const auto accept = [&] {
        const int row = list->GetSelection();
        if (row == wxNOT_FOUND) return;
        chosen = shown[row];
        dialog.EndModal(wxID_OK);
    };

    typed->Bind(wxEVT_TEXT, [&](wxCommandEvent&) { filter(); });
    typed->Bind(wxEVT_TEXT_ENTER, [&](wxCommandEvent&) { accept(); });
    list->Bind(wxEVT_LISTBOX_DCLICK, [&](wxCommandEvent&) { accept(); });
    dialog.Bind(wxEVT_CHAR_HOOK, [&](wxKeyEvent& event) {
        const int key = event.GetKeyCode();
        const int rows = static_cast<int>(list->GetCount());
        if (key == WXK_ESCAPE) {
            dialog.EndModal(wxID_CANCEL);
        } else if (key == WXK_RETURN || key == WXK_NUMPAD_ENTER) {
            accept();
        } else if ((key == WXK_UP || key == WXK_DOWN) && rows > 0) {
            const int row = list->GetSelection() + (key == WXK_UP ? -1 : 1);
            list->SetSelection((row + rows) % rows);
        } else {
            event.Skip();
        }
    });

    filter();
    typed->SetFocus();
    dialog.ShowModal();
    return chosen;
}
