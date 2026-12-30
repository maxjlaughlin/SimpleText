#include "xml_format.h"

#include <vector>

namespace simpletext {
namespace {

constexpr int kMaxDepth = 500;

struct Node {
    size_t start = 0, end = 0;       // the whole node in the source
    size_t openEnd = 0, closeAt = 0;  // elements: after the start tag, at the end tag
    bool keep = false;               // copy exactly
    std::vector<Node> children;
};

class Xml {
public:
    explicit Xml(const std::string& text) : text_(text) {}

    // Reads nodes until an end tag or the end of the text.
    bool Read(std::vector<Node>& nodes, bool& significant, int depth) {
        while (pos_ < text_.size() && !Starts("</")) {
            Node node;
            node.start = pos_;
            if (text_[pos_] != '<') {
                const size_t next = text_.find('<', pos_);
                pos_ = next == std::string::npos ? text_.size() : next;
                if (text_.find_first_not_of(" \t\r\n", node.start) < pos_) significant = true;
                continue;  // whitespace is dropped; kept text stays in its parent's copy
            }
            if (Starts("<!--")) {
                if (!Skip("-->")) return false;
            } else if (Starts("<![CDATA[")) {
                if (!Skip("]]>")) return false;
                significant = true;
            } else if (Starts("<?")) {
                if (!Skip("?>")) return false;
            } else if (Starts("<!")) {
                if (!SkipTag()) return false;
            } else {
                if (!SkipTag()) return false;
                node.openEnd = pos_;
                if (text_[pos_ - 2] != '/' && !Element(node, depth + 1)) return false;
            }
            node.end = pos_;
            nodes.push_back(std::move(node));
        }
        return true;
    }

    bool Done() const { return pos_ == text_.size(); }

private:
    bool Starts(const char* prefix) const {
        return text_.compare(pos_, std::char_traits<char>::length(prefix), prefix) == 0;
    }
    bool Skip(const char* to) {
        const size_t at = text_.find(to, pos_);
        if (at == std::string::npos) return false;
        pos_ = at + std::char_traits<char>::length(to);
        return true;
    }
    // Past the ">" of a tag or declaration, which quotes and [ ] may contain.
    bool SkipTag() {
        char quote = 0;
        int brackets = 0;
        for (++pos_; pos_ < text_.size(); ++pos_) {
            const char c = text_[pos_];
            if (quote) {
                if (c == quote) quote = 0;
            } else if (c == '"' || c == '\'') {
                quote = c;
            } else if (c == '[') {
                ++brackets;
            } else if (c == ']') {
                --brackets;
            } else if (c == '>' && brackets <= 0) {
                ++pos_;
                return true;
            }
        }
        return false;
    }
    bool Element(Node& node, int depth) {
        if (depth > kMaxDepth) return false;
        bool significant = false;
        if (!Read(node.children, significant, depth)) return false;
        node.closeAt = pos_;
        const std::string tag = text_.substr(node.start, node.openEnd - node.start);
        const bool preserve = tag.find("xml:space=\"preserve\"") != std::string::npos ||
                              tag.find("xml:space='preserve'") != std::string::npos;
        // Whitespace that is all an element holds may be its value.
        node.keep = significant || preserve || node.children.empty();
        return Skip(">");
    }

    const std::string& text_;
    size_t pos_ = 0;
};

void Write(const std::string& text, const Node& node, int depth, const std::string& indent,
           const std::string& eol, std::string& out) {
    const auto line = [&](size_t from, size_t to) {
        if (!indent.empty()) {
            if (!out.empty()) out += eol;
            for (int i = 0; i < depth; ++i) out += indent;
        }
        out.append(text, from, to - from);
    };
    if (node.keep || node.children.empty()) {
        line(node.start, node.end);
        return;
    }
    line(node.start, node.openEnd);
    for (const Node& child : node.children) Write(text, child, depth + 1, indent, eol, out);
    line(node.closeAt, node.end);
}

}  // namespace

bool FormatXml(const std::string& text, const std::string& indent, const std::string& eol,
               std::string& out) {
    Xml xml(text);
    std::vector<Node> nodes;
    bool significant = false;
    if (!xml.Read(nodes, significant, 0) || !xml.Done() || significant) return false;
    std::string result;
    for (const Node& node : nodes) Write(text, node, 0, indent, eol, result);
    // Keep a final line ending if there was one.
    if (!text.empty() && (text.back() == '\n' || text.back() == '\r')) result += eol;
    out.swap(result);
    return true;
}

}  // namespace simpletext
