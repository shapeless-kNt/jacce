# Instrument only the SD SPI driver. Keep the framework checkout unchanged.
idf_component_get_property(sd_target framework-arduinoespressif32 COMPONENT_LIB)
get_target_property(sd_sources ${sd_target} SOURCES)
get_target_property(sd_dir ${sd_target} SOURCE_DIR)
set(sd_matches ${sd_sources})
list(FILTER sd_matches INCLUDE REGEX "(^|/)sd_diskio[.]cpp$")
list(LENGTH sd_matches sd_count)
if(NOT sd_count EQUAL 1)
  message(FATAL_ERROR "Expected one Arduino SD SPI driver, found ${sd_count}")
endif()
get_filename_component(sd_original "${sd_matches}" ABSOLUTE BASE_DIR "${sd_dir}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${sd_original}")
file(READ "${sd_original}" sd_code)
string(REGEX MATCHALL "card->spi->beginTransaction[(]" sd_calls "${sd_code}")
list(LENGTH sd_calls sd_count)
if(NOT sd_count EQUAL 2 OR NOT sd_code MATCHES "card->spi->endTransaction[(][)]" OR NOT sd_code MATCHES "~AcquireSPI")
  message(FATAL_ERROR "Review the SD transaction hooks for this Arduino version")
endif()
string(REGEX REPLACE "(card->spi->beginTransaction[(][^;]+;)" "\\1\n    jacce::power::sd::begin();" sd_code "${sd_code}")
# Finish with CS high and eight clocks before another device owns the bus.
string(REPLACE "card->spi->endTransaction();" "digitalWrite(card->ssPin, HIGH);
    card->spi->transfer(0xff);
    jacce::power::sd::end();
    card->spi->endTransaction();" sd_code "${sd_code}")
set(sd_copy "${CMAKE_CURRENT_BINARY_DIR}/jacce_sd_diskio.cpp")
file(CONFIGURE OUTPUT "${sd_copy}" CONTENT "#include \"${CMAKE_CURRENT_LIST_DIR}/../../power/SdActivity.h\"
${sd_code}" @ONLY)
list(REMOVE_ITEM sd_sources "${sd_matches}")
list(APPEND sd_sources "${sd_copy}")
set_property(TARGET ${sd_target} PROPERTY SOURCES "${sd_sources}")
