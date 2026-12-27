# en-launcher: eldennet-launcher.exe, our own launcher and crash watcher (ARCH §4, O5, O71; the first in-game build,
# part 7). Three parts:
# - en_launcher_core, portable and tested on Linux: Steam's KeyValues and the game's discovery, the save backups with
#   their BLAKE3 manifests, GraceUI's pre-flight (graceui.toml, with our own SHA-256), the appid file and the
#   launcher's state, launcher.toml, the command line, the texts, the watcher's records, the S0 spikes' tally, and the
#   runs' folders and the game's environment (S0-E, S4, and S0-A to S0-D), the S0 kind's tasks, words and the facts of
#   eldennet.dll's report of an S0 run (s0.hpp), and the console's bounded queue of lines (WHY§290).
# - eldennet-launcher (Windows builds): processes, injection, the watch block, the dev console and the Mark (src/win/).
# - eldennet-dashboard (Windows builds): the dashboard with the game closed (src/dash/, with dash.hpp's rules).
# It depends on en-gal's offline part only (the PE reader, builds.toml's gate and the reports' vocabularies; ARCH §2.3),
# and through it on en-proto, whose watch block it shares with EldenNet in the game; the launcher's program also on
# en-logs, which packs the logs: never on en-core, en_shell or any other module of ours, which the link rules below refuse
# when the build is configured.
set(EN_LAUNCHER_CORE_SOURCES
  ${CMAKE_CURRENT_SOURCE_DIR}/src/blake3.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/sha256.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/disk.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/graceui.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/release_folder.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/graceui_install.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/eldennet_install.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/zip.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/update.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/vdf.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/steam.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/installs.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/mods.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/home.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/copies.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/join.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/backup.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/appid.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/config.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/dash.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/place.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/options.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/texts.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/tasks.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/job_run.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/shots.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/notes.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/answers.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/save_compare.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/record.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/spikes.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/s0.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/observer_tasks.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/exe.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/lines.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/share_log.cpp)
