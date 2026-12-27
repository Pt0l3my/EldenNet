# The search model (O283, O284; proposal 0023 §4): BGE-small-en-v1.5 (MIT; THIRD_PARTY.md), made one byte a number by
# tools/recall/make_model.py. The published files are taken from the author's page at one revision, each held to its
# SHA-256, and so is what is made of them, the same bytes on every computer.
#
# The result, 34 MB, is kept once for every build folder on this PC, in ~/.cache/eldennet-search unless EN_SEARCH_ROOT
# says otherwise (the published weights, 133 MB, go again once it is made). Without it, with no network say, the build
# goes on: EldenNet then finds memories by their words and references alone, and a package is refused
# (tools/release/build.py). -DEN_WITH_SEARCH_MODEL=OFF doesn't try.
find_package(Python3 COMPONENTS Interpreter)
option(EN_WITH_SEARCH_MODEL "Fetch and make the search model, where it isn't there yet" ON)
set(EN_SEARCH_NAME bge-small-en-v1.5)
set(EN_SEARCH_SHA256 433680d89ff6d5d991a87000ccf989b039e79a89149ab420b88cbcfda9595157)
set(EN_SEARCH_MODEL_FILE "")

if(DEFINED ENV{EN_SEARCH_ROOT})
  set(_en_search_root "$ENV{EN_SEARCH_ROOT}")
elseif(DEFINED ENV{HOME})
  set(_en_search_root "$ENV{HOME}/.cache/eldennet-search")
else()
  set(_en_search_root "${EN_DEPS}/search")
endif()
file(TO_CMAKE_PATH "${_en_search_root}" _en_search_root)
set(_en_search_file "${_en_search_root}/${EN_SEARCH_NAME}.model")

# The file at `path` has the sum.
function(_en_has_sum path sha256 out)
  set(${out} FALSE PARENT_SCOPE)
  if(EXISTS "${path}")
    file(SHA256 "${path}" have)
    if(have STREQUAL sha256)
      set(${out} TRUE PARENT_SCOPE)
    endif()
  endif()
endfunction()

function(_en_make_search_model)
  if(NOT Python3_Interpreter_FOUND)
    message(STATUS "The search model: no Python to make it with")
    return()
  endif()
  set(from "https://huggingface.co/BAAI/bge-small-en-v1.5/resolve/5c38ec7c405ec4b44b94cc5a9bb96e735b38267a")
  set(work "${_en_search_root}/making")
  file(MAKE_DIRECTORY "${work}")
  foreach(pin IN ITEMS
      "model.safetensors|3c9f31665447c8911517620762200d2245a2518d6e7208acc78cd9db317e21ad"
      "tokenizer.json|d241a60d5e8f04cc1b2b3e9ef7a4921b27bf526d9f6050ab90f9267a1f9e5c66")
    string(REPLACE "|" ";" pin "${pin}")
    list(GET pin 0 name)
    list(GET pin 1 sum)
    _en_has_sum("${work}/${name}" ${sum} there)
    if(NOT there)
      message(STATUS "The search model: fetching ${name}")
      en_download("${from}/${name}" "${work}/${name}" st)
      _en_has_sum("${work}/${name}" ${sum} there)
    endif()
    if(NOT there)
      message(STATUS "The search model: ${name} did not come as pinned (${st})")
      file(REMOVE_RECURSE "${work}")
      return()
    endif()
  endforeach()
  execute_process(COMMAND ${Python3_EXECUTABLE} -I ${PROJECT_SOURCE_DIR}/tools/recall/make_model.py
      "${work}/model.safetensors" "${work}/tokenizer.json" "${work}/made" --name ${EN_SEARCH_NAME}
      --ask "Represent this sentence for searching relevant passages: " --least 0.53 --twin 0.9 --everyday 0.08
    RESULT_VARIABLE code ERROR_VARIABLE why)
  _en_has_sum("${work}/made" ${EN_SEARCH_SHA256} there)
  if(there)
    file(RENAME "${work}/made" "${_en_search_file}")
  else()
    message(STATUS "The search model: what was made isn't what is pinned (${code}) ${why}")
  endif()
  file(REMOVE_RECURSE "${work}")
endfunction()

_en_has_sum("${_en_search_file}" ${EN_SEARCH_SHA256} _en_search_there)
if(NOT _en_search_there AND EN_WITH_SEARCH_MODEL)
  # Two build folders configured at once: the second waits, and finds it made.
  file(MAKE_DIRECTORY "${_en_search_root}")
  file(LOCK "${_en_search_root}/lock" GUARD FILE TIMEOUT 600 RESULT_VARIABLE _en_search_lock)
  _en_has_sum("${_en_search_file}" ${EN_SEARCH_SHA256} _en_search_there)
  if(NOT _en_search_there)
    _en_make_search_model()
    _en_has_sum("${_en_search_file}" ${EN_SEARCH_SHA256} _en_search_there)
  endif()
  file(LOCK "${_en_search_root}/lock" RELEASE)
endif()
if(_en_search_there)
  set(EN_SEARCH_MODEL_FILE "${_en_search_file}")
  # Under the name it has beside eldennet.dll, for the packer and the stand-in game's cases.
  file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/search")
  file(CREATE_LINK "${_en_search_file}" "${CMAKE_BINARY_DIR}/search/search.model" COPY_ON_ERROR SYMBOLIC)
else()
  message(WARNING "This build has no search model: memories are found by their words and references alone, and it "
    "can't be packed.")
endif()
