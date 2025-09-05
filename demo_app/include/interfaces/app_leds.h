#ifndef APP_LEDS_H
#define APP_LEDS_H

/**
 * @brief   Initialize DK's buttons
 * @return  0 if successful, or error code from dk_leds_init()
 */
int app_leds_init(void);

/**
 * @brief   If the LEDs are initialized, set all LEDs to indicate an error
 * @return  0 if successful, or error code from dk_leds_init()
 */
int app_leds_set_error(void);

#endif // APP_LEDS_H
