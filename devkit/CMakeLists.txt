# The devkit (O73 to O75, O79; proposals 0002 and 0013): EldenNet's own read-only reader of the player's game files.
# - en_devkit, the reader's library, under the DLL modules' rules. Built so far: the RSA public operation, the quick
#   searches for the archives' keys, and an index's blocks and survey.
# - en_devkit_trial, the key trial: `eldennet-engine devkit keys` alone links it, never the DLL or the launcher.
# - en_devkit_cmd, the devkit's commands, which eldennet-engine hands `devkit` to.
# Neither library can reach the game's memory: the link rules stop the configuration if either ever links en_gal_game.
add_library(en_devkit STATIC src/fault.cpp src/rsa.cpp src/keys.cpp src/index.cpp)
en_dll_module(en_devkit)
target_include_directories(en_devkit PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(en_devkit PUBLIC en_proto en_gal)
en_link_rule(en_devkit ALLOW en_proto en_gal en_third_party)

add_library(en_devkit_trial STATIC src/trial.cpp)
en_dll_module(en_devkit_trial)
target_link_libraries(en_devkit_trial PUBLIC en_devkit)
en_link_rule(en_devkit_trial ALLOW en_devkit en_proto en_gal en_third_party)

find_package(Threads REQUIRED)
add_library(en_devkit_cmd STATIC cmd/devkit.cpp cmd/key_check.cpp cmd/keys_report.cpp cmd/ask_file.cpp)
target_include_directories(en_devkit_cmd PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/cmd)
target_link_libraries(en_devkit_cmd PUBLIC en_devkit_trial en_devkit en_gal PRIVATE Threads::Threads)
if(WIN32)
  target_link_libraries(en_devkit_cmd PRIVATE comdlg32)  # the file window of --ask
endif()
en_link_rule(en_devkit_cmd ALLOW en_devkit_trial en_devkit en_proto en_gal en_third_party Threads::Threads)

if(EN_BUILD_TESTS)
  add_executable(en_devkit_tests tests/main.cpp tests/invented.cpp tests/test_rsa.cpp tests/test_keys.cpp
    tests/test_index.cpp tests/test_trial.cpp tests/test_key_check.cpp)
  target_include_directories(en_devkit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  target_link_libraries(en_devkit_tests PRIVATE en_devkit_cmd en_devkit_trial en_devkit en_doctest)
  add_test(NAME en_devkit_tests COMMAND en_devkit_tests)

  # The RSA public operation against Python's own arithmetic.
  add_executable(en_devkit_power_check tests/power_check.cpp)
  target_link_libraries(en_devkit_power_check PRIVATE en_devkit)
  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND AND NOT WIN32)
    add_test(NAME en_devkit_power
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/power_check.py
        --checker $<TARGET_FILE:en_devkit_power_check>)
    # The command end to end, on an invented game folder that Python writes.
    add_test(NAME en_devkit_cli
      COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.py
        --engine $<TARGET_FILE:eldennet-engine> --work ${CMAKE_CURRENT_BINARY_DIR}/cli)
  endif()
endif()
