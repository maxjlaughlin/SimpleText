// Text transformations on whole lines, in UTF-8. No wxWidgets here.
// Every function keeps the line endings it was given.
#pragma once

#include <string>
#include <vector>

namespace simpletext {

// Orders lines by their bytes, which for UTF-8 is code point order.
std::string SortLines(const std::string& text);
// Keeps the first of each set of identical lines.
std::string RemoveDuplicateLines(const std::string& text);
std::string TrimTrailingWhitespace(const std::string& text);
// Only indentation is converted, so tabs and spaces inside a line survive.
std::string IndentWithSpaces(const std::string& text, int tabWidth);
std::string IndentWithTabs(const std::string& text, int tabWidth);
// Comments every non-blank line, or uncomments if they all already are.
// close is empty for line comments.
std::string ToggleComment(const std::string& text, const std::string& open,
                          const std::string& close);

// Distinct words in text that start with prefix and are longer than it, sorted.
std::vector<std::string> WordsStartingWith(const std::string& text, const std::string& prefix,
                                           size_t limit);

}  // namespace simpletext
