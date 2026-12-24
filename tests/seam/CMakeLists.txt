# The seam between the reader and the core (test_seam.cpp): the reader's own-thread task over the fake game's memory,
# feeding a Core as the DLL does. A target of its own, as neither side links the other (ARCH §2.3).
if(NOT EN_BUILD_TESTS)
  return()
endif()
set(_en_gal_rig ${PROJECT_SOURCE_DIR}/src/en-gal/tests)
add_executable(en_seam_tests
  ${CMAKE_CURRENT_SOURCE_DIR}/test_seam.cpp
  ${_en_gal_rig}/main.cpp
  ${_en_gal_rig}/alloc_count.cpp
  ${_en_gal_rig}/fake_image.cpp
  ${_en_gal_rig}/fake_program.cpp
  ${_en_gal_rig}/fake_sys.cpp
  ${_en_gal_rig}/fake_world.cpp)
target_include_directories(en_seam_tests PRIVATE ${_en_gal_rig} ${PROJECT_SOURCE_DIR}/src/en-gal/src)
target_link_libraries(en_seam_tests PRIVATE en_core en_gal_game_probe en_gal en_doctest)
add_test(NAME en_seam_tests COMMAND en_seam_tests)
