# en-recall: the search by meaning (O283, O284; proposal 0023): the search model, run on the processor by our own code.
# It knows nothing of the game, of the store or of the core, and sends nothing anywhere.
file(GLOB EN_RECALL_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
add_library(en_recall STATIC ${EN_RECALL_SOURCES})
en_dll_module(en_recall)
target_include_directories(en_recall PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(en_recall PUBLIC en_proto en_third_party)

if(EN_BUILD_TESTS)
  file(GLOB EN_RECALL_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp)
  add_executable(en_recall_tests ${EN_RECALL_TESTS})
  target_link_libraries(en_recall_tests PRIVATE en_recall en_doctest)
  target_compile_definitions(en_recall_tests PRIVATE
    EN_RECALL_FIXTURES="${PROJECT_SOURCE_DIR}/tests/fixtures/recall" EN_SEARCH_MODEL_FILE="${EN_SEARCH_MODEL_FILE}")
  add_test(NAME en_recall_tests COMMAND en_recall_tests)
  if(Python3_Interpreter_FOUND)
    add_test(NAME en_recall_make_model_tests
      COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/recall/test_make_model.py)
  endif()
endif()
