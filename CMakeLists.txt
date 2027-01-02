# Sonar Windows — Phase 0 buildable skeleton (no UI, no packaging).
# Derived from the Linux reference CMakeLists.txt (read-only) per
# ARCHITECTURE_DECISION.md sections 5 and 9.2. Vendored core only.
cmake_minimum_required(VERSION 3.21)
project(SonarWindowsSkeleton VERSION 1.22.4 LANGUAGES CXX)

if(NOT WIN32)
 message(FATAL_ERROR "Phase 0 skeleton targets Windows only.")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
 message(FATAL_ERROR "The Windows port requires an x64 Qt, compiler and GStreamer SDK.")
endif()
if(NOT MSVC)
 message(FATAL_ERROR "Phase 0 skeleton requires the MSVC x64 toolset.")
endif()

add_compile_definitions(SONAR_VERSION="${PROJECT_VERSION}")
# projectM 4 visualization enabled (roadmap 3.5): Windows prebuilt deps in
# deps/projectm4 (projectM 4.1.8 + GLEW; local framebuffer patch — see the
# reference PROJECTM-WINDOWS.md). MPRIS is Linux-only (reference lines 16-20).
add_compile_definitions(SONAR_ENABLE_PROJECTM=1 SONAR_PROJECTM_MODERN=1 SONAR_ENABLE_MPRIS=0)
set(SONAR_UPDATE_REPOSITORY "Avergueiro/Sonar" CACHE STRING "Public GitHub owner/repo for release updates")
if(SONAR_UPDATE_REPOSITORY AND NOT SONAR_UPDATE_REPOSITORY MATCHES "^[A-Za-z0-9][A-Za-z0-9-]*/[A-Za-z0-9_][A-Za-z0-9_.-]*$")
 message(FATAL_ERROR "SONAR_UPDATE_REPOSITORY must be a GitHub owner/repo")
endif()
add_compile_definitions(SONAR_UPDATE_REPOSITORY="${SONAR_UPDATE_REPOSITORY}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(/utf-8 /Zc:__cplusplus)
add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 OpenGL Widgets Sql Network Test)
include(cmake/CheckQtToolchain.cmake)
qt_standard_project_setup()
include(cmake/Dependencies.cmake)

# --- projectM 4 (roadmap 3.5): vendored Windows prebuilt in deps/projectm4 ---
# The projectM4 package config calls find_dependency(GLEW) on Windows; the
# bundled GLEW config/headers/lib resolve through the same prefix path.
list(PREPEND CMAKE_PREFIX_PATH "${CMAKE_CURRENT_SOURCE_DIR}/deps/projectm4")
find_package(projectM4 4.1.8 REQUIRED CONFIG NAMES projectM4 libprojectM)
find_package(GLEW REQUIRED)
# Shared by sonar-modern and every QML-loading test suite (they all previously
# compiled the ProjectMView stub; now they compile the projectM 4 host).
set(SONAR_PROJECTM_SOURCES src/ProjectMViewModern.cpp src/ProjectMPaths.h src/ProjectMView.h)
set(SONAR_PROJECTM_LINKS libprojectM::projectM GLEW::GLEW)

# --- Shared core static libraries (vendored, unchanged from reference) ---
add_library(sonar_presets STATIC src/PresetStore.cpp src/PresetStore.h)
target_link_libraries(sonar_presets PUBLIC Qt6::Core)
target_include_directories(sonar_presets PUBLIC src)

add_library(sonar_audio STATIC src/AudioEngine.cpp src/AudioEngine.h)
target_link_libraries(sonar_audio PUBLIC Qt6::Core Qt6::Gui PRIVATE Sonar::GStreamer)
target_include_directories(sonar_audio PUBLIC src)

# --- Windows platform layer (Phase 1) ---
# DesktopServices keeps its upstream public contract byte-identical; Linux/X11
# behavior stays compiled out behind the existing Q_OS guards (LauncherIcon.h is
# header-only here; LauncherIcon::update is only referenced under Q_OS_LINUX).
add_library(sonar_platform STATIC
 src/DesktopServices.cpp src/DesktopServices.h
 src/WindowsTrayIcon.cpp src/WindowsTrayIcon.h
 src/WindowsMediaIntegration.cpp src/WindowsMediaIntegration.h
 src/DesktopToolTip.cpp src/DesktopToolTip.h)
target_link_libraries(sonar_platform PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Widgets PRIVATE sonar_audio shell32 user32 gdi32 windowsapp runtimeobject Sonar::TagLib)
target_include_directories(sonar_platform PUBLIC src)

