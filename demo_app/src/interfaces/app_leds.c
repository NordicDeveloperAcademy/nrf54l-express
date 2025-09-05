#include "interfaces/app_leds.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(app_leds, LOG_LEVEL_NONE);
// LOG_MODULE_REGISTER(app_leds, LOG_LEVEL_DBG);

#include <errno.h>
#include <dk_buttons_and_leds.h>

static bool leds_initialized = false;

int app_leds_set_error(void)
{
    int err;

    if (!leds_initialized) return -EAGAIN;

    err = dk_set_leds_state(DK_ALL_LEDS_MSK, 0);
    LOG_DBG("dk_set_leds_state() %d", err);

    return err;
}

int app_leds_init(void)
{
	int err;

	err = dk_leds_init();
    LOG_DBG("dk_leds_init() %d", err);
	if (!err) leds_initialized = true;

    return err;
}
