# The fake game (README.md): our own Windows program that stands in for a game in EldenNet's tests, and its harness,
# which runs it under Wine on Xvfb and checks each behaviour from outside. Windows builds only (clang-cl with xwin,
# and MinGW-w64), with the tests on. Nothing in it is a game's.
if(NOT WIN32 OR NOT EN_BUILD_TESTS)
  return()
endif()
enable_language(RC)

add_executable(fakegame WIN32
  asm.cpp blocks.cpp describe.cpp faults.cpp hub.cpp keys.cpp main.cpp present.cpp selftest.cpp usage.cpp world.cpp fakegame.rc)
# d3d12.dll and dxgi.dll are loaded by name with --d3d12 alone (present.cpp), so every other case runs without them;
# graceui_test.h (third_party/graceui-sys) for GraceUI's test exports, read through GetProcAddress, never linked.
target_link_libraries(fakegame PRIVATE en_third_party en_graceui_sys user32 gdi32 shell32 winmm version)

# A stand-in mod loader, which starts the fake game as a loader of a player's own does (O271): the launcher joins it.
add_executable(fakeloader fakeloader.cpp)
target_link_libraries(fakeloader PRIVATE shell32 ole32)

# --- The harness: CTest runs each case of harness.py (its CASES) under Wine on Xvfb, or directly on Windows ------------
find_package(Python3 COMPONENTS Interpreter)
if(NOT Python3_Interpreter_FOUND)
  message(STATUS "The fake game's harness is skipped: no Python 3")
  return()
endif()
if(CMAKE_HOST_WIN32)
  set(_en_runner_args --native)
else()
  find_program(EN_WINE NAMES wine64 wine HINTS /usr/lib/wine /usr/lib64/wine
    DOC "wine64, for the Windows tests under Wine (the fake game's harness)")
  find_program(EN_XVFB_RUN NAMES xvfb-run DOC "xvfb-run, for the Windows tests that open a window")
  set(EN_WINE_PREFIX "${CMAKE_BINARY_DIR}/wineprefix" CACHE PATH
    "The Wine prefix the Windows tests run in (made by the first test; several hundred MB)")
  if(NOT EN_WINE OR NOT EN_XVFB_RUN)
    message(STATUS "The fake game's harness is skipped: it needs wine64 and xvfb-run (EN_WINE, EN_XVFB_RUN)")
    return()
  endif()
  set(_en_runner_args --wine ${EN_WINE} --xvfb-run ${EN_XVFB_RUN} --prefix ${EN_WINE_PREFIX})
endif()
if(MSVC)
  set(_en_toolchain clang-cl)
else()
  set(_en_toolchain mingw)
endif()

# Paths a case may name besides the fake game's own ({exe}, {vehprobe}): a later part that adds chain cases (the DLL,
# the launcher) appends its target here, as `--set <name>=$<TARGET_FILE:<target>>` and the name to _en_have, and
# harness.py lists a case that needs a path only when it is given.
set(_en_have loader)
set(_en_set --set loader=$<TARGET_FILE:fakeloader>)
# The derivation's offline round (part 3): the Windows eldennet-engine.exe, run under Wine on fakegame.exe with the fake
# game's leads (derive-leads.toml), against what --describe says.
if(TARGET eldennet-engine)
  list(APPEND _en_have engine leads)
  list(APPEND _en_set --set engine=$<TARGET_FILE:eldennet-engine> --set leads=${CMAKE_CURRENT_SOURCE_DIR}/derive-leads.toml)
endif()

# The GAL in game (part 4): galtest.dll, loaded into fakegame.exe, discovers the fake game's facts from gal/ files the
# harness writes from probe-exe's derive.json and gal-layout.toml.in, registers its task and reads every group.
if(TARGET galtest AND TARGET eldennet-engine)
  list(APPEND _en_have galtest gallayout)
  list(APPEND _en_set --set galtest=$<TARGET_FILE:galtest> --set gallayout=${CMAKE_CURRENT_SOURCE_DIR}/gal-layout.toml.in)
endif()