# --- Phase 2A: first real visual application (sonar-modern.exe) ---
# Mirrors reference CMakeLists line 68 (sources) + line 121 (links). Catalog and
# friends compile directly into the exe exactly like the reference target.
# Icon/version resource: src\sonar_app.rc embeds assets\icons\sonar.ico (built
# by scripts\make-sonar-ico.ps1 from references\icons-modes\sonar-brand-unified.png)
# plus VERSIONINFO — the reference's Sonar.ico never existed in this tree; the
# brand PNG fills that gap. Keep the rc version in sync with project() above.
qt_add_executable(sonar-modern WIN32
 src/main.cpp
 src/sonar_app.rc
 src/StartupIntro.cpp src/StartupIntro.h
 src/DiscordRichPresence.cpp src/DiscordRichPresence.h
 src/DiscordIpc.cpp src/DiscordIpc.h
 src/EasterEggController.cpp src/EasterEggController.h
 ${SONAR_PROJECTM_SOURCES}
 src/UpdateService.cpp src/UpdateService.h src/UpdateHandoff.cpp src/UpdateHandoff.h
 src/LocalLyrics.cpp src/LocalLyrics.h
 src/OnlineLyrics.cpp src/OnlineLyrics.h
 src/ListeningStats.cpp src/ListeningStats.h
 src/SessionQueue.cpp src/SessionQueue.h
 src/Catalog.cpp src/Catalog.h
 src/PlaylistFile.cpp src/PlaylistFile.h
 src/LibraryStore.cpp src/LibraryStore.h
 src/MetadataReader.cpp src/MetadataReader.h)
target_include_directories(sonar-modern PRIVATE src)
target_compile_definitions(sonar-modern PRIVATE SONAR_DISCORD_APPLICATION_ID="1585520706047840423")
# Resource strategy: same as reference — qt_add_resources with PREFIX "/" over
# the qml tree + named assets. assets/skins/** is excluded upstream (third-party
# artwork not redistributed), so skin images are deliberately not vendored.
file(GLOB SONAR_QML_RESOURCES RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS "qml/*.qml" "qml/*.js")
set(SONAR_APP_RESOURCES ${SONAR_QML_RESOURCES}
 assets/shaders/ocean-caustics.frag assets/shaders/glass-blur.frag
 assets/shaders/glass-blur.frag.qsb assets/shaders/ocean-caustics.frag.qsb
 assets/shaders/squircle-mask.frag assets/shaders/squircle-mask.frag.qsb
 assets/manifesto.md assets/sonar-startup.wav
 translations/en.json translations/pt_BR.json
 packaging/SonarModern.desktop
 assets/themes/siren-ocean.png assets/themes/coral-ocean.png
 assets/themes/jellyfish-ocean.png assets/themes/emerald-ocean.png assets/themes/gold-ocean.png
 "references/icons-modes/sonar-brand-unified.png"
 "references/icons-modes/sonar-default-2026.png"
 "references/icons-modes/sonar-abyss-2026.png"
 "references/icons-modes/sonar-maelstrom-2026.png"
 "references/icons-modes/sonar-default-tilted.png"
 "references/icons-modes/sonar-maelstrom-transparent-v2.png"
 "references/icons-modes/sonar-lite.png"
 "references/icons-modes/sonar-siren.png"
 "references/icons-modes/sonar-coral.png"
 "references/icons-modes/sonar-jellyfish.png"
 "references/icons-modes/sonar music player default icon ver2.png"
 "references/icons-modes/sonar music player abyss mode ver2.png"
 "references/icons-modes/sonar music player maelstrom mode ver1.png"
 "references/icons-modes/sonar music player maelstrom neon mode ver2.png")
qt_add_resources(sonar-modern ui PREFIX "/" FILES ${SONAR_APP_RESOURCES})
target_link_libraries(sonar-modern PRIVATE sonar_platform sonar_audio sonar_presets ${SONAR_PROJECTM_LINKS}
 Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::OpenGL Qt6::Network Qt6::Sql
 Sonar::TagLib Sonar::GStreamer)

# projectM 4 runtime deployment next to sonar-modern.exe: the prebuilt DLLs
# plus the 12 CC0 Sonar presets under data/projectM/presets (resolved by
# ProjectMPaths.h; SONAR_PROJECTM_PRESET_DIR overrides at runtime). All test
# executables land in the same output directory, so the DLLs resolve there too.
add_custom_command(TARGET sonar-modern POST_BUILD
 COMMAND ${CMAKE_COMMAND} -E copy_if_different
  "${CMAKE_CURRENT_SOURCE_DIR}/deps/projectm4/bin/projectM-4.dll"
  "${CMAKE_CURRENT_SOURCE_DIR}/deps/projectm4/bin/glew.dll"
  $<TARGET_FILE_DIR:sonar-modern>
 COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different
  "${CMAKE_CURRENT_SOURCE_DIR}/assets/projectM/presets"
  "$<TARGET_FILE_DIR:sonar-modern>/data/projectM/presets")

# --- Portable CTest suites (9; UI/UiTest excluded from Phase 0) ---
include(CTest)

qt_add_executable(profile-settings-test tests/ProfileSettingsTest.cpp)
target_include_directories(profile-settings-test PRIVATE src)
target_link_libraries(profile-settings-test PRIVATE Qt6::Core Qt6::Test)
add_test(NAME profile-settings COMMAND profile-settings-test -o -,txt)

qt_add_executable(preset-store-test tests/PresetStoreTest.cpp)
target_link_libraries(preset-store-test PRIVATE sonar_presets Qt6::Test)
add_test(NAME preset-store COMMAND preset-store-test -o -,txt)

