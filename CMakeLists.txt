cmake_minimum_required(VERSION 3.16.0)
set(PROJECT_VER "0.5d")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

option(JACCE_COMPACT_APP "Share code across MAX presentation units and Newlib formatters" ON)
option(JACCE_EXPERIMENTAL_SIZE_LINK "Legacy size profile with private clock adapters" OFF)
project(jacce)

if(JACCE_TARGET STREQUAL "tdeckmax" AND IDF_TARGET STREQUAL "esp32s3")
  include(src/boards/tdeckmax/sd-activity.cmake)
endif()

if((JACCE_COMPACT_APP OR JACCE_EXPERIMENTAL_SIZE_LINK) AND
   JACCE_TARGET STREQUAL "tdeckmax" AND IDF_TARGET STREQUAL "esp32s3" AND
   CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  # Apply relaxation only to the application. Preserve the IDF linker scripts.
  target_link_options(jacce.elf PRIVATE "LINKER:--size-opt" "LINKER:-z,noexecstack")
  # UI, modem and LVGL objects use LTO. Keep the existing stack guard
  # and size policy when GCC materializes those functions at link time.
  if(CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 12)
    # GCC suppresses the linker plugin if -fno-lto appears anywhere,
    # even before a later -flto. Remove only IDF's app-level veto.
    get_target_property(jacce_link_options jacce.elf LINK_OPTIONS)
    list(REMOVE_ITEM jacce_link_options "-fno-lto")
    set_property(TARGET jacce.elf PROPERTY LINK_OPTIONS "${jacce_link_options}")
    target_link_options(jacce.elf PRIVATE -flto=6 -Oz -fstack-protector-strong -fipa-pta -fipa-icf)
  endif()
  if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.19)
    include(src/clockio/clock.cmake)
  endif()
endif()
