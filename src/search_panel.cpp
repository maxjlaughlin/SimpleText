#include "search_panel.h"

#include <wx/dirdlg.h>
#include <wx/sizer.h>

#include <chrono>
#include <system_error>

#include "editor_tab.h"

namespace {

constexpr size_t kMaxResults = 5000;
constexpr size_t kPreviewBytes = 250;

wxString Row(const std::filesystem::path& root, const simpletext::Match& match) {
    std::error_code ec;
    std::filesystem::path shown = std::filesystem::relative(match.file, root, ec);
    if (ec || shown.empty()) shown = match.file;

    // A stretch of the line around the match, cut between characters.
    const std::string& line = match.text;
    size_t from = match.start > 60 ? match.start - 60 : 0;
    size_t to = std::min(line.size(), from + kPreviewBytes);
    const auto inside = [&line](size_t i) {
        return i < line.size() && (static_cast<unsigned char>(line[i]) & 0xC0) == 0x80;
    };
    while (from > 0 && inside(from)) --from;
    while (inside(to)) ++to;
    wxString preview = wxString::FromUTF8(line.substr(from, to - from));
    preview.Replace("\t", " ");
    preview.Trim(false);
    return wxString::FromUTF8(shown.u8string()) + wxString::Format(":%d:  ", match.line) + preview;
}

}  // namespace

SearchPanel::SearchPanel(wxWindow* parent, std::function<void(const simpletext::Match&)> open,
                         std::function<void()> close)
    : wxPanel(parent), open_(std::move(open)) {
    const auto field = [this] {
        return new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                              wxTE_PROCESS_ENTER);
    };
    const auto label = [this](const char* text) { return new wxStaticText(this, wxID_ANY, text); };
    text_ = field();
    folder_ = field();
    filters_ = field();
    filters_->SetHint("All files, or for example *.cpp; *.h");
    search_ = new wxButton(this, wxID_ANY, "&Search");
    cancel_ = new wxButton(this, wxID_ANY, "Cancel");
    cancel_->Disable();
    auto* browse = new wxButton(this, wxID_ANY, "&Browse...");
    auto* hide = new wxButton(this, wxID_ANY, "Close");
    matchCase_ = new wxCheckBox(this, wxID_ANY, "Match case");
    wholeWord_ = new wxCheckBox(this, wxID_ANY, "Whole word");
    regex_ = new wxCheckBox(this, wxID_ANY, "Regular expression");
    status_ = new wxStaticText(this, wxID_ANY, "Searches saved files.");
    list_ = new wxListBox(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(-1, 160)), 0, nullptr,
                          wxLB_HSCROLL);

    const int gap = FromDIP(4);
    const auto centered = wxSizerFlags().CenterVertical();
    auto* grid = new wxFlexGridSizer(4, gap, gap);
    grid->AddGrowableCol(1);
    grid->Add(label("Find in files:"), centered);
    grid->Add(text_, wxSizerFlags().Expand());
    grid->Add(search_, centered);
    grid->Add(cancel_, centered);
    grid->Add(label("Folder:"), centered);
    grid->Add(folder_, wxSizerFlags().Expand());
    grid->Add(browse, centered);
    grid->Add(hide, centered);
    grid->Add(label("Files:"), centered);
    grid->Add(filters_, wxSizerFlags().Expand());

    auto* options = new wxBoxSizer(wxHORIZONTAL);
    for (wxCheckBox* box : {matchCase_, wholeWord_, regex_}) {
        options->Add(box, wxSizerFlags().CenterVertical().Border(wxRIGHT, FromDIP(12)));
    }
    options->Add(status_, wxSizerFlags(1).CenterVertical());

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(grid, wxSizerFlags().Expand().Border(wxALL, gap));
    all->Add(options, wxSizerFlags().Expand().Border(wxLEFT | wxRIGHT | wxBOTTOM, gap));
    all->Add(list_, wxSizerFlags().Expand());
    SetSizer(all);

    search_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Start(); });
    cancel_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { stop_ = true; });
    for (wxTextCtrl* input : {text_, folder_, filters_}) {
        input->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) { Start(); });
    }
    browse->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        wxDirDialog dialog(this, "Folder to search", folder_->GetValue(),
                           wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
        if (dialog.ShowModal() == wxID_OK) folder_->ChangeValue(dialog.GetPath());
    });
    hide->Bind(wxEVT_BUTTON, [close](wxCommandEvent&) { close(); });
    list_->Bind(wxEVT_LISTBOX_DCLICK, [this](wxCommandEvent& event) {
        const int row = event.GetSelection();
        if (row >= 0 && row < static_cast<int>(matches_.size())) open_(matches_[row]);
    });
    list_->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent& event) {
        const int row = list_->GetSelection();
        if (event.GetKeyCode() == WXK_RETURN && row >= 0) {
            open_(matches_[row]);
        } else {
            event.Skip();
        }
    });
    Bind(wxEVT_CHAR_HOOK, [close](wxKeyEvent& event) {
        if (event.GetKeyCode() == WXK_ESCAPE) {
            close();
        } else {
            event.Skip();
        }
    });
}

