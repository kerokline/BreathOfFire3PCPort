# bof3x_media: the STR / XA decoders and the XA clip reader (src/media,
# docs/psx-media-round.md). No operating-system header; linked into bof3x,
# bof3x-fmvdump and the Android game library. Host tests: tools/media_host.
get_filename_component(_media_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
add_library(bof3x_media STATIC
  "${_media_root}/src/media/xa_adpcm.cpp"
  "${_media_root}/src/media/resample.cpp"
  "${_media_root}/src/media/xa_clip.cpp"
  "${_media_root}/src/media/str_movie.cpp")
target_include_directories(bof3x_media PRIVATE "${_media_root}/src")
if(TARGET bof3x_project_flags)
  target_link_libraries(bof3x_media PRIVATE bof3x_project_flags)
endif()
