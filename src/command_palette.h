// A searchable list of every menu command.
#pragma once

#include <wx/frame.h>

// Returns the id of the command the user picked, or wxID_NONE.
int ChooseCommand(wxFrame* parent);