qt_add_executable(file-identity-test tests/FileIdentityTest.cpp)
target_include_directories(file-identity-test PRIVATE src)
target_link_libraries(file-identity-test PRIVATE Qt6::Core Qt6::Test)
add_test(NAME file-identity COMMAND file-identity-test -o -,txt)

qt_add_executable(catalog-test tests/CatalogTest.cpp src/Catalog.cpp src/Catalog.h src/PlaylistFile.cpp src/PlaylistFile.h src/LibraryStore.cpp src/LibraryStore.h src/MetadataReader.cpp src/MetadataReader.h)
target_include_directories(catalog-test PRIVATE src)
target_link_libraries(catalog-test PRIVATE Qt6::Sql Sonar::TagLib Qt6::Core Qt6::Test)
add_test(NAME catalog COMMAND catalog-test -o -,txt)

qt_add_executable(audio-test tests/AudioTest.cpp)
target_link_libraries(audio-test PRIVATE sonar_audio Qt6::Test Sonar::GStreamer)
add_test(NAME audio COMMAND audio-test -o -,txt)

# --- Phase 3B: real Windows audio output suite. Every slot skips unless
# SONAR_TEST_AUDIBLE=1 (same opt-in convention as AudioTest.systemOutput), so
# the default full-suite run stays device-independent; the enabled variant
# (audible-playback-system) is registered separately for explicit runs on
# machines with an audio endpoint. Uses the production AudioEngine path
# (playbin auto-sink -> native Windows sink), never the silent fakesink.
qt_add_executable(audible-playback-test tests/AudiblePlaybackTest.cpp)
target_include_directories(audible-playback-test PRIVATE tests)
target_link_libraries(audible-playback-test PRIVATE sonar_audio Qt6::Test Sonar::GStreamer)
file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" SONAR_AUDIBLE_FIXTURES_DIR)
target_compile_definitions(audible-playback-test PRIVATE SONAR_TEST_FIXTURE_DIR="${SONAR_AUDIBLE_FIXTURES_DIR}")
add_test(NAME audible-playback COMMAND audible-playback-test -o -,txt)
add_test(NAME audible-playback-system COMMAND audible-playback-test -o -,txt)

qt_add_executable(stats-test tests/StatsTest.cpp src/ListeningStats.cpp src/ListeningStats.h)
target_include_directories(stats-test PRIVATE src)
target_link_libraries(stats-test PRIVATE sonar_audio Qt6::Sql Qt6::Test)
add_test(NAME stats COMMAND stats-test -o -,txt)

qt_add_executable(lyrics-test tests/LyricsTest.cpp src/LocalLyrics.cpp src/LocalLyrics.h src/OnlineLyrics.cpp src/OnlineLyrics.h)
target_include_directories(lyrics-test PRIVATE src)
target_link_libraries(lyrics-test PRIVATE Sonar::TagLib Qt6::Network Qt6::Core Qt6::Test)
add_test(NAME lyrics COMMAND lyrics-test -o -,txt)

qt_add_executable(online-lyrics-test tests/OnlineLyricsTest.cpp src/OnlineLyrics.cpp src/OnlineLyrics.h src/LocalLyrics.cpp src/LocalLyrics.h)
target_include_directories(online-lyrics-test PRIVATE src)
target_link_libraries(online-lyrics-test PRIVATE Sonar::TagLib Qt6::Core Qt6::Network Qt6::Test)
add_test(NAME online-lyrics COMMAND online-lyrics-test -o -,txt)

qt_add_executable(update-service-test tests/UpdateServiceTest.cpp src/UpdateService.cpp src/UpdateService.h src/UpdateHandoff.cpp src/UpdateHandoff.h)
target_include_directories(update-service-test PRIVATE src)
target_link_libraries(update-service-test PRIVATE Qt6::Core Qt6::Gui Qt6::Network Qt6::Test)
add_test(NAME update-service COMMAND update-service-test -o -,txt)

# Phase 1B: focused native-platform runtime tests (tray + SMTC/app-command seam).
qt_add_executable(platform-test tests/PlatformTest.cpp)
target_include_directories(platform-test PRIVATE src)
target_link_libraries(platform-test PRIVATE sonar_platform sonar_audio Qt6::Gui Qt6::Test)
add_test(NAME platform COMMAND platform-test -o -,txt)

# --- Phase 2C: application smoke suite (real exe, isolated temp profile).
# Text-only checks inside app-smoke.ps1; the script sets its own process-scoped
# runtime env (Qt/GStreamer/TagLib), so no CTest ENVIRONMENT is required here.
add_test(NAME app-smoke COMMAND powershell -NoProfile -ExecutionPolicy Bypass -File "${CMAKE_CURRENT_SOURCE_DIR}/scripts/app-smoke.ps1")
set_tests_properties(app-smoke PROPERTIES TIMEOUT 240)

