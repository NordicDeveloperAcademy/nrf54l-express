#include <demo_sleep_modes.h>

#include <zephyr/device.h>
#include <zephyr/sys/poweroff.h>
#include <zephyr/pm/device.h>
#include <zephyr/drivers/timer/system_timer.h>

#include "interfaces/app_leds.h"

static void system_off_work_handler(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(system_off_work_delayable, system_off_work_handler);

int demo_sleep_modes_start(void)
{
	return 0;
}

int demo_sleep_modes_stop(void)
{
	return 0;
}

int demo_sleep_modes_progress(void)
{
	k_work_schedule(&system_off_work_delayable, K_MSEC(700));
	return 0;
}

static void system_off_work_handler(struct k_work *work)
{
	if (IS_ENABLED(CONFIG_PM_DEVICE) && IS_ENABLED(CONFIG_SERIAL)) {
		static const struct device *dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
		int err;
		enum pm_device_state state;
		err = pm_device_action_run(dev, PM_DEVICE_ACTION_SUSPEND);
		if (err < 0) {
			printk("Could not suspend console (%d)\n", err);
		}
		if (dev) {
			do {
				err = pm_device_state_get(dev, &state);
				printk("inside the loop");
			} while ((err == 0) && (state == PM_DEVICE_STATE_ACTIVE));
		}
	}

#if !IS_ENABLED(CONFIG_SYSTEM_OFF_GRTC_LFCLK_EN)
	sys_clock_disable();
#endif

	sys_poweroff();

	printk("sys_poweroff() should never return");
	app_leds_set_error();
	k_msleep(2000);
}
