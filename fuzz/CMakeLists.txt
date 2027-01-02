# libFuzzer's targets (ARCH §12.1's fuzz stage), built with EN_FUZZ (cmake/sanitizers.cmake). Each has its folder: the
# target's source, a dictionary for libFuzzer's -dict and a seed corpus of invented inputs, which also keeps, as a
# regression seed, the input of every finding once it is fixed. CTest runs each corpus once; `en_fuzz` builds them all.
add_custom_target(en_fuzz)

function(en_fuzz_target name)
  set(dir ${CMAKE_CURRENT_SOURCE_DIR}/${name})
  add_executable(en_fuzz_${name} ${dir}/fuzz_${name}.cpp)
  target_link_libraries(en_fuzz_${name} PRIVATE ${ARGN})
  target_link_options(en_fuzz_${name} PRIVATE -fsanitize=fuzzer)
  add_dependencies(en_fuzz en_fuzz_${name})
  if(EN_BUILD_TESTS)
    add_test(NAME en_fuzz_${name}_corpus COMMAND en_fuzz_${name} -runs=0 ${dir}/corpus)
  endif()
endfunction()

en_fuzz_target(sse en_llm)         # en-llm's SSE line parser and stream assembler
en_fuzz_target(answers en_llm)     # a model server's other answers: its list, what is loaded, a decision's pick
en_fuzz_target(json en_proto)      # en-proto's parse_json with its caps, and read_json
en_fuzz_target(game en_proto)      # en-proto's JSON forms of the game messages: snapshot, lifecycle, command, feed
en_fuzz_target(template en_prompt) # en-prompt's template compile from a memory source
en_fuzz_target(pe en_gal)          # en-gal's PE32+ reader, and the pattern scan over what it reads
en_fuzz_target(pattern en_gal)     # en-gal's pattern grammar and multi-pattern matcher
en_fuzz_target(galtoml en_gal)     # en-gal's schemas of gal/'s files: patterns.toml, builds.toml, a layout
en_fuzz_target(x86 en_gal)         # en-gal's x86-64 length decoder (the derivation kit)
en_fuzz_target(report en_gal)      # en-gal's numbers-only writer and its lint
en_fuzz_target(derive en_gal)      # en-gal's derivation over arbitrary executables, as probe-exe runs it
en_fuzz_target(config en_llm)      # en-llm's readers of the player's TOML files, checked before toml++ reads them
en_fuzz_target(tomlkeep en_proto)  # en-proto's changes to a player's TOML file, the rest of it kept
en_fuzz_target(sanitize en_core)   # en-core's sanitizer on a reply streamed in pieces (NPC 8.2, the first conversation)
en_fuzz_target(typed en_core)      # the player's own line: made safe, then read for a deed or their own harm
en_fuzz_target(pager en_core)      # en-core's pager: the caps, the page splitter and lazy sealing (NPC 8.5, 8.6)
en_fuzz_target(content en_core)    # en-core's whole load of the content, over a file a player wrote into the overrides
en_fuzz_target(turns en_core)      # what a talk's turn takes from the knowledge files: lines, keys, names asked for
target_compile_definitions(en_fuzz_turns PRIVATE EN_FLAGSTATES="${PROJECT_SOURCE_DIR}/tests/fixtures/flagstates")
en_fuzz_target(memory en_core)     # en-core's reader of a model's answer to a memory job
en_fuzz_target(command en_overlay) # EldenNet's space: a view's commands, over the fixture states' invented facts
target_include_directories(en_fuzz_command PRIVATE ${PROJECT_SOURCE_DIR}/src/en-overlay/tests)
en_fuzz_target(settings en_shell)   # the shell's settings.toml: read, and the pages' values written back into it
en_fuzz_target(wares en_shell en_third_party)  # a merchant's goods as a grid, held to GraceUI's rules for one
en_fuzz_target(rows en_shell)       # the order in which a person's own list is read, whatever answers
en_fuzz_target(question en_shell)   # which list or question of a talk is open, held to invented talks that know
en_fuzz_target(deal en_shell)       # a thing bought or sold for the player, while they meddle with the page themselves
en_fuzz_target(archive en_logs)     # the archive of all logs, packed and read back
en_fuzz_target(launcher_zip en_launcher_core)  # the launcher's reader of a download's zip file, and its inflating
en_fuzz_target(launcher_update en_launcher_core)  # GitHub's list of releases; launcher.toml, read back
en_fuzz_target(launcher_files en_launcher_core)   # Steam's texts, the launcher's record, a test's answers so far
en_fuzz_target(speech en_voice)    # whatever answers as the player's speech server: its calls, and its sounds
en_fuzz_target(voices_kept en_voice)  # the lists of whose voice is which, back from the player's disk
en_fuzz_target(recall_model en_recall)  # the search model's file, and any text cut and turned into its numbers
target_compile_definitions(en_fuzz_recall_model PRIVATE
  EN_RECALL_FIXTURES="${PROJECT_SOURCE_DIR}/tests/fixtures/recall")