# --- Phase 2H: focused UiTest subset port (in-process QML + real backends).
# tests/UiTest.cpp is a verbatim line-range extraction of the Linux reference
# suite (read-only), curated for the seven queue/playback priority areas; see
# the provenance header inside that file. Mirrors reference CMakeLists.txt
# lines 165-169 with three Windows adaptations: LauncherIcon excluded (XDG
# desktop-entry, out of scope), the existing SONAR_APP_RESOURCES qrc reused,
# and scenario names passed as QTest slot filters exactly like the reference.
qt_add_executable(ui-test tests/UiTest.cpp
 src/UpdateService.cpp src/UpdateService.h src/UpdateHandoff.cpp src/UpdateHandoff.h
 ${SONAR_PROJECTM_SOURCES}
 src/Catalog.cpp src/Catalog.h src/PlaylistFile.cpp src/PlaylistFile.h
 src/LibraryStore.cpp src/LibraryStore.h src/MetadataReader.cpp src/MetadataReader.h
 src/SessionQueue.cpp src/SessionQueue.h
 src/LocalLyrics.cpp src/LocalLyrics.h src/OnlineLyrics.cpp src/OnlineLyrics.h
 src/ListeningStats.cpp src/ListeningStats.h src/EasterEggController.cpp src/EasterEggController.h)
target_include_directories(ui-test PRIVATE src)
target_link_libraries(ui-test PRIVATE sonar_platform sonar_audio sonar_presets ${SONAR_PROJECTM_LINKS}
 Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::OpenGL Qt6::Network Qt6::Sql Qt6::Test
 Sonar::TagLib Sonar::GStreamer)
qt_add_resources(ui-test ui PREFIX "/" FILES ${SONAR_APP_RESOURCES})
add_test(NAME ui COMMAND ui-test -o -,txt
 sessionQueueModelPreservesHistory
 queueSourcesAndAppend
 droppedAudioReplacesQueue
 playingTrackFollowsQueue
 nowPlayingOwnsPlaybackOrder
 restoredLibraryDoesNotAutoplay
 shuffleHistoryAndVisualOptions
 presentationModesAndHistory)
# Phase 2H documented exclusions (upstream scenarios that cannot pass against
# the CURRENT QML on ANY platform — both are absent from the Linux curated-17
# subset, reference CMakeLists.txt:168; see PHASE2H_REPORT.md section 4):
#  - realPlaybackQueueAndModes: asserts compact==true after setMode(1), but
#    setMode sets compact=false in every mode (Main.qml:736-740, byte-identical
#    in the Linux reference Main.qml:817). Its repeat/shuffle coverage is
#    retained via queueSourcesAndAppend + nowPlayingOwnsPlaybackOrder (passing).
#  - restoredPlaybackKeepsCurrentTrackAndQueue: final assertion expects
#    shuffle-off to restore natural order, but in a playlist-less library
#    onChanged's playlistCount===0 guard calls resetPlayback() right after
#    restorePlaybackSession(), wiping naturalQueue (Main.qml:729-731, shared
#    lineage). Save/restore/no-autoplay/current/shuffle/repeat assertions all
#    passed before the stale final one; restore coverage is retained via
#    restoredLibraryDoesNotAutoplay + sessionQueueModelPreservesHistory.

# --- Phase 3A: focused music-library integration suite.
# tests/LibraryImportTest.cpp exercises the existing Catalog/MetadataReader/
# LibraryStore stack end to end (stored deterministic fixtures in tests/fixtures,
# generated once by scripts/make-library-fixtures.ps1) plus the shipped
# qrc:/qml/Main.qml library view. Source/link list mirrors the ui-test target
# because the QML journey loads the real Main.qml in-process.
qt_add_executable(library-import-test tests/LibraryImportTest.cpp
 src/UpdateService.cpp src/UpdateService.h src/UpdateHandoff.cpp src/UpdateHandoff.h
 ${SONAR_PROJECTM_SOURCES}
 src/Catalog.cpp src/Catalog.h src/PlaylistFile.cpp src/PlaylistFile.h
 src/LibraryStore.cpp src/LibraryStore.h src/MetadataReader.cpp src/MetadataReader.h
 src/SessionQueue.cpp src/SessionQueue.h
 src/LocalLyrics.cpp src/LocalLyrics.h src/OnlineLyrics.cpp src/OnlineLyrics.h
 src/ListeningStats.cpp src/ListeningStats.h src/EasterEggController.cpp src/EasterEggController.h)
target_include_directories(library-import-test PRIVATE src)
target_link_libraries(library-import-test PRIVATE sonar_platform sonar_audio sonar_presets ${SONAR_PROJECTM_LINKS}
 Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::OpenGL Qt6::Network Qt6::Sql Qt6::Test
 Sonar::TagLib Sonar::GStreamer)
qt_add_resources(library-import-test ui PREFIX "/" FILES ${SONAR_APP_RESOURCES})
file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" SONAR_LIBRARY_FIXTURES_DIR)
target_compile_definitions(library-import-test PRIVATE SONAR_TEST_FIXTURE_DIR="${SONAR_LIBRARY_FIXTURES_DIR}")
add_test(NAME library-import COMMAND library-import-test -o -,txt)

