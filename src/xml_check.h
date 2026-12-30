// Well-formedness checking with Expat.
#pragma once

#include <string>

#include "json_tools.h"

// text is UTF-8, whatever its XML declaration says.
bool ValidateXml(const std::string& text, simpletext::TextError& error);