# The launcher and its crash watcher (part 7): eldennet-launcher starts the fake game, with galtest.dll as the DLL in
# the clang-cl build.
if(TARGET eldennet-launcher)
  list(APPEND _en_have launcher)
  list(APPEND _en_set --set launcher=$<TARGET_FILE:eldennet-launcher>)
  if(EN_PROBE)
    list(APPEND _en_have pictures)  # its launcher takes the read-only round's pictures (K264): no path, a word alone
  endif()
endif()

# EldenNet's DLL (part 6): eldennet.dll, and with the probe option probe/eldennet.dll (the read-only round), each
# installed by a case beside its gal/ and injected by the launcher (clang-cl).
if(TARGET eldennet AND TARGET eldennet-launcher AND TARGET eldennet-engine)
  list(APPEND _en_have eldennet)
  list(APPEND _en_set --set eldennet=$<TARGET_FILE:eldennet>)
  if(EN_SEARCH_MODEL_FILE)  # the net beside eldennet.dll (O284); without it memories are found by their words alone
    list(APPEND _en_have search_model)
    list(APPEND _en_set --set search_model=${EN_SEARCH_MODEL_FILE})
  endif()
  if(TARGET eldennet_probe)
    list(APPEND _en_have eldennet_probe)
    list(APPEND _en_set --set eldennet_probe=$<TARGET_FILE:eldennet_probe>)
  endif()
  if(TARGET eldennet_trial)  # the package of the trials' own DLL and the file that writes (EN_TRIAL; O268)
    list(APPEND _en_have eldennet_trial trial_writer)
    list(APPEND _en_set --set eldennet_trial=$<TARGET_FILE:eldennet_trial> --set trial_writer=$<TARGET_FILE:eldennet-trial>)
  endif()
  if(TARGET eldennet_hand)  # the DLL that hides the game's lines and the file that writes for it (EN_HAND; O267)
    list(APPEND _en_have eldennet_hand hand_writer)
    list(APPEND _en_set --set eldennet_hand=$<TARGET_FILE:eldennet_hand> --set hand_writer=$<TARGET_FILE:eldennet-hand>)
  endif()
  if("turn" IN_LIST EN_HAND_PLAY)  # the file that goes with the probe build in a test package (O261)
    list(APPEND _en_have hand_play)
    list(APPEND _en_set --set hand_play=$<TARGET_FILE:eldennet-hand-play>)
  endif()
  if(TARGET eldennet_off_game_host)  # the tests' program in the place of the dashboard's (proposal 0014)
    list(APPEND _en_have off_game_host)
    list(APPEND _en_set --set off_game_host=$<TARGET_FILE:eldennet_off_game_host>)
  endif()
  if(TARGET eldennet-dashboard)
    list(APPEND _en_have dashboard)
    list(APPEND _en_set --set dashboard=$<TARGET_FILE:eldennet-dashboard>)
  endif()
endif()

# The devkit's reader (proposal 0013 §13): its process as the DLL runs it, by itself on both toolchains; and Tools ›
# Devkit through the DLL with no game, over a graceui.dll of the tests' own (src/eldennet/tests/fake_graceui_dll.cpp).
if(TARGET eldennet_reader_check AND TARGET eldennet-devkit-child)
  list(APPEND _en_have reader_check devkit_child)
  list(APPEND _en_set --set reader_check=$<TARGET_FILE:eldennet_reader_check>
    --set devkit_child=$<TARGET_FILE:eldennet-devkit-child>)
endif()
if(TARGET eldennet_fake_graceui)
  list(APPEND _en_have fake_graceui)
  list(APPEND _en_set --set fake_graceui=$<TARGET_FILE:eldennet_fake_graceui>)
endif()

