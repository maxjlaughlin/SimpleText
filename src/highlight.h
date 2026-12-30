// Colors, syntax highlighting and folding for one editing control.
#pragma once

#include <wx/font.h>
#include <wx/stc/stc.h>

#include "language.h"

// Restyles the whole control. Safe to call again with another language or theme.
void ApplyHighlighting(wxStyledTextCtrl& editor, simpletext::Language language, bool dark,
                       const wxFont& font);
