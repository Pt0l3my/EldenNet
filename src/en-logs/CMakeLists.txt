# en-logs: every log in one .7z, to send to somebody (O258): for System › Logs' Pack all logs, which eldennet.dll
# serves, and for the launcher's Logs page with the game closed (proposal 0020 §9). The archive's writer is ours,
# portable and tested on Linux; what goes in is chosen by the Windows builds' part (win/pack.cpp). It links nothing.
add_library(en_logs STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/archive.cpp)
if(WIN32)
  target_sources(en_logs PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/win/pack.cpp)
  target_compile_definitions(en_logs PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)
endif()
en_dll_module(en_logs)
target_include_directories(en_logs PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

if(EN_BUILD_TESTS)
  add_executable(en_logs_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_archive.cpp)
  if(WIN32)
    target_sources(en_logs_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_pack.cpp)
  endif()
  target_link_libraries(en_logs_tests PRIVATE en_logs en_doctest)
  add_test(NAME en_logs_tests COMMAND en_logs_tests)
endif()