# --- Phase 3C: queue/history/session suite on the real stack (real Main.qml,
# Catalog/LibraryStore SQLite, silent AudioEngine, real QueueController logic)
# with the stored fixtures + runtime WAVs as a six-track library.
qt_add_executable(queue-session-test tests/QueueSessionTest.cpp
 src/UpdateService.cpp src/UpdateService.h src/UpdateHandoff.cpp src/UpdateHandoff.h
 ${SONAR_PROJECTM_SOURCES}
 src/Catalog.cpp src/Catalog.h src/PlaylistFile.cpp src/PlaylistFile.h
 src/LibraryStore.cpp src/LibraryStore.h src/MetadataReader.cpp src/MetadataReader.h
 src/SessionQueue.cpp src/SessionQueue.h
 src/LocalLyrics.cpp src/LocalLyrics.h src/OnlineLyrics.cpp src/OnlineLyrics.h
 src/ListeningStats.cpp src/ListeningStats.h src/EasterEggController.cpp src/EasterEggController.h)
target_include_directories(queue-session-test PRIVATE src)
target_link_libraries(queue-session-test PRIVATE sonar_platform sonar_audio sonar_presets ${SONAR_PROJECTM_LINKS}
 Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::OpenGL Qt6::Network Qt6::Sql Qt6::Test
 Sonar::TagLib Sonar::GStreamer)
qt_add_resources(queue-session-test ui PREFIX "/" FILES ${SONAR_APP_RESOURCES})
file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" SONAR_QUEUE_FIXTURES_DIR)
target_compile_definitions(queue-session-test PRIVATE SONAR_TEST_FIXTURE_DIR="${SONAR_QUEUE_FIXTURES_DIR}")
add_test(NAME queue-session COMMAND queue-session-test -o -,txt)

