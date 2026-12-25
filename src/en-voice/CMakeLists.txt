# en-voice: the speech of the characters, made by a server of the player's own (O260; SN09 §7.1 V1 and V2). It asks the
# server for a sentence's sound, and mixes what came for the speakers. It knows nothing of the game or the core.
file(GLOB EN_VOICE_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_library(en_voice STATIC ${EN_VOICE_SOURCES})
en_dll_module(en_voice)
target_include_directories(en_voice PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(en_voice PUBLIC en_llm en_proto en_third_party)

if(EN_BUILD_TESTS)
  file(GLOB EN_VOICE_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
  # en-llm's local server stands in for the speech servers.
  add_executable(en_voice_tests ${EN_VOICE_TESTS} ${PROJECT_SOURCE_DIR}/src/en-llm/tests/local_server.cpp
    ${PROJECT_SOURCE_DIR}/src/en-llm/tests/fault_alloc.cpp)
  target_include_directories(en_voice_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/en-llm/tests)
  target_link_libraries(en_voice_tests PRIVATE en_voice en_doctest)
  if(WIN32)
    target_link_libraries(en_voice_tests PRIVATE ws2_32)
  endif()
  add_test(NAME en_voice_tests COMMAND en_voice_tests)
endif()
