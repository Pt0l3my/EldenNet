# en-ledger: the ledger of the few numbers in the game's memory that EldenNet may change for a while (O268, O267;
# docs/ops/spikes/2026-12-25-first-writes.md §6), shared by the files that do so, each with its own rules.
# - en_ledger_abi, the header alone. It holds no code that writes.
# - en_ledger, the ledger, whole rows of the list of lines held by it (rows.hpp), one person's heading (turn.hpp), both
#   with a post for a caller that may not wait (rows_post.hpp, turn_post.hpp), the compass's switch (switch.hpp) and its
#   place (shift.hpp, used by nobody yet): portable, tested in every build, and without hands.
# - en_ledger_hands, the one place that writes (Windows). It is built for whoever links it and never by itself: today
#   eldennet-trial.dll alone, with EN_TRIAL on (src/en-trial). eldennet.dll and the launcher never reach it.
add_library(en_ledger_abi INTERFACE)
target_include_directories(en_ledger_abi INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
add_library(en_ledger STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/ledger.cpp ${CMAKE_CURRENT_SOURCE_DIR}/src/rows.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/rows_post.cpp ${CMAKE_CURRENT_SOURCE_DIR}/src/shift.cpp ${CMAKE_CURRENT_SOURCE_DIR}/src/switch.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/turn.cpp ${CMAKE_CURRENT_SOURCE_DIR}/src/turn_post.cpp)
target_link_libraries(en_ledger PUBLIC en_ledger_abi)
en_link_rule(en_ledger ALLOW en_ledger_abi)
set(_en_ledger en_ledger)
if(WIN32)
  add_library(en_ledger_hands STATIC EXCLUDE_FROM_ALL ${CMAKE_CURRENT_SOURCE_DIR}/win/hands.cpp)
  target_link_libraries(en_ledger_hands PUBLIC en_ledger_abi)
  target_compile_definitions(en_ledger_hands PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  en_link_rule(en_ledger_hands ALLOW en_ledger_abi)
  list(APPEND _en_ledger en_ledger_hands)
endif()
foreach(_en_no_writer eldennet eldennet_probe eldennet-launcher)
  en_link_never(${_en_no_writer} REACHES ${_en_ledger})
endforeach()

if(EN_BUILD_TESTS)
  add_executable(en_ledger_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_talk.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_rows.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_rows_post.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_shift.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_switch.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_turn.cpp ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_turn_post.cpp)
  target_link_libraries(en_ledger_tests PRIVATE en_ledger en_doctest)
  add_test(NAME en_ledger_tests COMMAND en_ledger_tests)
endif()
