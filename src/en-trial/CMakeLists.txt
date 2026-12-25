# en-trial: the trials that change something in the running game (O268; docs/ops/spikes/2026-12-25-first-writes.md §6).
# - en_trial_abi, the header alone: what eldennet.dll's probe build asks the file for. It holds no code that writes.
# - en_trial_plan, what a job of the trials asks for and when: it writes nothing either.
# - en_trial, the ledger, portable and tested in every build.
# - eldennet-trial.dll, in the Windows builds with the probe option or the tests on: the ledger over the game's memory.
#   Only the package of the trials carries it (tools/spikepkg), and nothing links it.
add_library(en_trial_abi INTERFACE)
target_include_directories(en_trial_abi INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
add_library(en_trial_plan STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/director.cpp)
target_link_libraries(en_trial_plan PUBLIC en_trial_abi)
en_link_rule(en_trial_plan ALLOW en_trial_abi)
add_library(en_trial STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/ledger.cpp)
target_link_libraries(en_trial PUBLIC en_trial_abi)
en_link_rule(en_trial ALLOW en_trial_abi)
en_link_never(eldennet REACHES en_trial)
en_link_never(eldennet_probe REACHES en_trial)
en_link_never(eldennet-launcher REACHES en_trial)

if(WIN32 AND (EN_BUILD_TESTS OR EN_PROBE))
  add_library(eldennet-trial SHARED ${CMAKE_CURRENT_SOURCE_DIR}/win/dll.cpp)
  en_dll_module(eldennet-trial)
  target_compile_definitions(eldennet-trial PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(eldennet-trial PRIVATE en_trial)
  set_target_properties(eldennet-trial PROPERTIES PREFIX "")
  en_link_rule(eldennet-trial ALLOW en_trial en_trial_abi)
endif()

if(EN_BUILD_TESTS)
  add_executable(en_trial_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/main.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_ledger.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_director.cpp)
  target_link_libraries(en_trial_tests PRIVATE en_trial en_trial_plan en_doctest)
  add_test(NAME en_trial_tests COMMAND en_trial_tests)
endif()
