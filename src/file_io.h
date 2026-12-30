// Reading and writing text files without altering their bytes.
#pragma once

#include <filesystem>
#include <string>

namespace simpletext {

enum class LineEnding { LF, CRLF, CR };

struct Document {
    std::string text;       // UTF-8, without the byte order mark
    bool hasBom = false;
    LineEnding lineEnding = LineEnding::LF;
};

// On failure returns false and sets error to a message for the user.
bool LoadDocument(const std::filesystem::path& path, Document& doc, std::string& error);

// Writes a temporary file next to the target and then swaps it in, so a failed
// save leaves the original untouched.
bool SaveDocument(const std::filesystem::path& path, const Document& doc, std::string& error);

bool IsValidUtf8(const std::string& bytes);

// The most common line ending in text, or fallback if it has none.
LineEnding DetectLineEnding(const std::string& text, LineEnding fallback);

}  // namespace simpletext
