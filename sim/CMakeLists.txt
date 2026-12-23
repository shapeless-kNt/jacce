cmake_minimum_required(VERSION 3.16)
project(jacce_sim C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

set(JACCE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

include(FetchContent)
FetchContent_Declare(lvgl
  URL https://github.com/lvgl/lvgl/archive/refs/tags/v8.3.11.tar.gz
  URL_HASH SHA256=83b7325a4b78cbb19a39f3ac75346c8086926d7faeab5ff2d825c20da0bbdb46
  SOURCE_SUBDIR _no_cmake_
)
FetchContent_MakeAvailable(lvgl)

file(GLOB_RECURSE LVGL_SOURCES CONFIGURE_DEPENDS ${lvgl_SOURCE_DIR}/src/*.c)
add_library(lvgl STATIC ${LVGL_SOURCES})
target_include_directories(lvgl PUBLIC ${lvgl_SOURCE_DIR} ${JACCE_ROOT}/src/ui)
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE=1)
target_compile_options(lvgl PRIVATE -w)

file(GLOB JACCE_UI_SOURCES CONFIGURE_DEPENDS
  ${JACCE_ROOT}/src/ui/*.cpp
  ${JACCE_ROOT}/src/ui/apps/*.cpp
  ${JACCE_ROOT}/src/ui/assets/*.c
)
add_library(jacce_phone_text STATIC
  ${JACCE_ROOT}/src/modem/ModemText.cpp
  ${JACCE_ROOT}/src/modem/ModemGsm7.cpp)
add_library(jacce_ui STATIC ${JACCE_UI_SOURCES})
target_link_libraries(jacce_ui PUBLIC jacce_phone_text)
target_include_directories(jacce_ui PUBLIC ${JACCE_ROOT}/src/ui)
target_link_libraries(jacce_ui PUBLIC lvgl)
target_compile_options(jacce_ui PRIVATE -Wall -Wextra)
option(JACCE_TEST_PACKED_INK "Exercise packed native font assets in simulator" OFF)
find_package(ZLIB REQUIRED)
target_sources(jacce_ui PRIVATE tests/packed_ink_zlib.c)
target_link_libraries(jacce_ui PRIVATE ZLIB::ZLIB)
if(JACCE_TEST_PACKED_INK)
  target_compile_definitions(jacce_ui PRIVATE JACCE_TEST_PACKED_INK=1)
endif()

add_library(jacce_epd STATIC ${JACCE_ROOT}/src/epd/EpdRefreshPolicy.cpp)
target_include_directories(jacce_epd PUBLIC ${JACCE_ROOT}/src/epd)
target_compile_options(jacce_epd PRIVATE -Wall -Wextra)

option(JACCE_HEADLESS_ONLY "Build UI checks without SDL2" OFF)
if(NOT JACCE_HEADLESS_ONLY)
  find_package(SDL2 REQUIRED)
  add_executable(jacce_sim main.cpp EpdPanelSim.cpp FakeBoot.cpp FakeBackend.cpp FakeRrc.cpp)
  target_link_libraries(jacce_sim PRIVATE jacce_ui jacce_epd SDL2::SDL2)
  target_compile_options(jacce_sim PRIVATE -Wall -Wextra)
  target_include_directories(jacce_sim PRIVATE ${JACCE_ROOT}/src)
endif()
add_executable(test_ui_flow tests/test_ui_flow.cpp FakeBackend.cpp FakeRrc.cpp)
target_link_libraries(test_ui_flow PRIVATE jacce_ui)
target_include_directories(test_ui_flow PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${JACCE_ROOT}/src)
target_compile_options(test_ui_flow PRIVATE -Wall -Wextra)

enable_testing()
add_executable(test_refresh_policy tests/test_refresh_policy.cpp EpdPanelSim.cpp)
target_link_libraries(test_refresh_policy PRIVATE jacce_epd)
add_test(NAME refresh_policy COMMAND test_refresh_policy)

add_executable(test_text tests/test_text.cpp ${JACCE_ROOT}/src/ui/Text.cpp)
target_include_directories(test_text PRIVATE ${JACCE_ROOT}/src/ui)
target_compile_options(test_text PRIVATE -Wall -Wextra)
target_link_libraries(test_text PRIVATE jacce_phone_text)
add_test(NAME text COMMAND test_text)

add_test(NAME ui_flow COMMAND test_ui_flow)
add_executable(test_irc tests/test_irc.cpp)
target_include_directories(test_irc PRIVATE ${JACCE_ROOT}/src/ui ${JACCE_ROOT}/src/core)
add_test(NAME irc COMMAND test_irc)
add_executable(test_ircii tests/test_ircii.cpp)
target_include_directories(test_ircii PRIVATE ${JACCE_ROOT}/src/ui)
add_test(NAME ircii COMMAND test_ircii)
if(UNIX)
  add_executable(test_dcc tests/test_dcc.cpp)
  target_include_directories(test_dcc PRIVATE ${JACCE_ROOT}/src/ui)
  add_test(NAME dcc COMMAND test_dcc)
endif()
