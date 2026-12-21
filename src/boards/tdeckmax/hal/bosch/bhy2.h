#ifndef __BHY2_H__
#define __BHY2_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "bhy2_defs.h"

int8_t bhy2_init(enum bhy2_intf intf,
                 bhy2_read_fptr_t read,
                 bhy2_write_fptr_t write,
                 bhy2_delay_us_fptr_t delay_us,
                 uint32_t read_write_len,
                 void *intf_ptr,
                 struct bhy2_dev *dev);

int8_t bhy2_get_regs(uint8_t reg_addr, uint8_t *reg_data, uint16_t length, struct bhy2_dev *dev);

int8_t bhy2_set_regs(uint8_t reg_addr, const uint8_t *reg_data, uint16_t length, struct bhy2_dev *dev);

int8_t bhy2_get_product_id(uint8_t *product_id, struct bhy2_dev *dev);

int8_t bhy2_get_chip_id(uint8_t *chip_id, struct bhy2_dev *dev);

int8_t bhy2_get_revision_id(uint8_t *revision_id, struct bhy2_dev *dev);

int8_t bhy2_get_rom_version(uint16_t *rom_version, struct bhy2_dev *dev);

int8_t bhy2_get_kernel_version(uint16_t *kernel_version, struct bhy2_dev *dev);

int8_t bhy2_get_user_version(uint16_t *user_version, struct bhy2_dev *dev);

int8_t bhy2_get_boot_status(uint8_t *boot_status, struct bhy2_dev *dev);

int8_t bhy2_get_host_status(uint8_t *host_status, struct bhy2_dev *dev);

int8_t bhy2_get_feature_status(uint8_t *feat_status, struct bhy2_dev *dev);

int8_t bhy2_get_virt_sensor_list(struct bhy2_dev *dev);

int8_t bhy2_get_virt_sensor_cfg(uint8_t sensor_id, struct bhy2_virt_sensor_conf *virt_sensor_conf,
                                struct bhy2_dev *dev);

int8_t bhy2_set_virt_sensor_cfg(uint8_t sensor_id, bhy2_float sample_rate, uint32_t latency, struct bhy2_dev *dev);

int8_t bhy2_set_virt_sensor_range(uint8_t sensor_id, uint16_t range, struct bhy2_dev *dev);

int8_t bhy2_get_and_process_fifo(uint8_t *work_buffer, uint32_t buffer_size, struct bhy2_dev *dev);

int8_t bhy2_get_fifo_ctrl(uint32_t *fifo_ctrl, struct bhy2_dev *dev);

int8_t bhy2_set_fifo_wmark_wkup(uint32_t watermark, struct bhy2_dev *dev);

int8_t bhy2_get_fifo_wmark_wkup(uint32_t *watermark, struct bhy2_dev *dev);

int8_t bhy2_set_fifo_wmark_nonwkup(uint32_t watermark, struct bhy2_dev *dev);

int8_t bhy2_get_fifo_wmark_nonwkup(uint32_t *watermark, struct bhy2_dev *dev);

int8_t bhy2_flush_fifo(uint8_t sensor_id, struct bhy2_dev *dev);

int8_t bhy2_set_fifo_format_ctrl(uint8_t param, struct bhy2_dev *dev);

int8_t bhy2_upload_firmware_to_ram(const uint8_t *firmware, uint32_t length, struct bhy2_dev *dev);

int8_t bhy2_upload_firmware_to_ram_partly(const uint8_t *firmware,
                                          uint32_t total_size,
                                          uint32_t cur_pos,
                                          uint32_t packet_len,
                                          struct bhy2_dev *dev);

int8_t bhy2_boot_from_ram(struct bhy2_dev *dev);

int8_t bhy2_erase_flash(uint32_t start_address, uint32_t end_addr, struct bhy2_dev *dev);

int8_t bhy2_upload_firmware_to_flash(const uint8_t *firmware, uint32_t length, struct bhy2_dev *dev);

int8_t bhy2_upload_firmware_to_flash_partly(const uint8_t *firmware,
                                            uint32_t cur_pos,
                                            uint32_t packet_len,
                                            struct bhy2_dev *dev);

int8_t bhy2_boot_from_flash(struct bhy2_dev *dev);

int8_t bhy2_set_host_interrupt_ctrl(uint8_t hintr_ctrl, struct bhy2_dev *dev);

int8_t bhy2_get_host_interrupt_ctrl(uint8_t *hintr_ctrl, struct bhy2_dev *dev);

int8_t bhy2_get_interrupt_status(uint8_t *int_status, struct bhy2_dev *dev);

