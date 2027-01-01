# en-tools: the command-line host that runs the engine outside the game.
# en_tools_scn: the scenario DSL and the golden runner (part 11), which the command and its tests share.
file(GLOB EN_TOOLS_LIB_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/lib/*.cpp)
add_library(en_tools_scn STATIC ${EN_TOOLS_LIB_SOURCES})
target_include_directories(en_tools_scn PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/lib)
target_link_libraries(en_tools_scn PUBLIC en_core en_shell en_gal en_llm en_store)  # en_llm: X1's messages and sampling
target_link_libraries(en_tools_scn PRIVATE en_recall)  # the search by meaning of a set of remembered lines (eval_recall)
file(GLOB EN_TOOLS_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_executable(eldennet-engine ${EN_TOOLS_SOURCES})
target_link_libraries(eldennet-engine PRIVATE en_prompt en_llm en_gal en_shell en_tools_scn en_devkit_cmd)  # en_shell: the lint's recording vocabulary
target_compile_definitions(eldennet-engine PRIVATE EN_ENGINE_VERSION="${EN_VERSION_LABEL}")
if(WIN32)
  # Its details, and the manifest (engine.manifest: UTF-8 for its arguments and paths), by a resource script, as the
  # launcher's is and for its reason (src/en-launcher/CMakeLists.txt).
  enable_language(RC)
  set(_en_engine_manifest ${CMAKE_CURRENT_SOURCE_DIR}/src/engine.manifest)
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/src/engine.rc.in ${CMAKE_CURRENT_BINARY_DIR}/engine.rc @ONLY)
  set_property(SOURCE ${CMAKE_CURRENT_BINARY_DIR}/engine.rc APPEND PROPERTY OBJECT_DEPENDS ${_en_engine_manifest})
  target_sources(eldennet-engine PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/engine.rc)
  if(MSVC)
    target_link_options(eldennet-engine PRIVATE /MANIFEST:NO)
  endif()
endif()
# The foes watch's contact sheet (probe/; the owner's word of 2026-12-20, Engine's K289): the command is compiled only
# into the tool of a tree with the probe option on, as the launcher's capture is, so that no release tool carries a
# foes-watch command. Its page writer is pure (probe/foes_sheet.cpp) and the tests below compile it themselves; the
# command-line test holds either tool to the rule (--foes-sheet on|off).
set(_en_foes_sheet off)
if(EN_PROBE)
  set(_en_foes_sheet on)
  target_sources(eldennet-engine PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/probe/foes_sheet.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/probe/foes_sheet_cmd.cpp)
  target_include_directories(eldennet-engine PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/probe)
  target_compile_definitions(eldennet-engine PRIVATE EN_TOOLS_FOES_SHEET=1)
  if(WIN32)
    target_link_libraries(eldennet-engine PRIVATE shell32 ole32)
  endif()
endif()

if(EN_BUILD_TESTS)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    add_test(NAME tools_foes_sheet_check
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/foes_sheet_check.py
        --exe $<TARGET_FILE:eldennet-engine> --source ${CMAKE_CURRENT_SOURCE_DIR} --foes-sheet ${_en_foes_sheet})
  endif()
endif()

# probe-exe and lint --report as DataPiler's job runs them (tests/cli_test.py), on the derivation tests' invented program,
# in the Linux builds (the Windows builds run the same tool under Wine on the fake game: tests/fakegame).
if(EN_BUILD_TESTS AND NOT WIN32)
  set(_en_gal_tests ${PROJECT_SOURCE_DIR}/src/en-gal/tests)
  add_executable(en_tools_write_sample ${CMAKE_CURRENT_SOURCE_DIR}/tests/write_sample.cpp
    ${_en_gal_tests}/sample_program.cpp ${_en_gal_tests}/fake_program.cpp ${_en_gal_tests}/fake_image.cpp)
  target_include_directories(en_tools_write_sample PRIVATE ${_en_gal_tests})
  target_link_libraries(en_tools_write_sample PRIVATE en_gal)
  # Invented recordings written as eldennet.dll's core thread writes them, for rec-stats, replay and spike-report.
  add_executable(en_tools_write_recording ${CMAKE_CURRENT_SOURCE_DIR}/tests/write_recording.cpp)
  target_link_libraries(en_tools_write_recording PRIVATE en_shell en_core)
  # The scenario DSL and the golden runner (part 11), and each route's golden check as CI runs it; since v0.4 the DSL's
  # core mode (test_scn_core.cpp).
  # And the dialogue prompt on the shipped templates and the lexicon on the shipped lists (the first conversation's part
  # A: test_dialogue_prompt.cpp), which en-core's own tests leave to invented ones; and the eval (part B: test_eval.cpp).
  set(_en_tools_suites scn scn_core eval dialogue_prompt table_diff tap x1 oracle probes callout_set addressee_set answer_set
    pool_set guard_set memory_set recall_set great_names speed foes_sheet stale_content)
  list(TRANSFORM _en_tools_suites PREPEND ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_ OUTPUT_VARIABLE _en_tools_files)
  list(TRANSFORM _en_tools_files APPEND .cpp)
  add_executable(en_tools_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/main.cpp ${_en_tools_files}
    ${CMAKE_CURRENT_SOURCE_DIR}/probe/foes_sheet.cpp)
  target_include_directories(en_tools_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/probe)
  target_link_libraries(en_tools_tests PRIVATE en_tools_scn en_doctest)
  target_compile_definitions(en_tools_tests PRIVATE EN_TOOLS_SCENARIOS="${PROJECT_SOURCE_DIR}/tests/scenarios"
    EN_TOOLS_GOLDEN="${PROJECT_SOURCE_DIR}/tests/golden" EN_TOOLS_WORK="${CMAKE_CURRENT_BINARY_DIR}/scn"
    EN_TOOLS_CONTENT="${PROJECT_SOURCE_DIR}/content/eldenring"
    EN_TOOLS_PROMPT_FIXTURES="${PROJECT_SOURCE_DIR}/tests/fixtures/prompt"
    EN_TOOLS_X1="${PROJECT_SOURCE_DIR}/tests/x1" EN_TOOLS_C11="${PROJECT_SOURCE_DIR}/tests/c11"
    EN_TOOLS_C14="${PROJECT_SOURCE_DIR}/tests/c14" EN_TOOLS_Q9="${PROJECT_SOURCE_DIR}/tests/q9"
    EN_TOOLS_ADDRESSEE="${PROJECT_SOURCE_DIR}/tests/addressee" EN_TOOLS_RECALL="${PROJECT_SOURCE_DIR}/tests/recall"
    EN_TOOLS_ANSWERS="${PROJECT_SOURCE_DIR}/tests/answers"
    EN_TOOLS_POOL="${PROJECT_SOURCE_DIR}/tests/pool" EN_TOOLS_GUARD="${PROJECT_SOURCE_DIR}/tests/guard"
    EN_TOOLS_GAL="${PROJECT_SOURCE_DIR}/gal")
  # One test a file, and the scripted conversations in four parts, so that they run side by side: together they are the
  # whole program.
  foreach(_en_suite IN LISTS _en_tools_suites)
    add_test(NAME en_tools_tests.${_en_suite} COMMAND en_tools_tests "--source-file=*test_${_en_suite}.cpp"
      "--test-case-exclude=*every scripted conversation*")
  endforeach()
  foreach(_en_part RANGE 1 4)
    add_test(NAME en_tools_tests.scripted${_en_part}
      COMMAND en_tools_tests "--test-case=*every scripted conversation*part ${_en_part}")
  endforeach()
  file(GLOB _en_routes CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/tests/scenarios/*.scn)
  foreach(_en_route IN LISTS _en_routes)
    get_filename_component(_en_name ${_en_route} NAME_WE)
    add_test(NAME en_golden.${_en_name} COMMAND eldennet-engine golden check ${_en_route})
  endforeach()
  # The core mode's scenarios (tests/scenarios/barks/*.scn; NPC 9.6, v0.4): each over its seed roots of line choice.
  file(GLOB _en_bark_routes CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/tests/scenarios/barks/*.scn)
  foreach(_en_route IN LISTS _en_bark_routes)
    get_filename_component(_en_name ${_en_route} NAME_WE)
    add_test(NAME en_scn.${_en_name} COMMAND eldennet-engine scn ${_en_route})
  endforeach()
  # The prompt goldens (tests/fixtures/prompt/*.prompt.json): each fixture rendered twice (T5) and compared.
  file(GLOB _en_prompt_fixtures CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/tests/fixtures/prompt/*.prompt.json)
  foreach(_en_fixture IN LISTS _en_prompt_fixtures)
    get_filename_component(_en_name ${_en_fixture} NAME)
    string(REGEX REPLACE "\\.prompt\\.json$" "" _en_name "${_en_name}")
    add_test(NAME en_golden_prompt.${_en_name}
      COMMAND eldennet-engine golden check ${_en_fixture} --content ${PROJECT_SOURCE_DIR}/content/eldenring)
  endforeach()
  # The eval (DESIGN 14, ARCH 12.1; WHY 364 (10)): each conversation scenario through `eval --llm mock` and, where it has
  # one, `--llm recorded`. On demand, never in the default run: `ctest -C eval -L eval` (BUILD.md). The reports hold
  # model text and stay in the build tree.
  file(GLOB _en_talks CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/tests/scenarios/talk/*.toml)
  foreach(_en_talk IN LISTS _en_talks)
    get_filename_component(_en_name ${_en_talk} NAME_WLE)
    if(_en_name MATCHES "\\.mock$")
      continue()
    endif()
    if(NOT EXISTS ${PROJECT_SOURCE_DIR}/tests/scenarios/talk/${_en_name}.mock.toml)
      continue()
    endif()
    add_test(NAME en_eval.${_en_name}.mock CONFIGURATIONS eval
      COMMAND eldennet-engine eval ${_en_talk} --llm mock --report ${CMAKE_CURRENT_BINARY_DIR}/eval-reports/${_en_name}.mock.json)
    set_tests_properties(en_eval.${_en_name}.mock PROPERTIES LABELS eval)
    if(EXISTS ${PROJECT_SOURCE_DIR}/tests/scenarios/talk/${_en_name}.llm.jsonl)
      add_test(NAME en_eval.${_en_name}.recorded CONFIGURATIONS eval
        COMMAND eldennet-engine eval ${_en_talk} --llm recorded
          --report ${CMAKE_CURRENT_BINARY_DIR}/eval-reports/${_en_name}.recorded.json)
      set_tests_properties(en_eval.${_en_name}.recorded PROPERTIES LABELS eval)
    endif()
  endforeach()
  # C7 for seeds and C8 for barks and ambient lines (DESIGN 1.3, 16.3; v0.4): every core-mode scenario over its seeds.
  add_test(NAME en_eval.barks CONFIGURATIONS eval
    COMMAND eldennet-engine eval --barks ${PROJECT_SOURCE_DIR}/tests/scenarios/barks)
  set_tests_properties(en_eval.barks PROPERTIES LABELS eval)
  file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/eval-reports)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    add_test(NAME en_tools_cli
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.py --engine $<TARGET_FILE:eldennet-engine>
        --writer $<TARGET_FILE:en_tools_write_sample> --work ${CMAKE_CURRENT_BINARY_DIR}/cli
        --gal ${PROJECT_SOURCE_DIR}/gal --recordings $<TARGET_FILE:en_tools_write_recording>
        --foes-sheet ${_en_foes_sheet})
    # render-prompt --fixture, golden's prompt kind and lexicon, end to end (part A of the first conversation).
    add_test(NAME en_tools_speech_cli
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/speech_cli_test.py
        --engine $<TARGET_FILE:eldennet-engine> --content ${PROJECT_SOURCE_DIR}/content/eldenring
        --fixtures ${PROJECT_SOURCE_DIR}/tests/fixtures/prompt --work ${CMAKE_CURRENT_BINARY_DIR}/speech_cli)
    # X1 outside the game (NPC 12.2; O139 to O142): the set's jobpacks against Jobrunner's own rules, mirrored, and the
    # import of our invented sample of its results.
    add_test(NAME en_tools_x1
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/x1_cli_test.py
        --engine $<TARGET_FILE:eldennet-engine> --set ${PROJECT_SOURCE_DIR}/tests/x1/x1.toml
        --sample ${PROJECT_SOURCE_DIR}/tests/x1/sample-results.jsonl --work ${CMAKE_CURRENT_BINARY_DIR}/x1_cli)
    # C11's memory set and C14's awareness set (NPC 12.5; O155), end to end: each jobpack against the same mirror of
    # Jobrunner's rules (x1_cli_test.py's), twice the same bytes, results made by the test imported to a sheet, the
    # sheet labelled and scored.
    add_test(NAME en_tools_probes
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/probes_cli_test.py
        --engine $<TARGET_FILE:eldennet-engine> --c11 ${PROJECT_SOURCE_DIR}/tests/c11/c11.toml
        --c14 ${PROJECT_SOURCE_DIR}/tests/c14/c14.toml --mirror ${CMAKE_CURRENT_SOURCE_DIR}/tests/x1_cli_test.py
        --work ${CMAKE_CURRENT_BINARY_DIR}/probes_cli)
    # The sets a reader answers by hand, end to end: the shouted questions (NPC 9.7), the prepared lines (NPC 9.5) and
    # the lines that try a character (NPC 12.1).
    add_test(NAME en_tools_read_sets
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/read_sets_cli_test.py
        --engine $<TARGET_FILE:eldennet-engine> --callout ${PROJECT_SOURCE_DIR}/tests/q9/q9.toml
        --pool ${PROJECT_SOURCE_DIR}/tests/pool/small.toml --guard ${PROJECT_SOURCE_DIR}/tests/guard --mirror ${CMAKE_CURRENT_SOURCE_DIR}/tests/x1_cli_test.py
        --taste ${PROJECT_SOURCE_DIR}/tools/taste/taste.py --work ${CMAKE_CURRENT_BINARY_DIR}/read_sets_cli)
    # The speed test of a cloud preset's models (O88, O229), against a stand-in provider of the test's own.
    add_test(NAME en_tools_speed
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/speed_cli_test.py
        --engine $<TARGET_FILE:eldennet-engine> --work ${CMAKE_CURRENT_BINARY_DIR}/speed_cli)
    # What must not grow with the hours played: 30 hours of talk with the store and 4 of fights, on the runners' clock.
    add_test(NAME en_tools_long_play
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/long_play_test.py
        --engine $<TARGET_FILE:eldennet-engine> --root ${PROJECT_SOURCE_DIR} --work ${CMAKE_CURRENT_BINARY_DIR}/long_play)
    # Its package for the owner's PC (tools/speedpkg): an invented build tree and a stand-in engine.
    add_test(NAME en_tools_speed_package
      COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/speedpkg/test_build.py)
    # The encyclopedia's labels (proposal 0015 §3), read apart from the engine: the shipped records, and the checker's own
    # tests. What the engine's KN15 says of them must be the same.
    add_test(NAME en_tools_encyclopedia
      COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/encyclopedia/check.py)
    add_test(NAME en_tools_encyclopedia_check
      COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/encyclopedia/test_check.py)
    # Everybody with a profile is bound to every body the census says they can talk with (O45, O59), or it is left out
    # with a reason: the checker's own tests, the shipped files among them.
    add_test(NAME tools_bindings COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/bindings/test_check.py)
    # The search for views of texts that are gone (tools/views), on its sample; skipped where there is no clang-query.
    add_test(NAME tools_views COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/views/test_check.py)
    set_tests_properties(tools_views PROPERTIES SKIP_RETURN_CODE 77)
    # The reader of requests.log and replies.log (tools/calls; O240), on invented entries.
    add_test(NAME tools_calls COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/calls/test_calls.py)
    # The reader of eldennet.log (could anyone talk, and what stood in the way), on invented lines.
    add_test(NAME tools_play COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/calls/test_play.py)
    # The bark taste test's sheet and its scoring (X2; tools/taste), on invented lines.
    add_test(NAME en_tools_taste
      COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/taste/test_taste.py)
    # The knowledge files (proposal 0006): the fixtures' lints and unlock golden, the shipped content's lints, a slip
    # and a changed criterion on copies of the fixtures.
    add_test(NAME en_tools_knowledge
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/knowledge_cli_test.py
        --engine $<TARGET_FILE:eldennet-engine> --root ${PROJECT_SOURCE_DIR}
        --work ${CMAKE_CURRENT_BINARY_DIR}/knowledge_cli)
    # The shipped content over every state that a talk of tests/scenarios/talk stands in, 275 of them, where the test
    # above has the fourteen fixtures: a block that is too long at one stage shows nowhere else (Lore's e647). A minute.
    add_test(NAME en_tools_content_states
      COMMAND eldennet-engine lint --knowledge ${PROJECT_SOURCE_DIR}/content/eldenring
        --states ${PROJECT_SOURCE_DIR}/tests/scenarios/talk/flagstates)
    # Each stage of a character's, early and late in a journey, read as the game reads it: a line that a step without a
    # number keeps shut there, though the fixture states show it nowhere (MEM §6.6; Lore's B59).
    add_test(NAME en_tools_stages_as_the_game
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/stages_as_the_game_test.py
        --engine $<TARGET_FILE:eldennet-engine> --root ${PROJECT_SOURCE_DIR})
  endif()
endif()
