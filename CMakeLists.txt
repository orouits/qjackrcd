cmake_minimum_required(VERSION 3.16)

project(qjackrcd VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

include(GNUInstallDirs)

# Qt6, jack, PipeWire and sndfile
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
find_package(Threads REQUIRED)

find_path(JACK_INCLUDE_DIR jack/jack.h)
find_library(JACK_LIBRARY jack)
find_path(SNDFILE_INCLUDE_DIR sndfile.h)
find_library(SNDFILE_LIBRARY sndfile)
find_path(PIPEWIRE_INCLUDE_DIR pipewire/pipewire.h PATH_SUFFIXES pipewire-0.3)
find_path(SPA_INCLUDE_DIR spa/param/param.h PATH_SUFFIXES spa-0.2)
find_library(PIPEWIRE_LIBRARY pipewire-0.3)
if(NOT JACK_INCLUDE_DIR OR NOT JACK_LIBRARY OR NOT SNDFILE_INCLUDE_DIR OR NOT SNDFILE_LIBRARY)
    message(FATAL_ERROR "jack and sndfile development packages are required")
endif()
if(NOT PIPEWIRE_INCLUDE_DIR OR NOT SPA_INCLUDE_DIR OR NOT PIPEWIRE_LIBRARY)
    message(FATAL_ERROR "PipeWire development package (libpipewire-0.3-dev) is required")
endif()

set(SOURCES
    src/jackbackend.cpp
    src/pipewirebackend.cpp
    src/main.cpp
    src/mainconsole.cpp
    src/mainwindow.cpp
    src/prerollbuffer.cpp
    src/qjrmeter.cpp
    src/recorder.cpp
)

set(HEADERS
    src/audiobackend.h
    src/audioringbuffer.h
    src/jackbackend.h
    src/pipewirebackend.h
    src/mainconsole.h
    src/mainwindow.h
    src/prerollbuffer.h
    src/qjrmeter.h
    src/recorder.h
)

add_executable(qjackrcd
    ${SOURCES}
    ${HEADERS}
    src/mainwindow.ui
    resources/qjackrcd.qrc
)

target_include_directories(qjackrcd PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${JACK_INCLUDE_DIR}
    ${SNDFILE_INCLUDE_DIR}
    ${PIPEWIRE_INCLUDE_DIR}
    ${SPA_INCLUDE_DIR}
)

target_link_libraries(qjackrcd PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Threads::Threads
    ${JACK_LIBRARY}
    ${PIPEWIRE_LIBRARY}
    ${SNDFILE_LIBRARY}
)

# Translations
set(TS_FILES
    translations/qjackrcd_cs.ts
    translations/qjackrcd_de.ts
    translations/qjackrcd_en.ts
    translations/qjackrcd_fr.ts
    translations/qjackrcd_it.ts
)

find_package(Qt6 QUIET OPTIONAL_COMPONENTS LinguistTools)
if(TARGET Qt6::lrelease)
    set(LRELEASE_EXECUTABLE $<TARGET_FILE:Qt6::lrelease>)
else()
    set(_qt_tool_dirs
        /usr/lib/qt6/bin
        /usr/lib/${CMAKE_LIBRARY_ARCHITECTURE}/qt6/bin
    )
    foreach(_tool Qt6::moc Qt6::rcc)
        if(TARGET ${_tool})
            get_target_property(_loc ${_tool} IMPORTED_LOCATION)
            if(_loc)
                get_filename_component(_real "${_loc}" REALPATH)
                get_filename_component(_dir "${_real}" DIRECTORY)
                list(APPEND _qt_tool_dirs "${_dir}" "${_dir}/../bin" "${_dir}/../libexec")
            endif()
        endif()
    endforeach()
    find_program(LRELEASE_EXECUTABLE
        NAMES lrelease-qt6 lrelease
        HINTS ${_qt_tool_dirs}
    )
endif()
if(NOT LRELEASE_EXECUTABLE)
    message(FATAL_ERROR "lrelease not found (install Qt Linguist tools)")
endif()

set(QM_DIR ${CMAKE_CURRENT_BINARY_DIR}/locale)
set(QM_FILES)
foreach(ts ${TS_FILES})
    get_filename_component(name ${ts} NAME_WE)
    set(qm ${QM_DIR}/${name}.qm)
    add_custom_command(
        OUTPUT ${qm}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${QM_DIR}
        COMMAND ${LRELEASE_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/${ts} -qm ${qm}
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${ts}
        VERBATIM
    )
    list(APPEND QM_FILES ${qm})
endforeach()

add_custom_target(translations ALL DEPENDS ${QM_FILES})
add_dependencies(qjackrcd translations)

# Man page
set(MAN_PAGE ${CMAKE_CURRENT_BINARY_DIR}/qjackrcd.1.gz)
find_program(LOWDOWN_EXECUTABLE NAMES lowdown)
if(LOWDOWN_EXECUTABLE)
    string(TIMESTAMP MAN_DATE "%Y-%m-%d" UTC)
    add_custom_command(
        OUTPUT ${MAN_PAGE}
        COMMAND sh -c "\"${LOWDOWN_EXECUTABLE}\" -Tman -s -M \"title=qjackrcd\" -M \"section=1\" -M \"source=QJackRcd ${PROJECT_VERSION}\" -M \"date=${MAN_DATE}\" \"${CMAKE_CURRENT_SOURCE_DIR}/README.md\" | gzip -9 > \"${MAN_PAGE}\""
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/README.md
        VERBATIM
    )
    add_custom_target(man ALL DEPENDS ${MAN_PAGE})
    add_dependencies(qjackrcd man)
else()
    message(WARNING "lowdown not found: man page will not be installed")
    set(MAN_PAGE "")
endif()

# Documentation
find_program(DOXYGEN_EXECUTABLE NAMES doxygen)
if(DOXYGEN_EXECUTABLE)
    add_custom_target(doxy
        COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/src/Doxyfile
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/src
        DEPENDS src/Doxyfile ${SOURCES} ${HEADERS} src/mainwindow.ui
        COMMENT "Generating API documentation with Doxygen"
        VERBATIM
    )
endif()

# Installation
install(TARGETS qjackrcd RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${QM_FILES} DESTINATION ${CMAKE_INSTALL_DATADIR}/qjackrcd/locale)
install(FILES qjackrcd.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES resources/qjackrcd.png DESTINATION ${CMAKE_INSTALL_DATADIR}/pixmaps)
if(MAN_PAGE)
    install(FILES ${MAN_PAGE} DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
endif()

# Release
add_custom_target(release
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/scripts/release.sh
            ${PROJECT_VERSION}
            ${CMAKE_CURRENT_BINARY_DIR}
            ${CMAKE_CURRENT_SOURCE_DIR}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    USES_TERMINAL
    COMMENT "Creating release v${PROJECT_VERSION}"
)
add_dependencies(release qjackrcd)
if(TARGET doxy)
    add_dependencies(release doxy)
else()
    message(WARNING "doxygen not found: the release target requires documentation")
endif()
