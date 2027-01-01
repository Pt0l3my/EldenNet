# The devkit (O73 to O75, O79; proposals 0002 and 0013): EldenNet's own read-only reader of the player's game files.
# - en_devkit, the reader's library, under the DLL modules' rules: the archives' keys found in the player's own
#   executable, a file looked up and read by its path, the packed container and the binder, the player's own Oodle, and
#   the map's files and the text tables once they are out of their binders.
# - en_devkit_trial, the key trial: `eldennet-engine devkit keys` alone links it, never the DLL or the launcher.
# - en_devkit_next_lines, which lines a talk would say next, and where its script lies: for the reader's own process and
#   the counts.
# - en_devkit_voices, people's voices: the sound engine's banks and recordings, and a pick of these for one person.
# - en_devkit_sound, such a pick decoded, for the reader's own process.
# - en_devkit_counts, what DataPiler's library counts for research and nothing else needs: no command or program links it.
# - en_devkit_cmd, the devkit's commands, which eldennet-engine hands `devkit` to.
# - en_devkit_library, eldennet-devkit.dll: the reader behind a C interface, for DataPiler's helper process (DataPiler
#   DP39). No other target makes that file: it is left out of the default build, and tools/spikepkg asks for it by name.
# - en_dk_messages, what the dashboard and the reader's own process say to each other: both sides link it, and it holds
#   nothing of the reader (0013 §13.5).
# - eldennet-devkit-child, eldennet-devkit.exe: that process, for the dashboard's tools while the game is closed.
# None of the libraries can reach the game's memory: the link rules stop the configuration if one ever links
# en_gal_game.
add_library(en_devkit STATIC src/fault.cpp src/rsa.cpp src/keys.cpp src/index.cpp src/aes.cpp src/sha256.cpp
  src/file.cpp src/archive.cpp src/install.cpp src/dcx.cpp src/oodle.cpp src/bnd4.cpp src/model.cpp src/placement.cpp
  src/texture.cpp src/pixels.cpp src/tile_mask.cpp src/text.cpp src/paths.cpp src/game_files.cpp
  src/map_tiles.cpp src/map_area.cpp src/player_game.cpp src/heights.cpp src/even_out.cpp src/land.cpp
  src/caves.cpp src/script.cpp src/fights.cpp src/flags.cpp src/ways.cpp src/hearing.cpp src/event_flow.cpp src/switches.cpp
  src/image_forms.cpp src/icons.cpp src/characters.cpp src/model_view.cpp src/material.cpp src/picture_packs.cpp
  src/skin.cpp src/model_colours.cpp src/flag_asks.cpp src/talk.cpp src/talk_calls.cpp src/talk_words.cpp
  src/talk_flags.cpp src/talk_order.cpp src/own_words.cpp)
