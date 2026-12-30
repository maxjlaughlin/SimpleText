// Command line arguments of the form path, path:line or path:line:column.
#pragma once

#include <functional>
#include <string>

namespace simpletext {

struct FileArgument {
    std::string path;
    int line = 0;    // 1-based, 0 if not given
    int column = 0;  // 1-based, 0 if not given
};

// An argument naming an existing file is taken whole, even if it looks like it
// ends in a line number.
FileArgument ParseFileArgument(const std::string& argument,
                               const std::function<bool(const std::string&)>& exists);

}  // namespace simpletext
