/*
 * Copyright (c) 2024 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

/** @file
 *  @brief TODO
 */

#include <errno.h>
#include <zephyr/kernel.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>

#include <bluetooth/services/nus.h>
#include <bluetooth/services/nus_client.h>
#include <bluetooth/gatt_dm.h>

#include <zephyr/settings/settings.h>

#include <zephyr/logging/log.h>

#include <dk_buttons_and_leds.h>

#define LOG_MODULE_NAME central_uart
LOG_MODULE_REGISTER(LOG_MODULE_NAME);

#define CONN_INTERVAL_1000ms 800
#define CONN_INTERVAL_100ms 80
#define CONN_INTERVAL_40ms 64

#define APP_CFG_PEER_54L15
// #define APP_CFG_PEER_52840

#if defined(APP_CFG_PEER_54L15)
static const uint8_t target_manuf_data[] = "\x00\x59h3110w-nrf54l15";
#elif defined(APP_CFG_PEER_52840)
static const uint8_t target_manuf_data[] = "\x00\x59h3110w-nrf52840";
#else
// Only supports nRF52840 DK and nRF54L15 DK
#error "main: Unsupported board"
#endif


static struct bt_conn *default_conn;
static struct bt_nus_client nus_client;

static volatile uint32_t byte_counter = 0;
static volatile uint32_t message_counter = 0;

static volatile bool is_connected = false;


#if defined(APP_CFG_PEER_54L15)
static void set_led_pattern_1(void)
{
	dk_set_led_on(DK_LED1);
	dk_set_led_on(DK_LED2);
	dk_set_led_on(DK_LED3);
	dk_set_led_on(DK_LED4);
}

static void set_led_pattern_2(void)
{
	dk_set_led_off(DK_LED1);
	dk_set_led_off(DK_LED2);
	dk_set_led_off(DK_LED3);
	dk_set_led_off(DK_LED4);
}
#elif defined(APP_CFG_PEER_52840)
static void set_led_pattern_1(void)
{
	dk_set_led_on(DK_LED1);
	dk_set_led_on(DK_LED2);
	dk_set_led_off(DK_LED3);
	dk_set_led_off(DK_LED4);
}

static void set_led_pattern_2(void)
{
	dk_set_led_off(DK_LED1);
	dk_set_led_off(DK_LED2);
	dk_set_led_on(DK_LED3);
	dk_set_led_on(DK_LED4);
}
#endif


static int change_conn_interval(uint16_t conn_interval)
{
#if defined(CONFIG_BT_AUTO_PHY_UPDATE)
	/* Temporary. Peer app is only meant to control conn params if it also controls PHY */
	if (!default_conn) {
		return -ENOTCONN;
	}

	static struct bt_le_conn_param conn_param = {
		.latency = 0,
	};

	conn_param.interval_min = conn_interval;
	conn_param.interval_max = conn_interval;
	conn_param.timeout = (conn_interval / 4) + 4;

	return bt_conn_le_param_update(default_conn, &conn_param);
#endif
	return 0;
}

static int start_scan(void);

static bool parse_adv_data(struct bt_data *data, void *user_data)
{
	bt_addr_le_t *addr = user_data;
	int err;
	char addr_str[BT_ADDR_LE_STR_LEN];
	const uint8_t target_manuf_data_len = sizeof(target_manuf_data) - 1;
	
	uint8_t i;

	// This callback should return true if we want to continue parsing.
	// However, in the demo, the only data in the advertising packet is complete name.
	// Therefore, if data->type isn't BT_DATA_NAME_COMPLETE, we can return false.
	if (data->type != BT_DATA_MANUFACTURER_DATA) {
		return false;
	}

	LOG_INF("Scanned len: %d", data->data_len);
	LOG_HEXDUMP_INF(data->data, data->data_len, "--");
	LOG_INF("Target len: %d", target_manuf_data_len);
	LOG_HEXDUMP_INF(target_manuf_data, target_manuf_data_len, "--");

	if (data->data_len != target_manuf_data_len) {
		LOG_INF("Data length mismatch");
		return false;
	}

	for (i = 0; i < target_manuf_data_len; i++) {
		if (data->data[i] != target_manuf_data[i]) {
			LOG_INF("Data length dif at %d", i);
			return false;
		}
	}

	bt_addr_le_to_str(addr, addr_str, sizeof(addr_str));
	LOG_INF("Found target device: %s", addr_str);

	err = bt_le_scan_stop();
	if (err) {
		LOG_ERR("bt_le_scan_stop failed (err %d)\n", err);
		// TODO handle err
	}

	err = bt_conn_le_create(addr, BT_CONN_LE_CREATE_CONN,
				BT_LE_CONN_PARAM_DEFAULT, &default_conn);
	
	if (err) {
		LOG_ERR("bt_conn_le_create failed (err %d)", err);
		err = start_scan();
		// TODO handle err
		return false;
	}

	// Again, if the complete name doesn't match, it isn't the demo device. No need to parse further.
	return false;
}

static void device_found(const bt_addr_le_t *addr, int8_t rssi, uint8_t type,
			 struct net_buf_simple *ad)
{	
	if (default_conn) {
		return;
	}

	/* We're only interested in legacy connectable events */
	if (type != BT_GAP_ADV_TYPE_ADV_IND &&
	    type != BT_GAP_ADV_TYPE_ADV_DIRECT_IND) {
		return;
	}
	
