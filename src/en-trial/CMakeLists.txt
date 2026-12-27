# en-trial: the trials that change something in the running game (O268; docs/ops/spikes/2026-12-25-first-writes.md §6).
# - en_trial_abi, the header alone: what eldennet.dll's probe build asks the file for. It holds no code that writes.
# - en_trial_plan, what a job of the trials asks for and when: it writes nothing either.
# The ledger itself is en-ledger's (src/en-ledger), under the trials' rules; its tests under them are here.
# With EN_TRIAL on alone, and in no build that is played or released (Engine's K935):
# - eldennet-trial.dll, the ledger over the game's memory. Only the package of the trials carries it (tools/spikepkg),
#   and nothing links it.
# - en_trial_loader, the one place that names that file, for the eldennet.dll of the same package (src/eldennet).
option(EN_TRIAL "Build the package of the trials that change something in the game (O268; never in a release)" OFF)
add_library(en_trial_abi INTERFACE)
target_include_directories(en_trial_abi INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(en_trial_abi INTERFACE en_ledger_abi)
add_library(en_trial_plan STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/director.cpp)
target_link_libraries(en_trial_plan PUBLIC en_trial_abi)
en_link_rule(en_trial_plan ALLOW en_trial_abi en_ledger_abi)
foreach(_en_no_writer eldennet eldennet_probe eldennet-launcher)
  en_link_never(${_en_no_writer} REACHES en_trial_loader)
endforeach()

if(WIN32 AND EN_TRIAL)
  add_library(en_trial_loader STATIC ${CMAKE_CURRENT_SOURCE_DIR}/win/loader.cpp)
  target_link_libraries(en_trial_loader PUBLIC en_trial_abi)
  target_compile_definitions(en_trial_loader PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  en_link_rule(en_trial_loader ALLOW en_trial_abi en_ledger_abi)
  enable_language(RC)
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/win/trial.rc.in ${CMAKE_CURRENT_BINARY_DIR}/trial.rc @ONLY)
  add_library(eldennet-trial SHARED ${CMAKE_CURRENT_SOURCE_DIR}/win/dll.cpp ${CMAKE_CURRENT_BINARY_DIR}/trial.rc)
  en_dll_module(eldennet-trial)
  target_compile_definitions(eldennet-trial PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  target_link_libraries(eldennet-trial PRIVATE en_trial_abi en_ledger en_ledger_hands en_proto)  # en-proto for ffi_guard alone (R3); it brings its headers
  set_target_properties(eldennet-trial PROPERTIES PREFIX "")
  en_link_rule(eldennet-trial ALLOW en_trial_abi en_ledger en_ledger_abi en_ledger_hands en_proto en_third_party)
endif()

if(EN_BUILD_TESTS)
  add_executable(en_trial_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/main.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_ledger.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_director.cpp)
  target_link_libraries(en_trial_tests PRIVATE en_ledger en_trial_plan en_doctest)
  add_test(NAME en_trial_tests COMMAND en_trial_tests)
  if(TARGET eldennet-trial)  # the file itself, loaded: whether it opens beside the other one that writes
    add_executable(en_trial_alone_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/main.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_alone.cpp)
    target_compile_definitions(en_trial_alone_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(en_trial_alone_tests PRIVATE en_trial_abi en_doctest)
    add_dependencies(en_trial_alone_tests eldennet-trial)
  endif()
endif()
