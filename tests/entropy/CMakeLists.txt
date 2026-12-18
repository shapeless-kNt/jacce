cmake_minimum_required(VERSION 3.16)
project(jacce_entropy_tests CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

get_filename_component(JACCE_ROOT ${CMAKE_CURRENT_LIST_DIR}/../.. ABSOLUTE)
add_executable(test_entropy
  test_entropy.cpp
  ${JACCE_ROOT}/src/entropy/Sha256.cpp
  ${JACCE_ROOT}/src/entropy/HmacDrbg.cpp
  ${JACCE_ROOT}/src/entropy/HealthTests.cpp
  ${JACCE_ROOT}/src/entropy/Entropy.cpp)
target_include_directories(test_entropy PRIVATE ${JACCE_ROOT}/src/entropy ${CMAKE_CURRENT_LIST_DIR})
target_compile_options(test_entropy PRIVATE -Wall -Wextra -Werror)

include(CheckCXXSourceCompiles)
set(CMAKE_REQUIRED_FLAGS "-fsanitize=address,undefined")
set(CMAKE_REQUIRED_LINK_OPTIONS "-fsanitize=address,undefined")
check_cxx_source_compiles("int main() { return 0; }" JACCE_HAVE_SANITIZERS)
unset(CMAKE_REQUIRED_FLAGS)
unset(CMAKE_REQUIRED_LINK_OPTIONS)
if(JACCE_HAVE_SANITIZERS)
  target_compile_options(test_entropy PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(test_entropy PRIVATE -fsanitize=address,undefined)
  message(STATUS "entropy tests: ASan + UBSan on")
else()
  message(STATUS "entropy tests: sanitizers not available, building without them")
endif()

enable_testing()
add_test(NAME entropy COMMAND test_entropy)
