// Reading and writing text files without altering their bytes.
#pragma once

#include <filesystem>
#include <string>

namespace simpletext {

enum class LineEnding { LF, CRLF, CR };

enum class Encoding { Utf8, Utf8Bom, Utf16LeBom, Utf16BeBom, Utf16Le, Utf16Be, Windows1252 };

struct Document {
    std::string text;       // always UTF-8 in memory, without a byte order mark
    Encoding encoding = Encoding::Utf8;
    LineEnding lineEnding = LineEnding::LF;
};

// On failure returns false and sets error to a message for the user.
bool LoadDocument(const std::filesystem::path& path, Document& doc, std::string& error);

// Writes a temporary file next to the target and then swaps it in, so a failed
// save leaves the original untouched.
bool SaveDocument(const std::filesystem::path& path, const Document& doc, std::string& error);

bool IsValidUtf8(const std::string& bytes);

// Converts a file's bytes to text, detecting the encoding. Fails for files that
// could not be written back byte for byte, such as binary files.
bool Decode(const std::string& bytes, std::string& text, Encoding& encoding, std::string& error);

// The reverse of Decode. Fails if the encoding cannot hold some character.
bool Encode(const std::string& text, Encoding encoding, std::string& bytes, std::string& error);

// The most common line ending in text, or fallback if it has none.
LineEnding DetectLineEnding(const std::string& text, LineEnding fallback);

}  // namespace simpletext