foreach(name answers speech)  # their server is a script of the input's
  target_include_directories(en_fuzz_${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
endforeach()
en_fuzz_target(dk_keys en_devkit)  # the devkit's quick searches for public keys, over arbitrary files
en_fuzz_target(dk_index en_devkit) # the devkit's survey of an archive's index, its blocks, and look-ups and reads in it
en_fuzz_target(dk_dcx en_devkit)   # the devkit's packed files: the header, and the unpacking behind a stand-in
en_fuzz_target(dk_bnd4 en_devkit)  # the devkit's binders, in one file and in two: their headers, inner files and names
en_fuzz_target(dk_model en_devkit) # the devkit's models of the map's pieces: corners, and triangles that name them
en_fuzz_target(dk_material en_devkit)    # the devkit's materials: which pictures one names, and where such a picture lies
en_fuzz_target(dk_model_view en_devkit)  # the devkit's picture of a model's triangles, from any side
en_fuzz_target(dk_placement en_devkit)  # the devkit's placement files: a map's models and parts
en_fuzz_target(dk_texture en_devkit)    # the devkit's texture packs, and the images in them
en_fuzz_target(dk_pixels en_devkit)     # the devkit's packed pixels, BC1 and BC7, of any size
en_fuzz_target(dk_tile_mask en_devkit)  # the devkit's masks of the map's tiles
en_fuzz_target(dk_text en_devkit)       # the devkit's text tables: every number asked for, its text read
en_fuzz_target(dk_own_words en_devkit)  # our own text against the game's, held against the plain way
en_fuzz_target(dk_heights en_devkit)    # the ground under a sheet of the map, and the caves' floors, over any triangles
en_fuzz_target(dk_script en_devkit_counts)  # the devkit's event scripts, and what is looked for in them
en_fuzz_target(dk_talk en_devkit)       # the devkit's talk scripts, and the flags they set and clear
en_fuzz_target(dk_next_lines en_devkit_next_lines)  # what follows a talk script to its next lines
en_fuzz_target(dk_next_answer en_devkit_next_lines en_dk_messages)  # and what the reader's process answers of them
target_sources(en_fuzz_dk_next_answer PRIVATE ${PROJECT_SOURCE_DIR}/devkit/child/next.cpp)
target_include_directories(en_fuzz_dk_next_answer PRIVATE ${PROJECT_SOURCE_DIR}/devkit/child)
en_fuzz_target(dk_choices en_devkit_next_lines en_dk_messages)  # and of a person's lists
target_sources(en_fuzz_dk_choices PRIVATE ${PROJECT_SOURCE_DIR}/devkit/child/choices.cpp)
target_include_directories(en_fuzz_dk_choices PRIVATE ${PROJECT_SOURCE_DIR}/devkit/child)
en_fuzz_target(dk_talk_count en_devkit_counts)      # the counts over talk scripts, and the answers they look for
en_fuzz_target(dk_movements en_devkit_counts)       # a character's movements: their tables, files and names
en_fuzz_target(dk_sounds en_devkit_counts)          # the sound engine's banks, and its recordings' heads and packets
en_fuzz_target(dk_voice_sound en_devkit_sound)      # the voices' decoder, with libvorbis behind it
en_fuzz_target(dk_voice_file en_devkit_voice_files)  # the player's own sound files, with their decoders
en_fuzz_target(dk_messages en_dk_messages)  # what the dashboard and the devkit's reader send each other, both ways
# The layout's build is gated on an invented image, made by the tests' own FakeImage.
target_sources(en_fuzz_galtoml PRIVATE ${PROJECT_SOURCE_DIR}/src/en-gal/tests/fake_image.cpp)
target_include_directories(en_fuzz_galtoml PRIVATE ${PROJECT_SOURCE_DIR}/src/en-gal/tests)