# GraceUI with EldenNet (part 12): the GraceUI folder of a test build of GraceUI (GRACEUI_TEST_EXPORTS), built from
# GraceUI's own repository as its BUILD.md says, which lays it out beside bin/ (graceui.dll, LICENSE.txt, NOTICE.txt
# and the graceui.toml listing them; GraceUI D165). A case installs that folder as it is in the fake game's folder;
# the fake game presents on Direct3D 12 and reads GraceUI's test exports.
set(EN_GRACEUI_DIR "" CACHE PATH "The GraceUI folder of a GraceUI test build (graceui.dll with its test exports and \
graceui.toml)")
if(EN_GRACEUI_DIR AND EXISTS ${EN_GRACEUI_DIR}/graceui.dll AND EXISTS ${EN_GRACEUI_DIR}/graceui.toml
   AND TARGET eldennet AND TARGET eldennet-launcher AND TARGET eldennet-engine)
  list(APPEND _en_have graceui)
  list(APPEND _en_set --set graceui=${EN_GRACEUI_DIR}/graceui.dll)
elseif(EN_GRACEUI_DIR)
  message(STATUS "The GraceUI cases are left out: EN_GRACEUI_DIR holds no graceui.dll and graceui.toml (GraceUI's "
                 "GraceUI folder, beside its bin), or the DLL is not built")
endif()

set(_en_harness ${CMAKE_CURRENT_SOURCE_DIR}/harness.py)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_en_harness})
list(JOIN _en_have "," _en_have_list)
execute_process(COMMAND ${Python3_EXECUTABLE} -I ${_en_harness} list --toolchain ${_en_toolchain}
  --have "${_en_have_list}"
  OUTPUT_VARIABLE _en_cases RESULT_VARIABLE _en_listed OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT _en_listed EQUAL 0)
  message(FATAL_ERROR "harness.py could not list its cases")
endif()
string(REPLACE "\n" ";" _en_cases "${_en_cases}")

# One Wine prefix serves every test: the first test makes it (or checks it), and no two tests run in it at once.
add_test(NAME fakegame.prefix COMMAND ${Python3_EXECUTABLE} -I ${_en_harness} setup ${_en_runner_args})
set_tests_properties(fakegame.prefix PROPERTIES FIXTURES_SETUP en_wine_prefix RESOURCE_LOCK en_wine TIMEOUT 300)
foreach(_en_case IN LISTS _en_cases)
  add_test(NAME fakegame.${_en_case}
    COMMAND ${Python3_EXECUTABLE} -I ${_en_harness} run ${_en_case} --toolchain ${_en_toolchain}
      --exe $<TARGET_FILE:fakegame> --vehprobe $<TARGET_FILE:vehprobe> ${_en_set}
      --work ${CMAKE_CURRENT_BINARY_DIR}/harness ${_en_runner_args})
  # Twice a case's four minutes: the harness runs a case once more when it failed with EldenNet's gate closed on a gap
  # (S14.1.r), and each try is bounded by the case's own timeout.
  set_tests_properties(fakegame.${_en_case} PROPERTIES
    FIXTURES_REQUIRED en_wine_prefix RESOURCE_LOCK en_wine TIMEOUT 480)
endforeach()
# The states twice and the menus are some thirty tasks at eight seconds each: longer than the rest's four minutes (and
# twice that, for the rerun).
foreach(_en_long IN ITEMS launcher-eldennet-read-twice launcher-eldennet-read-menus launcher-eldennet-read-camera
    launcher-eldennet-read-sets launcher-eldennet-read-talk launcher-eldennet-read-voice
    launcher-eldennet-read-tape launcher-eldennet-read-narrow launcher-eldennet-read-speaker
    launcher-eldennet-graceui-stops-files launcher-eldennet-graceui-stops-game
    launcher-eldennet-graceui-quiet)
  if(TEST fakegame.${_en_long})
    set_tests_properties(fakegame.${_en_long} PROPERTIES TIMEOUT 960)
  endif()
endforeach()
# The soak's four rounds of two minutes, once more after a gap (with EN_SOAK_ROUNDS in the environment, run it by hand:
# harness.py run launcher-eldennet-graceui-soak, whose own time limit follows the rounds).
if(TEST fakegame.launcher-eldennet-graceui-soak)
  set_tests_properties(fakegame.launcher-eldennet-graceui-soak PROPERTIES TIMEOUT 2000)
endif()
