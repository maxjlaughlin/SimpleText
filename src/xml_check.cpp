#include "xml_check.h"

#include <expat.h>

#include <algorithm>
#include <climits>

bool ValidateXml(const std::string& text, simpletext::TextError& error) {
    if (text.size() > INT_MAX) {
        error = {0, "This text is too large to check."};
        return false;
    }
    // Naming the encoding overrides the declaration: the text in memory is UTF-8.
    XML_Parser parser = XML_ParserCreate("UTF-8");
    if (!parser) {
        error = {0, "Out of memory."};
        return false;
    }
    const bool ok = XML_Parse(parser, text.data(), static_cast<int>(text.size()), XML_TRUE) !=
                    XML_STATUS_ERROR;
    if (!ok) {
        const XML_Index at = XML_GetCurrentByteIndex(parser);
        error.offset = at < 0 ? 0 : std::min(static_cast<size_t>(at), text.size());
        error.message = XML_ErrorString(XML_GetErrorCode(parser));
    }
    XML_ParserFree(parser);
    return ok;
}
