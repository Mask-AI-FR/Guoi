# Icons and fonts: into resources/ for the build folder, into share/guoi when
# installed. Language files and parsers are in Parsers.cmake.

# ── The icon of each file type (Material Icon Theme, MIT) ───────────────────
guoi_fetch_archive(GUOI_FILE_ICONS_DIR "${GUOI_FILE_ICONS_URL}" "${GUOI_FILE_ICONS_SHA256}"
    "material-icon-theme-${GUOI_FILE_ICONS_VERSION}.tgz")

function(guoi_copy_file_icons from into)
    if(EXISTS "${into}/.complete-${GUOI_FILE_ICONS_VERSION}")
        return()
    endif()
    file(REMOVE_RECURSE "${into}")
    file(COPY "${from}/dist/material-icons.json" "${from}/LICENSE" DESTINATION "${into}")
    file(GLOB drawings "${from}/icons/*.svg")
    # Folders have one plain drawing in Guoi, so their 584 are left out.
    list(FILTER drawings EXCLUDE REGEX "/folder[^/]*$")
    foreach(drawing IN LISTS drawings)
        get_filename_component(name "${drawing}" NAME)
        # Drawings made out of another one are called "x.clone.svg", but asked for as "x".
        string(REPLACE ".clone.svg" ".svg" name "${name}")
        file(COPY_FILE "${drawing}" "${into}/${name}")
    endforeach()
    file(TOUCH "${into}/.complete-${GUOI_FILE_ICONS_VERSION}")
endfunction()

guoi_copy_file_icons("${GUOI_FILE_ICONS_DIR}" "${GUOI_RESOURCES}/file-icons")
install(DIRECTORY "${GUOI_RESOURCES}/file-icons" DESTINATION share/guoi PATTERN ".complete-*" EXCLUDE)

# ── The logo: one drawing, inside the program and as the icon of the app ────
set(logo_file "${CMAKE_SOURCE_DIR}/src/look/logo.svg")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${logo_file}")
file(READ "${logo_file}" logo_text)
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/made/logo.cpp" @ONLY CONTENT
[==[// Made from src/look/logo.svg by cmake/Assets.cmake.
#include "look/logo.hpp"

const std::string_view guoi::look::kLogo = R"svg(@logo_text@)svg";
]==])
target_sources(guoi_look PRIVATE "${CMAKE_BINARY_DIR}/made/logo.cpp")

# ── What a desktop needs to show and start Guoi ─────────────────────────────
# It does not say that Guoi opens folders (inode/directory): on desktops without a
# fixed file manager, niri or sway, every folder would then open in Guoi.
file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/made/guoi.desktop" @ONLY CONTENT
[==[[Desktop Entry]
Type=Application
Name=Guoi
GenericName=Code editor
Comment=@PROJECT_DESCRIPTION@
Exec=guoi %F
Icon=guoi
Terminal=false
StartupNotify=true
StartupWMClass=guoi
Categories=Development;IDE;TextEditor;
Keywords=code;editor;text;program;git;
MimeType=text/plain;text/x-python;text/x-csrc;text/x-c++src;text/x-java;text/rust;text/css;text/html;text/markdown;application/json;application/javascript;application/x-shellscript;application/xml;application/x-yaml;application/toml;
]==])
install(FILES "${CMAKE_BINARY_DIR}/made/guoi.desktop" DESTINATION share/applications)
install(FILES "${logo_file}" DESTINATION share/icons/hicolor/scalable/apps RENAME guoi.svg)