# --- Phase 3D: Windows media integration suite (SMTC publication readback,
# WM_APPCOMMAND seam single-dispatch, artwork extraction, tray lifecycle via
# DesktopServices, repeated init/shutdown). Runs on the real desktop session
# (no offscreen) like platform-test, because SMTC and Shell_NotifyIconW need it.
qt_add_executable(media-integration-test tests/MediaIntegrationTest.cpp src/PlaylistFile.cpp src/PlaylistFile.h)
# DesktopServices::updateIcon loads the brand icon from the app qrc; the tray
# test needs that resource exactly like the other in-process suites.
qt_add_resources(media-integration-test ui PREFIX "/" FILES ${SONAR_APP_RESOURCES})
target_include_directories(media-integration-test PRIVATE src tests)
# Embedded-artwork regression injects TagLib pictures into fixture copies.
target_link_libraries(media-integration-test PRIVATE sonar_platform sonar_audio Qt6::Gui Qt6::Test Sonar::TagLib)
file(TO_CMAKE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" SONAR_MEDIA_FIXTURES_DIR)
target_compile_definitions(media-integration-test PRIVATE SONAR_TEST_FIXTURE_DIR="${SONAR_MEDIA_FIXTURES_DIR}")
add_test(NAME media-integration COMMAND media-integration-test -o -,txt)

# Phase 3E: Discord Rich Presence via the documented local RPC/IPC protocol
# (no SDK binaries). Tests run against an in-process fake Discord pipe server.
qt_add_executable(discord-presence-test tests/DiscordPresenceTest.cpp
 src/DiscordRichPresence.cpp src/DiscordRichPresence.h src/DiscordIpc.cpp src/DiscordIpc.h)
target_include_directories(discord-presence-test PRIVATE src)
target_link_libraries(discord-presence-test PRIVATE Qt6::Core Qt6::Test)
add_test(NAME discord-presence COMMAND discord-presence-test -o -,txt)
set_tests_properties(discord-presence PROPERTIES TIMEOUT 180)

# --- Phase 1C: Windows launcher (packaged-app startup shim) ---
# Standalone WIN32 executable; static CRT keeps it independent of the VC runtime
# redistributable, matching the upstream reference. No Qt/GStreamer linkage:
# it only arranges the environment and spawns sonar-modern.exe.
add_executable(sonar-launcher WIN32 launcher/Launcher.cpp launcher/sonar_launcher.rc)
target_link_libraries(sonar-launcher PRIVATE shell32 user32)
set_target_properties(sonar-launcher PROPERTIES
 MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# --- Phase F4/F5: native update helper (real installation workflow) ---
# Standalone WIN32 executable next to sonar-modern.exe; native Win32 only —
# no Qt/GStreamer linkage — static CRT like the launcher. F5: waits for the
# main application to exit, revalidates the contract (src/UpdateContract.h:
# installer SHA-256 vs marker, update-cache location, transaction metadata,
# installation directory), backs up + verifies the installation under the
# transaction directory, elevates once through the standard UAC prompt
# (ShellExecuteW runas self-relaunch), runs the verified installer with the
# Inno Setup silent conventions, validates startup via startup-confirmed.json
# and rolls back from the verified backup on any failure. shell32:
# ShellExecuteW; advapi32: token elevation check; bcrypt: SHA-256.
add_executable(sonar-update-helper WIN32 src/update_helper/SonarUpdateHelper.cpp)
target_include_directories(sonar-update-helper PRIVATE src)
target_link_libraries(sonar-update-helper PRIVATE shell32 advapi32 bcrypt)
set_target_properties(sonar-update-helper PROPERTIES
 MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_dependencies(sonar-modern sonar-update-helper)

# --- Test runtime environment: Qt/GStreamer/TagLib DLL resolution (process-scoped) ---
get_target_property(_sonar_qtcore_imported Qt6::Core IMPORTED_LOCATION)
if(NOT _sonar_qtcore_imported)
 get_target_property(_sonar_qtcore_imported Qt6::Core IMPORTED_LOCATION_RELEASE)
endif()
get_filename_component(SONAR_QT_BIN_DIR "${_sonar_qtcore_imported}" DIRECTORY)
set(SONAR_TEST_PATH "${SONAR_QT_BIN_DIR};${SONAR_GSTREAMER_ROOT}/bin;${SONAR_TAGLIB_ROOT}/bin;$ENV{PATH}")
# Escape ';' so CTest keeps the whole PATH in a single VAR=VALUE list entry.
string(REPLACE ";" "\\;" SONAR_TEST_PATH_ESC "${SONAR_TEST_PATH}")
set(SONAR_TEST_ENV "PATH=${SONAR_TEST_PATH_ESC};GST_PLUGIN_PATH=${SONAR_GSTREAMER_ROOT}/lib/gstreamer-1.0;GST_REGISTRY=${CMAKE_CURRENT_BINARY_DIR}/gst-registry.xml")
foreach(_sonar_test IN ITEMS profile-settings preset-store file-identity catalog audio stats lyrics online-lyrics update-service platform library-import audible-playback media-integration discord-presence)
 set_tests_properties(${_sonar_test} PROPERTIES ENVIRONMENT "${SONAR_TEST_ENV}")
endforeach()
# Phase 3D: SMTC publication polls real playback; generous but bounded.
set_tests_properties(media-integration PROPERTIES TIMEOUT 300)
# Phase 2H: the ui suite reuses SONAR_TEST_ENV for DLL/GStreamer resolution and
# additionally forces offscreen rendering + software backend, exactly like the
# reference CMakeLists.txt line 169 (set_tests_properties(ui PROPERTIES
# ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")).
set_tests_properties(ui PROPERTIES
 ENVIRONMENT "${SONAR_TEST_ENV};QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
 TIMEOUT 1200)
# Phase 3A: the library-import suite also loads the real Main.qml in-process,
# so it gets the same offscreen/software environment as the ui suite.
set_tests_properties(library-import PROPERTIES
 ENVIRONMENT "${SONAR_TEST_ENV};QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
 TIMEOUT 300)
# Phase 3C: the queue-session suite loads the real Main.qml in-process too.
set_tests_properties(queue-session PROPERTIES
 ENVIRONMENT "${SONAR_TEST_ENV};QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
 TIMEOUT 600)
# --- Waves scroll stability: focused QML suite driving the real
# qrc:/qml/StatisticsPanel.qml against a fake statistics source (no audio or
# database stack needed). Offscreen/software rendering like the ui suite.
qt_add_executable(waves-scroll-test tests/WavesScrollTest.cpp)
target_link_libraries(waves-scroll-test PRIVATE
 Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::Test)
qt_add_resources(waves-scroll-test ui PREFIX "/" FILES ${SONAR_APP_RESOURCES})
add_test(NAME waves-scroll COMMAND waves-scroll-test -o -,txt)
set_tests_properties(waves-scroll PROPERTIES
 ENVIRONMENT "${SONAR_TEST_ENV};QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
 TIMEOUT 180)
# --- Navigation-root suite: selected-section clicks return Artists/Playlists
# nested pages to their section root (real Main.qml + empty Catalog + silent
# AudioEngine, isolated profile; navigation state is the contract).
qt_add_executable(nav-root-test tests/NavigationRootTest.cpp
 src/UpdateService.cpp src/UpdateService.h src/UpdateHandoff.cpp src/UpdateHandoff.h
 ${SONAR_PROJECTM_SOURCES}
 src/Catalog.cpp src/Catalog.h src/PlaylistFile.cpp src/PlaylistFile.h
 src/LibraryStore.cpp src/LibraryStore.h src/MetadataReader.cpp src/MetadataReader.h
 src/SessionQueue.cpp src/SessionQueue.h
 src/LocalLyrics.cpp src/LocalLyrics.h src/OnlineLyrics.cpp src/OnlineLyrics.h
 src/ListeningStats.cpp src/ListeningStats.h src/EasterEggController.cpp src/EasterEggController.h)
target_include_directories(nav-root-test PRIVATE src)
target_link_libraries(nav-root-test PRIVATE sonar_platform sonar_audio sonar_presets ${SONAR_PROJECTM_LINKS}
 Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::OpenGL Qt6::Network Qt6::Sql Qt6::Test
 Sonar::TagLib Sonar::GStreamer)
qt_add_resources(nav-root-test ui PREFIX "/" FILES ${SONAR_APP_RESOURCES})
add_test(NAME nav-root COMMAND nav-root-test -o -,txt)
set_tests_properties(nav-root PROPERTIES
 ENVIRONMENT "${SONAR_TEST_ENV};QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
 TIMEOUT 180)
# --- File-open suite: the Windows file-association opening path — Main.qml's
# playDroppedFiles (queue replacement preserving the Windows selection order,
# invalid/unsupported filtering, no crash on all-invalid input) on the real
# Main.qml + Catalog + silent AudioEngine, isolated profile.
qt_add_executable(file-open-test tests/FileOpenTest.cpp
src/UpdateService.cpp src/UpdateService.h src/UpdateHandoff.cpp src/UpdateHandoff.h
${SONAR_PROJECTM_SOURCES}
src/Catalog.cpp src/Catalog.h src/PlaylistFile.cpp src/PlaylistFile.h
src/LibraryStore.cpp src/LibraryStore.h src/MetadataReader.cpp src/MetadataReader.h
src/SessionQueue.cpp src/SessionQueue.h
src/LocalLyrics.cpp src/LocalLyrics.h src/OnlineLyrics.cpp src/OnlineLyrics.h
src/ListeningStats.cpp src/ListeningStats.h src/EasterEggController.cpp src/EasterEggController.h)
target_include_directories(file-open-test PRIVATE src)
target_link_libraries(file-open-test PRIVATE sonar_platform sonar_audio sonar_presets ${SONAR_PROJECTM_LINKS}
Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::OpenGL Qt6::Network Qt6::Sql Qt6::Test
Sonar::TagLib Sonar::GStreamer)
qt_add_resources(file-open-test ui PREFIX "/" FILES ${SONAR_APP_RESOURCES})
add_test(NAME file-open COMMAND file-open-test -o -,txt)
set_tests_properties(file-open PROPERTIES
 ENVIRONMENT "${SONAR_TEST_ENV};QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
 TIMEOUT 300)
# --- Favorites-tab suite: the Tracks-section Favorites tab (libraryTab2 ->
# internal tab 2 via the [0,1,2,4] mapping) — favorites-only rows, live
# add/remove updates, search/sort inside the collection, favorites-only
# playback/shuffle and untouched Now Playing / Tracks / History tabs (real
# Main.qml + Catalog + silent AudioEngine, isolated profile).
qt_add_executable(favorites-tab-test tests/FavoritesTabTest.cpp
 src/UpdateService.cpp src/UpdateService.h src/UpdateHandoff.cpp src/UpdateHandoff.h
 ${SONAR_PROJECTM_SOURCES}
 src/Catalog.cpp src/Catalog.h src/PlaylistFile.cpp src/PlaylistFile.h
 src/LibraryStore.cpp src/LibraryStore.h src/MetadataReader.cpp src/MetadataReader.h
 src/SessionQueue.cpp src/SessionQueue.h
 src/LocalLyrics.cpp src/LocalLyrics.h src/OnlineLyrics.cpp src/OnlineLyrics.h
 src/ListeningStats.cpp src/ListeningStats.h src/EasterEggController.cpp src/EasterEggController.h)
target_include_directories(favorites-tab-test PRIVATE src)
target_link_libraries(favorites-tab-test PRIVATE sonar_platform sonar_audio sonar_presets ${SONAR_PROJECTM_LINKS}
 Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::OpenGL Qt6::Network Qt6::Sql Qt6::Test
 Sonar::TagLib Sonar::GStreamer)
qt_add_resources(favorites-tab-test ui PREFIX "/" FILES ${SONAR_APP_RESOURCES})
add_test(NAME favorites-tab COMMAND favorites-tab-test -o -,txt)
set_tests_properties(favorites-tab PROPERTIES
 ENVIRONMENT "${SONAR_TEST_ENV};QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
 TIMEOUT 300)
# --- Navigation-customization suite: customizable bottom navigation —
# mandatory Tracks/Artists/Settings always visible, six optional destinations
# default on and toggle independently via the persisted navigation*Enabled
# settings, safe Tracks fallback, restart persistence, and Equalizer /
# Visualizer / Game Mode moved out of the removed three-dot menu (real
# Main.qml + Catalog + silent AudioEngine, isolated profile).
qt_add_executable(navigation-customization-test tests/NavigationCustomizationTest.cpp
 src/UpdateService.cpp src/UpdateService.h src/UpdateHandoff.cpp src/UpdateHandoff.h
 ${SONAR_PROJECTM_SOURCES}
 src/Catalog.cpp src/Catalog.h src/PlaylistFile.cpp src/PlaylistFile.h
 src/LibraryStore.cpp src/LibraryStore.h src/MetadataReader.cpp src/MetadataReader.h
 src/SessionQueue.cpp src/SessionQueue.h
 src/LocalLyrics.cpp src/LocalLyrics.h src/OnlineLyrics.cpp src/OnlineLyrics.h
 src/ListeningStats.cpp src/ListeningStats.h src/EasterEggController.cpp src/EasterEggController.h)
target_include_directories(navigation-customization-test PRIVATE src)
target_link_libraries(navigation-customization-test PRIVATE sonar_platform sonar_audio sonar_presets ${SONAR_PROJECTM_LINKS}
 Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::OpenGL Qt6::Network Qt6::Sql Qt6::Test
 Sonar::TagLib Sonar::GStreamer)
qt_add_resources(navigation-customization-test ui PREFIX "/" FILES ${SONAR_APP_RESOURCES})
add_test(NAME navigation-customization COMMAND navigation-customization-test -o -,txt)
set_tests_properties(navigation-customization PROPERTIES
 ENVIRONMENT "${SONAR_TEST_ENV};QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
 TIMEOUT 300)
# --- Update-bell suite (F3): title bar control order (Updates / Always-on-Top /
# Minimize), bell-driven immediate manual check, update panel anchored below the
# bell, updateNotifications preference (default on, persisted, never disables
# manual checks) and the enriched Settings update section. Real Main.qml harness
# plus a standalone UpdatePanel harness driven by a stub player (no network).
qt_add_executable(update-bell-test tests/UpdateBellTest.cpp
 src/UpdateService.cpp src/UpdateService.h src/UpdateHandoff.cpp src/UpdateHandoff.h
 ${SONAR_PROJECTM_SOURCES}
 src/Catalog.cpp src/Catalog.h src/PlaylistFile.cpp src/PlaylistFile.h
 src/LibraryStore.cpp src/LibraryStore.h src/MetadataReader.cpp src/MetadataReader.h
 src/SessionQueue.cpp src/SessionQueue.h
 src/LocalLyrics.cpp src/LocalLyrics.h src/OnlineLyrics.cpp src/OnlineLyrics.h
 src/ListeningStats.cpp src/ListeningStats.h src/EasterEggController.cpp src/EasterEggController.h)
target_include_directories(update-bell-test PRIVATE src)
target_link_libraries(update-bell-test PRIVATE sonar_platform sonar_audio sonar_presets ${SONAR_PROJECTM_LINKS}
 Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Widgets Qt6::OpenGL Qt6::Network Qt6::Sql Qt6::Test
 Sonar::TagLib Sonar::GStreamer)
qt_add_resources(update-bell-test ui PREFIX "/" FILES ${SONAR_APP_RESOURCES})
add_test(NAME update-bell COMMAND update-bell-test -o -,txt)
set_tests_properties(update-bell PROPERTIES
 ENVIRONMENT "${SONAR_TEST_ENV};QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
 TIMEOUT 300)
# --- Update-handoff suite (F4/F5): native helper argument/marker validation via
# the built sonar-update-helper.exe exit codes, application-side marker
# creation/read/validation, F5 startup confirmation, process-creation failure
# (player keeps running) and duplicate-handoff prevention. Marker writes are
# redirected into a temporary profile (SONAR_MODERN_PROFILE_DIR) — never the
# real user profile.
qt_add_executable(update-handoff-test tests/UpdateHandoffTest.cpp src/UpdateHandoff.cpp src/UpdateHandoff.h)
target_include_directories(update-handoff-test PRIVATE src tests)
target_link_libraries(update-handoff-test PRIVATE Qt6::Core Qt6::Test)
add_dependencies(update-handoff-test sonar-update-helper update-fixture)
add_test(NAME update-handoff COMMAND update-handoff-test -o -,txt)
set_tests_properties(update-handoff PROPERTIES
 ENVIRONMENT "${SONAR_TEST_ENV}"
 TIMEOUT 300)
# --- F5 dual-mode test fixture: copied into temporary trees as the installer
# (installer mode) and as sonar-modern.exe (application mode); native Win32,
# static CRT, no Qt. See tests/fixtures/UpdateFixture.cpp.
add_executable(update-fixture WIN32 tests/fixtures/UpdateFixture.cpp)
set_target_properties(update-fixture PROPERTIES
 MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# --- Update-workflow suite (F5): the real installation workflow of the helper
# observed through exit codes and the transaction directory — parent waiting/
# timeout, SHA-256 mismatch, update-cache location, backup creation/
# verification/never-overwrite, installer failure/cancellation and startup
# timeout → rollback, success cleanup, interrupted-transaction preservation,
# rollback-failure preservation. All scenarios run on isolated QTemporaryDir
# fixtures; elevation is disabled through the documented test knob.
qt_add_executable(update-workflow-test tests/UpdateWorkflowTest.cpp)
target_include_directories(update-workflow-test PRIVATE src tests)
target_link_libraries(update-workflow-test PRIVATE Qt6::Core Qt6::Test)
add_dependencies(update-workflow-test sonar-update-helper update-fixture)
add_test(NAME update-workflow COMMAND update-workflow-test -o -,txt)
set_tests_properties(update-workflow PROPERTIES
 ENVIRONMENT "${SONAR_TEST_ENV}"
 TIMEOUT 600)
# Phase 3B: the enabled real-sink variant runs the production Windows audio
# output path; explicit opt-in runs only (device present required).
set_tests_properties(audible-playback-system PROPERTIES
 ENVIRONMENT "${SONAR_TEST_ENV};SONAR_TEST_AUDIBLE=1"
 TIMEOUT 180)