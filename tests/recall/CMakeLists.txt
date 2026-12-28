# The search by meaning and the rules around it, measured on an invented trader's memories (README.md). A target of its
# own, as neither the core nor en-recall links the other (ARCH §2.3).
if(NOT EN_BUILD_TESTS)
  return()
endif()
add_executable(en_recall_sets_tests ${CMAKE_CURRENT_SOURCE_DIR}/test_recall_sets.cpp)
target_compile_definitions(en_recall_sets_tests PRIVATE
  EN_RECALL_SETS="${CMAKE_CURRENT_SOURCE_DIR}" EN_SEARCH_MODEL_FILE="${EN_SEARCH_MODEL_FILE}")
target_link_libraries(en_recall_sets_tests PRIVATE en_core en_recall en_doctest)
add_test(NAME en_recall_sets_tests COMMAND en_recall_sets_tests)
