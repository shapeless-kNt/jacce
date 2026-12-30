if(CMAKE_BUILD_EARLY_EXPANSION)
  idf_component_register(PRIV_REQUIRES framework-arduinoespressif32 app_update esp_psram nvs_flash esp_wifi esp_netif mbedtls bt esp-tls esp_http_client usb lwip esp_pm fatfs)
  return()
endif()

if(NOT DEFINED JACCE_TARGET)
  message(FATAL_ERROR "JACCE_TARGET is not set: add -DJACCE_TARGET=... to board_build.cmake_extra_args")
endif()

set(src ${CMAKE_CURRENT_LIST_DIR})
if(JACCE_TARGET STREQUAL "tdeckmax")
  file(GLOB_RECURSE jacce_sources
       ${src}/boards/tdeckmax/*.cpp ${src}/boards/tdeckmax/hal/bosch/*.c ${src}/boards/tdeckmax/app/Mp3Decoder.c
       ${src}/core/*.cpp ${src}/core/*.c)
  file(GLOB jacce_ui_sources
       ${src}/ui/*.cpp ${src}/ui/apps/*.cpp ${src}/ui/assets/*.c
       ${src}/epd/*.cpp ${src}/entropy/*.cpp
       ${src}/modem/*.cpp)
  list(APPEND jacce_sources ${jacce_ui_sources} "${src}/net/IrcSession.cpp")
  set(jacce_includes "${src}/boards/tdeckmax" "${src}/core" "${src}/.." "${src}" "${src}/ui" "${src}/epd" "${src}/modem")
else()
  message(FATAL_ERROR "Unknown JACCE_TARGET '${JACCE_TARGET}'")
endif()

idf_component_register(SRCS ${jacce_sources}
                       INCLUDE_DIRS ${jacce_includes} "${CMAKE_CURRENT_LIST_DIR}/../protocol/include"
                       PRIV_REQUIRES framework-arduinoespressif32 app_update esp_psram nvs_flash esp_wifi esp_netif mbedtls bt esp-tls esp_http_client usb lwip esp_pm fatfs)

include("${src}/usbnet/network.cmake")

target_link_libraries(${COMPONENT_LIB} PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../protocol/prebuilt/jacce-xtensa-esp32s3/small/libratspeak_protocol.a")

if(JACCE_TARGET STREQUAL "tdeckmax")
  include(${CMAKE_CURRENT_LIST_DIR}/audio/amr.cmake)
  include(${CMAKE_CURRENT_LIST_DIR}/audio/codec2.cmake)
  jacce_codec2_library(jacce_codec2)
  target_compile_definitions(jacce_codec2 PRIVATE JACCE_CODEC2_VOICE_PROFILE)
  target_link_libraries(${COMPONENT_LIB} PRIVATE jacce_codec2)
endif()

if(JACCE_TARGET STREQUAL "tdeckmax" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 12)
  target_compile_options(${COMPONENT_LIB} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-Oz>")
  if(JACCE_COMPACT_APP AND IDF_TARGET STREQUAL "esp32s3")
    # Keep one linkable definition for shared inline helpers (notably IRC,
    # strings and storage) instead of per-translation-unit argument clones.
    target_compile_options(${COMPONENT_LIB} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-fno-ipa-sra>")
  endif()
  # ISR, board drivers, codecs and statically placed assets stay
  # outside LTO. The app linker enables the matching plugin in the root file.
  if((JACCE_COMPACT_APP OR JACCE_EXPERIMENTAL_SIZE_LINK) AND IDF_TARGET STREQUAL "esp32s3")
    file(GLOB jacce_app_lto "${src}/ui/*.cpp" "${src}/ui/apps/*.cpp" "${src}/modem/*.cpp" "${src}/boards/tdeckmax/app/ModemBackup.cpp")
    set_property(SOURCE ${jacce_app_lto} APPEND PROPERTY COMPILE_OPTIONS -flto=6)
  endif()
endif()

if(JACCE_TARGET STREQUAL "tdeckmax" AND CMAKE_C_COMPILER_ID STREQUAL "GNU")
  set_source_files_properties("${src}/ui/assets/font_ink.c" PROPERTIES COMPILE_OPTIONS "-fmerge-all-constants")
endif()

if(JACCE_TARGET STREQUAL "tdeckmax")
  if(NOT JACCE_SSH2_PROBE_DIR)
    set(JACCE_SSH2_PROBE_DIR "${CMAKE_CURRENT_LIST_DIR}/../third_party/libssh2-1.11.1")
  endif()
  include("${src}/ssh/libssh2.cmake")
endif()

if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/../third_party/minimp3/minimp3.h")
  message(FATAL_ERROR "Run scripts/fetch-minimp3.sh")
endif()
# Only the serialized utility worker calls minimp3. Keep its large scratch area
# in external BSS to preserve internal task stack space.
file(READ "${CMAKE_CURRENT_LIST_DIR}/../third_party/minimp3/minimp3.h" mp3_header)
if(NOT mp3_header MATCHES "mp3dec_scratch_t scratch;")
  message(FATAL_ERROR "Unexpected minimp3 scratch layout")
endif()
string(REPLACE "mp3dec_scratch_t scratch;" "static EXT_RAM_BSS_ATTR mp3dec_scratch_t scratch;" mp3_header "${mp3_header}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/jacce_mp3.h" "${mp3_header}")
target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" "${CMAKE_CURRENT_LIST_DIR}/../third_party/minimp3")

# The top-level UI, display and modem have no recovery handlers. Keep the
# normal IDF exception ABI in the core, storage and radio services.
if(JACCE_TARGET STREQUAL "tdeckmax" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  # Standalone workers use explicit results and never unwind into the UI.
  # Keep exception support in FirmwareBackend (including RSS reservation),
  # storage and the core. Keep stack protection in every translation unit.
  set_property(SOURCE ${jacce_ui_sources}
    "${src}/boards/tdeckmax/app/IrcWorker.cpp"
    "${src}/boards/tdeckmax/app/SshWorker.cpp"
    "${src}/boards/tdeckmax/app/Telephony.cpp"
    "${src}/boards/tdeckmax/app/PhoneJournal.cpp"
    "${src}/boards/tdeckmax/app/BasebandOta.cpp"
    "${src}/boards/tdeckmax/app/BluetoothChat.cpp"
    "${src}/boards/tdeckmax/app/ModemBackup.cpp"
    "${src}/boards/tdeckmax/app/UtilityWorker.cpp" APPEND PROPERTY COMPILE_OPTIONS
    "$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions;-fno-unwind-tables;-fno-asynchronous-unwind-tables>")
endif()

# warning settings for legacy single-line UI sources, keep diagnostics visible
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-error=misleading-indentation)
