// Re-indenting XML. No wxWidgets here.
#pragma once

#include <string>

namespace simpletext {

// text must already be known to be well-formed. Only whitespace between tags
// changes: an element that holds text, CDATA, only whitespace, or says
// xml:space="preserve" is copied exactly. An empty indent minifies.
// False if the text is nested too deeply or cannot be followed.
bool FormatXml(const std::string& text, const std::string& indent, const std::string& eol,
               std::string& out);

}  // namespace simpletext
