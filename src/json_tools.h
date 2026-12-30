// Checking and reformatting JSON. No wxWidgets here.
// Only the whitespace between values changes: key order, numbers and string
// escapes are copied exactly as written.
#pragma once

#include <cstddef>
#include <string>

namespace simpletext {

struct TextError {
    std::size_t offset = 0;  // in bytes from the start of the text
    std::string message;
};

// An empty indent minifies, and eol is then unused. On failure out is left alone.
bool FormatJson(const std::string& text, const std::string& indent, const std::string& eol,
                std::string& out, TextError& error);
bool ValidateJson(const std::string& text, TextError& error);

}  // namespace simpletext
