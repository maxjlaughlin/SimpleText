cmake_minimum_required(VERSION 3.24)

# Must be set before project() to take effect on macOS.
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest macOS to support")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(SimpleText VERSION 0.7.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SIMPLETEXT_BUILD_APP "Build the editor (downloads wxWidgets)" ON)

include(CTest)

add_library(simpletext_core STATIC src/file_argument.cpp src/file_io.cpp src/language.cpp
    src/line_tools.cpp src/session.cpp
    src/find_in_files.cpp src/json_tools.cpp src/xml_format.cpp)
target_include_directories(simpletext_core PUBLIC src)
find_package(Threads REQUIRED)
target_link_libraries(simpletext_core PUBLIC Threads::Threads)

if(SIMPLETEXT_BUILD_APP)
    # Static libraries only, without the parts of wxWidgets the editor never uses.
    set(wxBUILD_SHARED OFF CACHE BOOL "")
    set(wxBUILD_USE_STATIC_RUNTIME ON CACHE BOOL "")
    set(wxUSE_WEBVIEW OFF CACHE BOOL "")
    set(wxUSE_MEDIACTRL OFF CACHE BOOL "")
    set(wxUSE_OPENGL OFF CACHE STRING "")
    set(wxUSE_LIBTIFF OFF CACHE STRING "")

    include(FetchContent)
    FetchContent_Declare(wxWidgets
        URL https://github.com/wxWidgets/wxWidgets/releases/download/v3.4.0/wxWidgets-3.4.0.tar.bz2
        URL_HASH SHA256=e23668b201f7be4379db70006e307414657a1739300c3720f5915947533031f9
        DOWNLOAD_EXTRACT_TIMESTAMP FALSE
        EXCLUDE_FROM_ALL
        SYSTEM
    )
    FetchContent_MakeAvailable(wxWidgets)

    add_executable(SimpleText WIN32 MACOSX_BUNDLE src/app.cpp src/command_palette.cpp
        src/editor_tab.cpp src/find_bar.cpp src/highlight.cpp src/main_window.cpp
        src/search_panel.cpp src/settings.cpp src/xml_check.cpp)
    target_link_libraries(SimpleText PRIVATE simpletext_core wx::stc wx::aui wx::core wx::base)

    # Expat checks XML. Use the copy wxWidgets built, or the system's if it uses that.
    if(TARGET wxexpat)
        target_link_libraries(SimpleText PRIVATE wxexpat)
        target_include_directories(SimpleText SYSTEM PRIVATE
            "${wxwidgets_SOURCE_DIR}/src/expat/expat/lib")
        target_compile_definitions(SimpleText PRIVATE XML_STATIC)
    else()
        find_package(EXPAT REQUIRED)
        target_link_libraries(SimpleText PRIVATE EXPAT::EXPAT)
    endif()

    if(WIN32)
        # The manifest declares per-monitor DPI awareness. Without it Windows
        # stretches the window on scaled displays and the text looks blurry.
        configure_file(packaging/version.rc.in version.rc @ONLY)
        target_sources(SimpleText PRIVATE
            src/app.rc
            "${CMAKE_BINARY_DIR}/version.rc"
            "${wxwidgets_SOURCE_DIR}/include/wx/msw/wx_dpi_aware_pmv2.manifest")
    endif()

    set_target_properties(SimpleText PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_SOURCE_DIR}/packaging/Info.plist.in"
        MACOSX_BUNDLE_BUNDLE_NAME "SimpleText"
        MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.maxjlaughlin.simpletext"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )

    include(packaging/notices.cmake)
    set(notices "${CMAKE_BINARY_DIR}/THIRD_PARTY_NOTICES.txt")
    simpletext_write_notices("${wxwidgets_SOURCE_DIR}" "${notices}")

    if(APPLE)
        set(resources packaging/SimpleText.icns "${notices}")
        target_sources(SimpleText PRIVATE ${resources})
        set_source_files_properties(${resources} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        set_target_properties(SimpleText PROPERTIES MACOSX_BUNDLE_ICON_FILE SimpleText.icns)
    elseif(WIN32)
        # "cpack" makes the portable zip. macOS is zipped after signing instead.
        install(TARGETS SimpleText RUNTIME DESTINATION .)
        install(FILES "${notices}" README.md DESTINATION .)
        set(CPACK_GENERATOR ZIP)
        set(CPACK_PACKAGE_FILE_NAME SimpleText-Windows)
        include(CPack)
    endif()
endif()

if(BUILD_TESTING)
    add_executable(file_io_test tests/file_io_test.cpp)
    target_link_libraries(file_io_test PRIVATE simpletext_core)
    add_test(NAME file_io COMMAND file_io_test)

    add_executable(language_test tests/language_test.cpp)
    target_link_libraries(language_test PRIVATE simpletext_core)
    add_test(NAME language COMMAND language_test)

    add_executable(line_tools_test tests/line_tools_test.cpp)
    target_link_libraries(line_tools_test PRIVATE simpletext_core)
    add_test(NAME line_tools COMMAND line_tools_test)

    add_executable(session_test tests/session_test.cpp)
    target_link_libraries(session_test PRIVATE simpletext_core)
    add_test(NAME session COMMAND session_test)

    add_executable(tools_test tests/tools_test.cpp)
    target_link_libraries(tools_test PRIVATE simpletext_core)
    add_test(NAME tools COMMAND tools_test)
endif()