SearchPanel::~SearchPanel() { Stop(); }

void SearchPanel::Open(const wxString& text, const wxString& folder) {
    if (!text.empty()) text_->ChangeValue(text);
    if (folder_->GetValue().empty()) folder_->ChangeValue(folder);
    text_->SetFocus();
    text_->SelectAll();
}

void SearchPanel::Stop() {
    stop_ = true;
    if (thread_.joinable()) thread_.join();
}

void SearchPanel::Start() {
    simpletext::SearchQuery query;
    query.text = text_->GetValue().utf8_string();
    query.filters = filters_->GetValue().utf8_string();
    query.matchCase = matchCase_->GetValue();
    query.wholeWord = wholeWord_->GetValue();
    query.regex = regex_->GetValue();
    const std::filesystem::path root = ToPath(folder_->GetValue());
    std::error_code ec;

    if (query.text.empty()) return;
    if (!simpletext::LineMatcher(query).Valid()) {
        status_->SetLabel("That regular expression is not valid.");
        return;
    }
    if (!std::filesystem::is_directory(root, ec)) {
        status_->SetLabel("Choose a folder that exists.");
        return;
    }

    Stop();
    stop_ = false;
    const int search = ++current_;
    root_ = root;
    matches_.clear();
    list_->Clear();
    status_->SetLabel("Searching...");
    cancel_->Enable();

    thread_ = std::thread([this, query, root, search] {
        std::vector<simpletext::Match> batch;
        simpletext::SearchStats stats;
        size_t total = 0;
        auto sent = std::chrono::steady_clock::now();
        const auto send = [&] {
            CallAfter([this, batch, search] { Add(batch, search); });
            batch.clear();
            sent = std::chrono::steady_clock::now();
        };
        // Nothing thrown here may take the program down with unsaved tabs.
        try {
            simpletext::SearchFolder(root, query, stop_, [&](const simpletext::Match& match) {
                batch.push_back(match);
                if (batch.size() >= 100 ||
                    std::chrono::steady_clock::now() - sent > std::chrono::milliseconds(200)) {
                    send();
                }
                return ++total < kMaxResults;
            }, stats);
        } catch (const std::exception&) {
            ++stats.skipped;
        }
        send();
        const bool full = total >= kMaxResults;
        CallAfter([this, stats, full, search] { Finish(stats, full, search); });
    });
}

void SearchPanel::Add(std::vector<simpletext::Match> batch, int search) {
    if (search != current_ || batch.empty()) return;
    wxArrayString rows;
    for (const simpletext::Match& match : batch) {
        rows.Add(Row(root_, match));
        matches_.push_back(match);
    }
    list_->Append(rows);
    status_->SetLabel(wxString::Format("Searching... %zu found", matches_.size()));
}

void SearchPanel::Finish(simpletext::SearchStats stats, bool full, int search) {
    if (search != current_) return;
    cancel_->Disable();
    wxString message = wxString::Format("%zu matching lines in %d files searched.",
                                        matches_.size(), stats.searched);
    if (stats.skipped > 0) message += wxString::Format(" %d skipped.", stats.skipped);
    if (full) message += " Stopped at the limit.";
    if (stop_) message = "Cancelled. " + message;
    status_->SetLabel(message);
}
