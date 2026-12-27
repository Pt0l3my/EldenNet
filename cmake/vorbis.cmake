# libogg 1.3.5 and libvorbis 1.3.7 (Engine's K887 and K1123; proposals 0013 §21 and 0022): the Xiph.Org Foundation's, BSD
# with three clauses, from their projects' own releases, each pinned by the SHA-256 of its archive, fetched at configure
# time into the build tree and never into the repository. They decode the voices' recordings in the player's own game and
# the OGG files of the player's own, in the devkit's own process: en_devkit_sound and en_devkit_voice_files alone link
# them, and nothing of the game's process or the dashboard's does.
#
# The sound engine leaves the code books out of its recordings and names them by number: 598 of them, which are
# libvorbis's own, in the order of three of its source files (0013 §21.1). So that table is made here from these files.
enable_language(C)

foreach(pin IN ITEMS
    "ogg|1.3.5|c4d91be36fc8e54deae7575241e03f4211eb102afb3fc0775fbbc1b740016705"
    "vorbis|1.3.7|b33cc4934322bcbf6efcbacf49e3ca01aadbea4114ec9589d1b1e9d20f72954b")
  string(REPLACE "|" ";" pin "${pin}")
  list(GET pin 0 _en_lib)
  list(GET pin 1 _en_version)
  list(GET pin 2 _en_sha256)
  set(_en_name lib${_en_lib}-${_en_version})
  en_fetch(https://github.com/xiph/${_en_lib}/releases/download/v${_en_version}/${_en_name}.tar.xz ${_en_name}.tar.xz
    ${_en_sha256})
  # COPYING is moved last: a folder without it was not filled to the end.
  if(NOT EXISTS ${EN_DEPS}/${_en_name}/COPYING)
    file(REMOVE_RECURSE ${EN_DEPS}/${_en_name} ${EN_DEPS}/vorbis-extract)
    file(ARCHIVE_EXTRACT INPUT ${EN_DEPS}/${_en_name}.tar.xz DESTINATION ${EN_DEPS}/vorbis-extract)
    file(MAKE_DIRECTORY ${EN_DEPS}/${_en_name})
    foreach(_en_part include src lib COPYING)
      if(EXISTS ${EN_DEPS}/vorbis-extract/${_en_name}/${_en_part})
        file(RENAME ${EN_DEPS}/vorbis-extract/${_en_name}/${_en_part} ${EN_DEPS}/${_en_name}/${_en_part})
      endif()
    endforeach()
    file(REMOVE_RECURSE ${EN_DEPS}/vorbis-extract)
  endif()
endforeach()
set(EN_OGG_DIR ${EN_DEPS}/libogg-1.3.5)
set(EN_VORBIS_DIR ${EN_DEPS}/libvorbis-1.3.7)
set(_en_made ${EN_DEPS}/vorbis-made)
# What libogg's own configure would write, for the systems whose types it doesn't know.
file(CONFIGURE OUTPUT ${_en_made}/ogg/config_types.h CONTENT "#include <stdint.h>
typedef int16_t ogg_int16_t;
typedef uint16_t ogg_uint16_t;
typedef int32_t ogg_int32_t;
typedef uint32_t ogg_uint32_t;
typedef int64_t ogg_int64_t;
typedef uint64_t ogg_uint64_t;
" @ONLY)

set(_en_books "")
foreach(_en_file floor/floor_books uncoupled/res_books_uncoupled coupled/res_books_stereo)
  file(STRINGS ${EN_VORBIS_DIR}/lib/books/${_en_file}.h _en_lines REGEX "^static const static_codebook ")
  foreach(_en_line IN LISTS _en_lines)
    string(REGEX REPLACE "^static const static_codebook ([a-zA-Z0-9_]+).*$" "&\\1,\n" _en_line "${_en_line}")
    string(APPEND _en_books "${_en_line}")
  endforeach()
endforeach()
string(REGEX MATCHALL "&" _en_count "${_en_books}")
list(LENGTH _en_count _en_count)
if(NOT _en_count EQUAL 598)
  message(FATAL_ERROR "libvorbis's three files hold ${_en_count} books, not 598 (cmake/vorbis.cmake)")
endif()
file(CONFIGURE OUTPUT ${_en_made}/en_vorbis_books.inc CONTENT "${_en_books}" @ONLY)

set(_en_vorbis_sources analysis bitrate block codebook envelope floor0 floor1 info lookup lpc lsp mapping0 mdct psy
  registry res0 sharedbook smallft synthesis window)
list(TRANSFORM _en_vorbis_sources PREPEND ${EN_VORBIS_DIR}/lib/)
list(TRANSFORM _en_vorbis_sources APPEND .c)
add_library(en_vorbis STATIC ${EN_OGG_DIR}/src/bitwise.c ${EN_OGG_DIR}/src/framing.c ${_en_vorbis_sources}
  ${CMAKE_CURRENT_SOURCE_DIR}/devkit/vorbis/books.c)
target_include_directories(en_vorbis SYSTEM PUBLIC ${EN_OGG_DIR}/include ${EN_VORBIS_DIR}/include ${_en_made})
target_include_directories(en_vorbis PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/devkit/vorbis)
target_include_directories(en_vorbis PRIVATE ${EN_VORBIS_DIR}/lib)
set(_en_vorbis_targets en_vorbis)
if(EN_BUILD_TESTS)
  # The tests make recordings of their own with it. No program links it.
  add_library(en_vorbis_encoder STATIC ${EN_VORBIS_DIR}/lib/vorbisenc.c)
  target_include_directories(en_vorbis_encoder PRIVATE ${EN_VORBIS_DIR}/lib)
  target_link_libraries(en_vorbis_encoder PUBLIC en_vorbis)
  list(APPEND _en_vorbis_targets en_vorbis_encoder)
endif()
# Third-party code, not held to our warnings.
foreach(_en_target IN LISTS _en_vorbis_targets)
  if(MSVC)
    target_compile_options(${_en_target} PRIVATE /w)
  else()
    target_compile_options(${_en_target} PRIVATE -w)
    if(EN_SANITIZE OR EN_FUZZ)
      # libogg shifts bits into an int's sign, which C leaves open and every compiler here does alike.
      target_compile_options(${_en_target} PRIVATE -fno-sanitize=shift)
    endif()
    set_target_properties(${_en_target} PROPERTIES POSITION_INDEPENDENT_CODE ON)
  endif()
endforeach()
if(EN_SANITIZE OR EN_FUZZ)
  # As the encoder begins, it reads one number past a list at the highest pitch, and takes it 0 times. The tests' alone.
  set_source_files_properties(${EN_VORBIS_DIR}/lib/psy.c PROPERTIES COMPILE_OPTIONS -fno-sanitize=bounds)
endif()
if(UNIX)
  target_link_libraries(en_vorbis PUBLIC m)
endif()