add_library(en_launcher_core STATIC ${EN_LAUNCHER_CORE_SOURCES})
target_include_directories(en_launcher_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(en_launcher_core PUBLIC en_gal en_proto en_third_party)

if(WIN32)
  enable_language(RC)
  file(GLOB EN_LAUNCHER_WIN_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/win/*.cpp)
  # The manifest: the resource script embeds launcher.manifest as it stands, in both toolchains. lld-link's own merge
  # (/MANIFESTINPUT) rewrote its trustInfo with namespaced attributes (ms_asmv1:level), which Windows refuses with a
  # side-by-side error while Wine accepts them; so lld-link makes no manifest of its own (/MANIFEST:NO).
  set(EN_LAUNCHER_MANIFEST ${CMAKE_CURRENT_SOURCE_DIR}/src/win/launcher.manifest)
  set(EN_LAUNCHER_ICON ${CMAKE_CURRENT_SOURCE_DIR}/icon/eldennet.ico)
  set(EN_LAUNCHER_MANIFEST_RC "1 24 \"${EN_LAUNCHER_MANIFEST}\"")
  set(_en_manifest_source "")
  set(EN_PROGRAM eldennet-launcher)
  set(EN_PROGRAM_FILE EldenNet.exe)  # what a package calls it (O269)
  set(EN_PROGRAM_IS "EldenNet launcher and crash watcher")
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/src/win/launcher.rc.in ${CMAKE_CURRENT_BINARY_DIR}/launcher.rc @ONLY)
  set_property(SOURCE ${CMAKE_CURRENT_BINARY_DIR}/launcher.rc APPEND PROPERTY OBJECT_DEPENDS
    ${EN_LAUNCHER_MANIFEST} ${EN_LAUNCHER_ICON})
  add_executable(eldennet-launcher WIN32 ${EN_LAUNCHER_WIN_SOURCES} ${CMAKE_CURRENT_BINARY_DIR}/launcher.rc
    ${_en_manifest_source})
  # The report's vocabulary, with which the launcher lints the read-only round's report after its session (--read), is
  # en-gal's offline part's (lodestar.hpp), which en_launcher_core brings.
  target_link_libraries(eldennet-launcher PRIVATE en_launcher_core en_logs comdlg32 shell32 ole32 advapi32 iphlpapi d2d1 dwrite dwmapi winhttp)
  # The foes watch's pictures of the game's window (plan 19; the owner's O221, Engine's K264): compiled only into the
  # launcher of a tree with the probe option on, so that no release launcher can take a picture. The test below holds
  # either launcher to it by its imports.
  if(EN_PROBE)
    target_sources(eldennet-launcher PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/win/probe/shots.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/src/win/probe/note.cpp)
    target_compile_definitions(eldennet-launcher PRIVATE EN_LAUNCHER_SHOTS=1)
    target_link_libraries(eldennet-launcher PRIVATE gdi32)
  endif()
  if(MSVC)
    # /DEPENDENTLOADFLAG: the libraries it is linked to come from Windows' own folder, never from the program's. Installed,
    # it lies beside the game, where other mods put libraries under Windows' names (O269; Quarry's QY194).
    target_link_options(eldennet-launcher PRIVATE /MANIFEST:NO /DEPENDENTLOADFLAG:0x800)
  endif()
  target_compile_definitions(eldennet-launcher PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0A00
    EN_LAUNCHER_VERSION="${EN_VERSION_LABEL}")
  if(NOT MSVC)
    target_link_options(eldennet-launcher PRIVATE -municode)  # MinGW: the wide entry point, wWinMain
  endif()

  # eldennet-dashboard.exe: the dashboard with the game closed (O232; proposal 0014). It loads graceui.dll and
  # eldennet.dll and links neither, nor anything of the engine; what it shares with the launcher is named here.
  set(EN_PROGRAM eldennet-dashboard)
  set(EN_PROGRAM_FILE eldennet-dashboard.exe)
  set(EN_PROGRAM_IS "EldenNet's dashboard, with the game closed")
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/src/win/launcher.rc.in ${CMAKE_CURRENT_BINARY_DIR}/dashboard.rc @ONLY)
  set_property(SOURCE ${CMAKE_CURRENT_BINARY_DIR}/dashboard.rc APPEND PROPERTY OBJECT_DEPENDS
    ${EN_LAUNCHER_MANIFEST} ${EN_LAUNCHER_ICON})
  set(_en_shared ${EN_LAUNCHER_WIN_SOURCES})
  list(FILTER _en_shared INCLUDE REGEX "/src/win/(dashboard|dialogs|game|out|sys)\\.cpp$")
  add_executable(eldennet-dashboard WIN32 ${CMAKE_CURRENT_SOURCE_DIR}/src/dash/main.cpp ${_en_shared}
    ${CMAKE_CURRENT_BINARY_DIR}/dashboard.rc)
  target_link_libraries(eldennet-dashboard PRIVATE en_launcher_core comdlg32 shell32 ole32 advapi32 iphlpapi)
  target_compile_definitions(eldennet-dashboard PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0A00
    EN_LAUNCHER_VERSION="${EN_VERSION_LABEL}")
  if(MSVC)
    target_link_options(eldennet-dashboard PRIVATE /MANIFEST:NO /DEPENDENTLOADFLAG:0x800)
  else()
    target_link_options(eldennet-dashboard PRIVATE -municode)
  endif()
endif()

# ARCH §2.3: the launcher and its core link en-gal's offline part, en-proto and the header-only libraries, and no other
# target of the build (cmake/link_rules.cmake); the launcher itself en-logs too, which packs the logs. en_gal_game, the in-game part, is not among them either.
en_link_rule(en_launcher_core ALLOW en_gal en_proto en_third_party)
en_link_rule(eldennet-launcher ALLOW en_launcher_core en_gal en_logs en_proto en_third_party)
en_link_rule(eldennet-dashboard ALLOW en_launcher_core en_gal en_proto en_third_party)

if(EN_BUILD_TESTS)
  file(GLOB EN_LAUNCHER_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
  # en-gal's invented-image builder, for the gate's and the DLL check's tests.
  add_executable(en_launcher_tests ${EN_LAUNCHER_TESTS} ${PROJECT_SOURCE_DIR}/src/en-gal/tests/fake_image.cpp)
  target_include_directories(en_launcher_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/en-gal/tests)
  target_link_libraries(en_launcher_tests PRIVATE en_launcher_core en_doctest)
  add_test(NAME en_launcher_tests COMMAND en_launcher_tests)
  # The player's package (tools/release/build.py): packed from invented build trees, and refused for each of its reasons.
  if(NOT WIN32)
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND AND Python3_VERSION VERSION_GREATER_EQUAL 3.11)  # tomllib
      add_test(NAME en_release_package_tests
        COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/release/test_build.py)
      # Where two builds of a release differ, told by the part of the program (tools/release/reproduce.py).
      add_test(NAME en_release_reproduce_tests
        COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/release/test_reproduce.py)
    endif()
  endif()
  # tests/graceui-manifest.toml: the graceui.toml GraceUI's tools/release/manifest.py wrote (GraceUI D165; at 3d474fb)
  # for an invented GraceUI folder of ours, compiled into the tests byte for byte, so that every build reads the
  # committed file itself, under Wine too, with no path to it. The tests put EldenNet's floor in its version's place.
  set(_en_fixture ${CMAKE_CURRENT_SOURCE_DIR}/tests/graceui-manifest.toml)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_en_fixture})
  file(READ ${_en_fixture} _en_bytes HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _en_bytes "${_en_bytes}")
  file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/fixtures/graceui_manifest.inc CONTENT "${_en_bytes}\n" @ONLY)
  target_include_directories(en_launcher_tests PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/fixtures)
  # Package 50's four jobs as job files (tools/spikepkg/jobs/), which en-gal's tests compile in too (job_files_text.hpp).
  target_include_directories(en_launcher_tests PRIVATE ${PROJECT_BINARY_DIR}/src/en-gal/gen)
endif()

# Only the probe option's launcher can take a picture of the game's window (O221, K264): the sources name the capture
# in src/win/probe alone, and the built launcher's imports hold the capture's functions with the option and none of
# them without it.
if(EN_BUILD_TESTS AND WIN32 AND CMAKE_OBJDUMP)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    set(_en_capture off)
    if(EN_PROBE)
      set(_en_capture on)
    endif()
    add_test(NAME launcher_capture_check
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/capture_check.py
        --source ${CMAKE_CURRENT_SOURCE_DIR} --objdump ${CMAKE_OBJDUMP} --exe $<TARGET_FILE:eldennet-launcher>
        --capture ${_en_capture})
  endif()
endif()
