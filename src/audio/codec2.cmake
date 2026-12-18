include_guard(GLOBAL)

get_filename_component(JACCE_CODEC2_REPO "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(JACCE_AUDIO_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(JACCE_CODEC2_DIR "${JACCE_CODEC2_REPO}/third_party/codec2")
set(JACCE_CODEC2_GENERATED "${JACCE_CODEC2_REPO}/third_party/codec2-generated")
set(JACCE_CODEC2_COMMIT 310777b1c6f1af0bc7c72f5b32f80f6fd9136962)

if(NOT EXISTS "${JACCE_CODEC2_GENERATED}/COMMIT" OR NOT EXISTS "${JACCE_CODEC2_DIR}/src/codec2.c")
  message(FATAL_ERROR "Codec2 sources missing: run scripts/fetch-codec2.sh")
endif()
file(STRINGS "${JACCE_CODEC2_GENERATED}/COMMIT" _jacce_codec2_generated_commit LIMIT_COUNT 1)
if(NOT _jacce_codec2_generated_commit STREQUAL JACCE_CODEC2_COMMIT)
  message(FATAL_ERROR "third_party/codec2-generated is for ${_jacce_codec2_generated_commit}, expected "
                      "${JACCE_CODEC2_COMMIT}: run scripts/fetch-codec2.sh")
endif()

set(JACCE_CODEC2_UPSTREAM_FILES codec2 codec2_fft kiss_fft kiss_fftr lpc nlp postfilter sine newamp1 phase quantise
    pack lsp interp mbest)
set(JACCE_CODEC2_UPSTREAM_SOURCES)
foreach(_f ${JACCE_CODEC2_UPSTREAM_FILES})
  list(APPEND JACCE_CODEC2_UPSTREAM_SOURCES "${JACCE_CODEC2_DIR}/src/${_f}.c")
endforeach()
foreach(_f codebook codebookd codebookjmv codebookge codebooknewamp1 codebooknewamp1_energy)
  list(APPEND JACCE_CODEC2_UPSTREAM_SOURCES "${JACCE_CODEC2_GENERATED}/${_f}.c")
endforeach()
set(JACCE_CODEC2_INCLUDE_DIRS "${JACCE_CODEC2_GENERATED}" "${JACCE_CODEC2_DIR}/src")
set(JACCE_CODEC2_DEFINITIONS CODEC2_MODE_EN_DEFAULT=0 CODEC2_MODE_700C_EN=1)

function(jacce_codec2_library target)
  add_library(${target} STATIC ${JACCE_CODEC2_UPSTREAM_SOURCES} "${JACCE_AUDIO_DIR}/Codec2Voice.cpp")
  target_include_directories(${target} PRIVATE ${JACCE_CODEC2_INCLUDE_DIRS})
  target_include_directories(${target} PUBLIC "${JACCE_AUDIO_DIR}" "${JACCE_CODEC2_REPO}/protocol/include")
  target_compile_definitions(${target} PRIVATE ${JACCE_CODEC2_DEFINITIONS})
  target_compile_options(${target} PRIVATE -O2)
  target_compile_definitions(${target} PRIVATE "$<$<COMPILE_LANGUAGE:C>:__EMBEDDED__>")
  target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:C>:--include=${JACCE_AUDIO_DIR}/codec2_alloc.h>"
                                           "$<$<COMPILE_LANGUAGE:C>:-w>")
endfunction()
