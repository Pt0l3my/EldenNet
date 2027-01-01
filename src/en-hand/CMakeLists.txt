# en-hand: the one file of EldenNet's that may change a number in the running game for a player, a source for each kind
# of change (hand.hpp), each held to en-ledger's rules: the lines of a talk taken over (O267; proposal 0018 §9), and
# somebody turned to the player (O261).
# - en_hand_abi, the header alone: what eldennet.dll asks the file for. It holds no code that writes.
# With EN_HAND on alone:
# - eldennet-hand, the file with every kind, for the tests. Nothing links it, and no package has it.
# - en_hand_loader, the one place that names the file, for an eldennet.dll of the same build (src/eldennet).
# With EN_HAND_PLAY too, the kinds of a test package:
# - eldennet-hand-play, the same file with these kinds alone, and the loader in the probe build's own DLL.
option(EN_HAND "Build the file that may change a number in the running game (O261, O267), with every kind of it" OFF)
set(EN_HAND_PLAY "" CACHE STRING "The kinds of it that a test package's file has (turn); empty: no package has the file")
foreach(_en_kind IN LISTS EN_HAND_PLAY)
  if(_en_kind STREQUAL "lines")
    message(FATAL_ERROR "EN_HAND_PLAY: the file that hides the game's lines waits for the owner's yes to a package (O267)")
  elseif(NOT _en_kind STREQUAL "turn")
    message(FATAL_ERROR "EN_HAND_PLAY: there is no kind ${_en_kind}")
  endif()
endforeach()
if(EN_HAND_PLAY AND NOT EN_HAND)
  message(FATAL_ERROR "EN_HAND_PLAY needs EN_HAND")
endif()

add_library(en_hand_abi INTERFACE)
target_include_directories(en_hand_abi INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(en_hand_abi INTERFACE en_ledger_abi)
set(_en_no_writer eldennet eldennet-launcher)
if(NOT EN_HAND_PLAY)
  list(APPEND _en_no_writer eldennet_probe)
endif()
foreach(_en_target IN LISTS _en_no_writer)
  en_link_never(${_en_target} REACHES en_hand_loader)
endforeach()

# One file with these kinds and no other: what isn't named here isn't compiled into it.
function(en_hand_file target does)
  set(EN_HAND_DOES "${does}")
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/win/hand.rc.in ${CMAKE_CURRENT_BINARY_DIR}/${target}.rc @ONLY)
  add_library(${target} SHARED ${CMAKE_CURRENT_SOURCE_DIR}/win/dll.cpp ${CMAKE_CURRENT_BINARY_DIR}/${target}.rc)
  en_dll_module(${target})
  target_compile_definitions(${target} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  foreach(kind IN LISTS ARGN)
    string(TOUPPER ${kind} upper)
    target_sources(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/win/${kind}.cpp)
    target_compile_definitions(${target} PRIVATE EN_HAND_${upper}=1)
  endforeach()
  # en-proto for ffi_guard alone (R3); it brings its headers.
  target_link_libraries(${target} PRIVATE en_hand_abi en_ledger en_ledger_hands en_proto)
  set_target_properties(${target} PROPERTIES PREFIX "" OUTPUT_NAME eldennet-hand)
  en_link_rule(${target} ALLOW en_hand_abi en_ledger en_ledger_abi en_ledger_hands en_proto en_third_party)
endfunction()

if(WIN32 AND EN_HAND)
  add_library(en_hand_loader STATIC ${CMAKE_CURRENT_SOURCE_DIR}/win/loader.cpp)
  target_link_libraries(en_hand_loader PUBLIC en_hand_abi)
  target_compile_definitions(en_hand_loader PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  en_link_rule(en_hand_loader ALLOW en_hand_abi en_ledger_abi)
  enable_language(RC)
  en_hand_file(eldennet-hand "EldenNet's tests: every change it can make in the running game" lines turn)
  if(EN_HAND_PLAY)
    en_hand_file(eldennet-hand-play "EldenNet: turns the person you talk to towards you" ${EN_HAND_PLAY})
    set_target_properties(eldennet-hand-play PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/play
      LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/play ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/play)
  endif()
endif()
