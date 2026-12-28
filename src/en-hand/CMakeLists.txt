# en-hand: the one file of EldenNet's that may change a number in the running game for a player (O267; proposal 0018
# §9), held to en-ledger's rules of a talk taken over.
# - en_hand_abi, the header alone: what eldennet.dll asks the file for. It holds no code that writes.
# With EN_HAND on alone, which no package has before the owner's yes:
# - eldennet-hand.dll, which nothing links.
# - en_hand_loader, the one place that names that file, for the eldennet.dll of the same build (src/eldennet).
option(EN_HAND "Build the file that hides the game's own lines while EldenNet speaks them (O267; in no package)" OFF)
add_library(en_hand_abi INTERFACE)
target_include_directories(en_hand_abi INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(en_hand_abi INTERFACE en_ledger_abi)
foreach(_en_no_writer eldennet eldennet_probe eldennet-launcher)
  en_link_never(${_en_no_writer} REACHES en_hand_loader)
endforeach()

if(WIN32 AND EN_HAND)
  add_library(en_hand_loader STATIC ${CMAKE_CURRENT_SOURCE_DIR}/win/loader.cpp)
  target_link_libraries(en_hand_loader PUBLIC en_hand_abi)
  target_compile_definitions(en_hand_loader PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  en_link_rule(en_hand_loader ALLOW en_hand_abi en_ledger_abi)
  enable_language(RC)
  configure_file(${CMAKE_CURRENT_SOURCE_DIR}/win/hand.rc.in ${CMAKE_CURRENT_BINARY_DIR}/hand.rc @ONLY)
  add_library(eldennet-hand SHARED ${CMAKE_CURRENT_SOURCE_DIR}/win/dll.cpp ${CMAKE_CURRENT_BINARY_DIR}/hand.rc)
  en_dll_module(eldennet-hand)
  target_compile_definitions(eldennet-hand PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
  # en-proto for ffi_guard alone (R3); it brings its headers.
  target_link_libraries(eldennet-hand PRIVATE en_hand_abi en_ledger en_ledger_hands en_proto)
  set_target_properties(eldennet-hand PROPERTIES PREFIX "")
  en_link_rule(eldennet-hand ALLOW en_hand_abi en_ledger en_ledger_abi en_ledger_hands en_proto en_third_party)
endif()
