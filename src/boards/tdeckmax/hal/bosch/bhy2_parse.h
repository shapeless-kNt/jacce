#ifndef __BHY2_PARSE_H__
#define __BHY2_PARSE_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "bhy2.h"

void bhy2_parse_temperature_celsius(const uint8_t *data, bhy2_float *temperature);

void bhy2_parse_humidity(const uint8_t *data, bhy2_float *humidity);

void bhy2_parse_pressure(const uint8_t *data, bhy2_float *pressure);

void bhy2_parse_altitude(const uint8_t *data, bhy2_float *altitude);

void bhy2_parse_quaternion(const uint8_t *data, struct bhy2_data_quaternion *quaternion);

void bhy2_parse_orientation(const uint8_t *data, struct bhy2_data_orientation *orientation);

void bhy2_parse_xyz(const uint8_t *data, struct bhy2_data_xyz *vector);

#ifdef __cplusplus
}
#endif

#endif
