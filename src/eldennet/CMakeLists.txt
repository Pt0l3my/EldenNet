# eldennet: the DLL the launcher loads into the game (part 6 of the first in-game build; ARCH §2.2, §3): DllMain and the
# instance marker, T1's init machine, the threads v0.1 needs (T6 the core, T10 the watcher, T11 the log writer), the
# scrubbed logger, the numbers-only recorder, the watch block's status and the crash filter, and, in a probe build, the
# read-only round.
# Two parts:
# - en_shell, portable and tested on Linux and under Wine in every build: settings.toml, the log lines, the channels,
#   the recorder's lines, the safety checks' file names, the S0 runs' report (spikerun.hpp), Tools › Workshop's
#   keeping (workshop.hpp), AI › Payloads' (payloads.hpp), the entries of the calls' two files (callfiles.hpp), what a
#   bug report must not hold (report.hpp), the read round's talk as events (talkevents.hpp), its foes watch's
#   tally (foeswatch.hpp), Tools › Devkit's side of the devkit's reader (devkit.hpp, picture.hpp), the game's own talk
#   read for the engine (talk_read.hpp, rows_read.hpp, talk_scripts.hpp), its list answered for the player
#   (line_pick.hpp) and a good bought for them (goods_pick.hpp, goods_taps.hpp), whom one talks to turned to them
#   (facing.hpp), its people's recordings (recordings.hpp), and the bigger search model as the player's choice
#   (search_model.hpp). en-tools links it for the lint's recording and spike_run vocabularies; the read-only round's
#   report is en-gal's offline part's (lodestar.hpp), so that the launcher lints it without en-core.
# - eldennet.dll (win/), the clang-cl build's alone (NativeSys needs structured exception handling): the Win32 shell
#   around en-core and en-gal. With the tests or EN_PROBE on, the same DLL is also built with the probe option
#   (probe/eldennet.dll), which runs the read-only round.
add_library(en_shell STATIC
  ${CMAKE_CURRENT_SOURCE_DIR}/src/settings.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/logline.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/rings.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/names.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/record.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/talkevents.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/foeswatch.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/jobcheck.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/spikerun.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/workshop.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/payloads.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/callfiles.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/report.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/steamid.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/spill.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/c4.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/devkit.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/picture.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/player_files.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/reader_talk.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/line_pick.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/goods_deal.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/goods_pick.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/goods_taps.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/line_taps.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/facing.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/recordings.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/search_model.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/silent_ask.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/hushed.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/rows_read.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/open_question.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/talk_open.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/talk_read.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/talk_said.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/talk_scripts.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/own_goods.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/page_check.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/page_order.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/sale.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/wares.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/wares_census.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/wares_order.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/types_facts.cpp)
