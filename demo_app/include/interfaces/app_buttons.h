#ifndef APP_BUTTONS_H
#define APP_BUTTONS_H

#include <stdint.h>

#include <zephyr/kernel.h>

#include <dk_buttons_and_leds.h>

#define APP_BUTTONS_INVALID_BUTTON_IDX 0xFF

/**
 * @brief   Event generated when a button is pressed. Uses the same bitmasks as DK Library.
 */
extern struct k_event app_btn_event;

/**
 * @brief   Initialize DK's buttons
 * @return  0 if successful, or error code from dk_buttons_init()
 */
int app_btn_init(void);

#endif // APP_BUTTONS_H
