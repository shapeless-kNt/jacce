set(jusb "${CMAKE_CURRENT_LIST_DIR}")
set(tusb "${jusb}/tinyusb/src")
set(tnet "${jusb}/tinyusb/lib/networking")
set(dwc "${tusb}/portable/synopsys/dwc2")
set(usb_stack "${tusb}/tusb.c" "${tusb}/common/tusb_fifo.c"
    "${tusb}/device/usbd.c" "${tusb}/device/usbd_control.c"
    "${dwc}/dcd_dwc2.c" "${dwc}/dwc2_common.c"
    "${tusb}/class/net/ecm_rndis_device.c" "${tnet}/rndis_reports.c"
    "${tusb}/class/msc/msc_device.c" "${jusb}/UsbStorage.cpp"
    "${jusb}/Internal.cpp" "${jusb}/Descriptors.c" "${jusb}/UsbNetwork.cpp")
target_sources(${COMPONENT_LIB} PRIVATE ${usb_stack})
set_source_files_properties(${usb_stack} PROPERTIES INCLUDE_DIRECTORIES "${jusb};${tusb};${tnet}")
idf_component_get_property(jacce_lwip lwip COMPONENT_LIB)
target_include_directories(${jacce_lwip} PRIVATE "${jusb}")
target_compile_definitions(${jacce_lwip} PRIVATE ESP_IDF_LWIP_HOOK_FILENAME="JacceForward.h")