en_dll_module(en_shell)
target_include_directories(en_shell PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
# en_overlay for the pages' facts this library makes (types_facts.hpp, devkit.hpp); en_dk_messages, of the devkit alone,
# for what its reader's process is asked and says (proposal 0013 §13.5).
# en_llm and en_recall for the bigger search model, fetched and opened (search_model.hpp).
target_link_libraries(en_shell PUBLIC en_core en_dk_messages en_gal en_llm en_overlay en_proto en_recall PRIVATE en_third_party)

if(EN_BUILD_TESTS)
  en_embed_files(${CMAKE_CURRENT_BINARY_DIR}/said_pairs.cpp INCLUDE en/core/core.hpp NAMESPACE en::shell::test
    TYPE en::core::BuiltinFile FUNCTION said_pairs BASE ${PROJECT_SOURCE_DIR}
    FILES ${PROJECT_SOURCE_DIR}/tests/voice/said.toml)
  add_executable(en_shell_tests
    ${CMAKE_CURRENT_BINARY_DIR}/said_pairs.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_settings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_settle.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_logline.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_line_pick.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_goods_deal.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_goods_pick.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_goods_taps.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_line_taps.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_talk_open.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_facing.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_turn_whole.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_rings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_record.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_talkevents.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_foeswatch.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_jobcheck.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_spikerun.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_workshop.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_payloads.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_callfiles.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_report.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_steamid.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_spill.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_c4.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_devkit.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_hushed.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_rows_read.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_open_question.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_talk_read.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_talk_said.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_talk_scripts.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_own_goods.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_page_check.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_page_order.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_sale.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_wares_grid.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_wares_census.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_wares_order.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_player_files.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_recordings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_search_model.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_silent_ask.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_said.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_picture.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_types_facts.cpp)
  # en_overlay for its settings' description, whose bounds are held to the core's; en_voice for a reply's whole way to
  # the speech server; en_ledger for a turn's whole way to the heading.
  target_link_libraries(en_shell_tests PRIVATE en_shell en_ledger en_overlay en_llm en_voice en_third_party en_doctest)
  target_compile_definitions(en_shell_tests PRIVATE EN_RECALL_FIXTURES="${PROJECT_SOURCE_DIR}/tests/fixtures/recall")
  add_test(NAME en_shell_tests COMMAND en_shell_tests)
endif()

# The devkit's reader as the DLL runs it (win/reader_process.cpp), by itself on both Windows toolchains: with a process
# of the test's own, and with eldennet-devkit.exe on an invented game (tests/fakegame/harness.py's reader-process).
if(WIN32 AND EN_BUILD_TESTS)
  add_executable(eldennet_reader_check ${CMAKE_CURRENT_SOURCE_DIR}/tests/reader_check.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/win/reader_process.cpp)
  target_include_directories(eldennet_reader_check PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/win)
  target_compile_definitions(eldennet_reader_check PRIVATE EN_LABEL="${EN_VERSION_LABEL}")
  target_link_libraries(eldennet_reader_check PRIVATE en_shell)
  if(MINGW)
    target_link_options(eldennet_reader_check PRIVATE -municode)  # the wide entry point, wmain
  endif()
endif()

# The DLL's files (win/files.cpp) by themselves, on both Windows toolchains.
if(WIN32 AND EN_BUILD_TESTS)
  add_executable(en_files_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_files.cpp ${CMAKE_CURRENT_SOURCE_DIR}/win/files.cpp)
  target_include_directories(en_files_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/win)
  target_link_libraries(en_files_tests PRIVATE en_doctest)
  add_test(NAME en_files_tests COMMAND en_files_tests)
endif()

if(NOT MSVC)
  message(STATUS "eldennet: the DLL is built by an MSVC-like compiler only (NativeSys's structured exception "
    "handling); cmake/clang-cl-xwin.cmake builds it")
  return()
endif()

enable_language(RC)
set(EN_DLL_SOURCES
  ${CMAKE_CURRENT_SOURCE_DIR}/win/exports.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/boot.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/files.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/platform.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/logger.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/block.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/watcher.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/alloc_count.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/shell.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/overlay.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/conversation.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/game_lines.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/wares.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/recordings.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/samples.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/search_model.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/own_voices.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/voice_folder.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/voice.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/store.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/search.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/memory.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/ai.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/profiles.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/workshop.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/report.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/logpack.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/devkit.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/reader_process.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/probe_read.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/win/spike.cpp)
# One DLL per flavour: `release` links en_gal_game, `probe` en_gal_game_probe and brings EN_PROBE (ARCH §2.5).
# Each has its own version resource, configured from win/eldennet.rc.in with the build's label (and, for the probe
# build, SpecialBuild "probe"); the label is in the log's boot line too.
# O267 before it is on a page: what a test build does with the game's own talk while settings.toml says nothing of
# debug.game_talk. `dry` makes the package that only logs. A release has no such default (tools/release/build.py).
set(EN_GAME_TALK "off" CACHE STRING "The probe build's debug.game_talk where settings.toml doesn't say: off, dry, after or over")
if(NOT EN_GAME_TALK MATCHES "^(off|dry|after|over)$")
  message(FATAL_ERROR "EN_GAME_TALK must be off, dry, after or over")
endif()
function(en_dll target gal special)
  set(EN_RC_FLAGS 0x0)
  set(EN_RC_SPECIAL "")
  if(special)
    set(EN_RC_FLAGS 0x20)
    set(EN_RC_SPECIAL "\n      VALUE \"SpecialBuild\", \"probe\"")
  endif()
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/win/eldennet.rc.in ${CMAKE_CURRENT_BINARY_DIR}/${target}.rc @ONLY)
  add_library(${target} SHARED ${EN_DLL_SOURCES} ${CMAKE_CURRENT_BINARY_DIR}/${target}.rc)
  en_dll_module(${target})
  en_dll_entry(${target})
  set_target_properties(${target} PROPERTIES OUTPUT_NAME eldennet)
  target_compile_definitions(${target} PRIVATE EN_DLL_VERSION_LABEL="${EN_VERSION_LABEL}"
    "EN_DLL_VERSION_NUMBERS=${PROJECT_VERSION_MAJOR}, ${PROJECT_VERSION_MINOR}, ${PROJECT_VERSION_PATCH}")
  if(special)
    target_compile_definitions(${target} PRIVATE EN_GAME_TALK="${EN_GAME_TALK}")
  endif()
  # en_llm: the AI pages' model client (its WinHTTP loaded by its full path, never imported); en_store: T9 and the
  # playthrough files (SQLite); advapi32 for secrets.toml's access list (write_private).
  target_link_libraries(${target} PRIVATE en_shell ${gal} en_core en_store en_recall en_gal en_logs en_overlay en_voice en_llm
    en_proto en_third_party advapi32)
