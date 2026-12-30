#include "json_tools.h"

#include <cctype>
#include <vector>

namespace simpletext {
namespace {

// A strict RFC 8259 reader that copies each token as it goes. It keeps its own
// stack, so deeply nested input cannot overflow the program's.
class Json {
public:
    Json(const std::string& text, const std::string& indent, const std::string& eol,
         TextError& error)
        : text_(text), indent_(indent), eol_(eol), error_(error) {}

    bool Run(std::string& out) {
        bool wantValue = true;
        for (;;) {
            Space();
            if (wantValue) {
                if (At('{') || At('[')) {
                    const char open = text_[pos_++];
                    const char close = open == '{' ? '}' : ']';
                    out_ += open;
                    Space();
                    if (At(close)) {  // empty containers stay on one line
                        out_ += text_[pos_++];
                        wantValue = false;
                        continue;
                    }
                    open_.push_back(close);
                    NewLine();
                    if (open == '{' && !Key()) return false;
                    continue;
                }
                if (!Scalar()) return false;
                wantValue = false;
                continue;
            }
            if (open_.empty()) break;
            const char close = open_.back();
            if (At(close)) {
                ++pos_;
                open_.pop_back();
                NewLine();
                out_ += close;
                continue;
            }
            if (!At(',')) {
                return Fail(close == '}' ? "Expected \",\" or \"}\"." : "Expected \",\" or \"]\".");
            }
            out_ += text_[pos_++];
            NewLine();
            if (close == '}') {
                Space();
                if (!Key()) return false;
            }
            wantValue = true;
        }
        if (pos_ < text_.size()) return Fail("There is more text after the end of the JSON.");
        out.swap(out_);
        return true;
    }

private:
    bool At(char c) const { return pos_ < text_.size() && text_[pos_] == c; }
    bool Digit() const {
        return pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]));
    }
    bool Fail(const char* message) {
        error_.offset = pos_;
        error_.message = message;
        return false;
    }
    void Space() {
        while (At(' ') || At('\t') || At('\r') || At('\n')) ++pos_;
    }
    void NewLine() {
        if (indent_.empty()) return;
        out_ += eol_;
        for (size_t i = 0; i < open_.size(); ++i) out_ += indent_;
    }
    bool Key() {
        if (!At('"')) return Fail("Expected a name in double quotes.");
        if (!String()) return false;
        Space();
        if (!At(':')) return Fail("Expected \":\" after the name.");
        ++pos_;
        out_ += indent_.empty() ? ":" : ": ";
        return true;
    }
    bool Scalar() {
        if (At('"')) return String();
        for (const std::string word : {"true", "false", "null"}) {
            if (text_.compare(pos_, word.size(), word) == 0) {
                out_ += word;
                pos_ += word.size();
                return true;
            }
        }
        const size_t start = pos_;
        if (At('-')) ++pos_;
        if (!Digit()) {
            pos_ = start;
            return Fail(At('/') ? "Comments are not allowed in JSON." : "Expected a value.");
        }
        if (At('0')) {
            ++pos_;
        } else {
            while (Digit()) ++pos_;
        }
        if (At('.')) {
            ++pos_;
            if (!Digit()) return Fail("Expected a digit after the decimal point.");
            while (Digit()) ++pos_;
        }
        if (At('e') || At('E')) {
            ++pos_;
            if (At('+') || At('-')) ++pos_;
            if (!Digit()) return Fail("Expected a digit in the exponent.");
            while (Digit()) ++pos_;
        }
        out_.append(text_, start, pos_ - start);
        return true;
    }
    bool String() {
        const size_t start = pos_++;
        while (pos_ < text_.size()) {
            const auto c = static_cast<unsigned char>(text_[pos_]);
            if (c == '"') {
                ++pos_;
                out_.append(text_, start, pos_ - start);
                return true;
            }
            if (c < 0x20) return Fail("Line breaks and tabs must be escaped inside a string.");
            if (c == '\\') {
                ++pos_;
                if (At('u')) {
                    for (int i = 0; i < 4; ++i) {
                        ++pos_;
                        if (pos_ >= text_.size() ||
                            !std::isxdigit(static_cast<unsigned char>(text_[pos_]))) {
                            return Fail("\\u needs four hexadecimal digits.");
                        }
                    }
                } else if (pos_ >= text_.size() ||
                           std::string("\"\\/bfnrt").find(text_[pos_]) == std::string::npos) {
                    return Fail("Unknown escape in a string.");
                }
            }
            ++pos_;
        }
        pos_ = start;
        return Fail("This string is never closed.");
    }

    const std::string& text_;
    const std::string& indent_;
    const std::string& eol_;
    TextError& error_;
    std::string out_;
    std::vector<char> open_;  // the bracket that closes each open level
    size_t pos_ = 0;
};

}  // namespace

bool FormatJson(const std::string& text, const std::string& indent, const std::string& eol,
                std::string& out, TextError& error) {
    return Json(text, indent, eol, error).Run(out);
}

bool ValidateJson(const std::string& text, TextError& error) {
    std::string unused;
    return FormatJson(text, "", "", unused, error);
}

}  // namespace simpletext
