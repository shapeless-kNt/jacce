#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

bool jacce_ink_assets_init(void);
bool jacce_images_init(void);

LV_IMG_DECLARE(img_jacce_house);
LV_IMG_DECLARE(img_jacce_house_thumb);
LV_IMG_DECLARE(img_jacce_radio_dish);
LV_IMG_DECLARE(img_jacce_radio_dish_thumb);
LV_IMG_DECLARE(img_jacce_cyberdeck);
LV_IMG_DECLARE(img_jacce_cyberdeck_thumb);
LV_IMG_DECLARE(img_jacce_wordmark);

#ifdef __cplusplus
}
#endif
