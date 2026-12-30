#include "file_argument.h"

namespace simpletext {
namespace {

// Removes a trailing ":number" and returns the number, or 0 if there is none.
int TakeNumber(std::string& text) {
    const size_t colon = text.rfind(':');
    if (colon == std::string::npos || colon == 0) return 0;
    // A lone drive letter before the colon means "C:5" is a path.
    if (colon == 1) return 0;
    const std::string digits = text.substr(colon + 1);
    if (digits.empty() || digits.size() > 9 ||
        digits.find_first_not_of("0123456789") != std::string::npos) {
        return 0;
    }
    const int number = std::stoi(digits);
    if (number > 0) text.erase(colon);
    return number;
}

}  // namespace

FileArgument ParseFileArgument(const std::string& argument,
                               const std::function<bool(const std::string&)>& exists) {
    FileArgument result;
    result.path = argument;
    if (exists(argument)) return result;

    result.line = TakeNumber(result.path);
    if (result.line == 0 || exists(result.path)) return result;

    const int line = TakeNumber(result.path);
    if (line != 0) {
        result.column = result.line;
        result.line = line;
    }
    return result;
}

}  // namespace simpletext
