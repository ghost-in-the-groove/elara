# elara: the Qt Quick desktop application. Qt draws, JUCE plays (ADR-0002);
# the app talks to audio only through elara::audio_juce's plain C++ API.
qt_standard_project_setup(REQUIRES 6.12
  I18N_SOURCE_LANGUAGE en
  I18N_TRANSLATED_LANGUAGES es)

# Painting of display lists and the list models the views show, in a library
# of their own so that tests link them without the QML application.
add_library(elara_app_view STATIC
  src/command_search.cpp
  src/general_midi.cpp
  src/included_sound.cpp
  src/key_map.cpp
  src/keyboard_guide.cpp
  src/mix_changes.cpp
  src/recent_scores.cpp
  src/recovery_store.cpp
  src/score_painter.cpp
  src/track_list.cpp
  src/updates.cpp
  src/window_state.cpp)
target_include_directories(elara_app_view PUBLIC src)
# Qt Network asks GitHub whether a newer Elara is out (ADR-0192).
target_link_libraries(elara_app_view PUBLIC Qt6::Gui elara::notation elara::update PRIVATE elara::io Qt6::Network)
elara_source_warnings(src/command_search.cpp src/general_midi.cpp src/included_sound.cpp src/key_map.cpp
  src/keyboard_guide.cpp src/mix_changes.cpp src/recent_scores.cpp src/recovery_store.cpp
  src/score_painter.cpp src/track_list.cpp src/updates.cpp src/window_state.cpp)

# The app icon (ADR-0064), drawn from icons/elara.svg at build time by a tool of
# its own: PNG images for the window, an .ico file for the Windows executable
# and an .icns file for the macOS bundle. Linux desktops take the SVG itself.
add_library(elara_app_icon STATIC src/app_icon.cpp)
target_include_directories(elara_app_icon PUBLIC src)
target_link_libraries(elara_app_icon PUBLIC Qt6::Gui Qt6::Svg)
elara_source_warnings(src/app_icon.cpp)

add_executable(elara_icon_files tools/icon_files.cpp)
set_target_properties(elara_icon_files PROPERTIES OUTPUT_NAME elara-icon-files)
target_link_libraries(elara_icon_files PRIVATE elara_app_icon)
elara_source_warnings(tools/icon_files.cpp)

set(ELARA_ICON_DIR "${CMAKE_CURRENT_BINARY_DIR}/icon")
set(_elara_icon_pngs)
foreach(size IN ITEMS 16 24 32 48 64 128 256)
  list(APPEND _elara_icon_pngs "${ELARA_ICON_DIR}/elara-${size}.png")
endforeach()
add_custom_command(
  OUTPUT ${_elara_icon_pngs} "${ELARA_ICON_DIR}/elara.ico" "${ELARA_ICON_DIR}/elara.icns"
  # On Windows the tool finds the Qt libraries on PATH.
  COMMAND "${CMAKE_COMMAND}" -E env --modify "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    "$<TARGET_FILE:elara_icon_files>" "${CMAKE_CURRENT_SOURCE_DIR}/icons/elara.svg"
    "${ELARA_ICON_DIR}"
  DEPENDS elara_icon_files icons/elara.svg
  COMMENT "Drawing the app icon"
  VERBATIM)

qt_add_executable(elara WIN32 MACOSX_BUNDLE
  src/main.cpp)

# macOS asks the user before an app may listen to the microphone (the tuner,
# ADR-0029), and quits an app whose Info.plist does not say why it wants to.
set_target_properties(elara PROPERTIES
  MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
  MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.ghost-in-the-groove.elara"
  MACOSX_BUNDLE_BUNDLE_NAME "Elara"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
  MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}")

