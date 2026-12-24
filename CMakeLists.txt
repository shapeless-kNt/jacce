cmake_minimum_required(VERSION 3.16.0)
set(PROJECT_VER "0.5c-2")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Use the IDF linker and stock Newlib on the device. Aggressive relaxation,
# cross-component LTO and clock adapters require separate hardware validation.
option(JACCE_EXPERIMENTAL_SIZE_LINK "Enable experimental size optimizations" OFF)
project(jacce)

if(JACCE_EXPERIMENTAL_SIZE_LINK)
# Let the Xtensa linker prefer shorter relaxed long calls in the application.
# Keep the bootloader and the IDF linker scripts unchanged.
if(JACCE_TARGET STREQUAL "tdeckmax" AND IDF_TARGET STREQUAL "esp32s3" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  target_link_options(jacce.elf PRIVATE "LINKER:--size-opt")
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
endif()

if(JACCE_TARGET STREQUAL "tdeckmax" AND IDF_TARGET STREQUAL "esp32s3" AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.19)
  include(src/clockio/clock.cmake)
endif()
endif()