	bt_data_parse(ad, parse_adv_data, (void *)addr);
}

static int start_scan(void)
{
	int err;

	/* This demo doesn't require active scan */
	err = bt_le_scan_start(BT_LE_SCAN_PASSIVE, device_found);
	if (err) LOG_ERR("bt_le_scan_start failed (err %d)", err);
	else LOG_INF("bt_le_scan_start succeeded");
	return err;
}

static uint8_t ble_data_received(struct bt_nus_client *nus,
						const uint8_t *data, uint16_t len)
{
	ARG_UNUSED(nus);
	ARG_UNUSED(data);

	message_counter++;
	byte_counter += len;
	// LOG_INF("msg %d %d", message_counter, len);

	return BT_GATT_ITER_CONTINUE;
}

static void discovery_complete(struct bt_gatt_dm *dm,
			       void *context)
{
	int err;
	struct bt_nus_client *nus = context;
	LOG_INF("Service discovery completed");

	// bt_gatt_dm_data_print(dm);

	bt_nus_handles_assign(dm, nus);
	bt_nus_subscribe_receive(nus);
	bt_gatt_dm_data_release(dm);

	err = change_conn_interval(CONN_INTERVAL_100ms);
	// TODO handle err
}

static void discovery_service_not_found(struct bt_conn *conn,
					void *context)
{
	LOG_INF("Service not found");
}

static void discovery_error(struct bt_conn *conn,
			    int err,
			    void *context)
{
	LOG_WRN("Error while discovering GATT database: (%d)", err);
}

struct bt_gatt_dm_cb discovery_cb = {
	.completed         = discovery_complete,
	.service_not_found = discovery_service_not_found,
	.error_found       = discovery_error,
};

static void gatt_discover(struct bt_conn *conn)
{
	int err;

	if (conn != default_conn) {
		return;
	}

	err = bt_gatt_dm_start(conn,
			       BT_UUID_NUS_SERVICE,
			       &discovery_cb,
			       &nus_client);
	if (err) {
		LOG_ERR("could not start the discovery procedure, error "
			"code: %d", err);
	}
}

static void connected(struct bt_conn *conn, uint8_t conn_err)
{
	char addr[BT_ADDR_LE_STR_LEN];
	int err;

	bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));

	if (conn_err) {
		LOG_INF("Failed to connect to %s, 0x%02x %s", addr, conn_err,
			bt_hci_err_to_str(conn_err));

		if (default_conn == conn) {
			bt_conn_unref(default_conn);
			default_conn = NULL;

			err = start_scan();
			// TODO handle err
		}

		return;
	}

	is_connected = true;
	LOG_INF("Connected: %s", addr);
	gatt_discover(conn);

	err = bt_le_scan_stop();
	if (err) LOG_ERR("L%03d bt_le_scan_stop failed (err %d)", __LINE__, err);
	// TODO handle err
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	char addr[BT_ADDR_LE_STR_LEN];
	int err;

	bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));

	LOG_INF("Disconnected: %s, reason 0x%02x %s", addr, reason, bt_hci_err_to_str(reason));

	if (default_conn != conn) {
		return;
	}

	bt_conn_unref(default_conn);
	default_conn = NULL;

	is_connected = false;
	
	err = start_scan();
	// TODO handle err
	
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
};

static int nus_client_init(void)
{
	int err;
	struct bt_nus_client_init_param init = {
		.cb = {
			.received = ble_data_received,
			// .sent = ble_data_sent,
		}
	};

	err = bt_nus_client_init(&nus_client, &init);
	if (err) {
		LOG_ERR("NUS Client initialization failed (err %d)", err);
		return err;
	}

	LOG_INF("NUS Client module initialized");
	return err;
}

int main(void)
{
	int err;

	dk_leds_init();

	err = bt_enable(NULL);
	if (err) {
		LOG_ERR("Bluetooth init failed (err %d)", err);
		return 0;
	}
	LOG_INF("Bluetooth initialized");

	if (IS_ENABLED(CONFIG_SETTINGS)) {
		settings_load();
	}

	err = nus_client_init();
	if (err != 0) {
		LOG_ERR("nus_client_init failed (err %d)", err);
		return 0;
	}

	printk("Starting Bluetooth Central UART example\n");

	err = start_scan();
	if (err) LOG_ERR("L%03d start_scan failed (err %d)", __LINE__, err);
	else LOG_DBG("L%03d start_scan succeeded", __LINE__);
}

void thread_periodic_action(void)
{
	while (1) {
		
		static bool led_toggle_bool = true;
		led_toggle_bool = !led_toggle_bool;
		if (led_toggle_bool) set_led_pattern_2();
		else set_led_pattern_1();

		if (is_connected) {
			LOG_INF("Last 1s, received %d bytes in %d messages", byte_counter, message_counter);
			byte_counter = 0;
			message_counter = 0;
			k_msleep(1000);
		}
		else {
			byte_counter = 0;
			message_counter = 0;
			k_msleep(100);
		}
	}
}

K_THREAD_DEFINE(
	thread_periodic_action_id, 
	1024, 
	thread_periodic_action, 
	NULL, 
	NULL, 
	NULL, 
	3, 
	0, 
	0
);