endfunction()
en_dll(eldennet en_gal_game OFF)
if(EN_BUILD_TESTS OR EN_PROBE)
  en_dll(eldennet_probe en_gal_game_probe ON)
  set_target_properties(eldennet_probe PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/probe
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/probe ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/probe)
endif()
# The package of the trials' own (EN_TRIAL, src/en-trial; O268, Engine's K935): the probe build with the one place that
# loads eldennet-trial.dll. The two DLLs above hold neither that place nor the file's name (eldennet_dll_checks).
if(EN_TRIAL)
  en_dll(eldennet_trial en_gal_game_probe ON)
  target_sources(eldennet_trial PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/win/trials.cpp)
  target_compile_definitions(eldennet_trial PRIVATE EN_TRIAL=1)
  target_link_libraries(eldennet_trial PRIVATE en_trial_loader en_trial_plan)
  set_target_properties(eldennet_trial PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/trial
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/trial ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/trial)
endif()
# Likewise the build that takes a talk over whole (EN_HAND, src/en-hand; O267): the probe build with the one place that
# loads eldennet-hand.dll, until the owner's yes to a kind puts it into the two above. EN_HAND in the sources is the
# game's lines, EN_HAND_TURN people turned to the player (O261), which with EN_HAND_PLAY=turn is the probe build's too.
if(EN_HAND)
  en_dll(eldennet_hand en_gal_game_probe ON)
  target_sources(eldennet_hand PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/win/hand.cpp ${CMAKE_CURRENT_SOURCE_DIR}/win/turned.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/win/line_taps.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/win/goods_taps.cpp)
  target_compile_definitions(eldennet_hand PRIVATE EN_HAND=1 EN_HAND_TURN=1 EN_ANSWERS=1)
  target_link_libraries(eldennet_hand PRIVATE en_hand_loader)
  set_target_properties(eldennet_hand PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/hand
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/hand ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/hand)
endif()
# The game's own list answered for the player by taps of its keys (O286; win/line_taps.cpp): in the tests' build above,
# and in the probe build only with this, until it is seen in play which keys the game's list takes. Without it nothing
# of it is there: no switch on the pages, and EldenNet doesn't ask GraceUI for the allowance.
option(EN_ANSWERS "The probe build lights and chooses the player's spoken answer in the game's own list (O286)" OFF)
if(EN_ANSWERS AND NOT (EN_BUILD_TESTS OR EN_PROBE))
  message(FATAL_ERROR "EN_ANSWERS is the probe build's: it needs EN_PROBE")
