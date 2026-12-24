# Apache-2.0. Decoder subset, including LICENSE, from Debian's upstream
# opencore-amr_0.1.6.orig.tar.gz sha256 483eb4061088e2b34b358e47540b5d495a96cd468e361050fae615b1809dc4a1.
set(amr_dir "${CMAKE_CURRENT_BINARY_DIR}/opencore-nb")
set(amr_src "${CMAKE_CURRENT_LIST_DIR}/opencore-amrnb-0.1.6.tar.gz")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${amr_src}")
file(ARCHIVE_EXTRACT INPUT "${amr_src}" DESTINATION "${amr_dir}")
file(GLOB amr_sources "${amr_dir}/amr_nb/*/src/*.cpp")
add_library(jacce_amrnb STATIC ${amr_sources} "${amr_dir}/amrnb/wrapper.cpp")
target_include_directories(jacce_amrnb PRIVATE "${amr_dir}/oscl" "${amr_dir}/amr_nb/dec/src"
  "${amr_dir}/amr_nb/common/include" "${amr_dir}/amr_nb/dec/include" "${amr_dir}/common/dec/include")
target_include_directories(jacce_amrnb PUBLIC "${amr_dir}/amrnb")
target_compile_options(jacce_amrnb PRIVATE -Oz -fno-strict-aliasing -fwrapv -ffunction-sections -fdata-sections -Wno-error)
target_link_libraries(${COMPONENT_LIB} PRIVATE jacce_amrnb)
