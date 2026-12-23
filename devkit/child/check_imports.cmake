# Stops the build when eldennet-devkit.exe imports a library of Windows other than these: it parses the game's files, so
# it is to have no way to the network (proposal 0013 §13.1).
#   cmake -DOBJDUMP=... -DBINARY=... -P check_imports.cmake
execute_process(COMMAND "${OBJDUMP}" -p "${BINARY}" OUTPUT_VARIABLE dump RESULT_VARIABLE failed)
if(failed)
  message(FATAL_ERROR "objdump could not read ${BINARY}")
endif()
string(TOLOWER "${dump}" dump)
string(REGEX MATCHALL "dll name: [^\r\n]+" imports "${dump}")
if(imports STREQUAL "")
  message(FATAL_ERROR "objdump names no import of ${BINARY}")
endif()
foreach(import IN LISTS imports)
  string(REGEX REPLACE "^dll name: *" "" import "${import}")
  string(STRIP "${import}" import)
  # The last two are MinGW's, whose build is for tests alone.
  if(NOT import MATCHES "^(kernel32|advapi32|msvcrt)\\.dll$" AND
     NOT import MATCHES "^(api-ms-win-crt-[a-z0-9-]+|libwinpthread-1)\\.dll$")
    message(FATAL_ERROR "${BINARY} imports ${import}, which is not on its list (proposal 0013 §13.1)")
  endif()
endforeach()
