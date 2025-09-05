#include "interfaces/app_uart_console.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(app_uart_console, LOG_LEVEL_NONE);
// LOG_MODULE_REGISTER(app_uart_console, LOG_LEVEL_DBG);

#include <zephyr/devicetree.h>
#include <zephyr/pm/device.h>

#include <errno.h>

#if defined(CONFIG_SERIAL) && DT_NODE_EXISTS(DT_CHOSEN(zephyr_console))

static const struct device* uart_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

int app_uart_suspend_uart(void)
{
    int err;
	err = pm_device_action_run(uart_dev, PM_DEVICE_ACTION_SUSPEND);
    return err;
}

int app_uart_resume_uart(void)
{
    int err;
	err = pm_device_action_run(uart_dev, PM_DEVICE_ACTION_RESUME);
    return err;
}

#else // defined(CONFIG_SERIAL) && DT_NODE_EXISTS(DT_CHOSEN(zephyr_console))

int app_uart_suspend_uart(void) { return -ENOTSUP; }
int app_uart_resume_uart(void) { return -ENOTSUP; }

#endif // defined(CONFIG_SERIAL) && DT_NODE_EXISTS(DT_CHOSEN(zephyr_console))