endif()
if(EN_ANSWERS)
  target_sources(eldennet_probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/win/line_taps.cpp
                 ${CMAKE_CURRENT_SOURCE_DIR}/win/goods_taps.cpp)
  target_compile_definitions(eldennet_probe PRIVATE EN_ANSWERS=1)
endif()
if("turn" IN_LIST EN_HAND_PLAY)
  target_sources(eldennet_probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/win/turned.cpp)
  target_compile_definitions(eldennet_probe PRIVATE EN_HAND_TURN=1)
  target_link_libraries(eldennet_probe PRIVATE en_hand_loader)
endif()

# The tests' program in the place of the dashboard's (proposal 0014 §4): loads the DLL with no game, by its path.
if(EN_BUILD_TESTS)
  add_executable(eldennet_off_game_host ${CMAKE_CURRENT_SOURCE_DIR}/tests/off_game_host.cpp)
  target_link_libraries(eldennet_off_game_host PRIVATE en_proto)
  # A graceui.dll of the tests' own for it, which plays a view's part from a file (tests/fake_graceui_dll.cpp).
  add_library(eldennet_fake_graceui SHARED ${CMAKE_CURRENT_SOURCE_DIR}/tests/fake_graceui_dll.cpp
    ${PROJECT_SOURCE_DIR}/src/en-overlay/tests/fake_grace.cpp)
  target_include_directories(eldennet_fake_graceui PRIVATE ${PROJECT_SOURCE_DIR}/src/en-overlay/tests)
  target_compile_definitions(eldennet_fake_graceui PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(eldennet_fake_graceui PRIVATE en_graceui_sys en_third_party)
  set_target_properties(eldennet_fake_graceui PROPERTIES OUTPUT_NAME graceui
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/fake-graceui
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/fake-graceui
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/fake-graceui)
endif()

# ARCH §12.1's checks on the DLL: the greps (DllMain's body, the empty detach branch, no hook library) over win/ and,
# but for DllMain's, over en-overlay's sources, and the built DLL's exports and imports against the allowlists beside
# this file.
if(EN_BUILD_TESTS AND CMAKE_OBJDUMP)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    set(_en_trial_dlls "")
    if(EN_TRIAL)
      set(_en_trial_dlls --trial-dll $<TARGET_FILE:eldennet_trial> --writer $<TARGET_FILE:eldennet-trial>
        --writer-source ${PROJECT_SOURCE_DIR}/src/en-trial)
    endif()
    if(EN_HAND)
      list(APPEND _en_trial_dlls --hand-dll $<TARGET_FILE:eldennet_hand> --writer $<TARGET_FILE:eldennet-hand>
        --writer-source ${PROJECT_SOURCE_DIR}/src/en-hand --hand-kinds $<TARGET_FILE:eldennet-hand>=lines,turn)
    endif()
    set(_en_plain_dlls --dll $<TARGET_FILE:eldennet>)
    if(EN_HAND_PLAY)  # the probe build's DLL goes with a file of its own, in a test package (O261)
      string(REPLACE ";" "," _en_play_kinds "${EN_HAND_PLAY}")
      list(APPEND _en_trial_dlls --hand-dll $<TARGET_FILE:eldennet_probe> --writer $<TARGET_FILE:eldennet-hand-play>
        --writer-source ${PROJECT_SOURCE_DIR}/src/en-hand --hand-kinds $<TARGET_FILE:eldennet-hand-play>=${_en_play_kinds})
    else()
      list(APPEND _en_plain_dlls --dll $<TARGET_FILE:eldennet_probe>)
    endif()
    add_test(NAME eldennet_dll_checks
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/dll_checks.py
        --source ${CMAKE_CURRENT_SOURCE_DIR} --module ${PROJECT_SOURCE_DIR}/src/en-overlay --objdump ${CMAKE_OBJDUMP}
        ${_en_plain_dlls} ${_en_trial_dlls})
  endif()
endif()