int8_t bhy2_set_host_intf_ctrl(uint8_t hintf_ctrl, struct bhy2_dev *dev);

int8_t bhy2_get_host_intf_ctrl(uint8_t *hintf_ctrl, struct bhy2_dev *dev);

int8_t bhy2_set_timestamp_event_req(uint8_t ts_ev_req, struct bhy2_dev *dev);

int8_t bhy2_get_hw_timestamp_ns(uint64_t *timestamp_ns, struct bhy2_dev *dev);

int8_t bhy2_set_host_ctrl(uint8_t host_ctrl, struct bhy2_dev *dev);

int8_t bhy2_get_host_ctrl(uint8_t *host_ctrl, struct bhy2_dev *dev);

int8_t bhy2_soft_reset(struct bhy2_dev *dev);

int8_t bhy2_perform_self_test(uint8_t phys_sensor_id, struct bhy2_self_test_resp *self_test_resp, struct bhy2_dev *dev);

int8_t bhy2_perform_foc(uint8_t phys_sensor_id, struct bhy2_foc_resp *foc_resp, struct bhy2_dev *dev);

int8_t bhy2_set_orientation_matrix(uint8_t phys_sensor_id, struct bhy2_orient_matrix orient_matrix,
                                   struct bhy2_dev *dev);

int8_t bhy2_get_phys_sensor_info(uint8_t phys_sensor_id,
                                 struct bhy2_phys_sensor_info *phy_sen_info,
                                 struct bhy2_dev *dev);

int8_t bhy2_get_orientation_matrix(uint8_t phys_sensor_id,
                                   struct bhy2_orient_matrix *orient_matrix,
                                   struct bhy2_dev *dev);

int8_t bhy2_set_sic_matrix(const uint8_t *sic_matrix, uint16_t matrix_len, struct bhy2_dev *dev);

int8_t bhy2_get_sic_matrix(uint8_t *sic_matrix, uint16_t matrix_len, uint32_t *actual_len, struct bhy2_dev *dev);

int8_t bhy2_get_calibration_profile(uint8_t phys_sensor_id,
                                    uint8_t *calib_prof,
                                    uint16_t prof_len,
                                    uint32_t *actual_len,
                                    struct bhy2_dev *dev);

int8_t bhy2_set_calibration_profile(uint8_t phys_sensor_idv,
                                    const uint8_t *calib_prof,
                                    uint16_t prof_len,
                                    struct bhy2_dev *dev);

int8_t bhy2_get_post_mortem_data(uint8_t *post_mortem, uint32_t buffer_len, uint32_t *actual_len, struct bhy2_dev *dev);

int8_t bhy2_register_fifo_parse_callback(uint8_t sensor_id,
                                         bhy2_fifo_parse_callback_t callback,
                                         void *callback_ref,
                                         struct bhy2_dev *dev);

int8_t bhy2_deregister_fifo_parse_callback(uint8_t sensor_id, struct bhy2_dev *dev);

int8_t bhy2_update_virtual_sensor_list(struct bhy2_dev *dev);

int8_t bhy2_get_sensor_info(uint8_t sensor_id, struct bhy2_sensor_info *info, struct bhy2_dev *dev);

int8_t bhy2_set_parameter(uint16_t param, const uint8_t *payload, uint32_t length, struct bhy2_dev *dev);

int8_t bhy2_get_parameter(uint16_t param,
                          uint8_t *payload,
                          uint32_t payload_len,
                          uint32_t *actual_len,
                          struct bhy2_dev *dev);

int8_t bhy2_get_error_value(uint8_t *error_value, struct bhy2_dev *dev);

int8_t bhy2_soft_passthrough_transfer(union bhy2_soft_passthrough_conf *conf,
                                      uint8_t reg_addr,
                                      uint8_t length,
                                      uint8_t *reg_data,
                                      struct bhy2_dev *dev);

uint8_t bhy2_is_sensor_available(uint8_t sensor_id, const struct bhy2_dev *dev);

int8_t bhy2_get_variant_id(uint32_t *variant_id, struct bhy2_dev *dev);

int8_t bhy2_inject_data(const uint8_t *payload, uint32_t payload_len, struct bhy2_dev *dev);

int8_t bhy2_set_data_injection_mode(enum bhy2_data_inj_mode mode, struct bhy2_dev *dev);

int8_t bhy2_clear_fifo(uint8_t flush_cfg, struct bhy2_dev *dev);

int8_t bhy2_read_status(uint16_t *status_code,
                        uint8_t *status_buff,
                        uint32_t status_len,
                        uint32_t *actual_len,
                        struct bhy2_dev *dev);

#ifdef __cplusplus
}
#endif

#endif
