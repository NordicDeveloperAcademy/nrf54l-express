#include <demo_adv.h>

#include <zephyr/bluetooth/bluetooth.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(demo_adv, CONFIG_LOG_DEFAULT_LEVEL);

#include <stdint.h>

#define ADV_INTERVAL_20ms       0x0020
#define ADV_INTERVAL_30ms       0x0030
#define ADV_INTERVAL_200ms      320
#define ADV_INTERVAL_2000ms     3200
#define ADV_INTERVAL_ABS_MIN    ADV_INTERVAL_20ms

static uint32_t stage = 0;

static const struct bt_data non_conn_adv_data[] = {
	BT_DATA(BT_DATA_NAME_COMPLETE, 
            CONFIG_BT_DEVICE_NAME, 
            (sizeof(CONFIG_BT_DEVICE_NAME) - 1)
            ),
};

static int start_non_connectable_adv(uint32_t adv_interval_min, uint32_t adv_interval_max)
{
    int err;
    static struct bt_le_adv_param adv_param = {
        .id = BT_ID_DEFAULT,
        .sid = 0,
        .options = BT_LE_ADV_OPT_NONE,
    };

    adv_param.interval_min = adv_interval_min;
    adv_param.interval_max = adv_interval_max;

    err = bt_le_adv_start(&adv_param, 
        non_conn_adv_data, 
        ARRAY_SIZE(non_conn_adv_data), 
        NULL,   // No scan response data
        0       // No scan response data
    );
    if (err) {
        LOG_ERR("L%03d bt_le_adv_start() %d", __LINE__, err);
    } else {
        LOG_DBG("L%03d bt_le_adv_start() %d", __LINE__, err);
    }

    return err;
}

static int stop_adv(void)
{
    int err;

    err = bt_le_adv_stop();
    if (err) {
        LOG_ERR("L%03d bt_le_adv_stop() %d", __LINE__, err);
    } else {
        LOG_DBG("L%03d bt_le_adv_stop() %d", __LINE__, err);
    }

    return err;
}

int demo_adv_start(void)
{
    stage = 0;
    return start_non_connectable_adv(ADV_INTERVAL_30ms, ADV_INTERVAL_30ms);
}

int demo_adv_stop(void)
{
    stage = 0;
    return stop_adv();
}

int demo_adv_progress(void)
{
    int err;
    err = stop_adv();
    if (err) {
        LOG_ERR("L%03d bt_le_adv_stop() %d", __LINE__, err);
        return err;
    } else {
        LOG_DBG("L%03d bt_le_adv_stop() %d", __LINE__, err);
    }

    stage++;
    switch (stage) {
        case 1:
            return start_non_connectable_adv(ADV_INTERVAL_200ms, ADV_INTERVAL_200ms);
        case 2:
            return start_non_connectable_adv(ADV_INTERVAL_2000ms, ADV_INTERVAL_2000ms);
        case 0:
        default:
            stage = 0;
            return start_non_connectable_adv(ADV_INTERVAL_30ms, ADV_INTERVAL_30ms);
    }
    
    // Shouldn't get here...
    return 0;
}
