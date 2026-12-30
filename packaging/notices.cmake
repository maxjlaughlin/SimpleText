# Gathers the licenses of the code built into SimpleText into one file, which
# must travel with the program.
function(simpletext_write_notices wx_source output)
    set(text "SimpleText includes the following third-party software.\n"
             "This software is based in part on the work of the Independent JPEG Group.\n")
    foreach(file
            docs/licence.txt
            src/stc/scintilla/License.txt
            src/stc/lexilla/License.txt
            src/expat/expat/COPYING
            src/zlib/LICENSE
            src/png/LICENSE
            src/jpeg/README
            3rdparty/libwebp/COPYING
            3rdparty/pcre/LICENCE.md
            3rdparty/nanosvg/LICENSE.txt)
        if(NOT EXISTS "${wx_source}/${file}")
            message(FATAL_ERROR "License file is missing: ${file}")
        endif()
        file(READ "${wx_source}/${file}" license)
        string(APPEND text "\n\n===== ${file} =====\n\n${license}")
    endforeach()
    file(WRITE "${output}" "${text}")
endfunction()
