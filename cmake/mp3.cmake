# dr_mp3 0.7.4 (Engine's K1078; proposal 0022): David Reid's, in the public domain or under MIT No Attribution, as one
# chooses, with minimp3's decoding in it (CC0). One header of its project at the release's commit, pinned by its SHA-256,
# fetched at configure time into the build tree and never into the repository. It decodes the MP3 files that a player
# hands in for a voice, in the devkit's own process: en_devkit_voice_files alone links it, and nothing of the game's
# process or the dashboard's does. A small C file of ours holds it, and lets its decoding of one frame out.
enable_language(C)

en_fetch(https://raw.githubusercontent.com/mackron/dr_libs/aec2dd20667f54acfdb66031217df6d240f56c52/dr_mp3.h
  dr_mp3-0.7.4/dr_mp3.h f5c8020eeebb79877184432efdd2651f24869f5bb8f379d45450fd0aed1ee915)
en_fetch(https://raw.githubusercontent.com/mackron/dr_libs/aec2dd20667f54acfdb66031217df6d240f56c52/LICENSE
  dr_mp3-0.7.4/LICENSE dd1c647e6f767f8ff4b2dfae0fed314726600a01e0cf1ef556afddd5fa96ff15)
add_library(en_mp3 STATIC ${CMAKE_CURRENT_SOURCE_DIR}/devkit/mp3/frames.c)
target_include_directories(en_mp3 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/devkit/mp3)
target_include_directories(en_mp3 SYSTEM PRIVATE ${EN_DEPS}/dr_mp3-0.7.4)
# Third-party code but for a few lines, not held to our warnings.
if(MSVC)
  target_compile_options(en_mp3 PRIVATE /w)
else()
  target_compile_options(en_mp3 PRIVATE -w)
endif()