# The theme is one object shared by every QML file.
set_source_files_properties(qml/Theme.qml qml/Icons.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(elara
  URI Elara.App
  VERSION 1.0
  QML_FILES
    qml/Main.qml
    qml/Theme.qml
    qml/Icons.qml
    qml/CommandBar.qml
    qml/SongString.qml
    qml/Readout.qml
    qml/StatusBar.qml
    qml/AppMenuBar.qml
    qml/AppMenu.qml
    qml/AppMenuItem.qml
    qml/AppMenuSeparator.qml
    qml/Picker.qml
    qml/Scroll.qml
    qml/Field.qml
    qml/Stepper.qml
    qml/Fader.qml
    qml/Chip.qml
    qml/TextButton.qml
    qml/Sheet.qml
    qml/AppDialog.qml
    qml/Elevation.qml
    qml/ScoreView.qml
    qml/EntryBar.qml
    qml/EffectsPalette.qml
    qml/CommandPalette.qml
    qml/MeasurePopup.qml
    qml/MixPopup.qml
    qml/GripCard.qml
    qml/RecoveryDialog.qml
    qml/WordsPopup.qml
    qml/LyricsPopup.qml
    qml/SignatureFields.qml
    qml/SymbolCard.qml
    qml/WelcomePane.qml
    qml/SegmentedControl.qml
    qml/IconButton.qml
    qml/Icon.qml
    qml/Logo.qml
    qml/MusicSymbol.qml
    qml/TunerPane.qml
    qml/UpdatesDialog.qml
    qml/LayoutSettingsDialog.qml
    qml/SongPane.qml
    qml/TuningFields.qml
    qml/PracticeControls.qml
    qml/PedalDialog.qml
    qml/KeysDialog.qml
    qml/KeyboardGuide.qml
    qml/SongTabs.qml
    qml/ProgramMenu.qml
  SOURCES
    src/audio_controller.hpp
    src/audio_controller.cpp
    src/key_names.hpp
    src/qml_types.hpp
    src/quit_as_crash.hpp
    src/quit_as_crash.cpp
    src/caret_editor.hpp
    src/caret_editor.cpp
    src/score_common.hpp
    src/score_document.hpp
    src/score_document.cpp
    src/document_set.hpp
    src/document_set.cpp
    src/score_page.hpp
    src/score_page.cpp
    src/startup.hpp
    src/startup.cpp
    src/tuner_controller.hpp
    src/tuner_controller.cpp
    src/pedal_controller.hpp
    src/pedal_controller.cpp)

# Translations of the UI strings (qsTr/tr), compiled into the executable under
# :/i18n. The `update_translations` target runs lupdate to refresh the .ts
# files from the sources; each build compiles them with lrelease.
qt_add_translations(elara
  SOURCE_TARGETS elara elara_app_view
  TS_FILE_DIR i18n
  TS_FILE_BASE elara
  RESOURCE_PREFIX /i18n
  LUPDATE_OPTIONS -no-obsolete -locations none)

# The fonts scores are painted with, and the controls style, built into the
# executable so that it finds them wherever it is installed.
qt_add_resources(elara "fonts"
  PREFIX "/fonts"
  BASE "${ELARA_FONT_DIR}"
  FILES
    "${ELARA_FONT_DIR}/Bravura.otf"
    "${ELARA_FONT_DIR}/Bravura.json"
    "${ELARA_FONT_DIR}/Arimo.ttf"
    "${ELARA_FONT_DIR}/Arimo-Italic.ttf"
    "${ELARA_FONT_DIR}/Arimo-Bold.ttf")
qt_add_resources(elara "style"
  PREFIX "/"
  FILES qtquickcontrols2.conf)
# The window's icon, at each size up to 256 pixels.
qt_add_resources(elara "icon"
  PREFIX "/icons"
  BASE "${ELARA_ICON_DIR}"
  FILES ${_elara_icon_pngs})

# The icon and version of the executable on Windows, and the icon of the bundle
# on macOS.
if(WIN32)
  set(_elara_icon_ico "${ELARA_ICON_DIR}/elara.ico")
  configure_file(elara.rc.in "${CMAKE_CURRENT_BINARY_DIR}/elara.rc" @ONLY)
  target_sources(elara PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/elara.rc")
  set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/elara.rc" PROPERTIES
    OBJECT_DEPENDS "${_elara_icon_ico}")
elseif(APPLE)
  set_source_files_properties("${ELARA_ICON_DIR}/elara.icns" PROPERTIES
    MACOSX_PACKAGE_LOCATION Resources)
  target_sources(elara PRIVATE "${ELARA_ICON_DIR}/elara.icns")
  set_target_properties(elara PROPERTIES MACOSX_BUNDLE_ICON_FILE elara.icns)
endif()

# The generated QML type registration includes each QML_ELEMENT header by its
# bare file name, so the directory holding those headers must be on the path.
target_include_directories(elara PRIVATE src)

target_link_libraries(elara PRIVATE
  Qt6::Quick
  Qt6::QuickControls2
  Qt6::Concurrent
  Qt6::Network
  elara_app_view
  elara::io
  elara::notation
  elara::core
  elara::audio_juce
  elara::audio_fluid)

# Strict warnings for our sources only, not for moc/qmlcache output.
elara_source_warnings(src/main.cpp src/audio_controller.cpp src/caret_editor.cpp
  src/quit_as_crash.cpp src/score_document.cpp
  src/score_page.cpp src/startup.cpp src/tuner_controller.cpp src/pedal_controller.cpp)

# Installing (ADR-0048): the app, then the Qt libraries, plugins and QML modules
# it uses, found by Qt's deployment (windeployqt, macdeployqt, or Qt's own on
# Linux). On Windows and Linux the offscreen platform plugin comes too, so a
# package can be smoke-tested without a screen (macOS uses its cocoa plugin).
# On Windows Qt's own translations come only for the languages the app speaks,
# and the compiler runtime as DLLs (see ElaraPackaging.cmake), not as its 25 MB
# installer.
install(TARGETS elara
  BUNDLE DESTINATION .
  RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
if(WIN32)
  install(FILES $<TARGET_RUNTIME_DLLS:elara> DESTINATION "${CMAKE_INSTALL_BINDIR}")
  # Left out (ADR-0145): the shader compilers, as Qt Quick draws through
  # Direct3D 11 with Windows' own d3dcompiler_47.dll (Windows 10 and later)
  # and only Direct3D 12 needs DXC; and plugins for what the app never does:
  # QML debugging, network information and TUIO touch over the network. Of the
  # TLS plugins only Windows' own Schannel comes, for the update check's HTTPS
  # (ADR-0192): OpenSSL's would need OpenSSL's libraries beside it.
  set(_elara_deploy_options INCLUDE_PLUGINS qoffscreen NO_COMPILER_RUNTIME
    DEPLOY_TOOL_OPTIONS "--translations;en,es;--no-system-d3d-compiler;--no-system-dxc-compiler;--skip-plugin-types;qmltooling,networkinformation,generic;--exclude-plugins;qopensslbackend,qcertonlybackend")
elseif(NOT APPLE AND TARGET Qt6::QOffscreenIntegrationPlugin)
  # Qt's Linux deployment brings only the default platform plugin (xcb).
  install(FILES $<TARGET_FILE:Qt6::QOffscreenIntegrationPlugin> DESTINATION plugins/platforms)
endif()
if(NOT WIN32 AND NOT APPLE)
  # The desktop entry and its icon, named after the app's id (ADR-0064).
  set(_elara_app_id io.github.ghost_in_the_groove.Elara)
  install(FILES elara.desktop
    DESTINATION "${CMAKE_INSTALL_DATADIR}/applications"
    RENAME "${_elara_app_id}.desktop")
  install(FILES icons/elara.svg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps"
    RENAME "${_elara_app_id}.svg")
  install(FILES "${ELARA_ICON_DIR}/elara-256.png"
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps"
    RENAME "${_elara_app_id}.png")
endif()
# The SoundFont that comes with the packages (ADR-0069): every file of the
# folder `elara.py package` fetches MuseScore General and its licence into,
# where the app looks for it (included_sound.hpp). Left empty, there is none.
set(ELARA_SOUNDFONT_DIR "" CACHE PATH "Folder of the SoundFont installed with the app")
if(ELARA_SOUNDFONT_DIR)
  if(APPLE)
    set(_elara_soundfonts elara.app/Contents/Resources/soundfonts)
  else()
    set(_elara_soundfonts "${CMAKE_INSTALL_DATADIR}/elara/soundfonts")
  endif()
  install(DIRECTORY "${ELARA_SOUNDFONT_DIR}/" DESTINATION "${_elara_soundfonts}")
endif()
# The guitar SFZ instrument that comes with the packages (ADR-0072): the folder
# `elara.py package` fetches FreePats' clean electric guitar into, with its
# samples and licence, in a folder of its own where the app looks for it.
set(ELARA_GUITAR_SFZ_DIR "" CACHE PATH "Folder of the guitar SFZ instrument installed with the app")
if(ELARA_GUITAR_SFZ_DIR)
  if(APPLE)
    set(_elara_sfz elara.app/Contents/Resources/sfz)
  else()
    set(_elara_sfz "${CMAKE_INSTALL_DATADIR}/elara/sfz")
  endif()
  install(DIRECTORY "${ELARA_GUITAR_SFZ_DIR}/" DESTINATION "${_elara_sfz}/freepats-clean-guitar")
endif()
qt_generate_deploy_qml_app_script(
  TARGET elara
  OUTPUT_SCRIPT _elara_deploy_script
  NO_UNSUPPORTED_PLATFORM_ERROR
  ${_elara_deploy_options})
install(SCRIPT "${_elara_deploy_script}")
# Qt's deployment brings every Qt Quick Controls style, since QtQuick.Controls
# may pick any of them at run time. The app always picks Material
# (qtquickcontrols2.conf), which builds on Basic: the other styles' libraries,
# plugins and QML, and the native style only the Windows and macOS styles use,
# are removed from what was installed (ADR-0145). The packages' smoke tests run
# the app from what is left.
install(CODE [[
  file(GLOB_RECURSE _elara_installed LIST_DIRECTORIES true
    "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/*")
  set(_elara_removed 0)
  foreach(_elara_path IN LISTS _elara_installed)
    get_filename_component(_elara_name "${_elara_path}" NAME)
    string(TOLOWER "${_elara_name}" _elara_name)
    if(_elara_name MATCHES "quickcontrols2(fluentwinui3|fusion|imagine|universal|windows|macos|ios)"
        OR _elara_name MATCHES "quicknativestyle"
        OR _elara_path MATCHES "/QtQuick/Controls/(FluentWinUI3|Fusion|Imagine|Universal|Windows|macOS|iOS)$"
        OR _elara_path MATCHES "/QtQuick/NativeStyle$")
      if(EXISTS "${_elara_path}")
        file(REMOVE_RECURSE "${_elara_path}")
        math(EXPR _elara_removed "${_elara_removed} + 1")
      endif()
    endif()
  endforeach()
  message(STATUS "Removed ${_elara_removed} files and folders of unused Qt Quick Controls styles")
]])
