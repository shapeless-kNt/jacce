#include "bhy2.h"
#include "bhy2_parse.h"

void bhy2_parse_temperature_celsius(const uint8_t *data, bhy2_float *temperature)
{

    float scale_factor = (float)1 / 100;

    *temperature = BHY2_LE2S16(data) * scale_factor;
}

void bhy2_parse_humidity(const uint8_t *data, bhy2_float *humidity)
{
    float scale_factor = (float)1;

    *humidity = data[0] * scale_factor;
}

void bhy2_parse_pressure(const uint8_t *data, bhy2_float *pressure)
{

    float scale_factor = (float)1 / 128;

    *pressure = (float)BHY2_LE2U24(data) * scale_factor;
}

void bhy2_parse_altitude(const uint8_t *data, bhy2_float *altitude)
{
    *altitude = (float)(data[0] | ((uint32_t)data[1] << 8) | ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24));
}

void bhy2_parse_quaternion(const uint8_t *data, struct bhy2_data_quaternion *quaternion)
{
    quaternion->x = BHY2_LE2S16(data);
    quaternion->y = BHY2_LE2S16(data + 2);
    quaternion->z = BHY2_LE2S16(data + 4);
    quaternion->w = BHY2_LE2S16(data + 6);
    quaternion->accuracy = BHY2_LE2U16(data + 8);
}

void bhy2_parse_xyz(const uint8_t *data, struct bhy2_data_xyz *vector)
{
    vector->x = BHY2_LE2S16(data);
    vector->y = BHY2_LE2S16(data + 2);
    vector->z = BHY2_LE2S16(data + 4);
}

void bhy2_parse_orientation(const uint8_t *data, struct bhy2_data_orientation *orientation)
{
    orientation->heading = BHY2_LE2S16(data);
    orientation->pitch = BHY2_LE2S16(data + 2);
    orientation->roll = BHY2_LE2S16(data + 4);
}