en_dll_module(en_devkit)
target_include_directories(en_devkit PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(en_devkit PUBLIC en_proto en_gal)
en_link_rule(en_devkit ALLOW en_proto en_gal en_third_party)

# The game's next lines (0013 §20, O267), for the reader's own process and the counts, and never for the game's.
add_library(en_devkit_next_lines STATIC src/next_lines.cpp src/talk_choices.cpp src/talk_leads.cpp src/talk_rows.cpp
  src/talk_scripts.cpp)
en_dll_module(en_devkit_next_lines)
target_include_directories(en_devkit_next_lines PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(en_devkit_next_lines PUBLIC en_devkit)
en_link_rule(en_devkit_next_lines ALLOW en_devkit en_proto en_gal en_third_party)

# People's voices in the player's own files (0013 §21): the way from a line to its recording, and which of a person's
# recordings make a sample of their voice. For the reader's own process and the counts, and never for the game's (K887).
add_library(en_devkit_voices STATIC src/sound_bank.cpp src/recording.cpp src/vorbis_set_up.cpp src/voice_banks.cpp
  src/voice_people.cpp src/voice_names.cpp src/silent_voices.cpp)
en_dll_module(en_devkit_voices)
target_include_directories(en_devkit_voices PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(en_devkit_voices PUBLIC en_devkit)
en_link_rule(en_devkit_voices ALLOW en_devkit en_proto en_gal en_third_party)
# Their sound: libvorbis is behind it, so the counts and DataPiler's library don't link it.
add_library(en_devkit_sound STATIC src/voice_sound.cpp)
en_dll_module(en_devkit_sound)
target_include_directories(en_devkit_sound PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(en_devkit_sound PUBLIC en_devkit_voices en_devkit PRIVATE en_vorbis)
en_link_rule(en_devkit_sound ALLOW en_devkit_voices en_devkit en_vorbis en_proto en_gal en_third_party)
en_link_never(en_devkit_counts REACHES en_devkit_sound en_vorbis)

# The player's own sound files (proposal 0022), with dr_mp3, libogg and libvorbis behind them. For the reader's own process alone, as above.
add_library(en_devkit_voice_files STATIC src/voice_file.cpp src/ogg_sound.cpp src/one_rate.cpp)
en_dll_module(en_devkit_voice_files)
target_include_directories(en_devkit_voice_files PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(en_devkit_voice_files PUBLIC en_devkit PRIVATE en_mp3 en_vorbis)
en_link_rule(en_devkit_voice_files ALLOW en_devkit en_mp3 en_vorbis en_proto en_gal en_third_party)
en_link_never(en_devkit_counts REACHES en_devkit_voice_files en_mp3)

# Counts over the player's own files, for DataPiler's jobs (its DP57 to DP59): numbers alone, and never what was counted.
add_library(en_devkit_counts STATIC src/talk_count.cpp src/talk_near.cpp src/talk_before.cpp src/talk_named.cpp src/talk_ways.cpp
  src/voice_count.cpp src/speaker_count.cpp src/voice_name_count.cpp src/model_count.cpp src/colour_count.cpp
  src/movements.cpp src/movement_table.cpp src/movement_way.cpp src/turnings.cpp src/plays.cpp)
en_dll_module(en_devkit_counts)
target_include_directories(en_devkit_counts PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(en_devkit_counts PUBLIC en_devkit_next_lines en_devkit_voices en_devkit)
en_link_rule(en_devkit_counts ALLOW en_devkit_next_lines en_devkit_voices en_devkit en_proto en_gal en_third_party)

add_library(en_dk_messages STATIC messages/src/messages.cpp)
en_dll_module(en_dk_messages)
target_include_directories(en_dk_messages PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/messages/include)
target_link_libraries(en_dk_messages PUBLIC en_proto PRIVATE en_third_party)
en_link_rule(en_dk_messages ALLOW en_proto en_third_party)
# Of the devkit, eldennet.dll and what it is made of may link the messages alone (Engine's K440): the reader parses the
# game's files, and that happens in another process than the store's and the game's. The dashboard's program is the
# store's too while the game is closed.
foreach(_en_dk_side eldennet eldennet_probe en_shell en_overlay eldennet-dashboard)
  en_link_never(${_en_dk_side} REACHES en_devkit en_devkit_trial en_devkit_cmd en_devkit_library en_devkit_next_lines en_devkit_voices
    en_devkit_sound en_devkit_counts en_vorbis en_devkit_voice_files en_mp3)
endforeach()

add_library(en_devkit_trial STATIC src/trial.cpp)
en_dll_module(en_devkit_trial)
target_link_libraries(en_devkit_trial PUBLIC en_devkit)
en_link_rule(en_devkit_trial ALLOW en_devkit en_proto en_gal en_third_party)

find_package(Threads REQUIRED)
add_library(en_devkit_cmd STATIC cmd/devkit.cpp cmd/say.cpp cmd/ask_file.cpp cmd/running.cpp cmd/game_files.cpp
  cmd/keys_run.cpp cmd/key_check.cpp cmd/keys_report.cpp cmd/check_run.cpp cmd/match.cpp cmd/match_report.cpp
  cmd/ground.cpp cmd/map_check.cpp cmd/map_report.cpp cmd/script_check.cpp cmd/talk_lines.cpp cmd/text_check.cpp
  cmd/look_run.cpp cmd/installed.cpp cmd/own_words.cpp cmd/words_run.cpp)
target_include_directories(en_devkit_cmd PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/cmd)
target_compile_definitions(en_devkit_cmd PRIVATE EN_DK_VERSION="${EN_VERSION_LABEL}")  # the log's first line
target_link_libraries(en_devkit_cmd PUBLIC en_devkit_trial en_devkit en_gal PRIVATE en_launcher_core Threads::Threads)
if(WIN32)
  # the windows of --ask; the folders and the registry of --installed
  target_link_libraries(en_devkit_cmd PRIVATE comdlg32 ole32 uuid shell32 advapi32)
endif()
# en_launcher_core: --installed finds the game as the launcher does, with its code. The commands alone may link it
# (Engine's K430), never the reader, the trial or DataPiler's library.
en_link_rule(en_devkit_cmd ALLOW en_devkit_trial en_devkit en_launcher_core en_proto en_gal en_third_party
  Threads::Threads)

# The C interface as a library of its own: `name` is the file's, without its ending.
function(en_devkit_shared target name)
  set(sources library/library.cpp library/counts.cpp)
  if(WIN32)
    set(EN_DK_FILE ${name})
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/library/library.rc.in ${CMAKE_CURRENT_BINARY_DIR}/${target}.rc @ONLY)
    list(APPEND sources ${CMAKE_CURRENT_BINARY_DIR}/${target}.rc)
  endif()
  add_library(${target} SHARED EXCLUDE_FROM_ALL ${sources})
  en_dll_module(${target})
  # Its debug file has a name of its own: the program eldennet-devkit.exe writes eldennet-devkit.pdb beside it.
  set_target_properties(${target} PROPERTIES PREFIX "" OUTPUT_NAME ${name} PDB_NAME ${name}-library
    CXX_VISIBILITY_PRESET hidden)
  target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/library)
  target_compile_definitions(${target} PRIVATE EN_DK_VERSION="${EN_VERSION_LABEL}")
  target_link_libraries(${target} PRIVATE en_devkit_counts en_devkit_next_lines en_devkit_voices en_devkit en_gal en_proto)
  en_link_rule(${target} ALLOW en_devkit_counts en_devkit_next_lines en_devkit_voices en_devkit en_proto en_gal
    en_third_party)
endfunction()
if(WIN32)
  en_devkit_shared(en_devkit_library eldennet-devkit)
endif()

# The dashboard's reader. A program without a window or a console: a console would be a second process beside it, and the
# job it runs in allows one.
# EldenNet's shipped content is built in, for the check of our own text against the game's (WHY§1912): the reader opens no
# file but the game's, and the page's program would have to send it all.
file(GLOB_RECURSE _en_shipped CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/content/eldenring/*.toml
  ${PROJECT_SOURCE_DIR}/content/eldenring/*.md ${PROJECT_SOURCE_DIR}/content/eldenring/*.j2)
list(FILTER _en_shipped EXCLUDE REGEX "/README\\.md$")
list(SORT _en_shipped)
en_embed_files(${CMAKE_CURRENT_BINARY_DIR}/shipped_texts.cpp INCLUDE shipped_texts.hpp NAMESPACE en::dk::child
  TYPE ShippedText FUNCTION shipped_texts BASE ${PROJECT_SOURCE_DIR}/content/eldenring FILES ${_en_shipped})
add_executable(eldennet-devkit-child WIN32 child/main.cpp child/reader.cpp child/handed_file.cpp child/next.cpp
  child/choices.cpp child/system.cpp child/told.cpp child/wma.cpp ${CMAKE_CURRENT_BINARY_DIR}/shipped_texts.cpp)
target_include_directories(eldennet-devkit-child PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/child)
set_target_properties(eldennet-devkit-child PROPERTIES OUTPUT_NAME eldennet-devkit)
target_compile_definitions(eldennet-devkit-child PRIVATE EN_DK_VERSION="${EN_VERSION_LABEL}")
target_link_libraries(eldennet-devkit-child PRIVATE en_dk_messages en_devkit_next_lines en_devkit_sound en_devkit_voices
  en_devkit_voice_files en_devkit en_gal en_proto Threads::Threads)
en_link_rule(eldennet-devkit-child ALLOW en_dk_messages en_devkit_next_lines en_devkit_sound en_devkit_voices
  en_devkit_voice_files en_devkit en_vorbis en_mp3 en_gal en_proto en_third_party Threads::Threads)
if(WIN32)
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/child/child.rc.in ${CMAKE_CURRENT_BINARY_DIR}/child.rc @ONLY)
  target_sources(eldennet-devkit-child PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/child.rc)
  target_link_libraries(eldennet-devkit-child PRIVATE advapi32)
  if(MSVC)
    # /DEPENDENTLOADFLAG: Windows' own libraries come from its own folder, never from the program's (O269).
    target_link_options(eldennet-devkit-child PRIVATE /ENTRY:mainCRTStartup /DEPENDENTLOADFLAG:0x800)
  endif()
  if(CMAKE_OBJDUMP)
    # It parses the game's files, so it may have no way to the network: the build stops when it imports anything but
    # the system's plain libraries.
    add_custom_command(TARGET eldennet-devkit-child POST_BUILD
      COMMAND ${CMAKE_COMMAND} -DOBJDUMP=${CMAKE_OBJDUMP} -DBINARY=$<TARGET_FILE:eldennet-devkit-child>
        -P ${CMAKE_CURRENT_SOURCE_DIR}/child/check_imports.cmake
      VERBATIM)
  endif()
endif()

if(EN_BUILD_TESTS)
  # The same library for the tests, under a name of its own, and a program that loads it.
  if(NOT WIN32)
    set_target_properties(en_devkit en_devkit_next_lines en_devkit_voices en_devkit_counts en_gal en_proto PROPERTIES
      POSITION_INDEPENDENT_CODE ON)
  endif()
  en_devkit_shared(en_devkit_library_tested en-dk-tested)
  add_executable(en_devkit_library_check tests/library_check.cpp)
  target_include_directories(en_devkit_library_check PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/library)
  target_link_libraries(en_devkit_library_check PRIVATE ${CMAKE_DL_LIBS} $<$<BOOL:${WIN32}>:shell32>)
  add_dependencies(en_devkit_library_check en_devkit_library_tested)

  add_executable(en_devkit_tests tests/main.cpp tests/invented.cpp tests/test_rsa.cpp tests/test_keys.cpp
    tests/test_index.cpp tests/test_trial.cpp tests/test_key_check.cpp tests/test_ciphers.cpp tests/test_archive.cpp
    tests/test_install.cpp tests/test_dcx.cpp tests/test_bnd4.cpp tests/test_match.cpp tests/invented_map.cpp
    tests/test_model.cpp tests/test_placement.cpp tests/test_texture.cpp tests/test_tile_mask.cpp tests/test_text.cpp
    tests/test_paths.cpp tests/test_looks.cpp tests/test_pixels.cpp tests/test_map_tiles.cpp
    tests/test_map_area.cpp tests/test_installed.cpp tests/test_messages.cpp tests/test_heights.cpp
    tests/test_caves.cpp tests/test_script.cpp tests/test_switches.cpp
    tests/test_talk.cpp tests/test_next_lines.cpp tests/test_talk_count.cpp tests/test_talk_named.cpp tests/test_talk_ways.cpp
    tests/invented_talk.cpp
    tests/test_talk_scripts.cpp tests/test_talk_rows.cpp tests/test_talk_choices.cpp
    tests/test_next.cpp child/next.cpp tests/test_choices.cpp child/choices.cpp
    tests/test_image_forms.cpp tests/test_icons.cpp tests/test_voices.cpp tests/test_voice_people.cpp
    tests/test_speaker_count.cpp tests/test_voice_names.cpp tests/test_silent_voices.cpp
    tests/test_voice_sound.cpp tests/invented_sound.cpp tests/spoken_sound.cpp tests/invented_ogg.cpp tests/test_voice_file.cpp
    tests/test_model_count.cpp tests/test_model_view.cpp tests/test_material.cpp tests/test_colour_count.cpp tests/test_model_colours.cpp
    tests/test_own_words.cpp tests/test_movements.cpp tests/test_turnings.cpp tests/test_plays.cpp)
  target_include_directories(en_devkit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/tests
    ${CMAKE_CURRENT_SOURCE_DIR}/child)
  target_link_libraries(en_devkit_tests PRIVATE en_devkit_cmd en_devkit_trial en_devkit_counts en_devkit_next_lines
    en_devkit_voices en_devkit_sound en_devkit_voice_files
    en_devkit en_dk_messages en_vorbis_encoder en_vorbis en_doctest)
  # Two halves, so that they run side by side: finding the keys, and reading files with them.
  set(_en_devkit_reading "*test_ciphers*,*test_archive*,*test_install*,*test_dcx*,*test_bnd4*,*test_match*")
  string(APPEND _en_devkit_reading ",*test_model*,*test_material*,*test_colour_count*,*test_placement*,*test_texture*,*test_tile_mask*,*test_text.*,*test_paths*,*test_looks*,*test_pixels*,*test_map_tiles*,*test_map_area*,*test_installed*,*test_messages*,*test_heights*,*test_caves*,*test_script*,*test_switches*,*test_talk*,*test_next_lines*,*test_image_forms*,*test_icons*,*test_voice*,*test_silent_voices*,*test_own_words*,*test_movements*,*test_turnings*,*test_plays*")
  add_test(NAME en_devkit_tests COMMAND en_devkit_tests --source-file-exclude=${_en_devkit_reading})
  add_test(NAME en_devkit_reading COMMAND en_devkit_tests --source-file=${_en_devkit_reading})
  if(WIN32)
    # Stand-ins for the player's Oodle, beside the tests: `standin` holds ours with the call and, under a newer name,
    # one without it; `standin-bare` holds the latter alone.
    function(en_standin target folder name)
      add_library(${target} SHARED tests/standin_oodle.cpp)
      target_compile_definitions(${target} PRIVATE ${ARGN})
      set_target_properties(${target} PROPERTIES PREFIX "" OUTPUT_NAME ${name}
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${folder}
        ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${folder})
      add_dependencies(en_devkit_tests ${target})
    endfunction()
    en_standin(en_standin_oodle standin oo2core_6_win64)
    en_standin(en_standin_newer standin oo2core_9_win64 EN_STANDIN_BARE)
    en_standin(en_standin_bare standin-bare oo2core_6_win64 EN_STANDIN_BARE)
  endif()

  # The packed pixels against Pillow, where the PC has it.
  add_executable(en_devkit_pixels_check tests/pixels_check.cpp)
  target_link_libraries(en_devkit_pixels_check PRIVATE en_devkit)
  # The RSA public operation against Python's own arithmetic.
  add_executable(en_devkit_power_check tests/power_check.cpp)
  target_link_libraries(en_devkit_power_check PRIVATE en_devkit)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND AND NOT WIN32)
    add_test(NAME en_devkit_power
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/power_check.py
        --checker $<TARGET_FILE:en_devkit_power_check>)
    add_test(NAME en_devkit_pixels
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/pixels_check.py
        --checker $<TARGET_FILE:en_devkit_pixels_check>)
    set_tests_properties(en_devkit_pixels PROPERTIES SKIP_RETURN_CODE 77)
    # The command end to end, on an invented game folder that Python writes.
    add_test(NAME en_devkit_cli
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.py
        --engine $<TARGET_FILE:eldennet-engine> --work ${CMAKE_CURRENT_BINARY_DIR}/cli)
    # The C interface, called from C++ and from Python, on such a folder too; from C++ alone under a sanitizer, whose
    # library Python can't load.
    set(_en_devkit_library_way)
    if(EN_SANITIZE)
      set(_en_devkit_library_way --only-checker)
    endif()
    add_test(NAME en_devkit_library
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/library_test.py
        --library $<TARGET_FILE:en_devkit_library_tested> --checker $<TARGET_FILE:en_devkit_library_check>
        --work ${CMAKE_CURRENT_BINARY_DIR}/library-test ${_en_devkit_library_way})
    # The dashboard's reader, through its pipes. ThreadSanitizer waits a second before it lets a program end.
    set(_en_devkit_child_way)
    if(EN_SANITIZE)
      set(_en_devkit_child_way --soon 5)
    endif()
    add_test(NAME en_devkit_child
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/child_test.py
        --child $<TARGET_FILE:eldennet-devkit-child> --work ${CMAKE_CURRENT_BINARY_DIR}/child-test
        ${_en_devkit_child_way})
  endif()
  # en_link_never's own test, beside those of en_link_rule (the top-level CMakeLists.txt).
  add_test(NAME en_link_rules.never
    COMMAND ${CMAKE_COMMAND} -S ${PROJECT_SOURCE_DIR}/tests/linkrules -B ${CMAKE_CURRENT_BINARY_DIR}/linkrules/never
      -DEN_CASE=never)
  set_tests_properties(en_link_rules.never PROPERTIES PASS_REGULAR_EXPRESSION
    "shell[ \t\r\n]+reaches[ \t\r\n]+tool[ \t\r\n]+\\(shell[ \t\r\n]+->[ \t\r\n]+core[ \t\r\n]+->[ \t\r\n]+tool\\)")
  add_test(NAME en_link_rules.never_kept
    COMMAND ${CMAKE_COMMAND} -S ${PROJECT_SOURCE_DIR}/tests/linkrules
      -B ${CMAKE_CURRENT_BINARY_DIR}/linkrules/never_kept -DEN_CASE=never_kept)
  set_tests_properties(en_link_rules.never_kept PROPERTIES FAIL_REGULAR_EXPRESSION "reaches")
endif()
