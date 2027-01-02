# EldenNet: our own engine core (O84), built outside the game first (roadmap S8.1.a).
cmake_minimum_required(VERSION 3.20)
# The one place the version's numbers stand: every program's resource, the label below, the pages and the log take them.
project(EldenNet VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# A Debug build of GCC's or Clang's is optimised a little: the tests read the whole content again and again, and the core
# suite runs eight times faster so, for the same time to build. The asserts stay, and a trace still names its lines. For
# a debugger that shows every variable, configure with -DCMAKE_CXX_FLAGS_DEBUG=-g3, or any flags but the plain -g.
if(CMAKE_CXX_FLAGS_DEBUG STREQUAL "-g")
  set(CMAKE_CXX_FLAGS_DEBUG "-O1 -g1")
endif()

option(EN_BUILD_TESTS "Build the unit tests" ON)
# The version the programs report: eldennet-launcher's log, eldennet-engine version, eldennet.dll's version resource and
# log. A spike package is labelled 0.1.0-spikes.N, 0.1.0-lodestar.N, 0.1.0-s0.N or 0.1.0-devkit.N (the plan's part 10;
# tools/spikepkg):
# the word after the dash is a letter, then letters or digits.
set(EN_VERSION_LABEL "${PROJECT_VERSION}" CACHE STRING "The build's version label")
if(NOT EN_VERSION_LABEL MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+(-[a-z][a-z0-9]*(\\.[0-9]+)?)?$")
  message(FATAL_ERROR "EN_VERSION_LABEL is a version such as 0.1.0, 0.1.0-spike.1 or 0.1.0-s0.1")
endif()
option(EN_WITH_CURL "Build the libcurl transport (Linux and test builds)" ON)

# Header-only libraries (THIRD_PARTY.md). inja and doctest are vendored with their licences; nlohmann/json and toml++
# are downloaded at configure time from their original projects, pinned by SHA-256, into the build tree, so that the
# repository holds no third-party author's contact details (the privacy sweep's rule).
set(EN_DEPS ${CMAKE_BINARY_DIR}/_deps)
# A site turns a request away now and then: up to three tries, a little apart. `out` is the last one's status, for the
# caller to judge; its first item is 0 when the file came.
function(en_download url file out)
  foreach(wait 5 15 0)
    file(DOWNLOAD ${url} ${file} TLS_VERIFY ON STATUS st)
    list(GET st 0 code)
    if(code EQUAL 0 OR wait EQUAL 0)
      break()
    endif()
    message(STATUS "${url} did not come (${st}): asked again in ${wait} s")
    execute_process(COMMAND ${CMAKE_COMMAND} -E sleep ${wait})
  endforeach()
  set(${out} "${st}" PARENT_SCOPE)
endfunction()
function(en_fetch url path sha256)
  # A file kept from an earlier configure is used only if it still has its hash: a failed download can leave an empty
  # or partial file behind, which the next configure would otherwise keep (WHY§500).
  if(EXISTS ${EN_DEPS}/${path})
    file(SHA256 ${EN_DEPS}/${path} have)
    if(NOT have STREQUAL sha256)
      message(STATUS "${path} does not have its hash: downloaded again")
      file(REMOVE ${EN_DEPS}/${path})
    endif()
  endif()
  if(NOT EXISTS ${EN_DEPS}/${path})
    # Checked here rather than by EXPECTED_HASH, which stops the configure before a failed file can be removed.
    en_download(${url} ${EN_DEPS}/${path} st)
    list(GET st 0 code)
    if(NOT code EQUAL 0)
      file(REMOVE ${EN_DEPS}/${path})
      message(FATAL_ERROR "Could not download ${url}: ${st}")
    endif()
    file(SHA256 ${EN_DEPS}/${path} got)
    if(NOT got STREQUAL sha256)
      file(REMOVE ${EN_DEPS}/${path})
      message(FATAL_ERROR "${url} does not have its pinned SHA-256 (${sha256}); got ${got}")
    endif()
  endif()
endfunction()
en_fetch(https://raw.githubusercontent.com/nlohmann/json/v3.11.3/single_include/nlohmann/json.hpp
  nlohmann/json.hpp 9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6)
en_fetch(https://raw.githubusercontent.com/nlohmann/json/v3.11.3/LICENSE.MIT
  nlohmann/LICENSE.MIT 86b998c792894ccb911a1cb7994f7a9652894e7a094c0b5e45be2f553f45cf14)
en_fetch(https://raw.githubusercontent.com/marzer/tomlplusplus/v3.4.0/toml.hpp
  tomlplusplus/toml.hpp 6b5172ad4dd6519aec67b919181fa7a38a2234131e5b2afa232dfe444819783e)
en_fetch(https://raw.githubusercontent.com/marzer/tomlplusplus/v3.4.0/LICENSE
  tomlplusplus/LICENSE 529bc3900a9571e49db285b0df432397e70b881cc3bf48de6667ae74ff4b06d8)

# Dear ImGui 1.93.0's core, for the F11 view (en-overlay; DESIGN O25, ARCH §2.3): the very pin GraceUI uses (its
# cmake/third_party.cmake at GraceUI a9aac78, unchanged since f51bcc7): tag v1.93.0's commit, from its own project,
# each file by its SHA-256, the core alone and no backend. Only the Windows builds build en-overlay's connection and
# the view, so only they fetch it.
if(WIN32)
  set(EN_IMGUI_COMMIT c1aaac65e896a45f81f47a4d68f9959e0f86c859)  # ocornut/imgui, tag v1.93.0
  set(EN_IMGUI_DIR ${EN_DEPS}/imgui-1.93.0)
  foreach(pin IN ITEMS
      "LICENSE.txt|173506a2d6f7fb67990d257fb2507f188690eca39060c39469ae7bef43aae2a3"
      "imconfig.h|fa91f606da783669ffd485f3f9e0cd0d92cddeac459efce4c2b9327cce7a3233"
      "imgui.h|314462301948fbd5673f5ead6f9a53acf54767cbee57e186e69f8f8b022c7094"
      "imgui.cpp|9542082a1eaeffcab7b3d8069e707839ce1714d167005e9f273ac9f656b415ed"
      "imgui_draw.cpp|fff3bb04ca11e32041144e83a37b89ec92f4d5c62d681eb7ef29ee6cd7663e84"
      "imgui_internal.h|61bc50172d907cc931159cdce48fbff1db616cda33251c9c3469e316056939e6"
      "imgui_tables.cpp|36635c1cf2ad1b7c88cdced456cceba3a1d02266d78a63d77e9cce92f4d48d61"
      "imgui_widgets.cpp|d2d388f711688f6a5ce1ae3b30168c1bf4f954ead40235b0b2b9667452850c93"
      "imstb_rectpack.h|889b396795202d1457560a797a7242e96f6f132d4b88ca2d69be58bf05e1771f"
      "imstb_textedit.h|a985f5fa0ed97353d493b497961e9eef52082edcd045cf6954b69990ec9d0741"
      "imstb_truetype.h|c51a0f7e7ea760f2366bd3752635ec58e21fccfec4a832501639990ba6ce0528")
    string(REPLACE "|" ";" pin "${pin}")
    list(GET pin 0 _en_path)
    list(GET pin 1 _en_sha256)
    en_fetch(https://raw.githubusercontent.com/ocornut/imgui/${EN_IMGUI_COMMIT}/${_en_path}
      imgui-1.93.0/${_en_path} ${_en_sha256})
  endforeach()
endif()

# GraceUI's graceui-sys (its C helper, C++ wrapper and headless Dear ImGui helper), the ABI header it includes, and
# graceui_test.h, the test build's exports, which the fake game reads in the tests alone: all five vendored unmodified
# with GraceUI's licence (third_party/graceui-sys, THIRD_PARTY.md). GraceUI is pinned at a336459 (0.2.205;
# graceui_pin.hpp's kCommit), and the five files are its own (proposal 0012 §3.6). graceui.h is a336459's (its
# table last changed at 0.2.203, and a place's own fields at 0.2.204, ABI 1.32): 1.24's file given with a command's answer, cap "files", which System ›
# Logs' packed logs take behind has_cap (D464); 1.25's soft edges of a face (cap "face-edges", D491) and 1.26's pairs of
# letters that would run into each other (cap "glyph-pairs", D493), which Floating Text takes; 1.27's panel that stands
# in the world, its list and a key that tells when it is let go (caps "world-panels", "list-panels" and
# "hotkey-release", D519 to D521) and 1.28's list as a grid of pictures (cap "list-pictures", D524), a person's own menu
# beside them (O285); 1.29's single taps in the game's own list (cap "list-taps", D530), by which the player's spoken
# answer is chosen there (O286), named only by a build with EN_ANSWERS; 1.30's size of that screen in the world, camera
# with the right button held, button of a list and tap of the talk (caps "world-object", "input-look", "list-press" and
# "tap-talk", D539 to D542); 1.17's pictures' capture (cap "pictures",
# D369), which EldenNet asks
# behind has_cap, so that an older GraceUI, which has no such slot, gives it no pictures and the floor does not move;
# 1.18's capture bytes (D373), which EldenNet does not take until the vision work calls them; 1.19's pointer (cap
# "pointer": a holder's pointer start, set_input_wants and set_pointer_shape, D374), which the chat box takes behind
# its has_cap; 1.20's open_page (cap "open-page", D375), with which the chat box's sheet opens its settings' page,
# its last line plain words without it; 1.21's menu key in a notice (cap "notice-keys", D393), for the setup's
# invitation, F5 in words without it; and 1.22's browser view with its state and its end (cap "browser-view", D408), for
# the dashboard with the game closed (O76, O232), whose program asks for GraceUI_ServeOnly by its name. It also declares ABI 1.12's map tiles (D298), 1.13's page keys (D306), 1.14's
# log (D323), 1.15's set_panel_bounds (D350) and 1.16's desktop of windows (G46), which EldenNet does not take, and
# 1.23's kept picture in a mod's own panel (cap "panel-picture", D434), the portrait beside the box (O243); and
# 1.31's faces in smaller sizes too (cap "face-sizes", D548), the chat box's small words, and its list that the mouse
# reaches while the chat box has the input (cap "pointer-list", D549, D550), the screen beside somebody; and 1.32's
# what stands before a screen in the world (cap "world-front", D551), the Tarnished's outline; so
# EldenNet connects at ABI 1.32, and a space with no maps registers as before.
# graceui_sys.hpp and graceui_imgui.hpp are a336459's (the first last changed at
# 0.2.203, set_pointer_list's call, D549; the second at 16d1084, 0.2.129, G46: the windows' wrappers and a
# window's events, unused; and the ImGui helper's pointer in the layout's units,
# D351, which a panel at scale 1 reads as before). graceui_sys.h is unchanged since beca859. graceui_test.h is
# a336459's (last changed at 0.2.203, a word in its standing), taken with each
# pin: since 0.2.91 (D315) the test build's sized exports fill
# as far as the caller's size reaches, so an older one would read every field it knows.
# Each file is checked against its SHA-256 here, so that an edit is caught when the build is configured.
foreach(pin IN ITEMS
    "LICENSE|8cdd091310968c1af65a292fad858fb4a13509d829e4d1e5594f3a391028a4e0"
    "graceui.h|00a99a228065a60accf8a4d5bbe42de89ce94be6454d253ceb8d3d02c92781db"
    "graceui_sys.h|ceb0caa996291b1d60b0e3b5e7f3d61dda0b1b50db6126d4333a9353dfdd1e0e"
    "graceui_sys.hpp|981bc8babd4acac2e4e29733416c51c07c12633e4109ecb7ed33826cb3f3ef09"
    "graceui_imgui.hpp|52180b6cc5348f563c3e17bb8770ca0a007a491d794bce14bf70f1b543e3f4bb"
    "graceui_test.h|928059309ea97ce49c9d36002c1cb2bccb623dd02b430df7c6a8503c009ceca4")
  string(REPLACE "|" ";" pin "${pin}")
  list(GET pin 0 _en_path)
  list(GET pin 1 _en_sha256)
  file(SHA256 ${CMAKE_CURRENT_SOURCE_DIR}/third_party/graceui-sys/${_en_path} _en_have)
  if(NOT _en_have STREQUAL _en_sha256)
    message(FATAL_ERROR "third_party/graceui-sys/${_en_path} is not the vendored GraceUI file (SHA-256 ${_en_have})")
  endif()
endforeach()
add_library(en_graceui_sys INTERFACE)
target_include_directories(en_graceui_sys SYSTEM INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/graceui-sys)

add_library(en_third_party INTERFACE)
target_include_directories(en_third_party SYSTEM INTERFACE
  ${EN_DEPS}
  ${EN_DEPS}/tomlplusplus
  ${CMAKE_CURRENT_SOURCE_DIR}/third_party/inja)
# toml++ without exceptions, in every module alike: en-gal may not throw (ARCH §2.4), so a parse answers its error. One
# setting for all: toml++'s internal reader interface has a virtual function only without exceptions, under the same
# name either way, so two settings in one program are two different vtables the linker merges into one (it crashed
# eldennet-engine's probe-exe, the first program to link en-gal and en-llm, in GCC's build).
# Its floats written by std::to_chars, the shortest form that reads back the same (0.4495, not 0.44950000000000001 in
# settings.toml's chat.x): toml++ 3.4.0 turns it off for every GCC and Clang by a note of 2020, but GCC 13's library,
# MinGW's and the MSVC library clang-cl uses all have it.
target_compile_definitions(en_third_party INTERFACE TOML_EXCEPTIONS=0 TOML_FLOAT_CHARCONV=1)

if(MSVC)
  add_compile_options(/W4 /permissive- /utf-8)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()
include(cmake/sanitizers.cmake)  # EN_SANITIZE and EN_FUZZ, for Clang on Linux (ARCH §12.1)
include(cmake/embed_files.cmake)  # en_embed_files: text files built in (Augur's rule files)
include(cmake/precompiled.cmake)  # EN_PCH: the standard headers precompiled, for the trees that needn't catch a missing one
include(cmake/link_rules.cmake)  # en_link_rule: ARCH §2.3's rules on the link graph, checked at configure time
include(cmake/sqlite.cmake)  # SQLite 3.54.1's amalgamation (O146), en-store's alone
include(cmake/vorbis.cmake)  # libogg and libvorbis (K887), for the voices that the devkit's own process decodes
include(cmake/mp3.cmake)  # dr_mp3 (proposal 0022), for the player's own sound files, which that process reads too
include(cmake/search_model.cmake)  # BGE-small (O284), made ready for en-recall, in one folder for every build

# The modules the DLL links hold no static object with a dynamic initialiser (it would run under the loader lock) or
# with a destructor that runs at exit (it would run at DLL_PROCESS_DETACH): ARCH §3.1 and §1.7. Nor does a number lose
# its upper part without a cast that says so (ARCH §2.4). Clang checks all of it.
function(en_dll_module target)
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(${target} PRIVATE -Werror=exit-time-destructors -Werror=global-constructors
      -Werror=shorten-64-to-32 -Werror=implicit-int-conversion)
  endif()
endfunction()

# A DLL of ours that links en_gal_game is entered through en-gal's src/sys/entry.cpp, which leaves the C++ runtime alone
# as the process ends: ARCH §1.7.
function(en_dll_entry target)
  target_link_options(${target} PRIVATE /ENTRY:en_dll_entry)
endfunction()

if(EN_BUILD_TESTS)
  enable_testing()
  add_library(en_doctest INTERFACE)
  target_include_directories(en_doctest SYSTEM INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/doctest)
endif()

add_subdirectory(src/en-prompt)
add_subdirectory(src/en-proto)
add_subdirectory(src/en-llm)
add_subdirectory(src/en-voice)  # the characters' speech: a server's client and the mixer (O260); game-neutral
add_subdirectory(src/en-recall)  # the search by meaning in what the characters remember (O283); game-neutral
add_subdirectory(src/en-augur)  # Augur, the event engine (part 11): below en-core, game-neutral
add_subdirectory(src/en-core)   # the core's v0.1 slice: the lifecycle, the gate, L1, L2 and Dormant (part 5)
add_subdirectory(src/en-store)  # the SQLite files, migrations and the store's request loop (v0.3; ARCH §2.2, MEM §8)
# en-gal's portable part builds with every compiler; its SEH-guarded copy (__try/__except, ARCH §2.6) only with an
# MSVC-like one, the clang-cl build (cmake/clang-cl-xwin.cmake): src/en-gal/CMakeLists.txt chooses.
add_subdirectory(src/en-gal)
# en-overlay (part 12): GraceUI's ABI 1 through graceui-sys. Its pure part (the F11 view's lines, the world-state
# claims) builds everywhere; the connection, the notices, the hotkeys and the view on Dear ImGui's core in the Windows
# builds.
add_subdirectory(src/en-overlay)
add_subdirectory(src/en-logs)   # every log in one .7z, for eldennet.dll and the launcher (O258)
add_subdirectory(src/en-ledger)  # the few numbers EldenNet may change in the game's memory for a while, and their one hand
add_subdirectory(src/en-trial)  # the trials that write (O268): a file of its own, never linked by eldennet.dll
add_subdirectory(src/en-hand)  # the file that hides the game's lines (O267): likewise, and in no package yet
add_subdirectory(src/eldennet)  # eldennet.dll (part 6) and its portable shell, en_shell, which en-tools' lint reads
add_subdirectory(devkit)  # the devkit's reader, its trial and its commands (proposal 0013), which en-tools dispatches to
add_subdirectory(src/en-tools)
add_subdirectory(src/en-launcher)  # eldennet-launcher and its crash watcher (part 7)
en_precompile(en_prompt en_proto en_proto_tests en_llm en_llm_tests en_voice en_voice_tests en_augur en_augur_tests en_core en_core_tests en_store
  en_store_tests en_gal en_gal_tests en_logs en_logs_tests en_overlay en_overlay_tests en_shell en_shell_tests en_tools_scn eldennet-engine
  en_tools_tests en_launcher_core en_launcher_tests)
# The Windows headers define `near` and `far` as nothing, and the DLL includes them before ours, so a name of ours so
# spelt vanishes there alone (WHY§478, §858, §990). One generated file defines both so and then includes every public
# header of the libraries the DLL links, so such a name fails in every build, the quick GCC one first. A header that
# includes Dear ImGui's or GraceUI's (the Windows builds' alone), or one of ours that does, is left out.
if(EN_BUILD_TESTS)
  file(GLOB_RECURSE _en_public_headers CONFIGURE_DEPENDS
    ${PROJECT_SOURCE_DIR}/src/en-proto/include/*.hpp ${PROJECT_SOURCE_DIR}/src/en-prompt/include/*.hpp
    ${PROJECT_SOURCE_DIR}/src/en-llm/include/*.hpp ${PROJECT_SOURCE_DIR}/src/en-augur/include/*.hpp
    ${PROJECT_SOURCE_DIR}/src/en-core/include/*.hpp ${PROJECT_SOURCE_DIR}/src/en-store/include/*.hpp
    ${PROJECT_SOURCE_DIR}/src/en-gal/include/*.hpp ${PROJECT_SOURCE_DIR}/src/en-overlay/include/*.hpp
    ${PROJECT_SOURCE_DIR}/src/en-voice/include/*.hpp ${PROJECT_SOURCE_DIR}/src/en-logs/include/*.hpp
    ${PROJECT_SOURCE_DIR}/src/en-ledger/include/*.hpp)
  list(SORT _en_public_headers)
  set(_en_guard_text "// Generated by CMakeLists.txt: the Windows headers' empty macros, then every public header.\n")
  string(APPEND _en_guard_text "#define near\n#define far\n")
  set(_en_left_out "")
  foreach(_pass 1 2 3)  # a header that includes a left-out one is left out too; three passes reach every chain here
    foreach(_h ${_en_public_headers})
      string(REGEX REPLACE ".*/include/" "" _h_rel ${_h})
      if(_h_rel IN_LIST _en_left_out)
        continue()
      endif()
      file(STRINGS ${_h} _en_includes REGEX "#include [<\"](imgui|graceui|en/)")
      foreach(_inc ${_en_includes})
        string(REGEX REPLACE "^#include [<\"]([^>\"]+)[>\"].*" "\\1" _inc ${_inc})
        if(_inc MATCHES "^(imgui|graceui)" OR _inc IN_LIST _en_left_out)
          list(APPEND _en_left_out ${_h_rel})
          break()
        endif()
      endforeach()
    endforeach()
  endforeach()
  foreach(_h ${_en_public_headers})
    string(REGEX REPLACE ".*/include/" "" _h_rel ${_h})
    if(NOT _h_rel IN_LIST _en_left_out)
      string(APPEND _en_guard_text "#include \"${_h_rel}\"\n")
    endif()
  endforeach()
  file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/windows_names_guard.cpp CONTENT "${_en_guard_text}" @ONLY)
  add_library(en_windows_names_guard OBJECT ${CMAKE_CURRENT_BINARY_DIR}/windows_names_guard.cpp)
  target_link_libraries(en_windows_names_guard PRIVATE en_core en_store en_llm en_logs en_gal en_overlay en_voice en_ledger_abi)
  # A member so erased leaves "declaration does not declare anything", which GCC only warns of: here it fails. (The
  # clang-cl builds have /WX for every file.)
  if(NOT MSVC)
    target_compile_options(en_windows_names_guard PRIVATE -Werror)
  endif()
endif()
if(EN_FUZZ)
  add_subdirectory(fuzz)
endif()
add_subdirectory(tests/seam)      # the reader and the core together: a target that links both
add_subdirectory(tests/recall)    # the search by meaning and the rules around it, on an invented trader's memories
add_subdirectory(tests/galtest)   # the GAL's test DLL, which the harness loads into the fake game (clang-cl)
add_subdirectory(tests/fakegame)  # the fake game and its Wine harness (Windows builds with the tests)
add_subdirectory(tests/vehprobe)  # the vectored-handler DLL the harness loads into it

# ARCH §2.4's and §12.1's greps over every module's sources (tests/source_rules), and each rule on a line that breaks it.
if(EN_BUILD_TESTS)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    add_test(NAME en_source_rules COMMAND ${Python3_EXECUTABLE} -I
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/source_rules/source_rules.py --root ${CMAKE_CURRENT_SOURCE_DIR} --self-test)
  endif()
endif()

# The link rules' own test (tests/linkrules): each case configures a small project of interface targets with the same
# cmake/link_rules.cmake; `clean` must configure, and each other case must stop with the chain that reaches en-core's
# stand-in. The real rules (src/en-launcher/CMakeLists.txt) are checked whenever this build is configured.
if(EN_BUILD_TESTS)
  set(_en_rules_cases
    "clean|"
    "through|launcher reaches shell \\(launcher -> shell\\)"
    "deep|launcher reaches core \\(launcher -> launcher_core -> gal -> core\\)"
    "link_only|launcher reaches core \\(launcher -> launcher_core -> core\\)"
    "condition|launcher reaches core \\(launcher -> core\\)"
    "alias|launcher reaches core \\(launcher -> core\\)")
  foreach(_en_rules_case IN LISTS _en_rules_cases)
    string(REGEX REPLACE "\\|.*" "" _en_case "${_en_rules_case}")
    string(REGEX REPLACE "^[^|]*\\|" "" _en_expect "${_en_rules_case}")
    # CMake wraps a long FATAL_ERROR message at a space, so a space in the pattern matches any run of white space.
    string(REPLACE " " "[ \t\r\n]+" _en_expect "${_en_expect}")
    add_test(NAME en_link_rules.${_en_case}
      COMMAND ${CMAKE_COMMAND} -S ${CMAKE_CURRENT_SOURCE_DIR}/tests/linkrules
        -B ${CMAKE_CURRENT_BINARY_DIR}/linkrules/${_en_case} -DEN_CASE=${_en_case})
    if(_en_expect)
      set_tests_properties(en_link_rules.${_en_case} PROPERTIES PASS_REGULAR_EXPRESSION "${_en_expect}")
    else()
      set_tests_properties(en_link_rules.${_en_case} PROPERTIES FAIL_REGULAR_EXPRESSION "reaches")
    endif()
  endforeach()
endif()
