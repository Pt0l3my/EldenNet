# EN_PCH: the standard library's headers and JSON's, compiled once for each of our larger targets instead of once for
# each file. With clang-cl that halves a Debug compile and takes a third off a Release one; with GCC, which spends its
# time elsewhere, it saves a tenth. None of our own headers is among them: a change to one of ours still builds only
# what includes it.
#
# A file that forgets an include still builds with this on, so it is off by default, and tools/verify turns it on only
# in clang-cl trees that are never the package.
option(EN_PCH "Precompile the standard headers (a faster build that doesn't notice a missing include)" OFF)

set(_EN_PCH_STD <algorithm> <array> <chrono> <cstdint> <filesystem> <functional> <map> <memory> <optional> <set> <span>
  <string> <string_view> <utility> <variant> <vector>)

function(en_precompile)
  if(NOT EN_PCH)
    return()
  endif()
  foreach(target ${ARGN})
    if(NOT TARGET ${target})
      continue()  # a target of the other platform's builds
    endif()
    set(headers ${_EN_PCH_STD})
    get_target_property(links ${target} LINK_LIBRARIES)
    if(NOT target MATCHES "gal|store|shell|launcher")  # these read JSON in a few files or none
      list(APPEND headers <nlohmann/json.hpp>)
    endif()
    if("en_doctest" IN_LIST links)
      list(APPEND headers <doctest.h>)
      # The file with doctest's own code asks for it before it includes the header.
      get_target_property(sources ${target} SOURCES)
      get_target_property(folder ${target} SOURCE_DIR)
      list(FILTER sources INCLUDE REGEX "/tests/main\\.cpp$")
      set_property(SOURCE ${sources} DIRECTORY ${folder} PROPERTY SKIP_PRECOMPILE_HEADERS ON)
    endif()
    target_precompile_headers(${target} PRIVATE ${headers})
  endforeach()
endfunction()
