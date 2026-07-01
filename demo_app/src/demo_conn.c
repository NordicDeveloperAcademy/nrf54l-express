#include "demo_conn.h"

#include <zephyr/logging/log.h>
//LOG_MODULE_REGISTER(demo_conn, CONFIG_LOG_DEFAULT_LEVEL);
 LOG_MODULE_REGISTER(demo_conn, LOG_LEVEL_DBG);

#include <zephyr/kernel.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/hci_types.h>
#include <zephyr/net_buf.h>
#include <zephyr/sys/byteorder.h>

#include <ncs_version.h>

#include <bluetooth/services/nus.h>

// ================================================================================================
#define SECTIONS__DEFINES // #define for easy navigation with IDEs
// ================================================================================================

#define UTIL_K_EVENT_ALL_EVT_MSK 0xFFFFFFFFU
#define PERIODIC_SEND_INTERVAL_MS 1000

//                                   Counting character from default strings
//                                   01234567890123456789012345678901234567890123456789
//                                   0---------1---------2---------3---------4---------5---------
#define NUS_DUMMY_DATA_FIXED_STRING "Hello from DevAcademy#"
#define NUS_DUMMY_DATA_FIXED_STRING_LEN (sizeof(NUS_DUMMY_DATA_FIXED_STRING) - 1)

#define NUS_DUMMY_DATA_PACKET_NUM_START_IDX     22
#define NUS_DUMMY_DATA_PACKET_NUM_LEN           8   // uint64_t
#define NUS_DUMMY_DATA_TOTAL_LEN                23   // Total length of the dummy data

#define GEN_DATA_FLAGS_NOTIFICATION_ENABLED_BIT BIT(0)
#define GEN_DATA_FLAGS_NON_ZERO_THROUGHPUT_BIT  BIT(1)

// ================================================================================================
#define SECTION__PROTOTYPES // #define for easy navigation with IDEs
// ================================================================================================

static void calc_optimal_msg_size_handler(struct k_work *work);
static void restart_adv_handler(struct k_work *work);

#if !defined(CONFIG_BT_AUTO_PHY_UPDATE)
static void phy_update_work_handler(struct k_work *work);
#endif

#if (!defined(CONFIG_BT_GATT_AUTO_UPDATE_MTU)) && defined(CONFIG_BT_GATT_CLIENT)
static void mtu_exchange_work_handler(struct k_work *work);
#endif

#if !defined(CONFIG_BT_AUTO_DATA_LEN_UPDATE)
static void data_len_update_work_handler(struct k_work *work);
#endif

#if !defined(CONFIG_BT_AUTO_CONN_PARAM_UPDATE)
static void conn_params_update_work_handler(struct k_work *work);
#endif

// ================================================================================================
#define SECTION__LOCAL_VARS // #define for easy navigation with IDEs
// ================================================================================================

static struct bt_conn *current_conn;

static char nus_dummy_data[CONFIG_BT_L2CAP_TX_MTU] = NUS_DUMMY_DATA_FIXED_STRING;

static volatile uint16_t tx_data_len_max;
static volatile uint16_t tx_mtu;
static volatile uint32_t bytes_per_sec = 0;
static volatile uint32_t optimal_msg_size = 495;

static atomic_t bytes_to_send = ATOMIC_INIT(0);
static atomic_t is_demo_running = ATOMIC_INIT(0);

static volatile uint32_t stage = 0;

// \x00\x59 is Nordic Semiconductor company ID
#if defined(CONFIG_BOARD_NRF54L15DK_NRF54L15_CPUAPP) || defined(CONFIG_BOARD_NRF54L15DK_NRF54L10_CPUAPP) || defined(CONFIG_BOARD_NRF54L15DK_NRF54L05_CPUAPP)
static const uint8_t conn_adv_manuf_data[] = "\x00\x59h3110w-nrf54l15";
#elif defined(CONFIG_BOARD_NRF52840DK_NRF52840)
static const uint8_t conn_adv_manuf_data[] = "\x00\x59h3110w-nrf52840";
#else
// Only supports nRF52840 DK and nRF54L15 DK
#error "Unsupported board"
#endif

// Use k_event as flags
K_EVENT_DEFINE(has_data_to_send_flag);
K_EVENT_DEFINE(gen_data_flags);

static K_WORK_DELAYABLE_DEFINE(calc_optimal_msg_size_delayable_work, calc_optimal_msg_size_handler);
static K_WORK_DEFINE(restart_adv_work, restart_adv_handler);

#if !defined(CONFIG_BT_AUTO_PHY_UPDATE)
static K_WORK_DELAYABLE_DEFINE(phy_update_work, phy_update_work_handler);
#endif

#if (!defined(CONFIG_BT_GATT_AUTO_UPDATE_MTU)) && defined(CONFIG_BT_GATT_CLIENT)
static K_WORK_DELAYABLE_DEFINE(mtu_exchange_work, mtu_exchange_work_handler);
#endif

#if !defined(CONFIG_BT_AUTO_DATA_LEN_UPDATE)
static K_WORK_DELAYABLE_DEFINE(data_len_update_work, data_len_update_work_handler);
#endif

#if !defined(CONFIG_BT_AUTO_CONN_PARAM_UPDATE)
static K_WORK_DELAYABLE_DEFINE(conn_params_update_work, conn_params_update_work_handler);
#endif

// ================================================================================================
#define SECTION__STATIC_HELPERS // #define for easy navigation with IDEs
// ================================================================================================

static void reset_demo_states(void)
{
	stage = 0;
	bytes_per_sec = 0;
	atomic_set(&bytes_to_send, 0);
	k_event_clear(&has_data_to_send_flag, UTIL_K_EVENT_ALL_EVT_MSK);
	k_event_clear(&gen_data_flags, UTIL_K_EVENT_ALL_EVT_MSK);
	return;
}

static int start_adv_connectable(void)
{
	static const struct bt_data conn_adv_data[] = {
		BT_DATA(BT_DATA_MANUFACTURER_DATA,
				conn_adv_manuf_data,
				sizeof(conn_adv_manuf_data) - 1
				),
	};

	static struct bt_le_adv_param adv_param = {
		.id = BT_ID_DEFAULT,
		.sid = 0,
		.interval_min = 0x0030, // 30ms
		.interval_max = 0x0030, // 30ms
		.options = BT_LE_ADV_OPT_CONN,
	};

	return bt_le_adv_start(&adv_param,
		conn_adv_data,
		ARRAY_SIZE(conn_adv_data),
		NULL,                   // No scan response data
		0                       // No scan response data
	);
}

#if !defined(CONFIG_BT_AUTO_CONN_PARAM_UPDATE)
static int conn_params_update(const uint16_t conn_interval_1250us)
{
	int err;
	struct bt_conn_info info;
	uint16_t supervision_timeout;

	LOG_DBG("L%03d conn_params_update()", __LINE__);

	if (!current_conn) {
		LOG_ERR("L%03d current_conn == NULL", __LINE__);
		return -ENOTCONN;
	}

	err = bt_conn_get_info(current_conn, &info);
	if (err) {
		LOG_ERR("L%03d bt_conn_get_info() returned err %d", __LINE__, err);
	}

	if (BT_GAP_US_TO_CONN_INTERVAL(info.le.interval_us) == conn_interval_1250us) {
		return 0;
	}

	// [Vol 6] Part B, Section 4.5.2)
	supervision_timeout = (conn_interval_1250us / 4) + 1;
	if (supervision_timeout < 10) {
		supervision_timeout = 10;
	}

	struct bt_le_conn_param conn_param = {
		.interval_min = conn_interval_1250us,   // x1.25ms
		.interval_max = conn_interval_1250us,   // x1.25ms
		.latency = 0,
		.timeout = supervision_timeout
	};

	err = bt_conn_le_param_update(current_conn, &conn_param);
	if (err) {
		LOG_ERR("L%03d bt_conn_le_param_update() returned err %d", __LINE__, err);
		return err;
	}

	return 0;
}
#endif

#if !defined(CONFIG_BT_AUTO_DATA_LEN_UPDATE)
// Refer from hci_core.c
static int bt_hci_le_read_max_data_len(uint16_t *tx_octets, uint16_t *tx_time)
{
	struct bt_hci_rp_le_read_max_data_len *rp;
	struct net_buf *rsp;
	int err;

	err = bt_hci_cmd_send_sync(BT_HCI_OP_LE_READ_MAX_DATA_LEN, NULL, &rsp);
	if (err) {
		LOG_ERR("L%03d bt_hci_cmd_send_sync() returned err %d", __LINE__, err);
		return err;
	}

	rp = (void *)rsp->data;
	*tx_octets = sys_le16_to_cpu(rp->max_tx_octets);
	*tx_time = sys_le16_to_cpu(rp->max_tx_time);
	net_buf_unref(rsp);

	if (!IN_RANGE(*tx_octets, BT_HCI_LE_MAX_TX_OCTETS_MIN, BT_HCI_LE_MAX_TX_OCTETS_MAX)) {
		LOG_WRN("L%03d tx_octets exceeds the valid range %u", __LINE__, *tx_octets);
	}
	if (!IN_RANGE(*tx_time, BT_HCI_LE_MAX_TX_TIME_MIN, BT_HCI_LE_MAX_TX_TIME_MAX)) {
		LOG_WRN("L%03d tx_time exceeds the valid range %u", __LINE__, *tx_time);
	}

	return 0;
}

static int tx_data_len_update_max(void)
{
	int err;
	struct bt_conn_info info;

	LOG_DBG("L%03d tx_data_len_update_max()", __LINE__);

	if (!current_conn) {
		LOG_ERR("L%03d current_conn == NULL", __LINE__);
		return -ENOTCONN;
	}

	err = bt_conn_get_info(current_conn, &info);
	if (err) {
		LOG_ERR("L%03d bt_conn_get_info() returned err %d", __LINE__, err);
	}

	static struct bt_conn_le_data_len_param data_len_update_params;

	err = bt_hci_le_read_max_data_len(&data_len_update_params.tx_max_len, &data_len_update_params.tx_max_time);
	if (err) {
		LOG_ERR("L%03d bt_hci_le_read_max_data_len() returned err %d", __LINE__, err);
		return err;
	}

	LOG_DBG("info.le.data_len->tx_max_len = %u", info.le.data_len->tx_max_len);
	LOG_DBG("info.le.data_len->tx_max_time = %u", info.le.data_len->tx_max_time);
	LOG_DBG("data_len_update_params.tx_max_len = %u", data_len_update_params.tx_max_len);
	LOG_DBG("data_len_update_params.tx_max_time = %u", data_len_update_params.tx_max_time);

	if (info.le.data_len->tx_max_len == data_len_update_params.tx_max_len
		&& info.le.data_len->tx_max_time >= data_len_update_params.tx_max_time
	) {
		LOG_DBG("Data length already updated to max: %u", data_len_update_params.tx_max_len);
		return 0;
	}

	LOG_DBG("tx_max_len = %u", data_len_update_params.tx_max_len);
	LOG_DBG("tx_max_time = %u", data_len_update_params.tx_max_time);

	err = bt_conn_le_data_len_update(current_conn, &data_len_update_params);
	if (err) {
		LOG_ERR("L%03d bt_conn_le_data_len_update() returned err %d", __LINE__, err);
		return err;
	}

	return 0;
}
#endif

static void incr_dummy_data(void)
{
	static uint64_t packet_number = 0; // Initialize the packet number
	memcpy(&nus_dummy_data[NUS_DUMMY_DATA_PACKET_NUM_START_IDX], &packet_number, NUS_DUMMY_DATA_PACKET_NUM_LEN);

	packet_number++;
}

static const char *phy2str(uint8_t phy)
{
	switch (phy) {
	case 0: return "No packets";
	case BT_GAP_LE_PHY_1M: return "1M";
	case BT_GAP_LE_PHY_2M: return "2M";

#if defined(_NCS_VERSION_H_) && (NCS_VERSION_MAJOR >= 3) && (NCS_PATCHLEVEL != 99)
	case BT_GAP_LE_PHY_CODED: return "CODED, coding scheme unspecified";
	case BT_GAP_LE_PHY_CODED_S2: return "CODED_S2";
	case BT_GAP_LE_PHY_CODED_S8: return "CODED_S8";
#else
	case BT_GAP_LE_PHY_CODED: return "CODED";
#endif

	default: return "Invalid or no 2str support";
	}
}

// ================================================================================================
#define SECTION__BT_CONN_CALLBACKS // #define for easy navigation with IDEs
// ================================================================================================

static void on_bt_conn_le_param_updated(struct bt_conn *conn, uint16_t interval,
			     uint16_t latency, uint16_t timeout)
{
	LOG_DBG("L%03d on_bt_conn_le_param_updated()", __LINE__);
	LOG_DBG("interval: %u", interval);
	LOG_DBG("latency: %u", latency);
	LOG_DBG("timeout: %u", timeout);
}

static void on_bt_conn_le_data_len_updated(struct bt_conn *conn,
				   struct bt_conn_le_data_len_info *data_len_info)
{
	LOG_DBG("L%03d on_bt_conn_data_len_updated()", __LINE__);
	LOG_DBG("tx_max_len: %u", data_len_info->tx_max_len);
	LOG_DBG("tx_max_time: %u", data_len_info->tx_max_time);
	LOG_DBG("rx_max_len: %u", data_len_info->rx_max_len);
	LOG_DBG("rx_max_time: %u", data_len_info->rx_max_time);

	tx_data_len_max = data_len_info->tx_max_len;
	k_work_schedule(&calc_optimal_msg_size_delayable_work, K_NO_WAIT);
}

static void on_bt_conn_le_phy_updated(struct bt_conn *conn,
			   struct bt_conn_le_phy_info *phy_info)
{
	LOG_DBG("L%03d on_bt_conn_le_phy_updated()", __LINE__);
	LOG_DBG("tx_phy: %u(%s)", phy_info->tx_phy, phy2str(phy_info->tx_phy));
	LOG_DBG("rx_phy: %u(%s)", phy_info->rx_phy, phy2str(phy_info->rx_phy));
}


// TODO: This is callback from central requesting conn param. Return true accepts it, but how is interval decided?
static bool on_bt_conn_le_param_requested(struct bt_conn *conn, struct bt_le_conn_param *param)
{
	LOG_DBG("L%03d on_bt_conn_le_param_requested()", __LINE__);
	LOG_DBG("interval_min: %0.2fms", ((double) (param->interval_min * 1.25f)));
	LOG_DBG("interval_max: %0.2fms", ((double) (param->interval_max * 1.25f)));
	LOG_DBG("latency: %u", param->latency);
	LOG_DBG("timeout: %ums", param->timeout * 10);
	return true;
}

static void on_bt_conn_connected(struct bt_conn *conn, uint8_t hci_err)
{
	int err;
	char addr[BT_ADDR_LE_STR_LEN];
	static struct bt_conn_info conn_info;

	LOG_DBG("L%03d on_bt_conn_connected()", __LINE__);

	if (hci_err) {
		LOG_ERR("L%03d hci_err 0x%02x %s", __LINE__, hci_err, bt_hci_err_to_str(hci_err));
		return;
	}

	bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));
	LOG_DBG("L%03d central %s", __LINE__, addr);

	current_conn = bt_conn_ref(conn);

	err = bt_conn_get_info(current_conn, &conn_info);
	if (!err) {
		tx_data_len_max = conn_info.le.data_len->tx_max_len;
		tx_mtu = bt_gatt_get_mtu(current_conn);
	} else {
		LOG_ERR("L%03d bt_conn_get_info() returned err %d", __LINE__, err);
		tx_data_len_max = 23;   // Assume default value from specs
		tx_mtu = 23;            // Assume default value from specs
	}

	k_work_schedule(&calc_optimal_msg_size_delayable_work, K_NO_WAIT);

#if (!defined(CONFIG_BT_GATT_AUTO_UPDATE_MTU)) && defined(CONFIG_BT_GATT_CLIENT)
		// Schedule MTU exchange after 0.5 seconds
		k_work_schedule(&mtu_exchange_work, K_MSEC(500));
#endif

#if !defined(CONFIG_BT_AUTO_PHY_UPDATE)
		// Schedule PHY update after 2 seconds
		k_work_schedule(&phy_update_work, K_SECONDS(2));
#endif

#if !defined(CONFIG_BT_AUTO_DATA_LEN_UPDATE)
		// Schedule Data Length update after 4 seconds
		k_work_schedule(&data_len_update_work, K_SECONDS(4));
#endif

#if !defined(CONFIG_BT_AUTO_CONN_PARAM_UPDATE)
		// Schedule connection parameter update after 5 seconds
		k_work_schedule(&conn_params_update_work, K_SECONDS(5));
#endif
}

static void on_bt_conn_disconnected(struct bt_conn *conn, uint8_t reason)
{
	char addr[BT_ADDR_LE_STR_LEN];

	bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));
	LOG_DBG("L%03d disconnected() - central %s, reason 0x%02x %s", __LINE__, addr, reason, bt_hci_err_to_str(reason));

	if (current_conn) {
		bt_conn_unref(current_conn);
		current_conn = NULL;
	}

	reset_demo_states();

	atomic_set(&bytes_to_send, 0);
}

static void on_bt_conn_recycled(void)
{
	k_work_submit(&restart_adv_work);
}

// ================================================================================================
#define SECTION__NUS_CALLBACKS // #define for easy navigation with IDEs
// ================================================================================================

static void on_nus_received(struct bt_conn *conn, const uint8_t *const data, uint16_t len)
{
	// LOG_HEXDUMP_DBG(data, len, "on_nus_received() - data:");
	// Do nothing
}

static void on_nus_notif_enabled(enum bt_nus_send_status status)
{
	LOG_DBG("L%03d on_nus_notif_enabled()", __LINE__);
	k_event_post(&gen_data_flags, GEN_DATA_FLAGS_NOTIFICATION_ENABLED_BIT);
}

// ================================================================================================
#define SECTION__GATT_CALLBACKS // #define for easy navigation with IDEs
// ================================================================================================

static void on_mtu_exchange(struct bt_conn *conn, uint8_t err, struct bt_gatt_exchange_params *params)
{
	if (err) LOG_WRN("L%03d on_mtu_exchange() - err = %d", __LINE__, err);
	else LOG_DBG("L%03d on_mtu_exchange() - err = 0 = success", __LINE__);
}

static void on_mtu_updated(struct bt_conn *conn, uint16_t tx, uint16_t rx)
{
	LOG_DBG("L%03d on_mtu_updated() - TX MTU = %u, RX MTU = %u", __LINE__, tx, rx);
	LOG_DBG("tx: %u", tx);
	LOG_DBG("rx: %u", rx);
	tx_mtu = tx;
	k_work_schedule(&calc_optimal_msg_size_delayable_work, K_NO_WAIT);
}

// ================================================================================================
#define SECTION__WORK_HANDLERS // #define for easy navigation with IDEs
// ================================================================================================

#if !defined(CONFIG_BT_AUTO_PHY_UPDATE)
static void phy_update_work_handler(struct k_work *work)
{
	int err;
	const struct bt_conn_le_phy_param preferred_phy = {
		.options = BT_CONN_LE_PHY_OPT_NONE,
		.pref_rx_phy = BT_GAP_LE_PHY_2M,
		.pref_tx_phy = BT_GAP_LE_PHY_2M,
	};

	if (current_conn) {
		err = bt_conn_le_phy_update(current_conn, &preferred_phy);
		if (err) {
			LOG_ERR("L%03d bt_conn_le_phy_update() returned %d", __LINE__, err);
		}
	} else {
		LOG_WRN("L%03d No current connection for PHY update", __LINE__);
	}
}
#endif


#if !defined(CONFIG_BT_AUTO_CONN_PARAM_UPDATE)
static void conn_params_update_work_handler(struct k_work *work)
{
	if (current_conn) {
		int err = conn_params_update(CONFIG_BT_PERIPHERAL_PREF_MIN_INT);
		if (err) {
			LOG_ERR("L%03d conn_params_update() returned %d", __LINE__, err);
		}
	} else {
		LOG_WRN("L%03d No current connection for interval update", __LINE__);
	}
}
#endif

#if (!defined(CONFIG_BT_GATT_AUTO_UPDATE_MTU)) && defined(CONFIG_BT_GATT_CLIENT)
static void mtu_exchange_work_handler(struct k_work *work)
{
	static struct bt_gatt_exchange_params mtu_exchange_params = {
		.func = on_mtu_exchange,
	};

	if (tx_mtu == CONFIG_BT_L2CAP_TX_MTU) {
		LOG_DBG("L%03d TX MTU already at max: %u", __LINE__, tx_mtu);
		return;
	}

	if (current_conn) {
		int err = bt_gatt_exchange_mtu(current_conn, &mtu_exchange_params);
		if (err) {
			LOG_ERR("L%03d bt_gatt_exchange_mtu() returned %d", __LINE__, err);
		}
	} else {
		LOG_WRN("L%03d No current connection for MTU exchange", __LINE__);
	}
}
#endif

#if !defined(CONFIG_BT_AUTO_DATA_LEN_UPDATE)
static void data_len_update_work_handler(struct k_work *work)
{
	if (current_conn) {
		int err = tx_data_len_update_max();
		if (err) {
			LOG_ERR("L%03d tx_data_len_update_max() returned %d", __LINE__, err);
		}
	} else {
		LOG_WRN("L%03d No current connection for data length update", __LINE__);
	}
}
#endif

static void calc_optimal_msg_size_handler(struct k_work *work)
{
	LOG_DBG("L%03d calc_optimal_msg_size()", __LINE__);

	static const uint_fast16_t L2CAP_HEADER_SIZE = 4; // L2CAP header size
	static const uint_fast16_t ATT_HEADER_SIZE = 3; // ATT header size - TODO: check for cases of longer ATT header

	uint_fast16_t ll_data_len;
	uint_fast16_t l2cap_mtu_tx;
	uint_fast16_t optimal_att_payload_size;
	uint_fast16_t mtu_bytes_first_ll_packet;
	uint_fast16_t mtu_bytes_after_first_ll_packet;
	uint_fast16_t remaining_bytes;

	uint_fast16_t total_packets;
	uint_fast16_t total_packets_except_first;

	ll_data_len = tx_data_len_max;
	if (ll_data_len == 0) return;

	l2cap_mtu_tx = tx_mtu;

	LOG_DBG("ll_data_len = %u", ll_data_len);
	LOG_DBG("l2cap_mtu_tx = %u", l2cap_mtu_tx);

	mtu_bytes_first_ll_packet = ll_data_len - L2CAP_HEADER_SIZE;

	if (l2cap_mtu_tx > mtu_bytes_first_ll_packet) {
		mtu_bytes_after_first_ll_packet = l2cap_mtu_tx - mtu_bytes_first_ll_packet;

		total_packets_except_first = mtu_bytes_after_first_ll_packet / ll_data_len;

		optimal_att_payload_size = mtu_bytes_first_ll_packet + (total_packets_except_first * ll_data_len);

		remaining_bytes = mtu_bytes_after_first_ll_packet % ll_data_len;
		if (remaining_bytes >= mtu_bytes_first_ll_packet) {
			// Better to send the remainder in one more packet than start a new GATT op
			total_packets_except_first++;
			optimal_att_payload_size += remaining_bytes;
		}

		total_packets = 1 + total_packets_except_first;
	} else {
		optimal_att_payload_size = l2cap_mtu_tx;
		total_packets = 1;
	}

	LOG_DBG("optimal_att_payload_size (with 3-byte ATT header) = %u", optimal_att_payload_size);
	LOG_DBG("total_packets = %u", total_packets);

	optimal_msg_size = optimal_att_payload_size - ATT_HEADER_SIZE;
}

static void restart_adv_handler(struct k_work *work)
{
	int err;
	LOG_DBG("L%03d restart_adv_handler()", __LINE__);
	if (atomic_get(&is_demo_running)) {
		LOG_DBG("L%03d Restarting advertising", __LINE__);
		err = start_adv_connectable();
		if (err) LOG_ERR("L%03d start_adv_connectable() returned err %d", __LINE__, err);
	} else {
		LOG_DBG("L%03d Demo not running. Do not restart advertising", __LINE__);
	}
}

// ================================================================================================
#define SECTION__PUBLIC_FUNCS // #define for easy navigation in IDEs
// ================================================================================================

int demo_conn_init(void)
{
	static struct bt_nus_cb nus_cb = {
		.received = on_nus_received,
		.sent = NULL,
		.send_enabled = on_nus_notif_enabled,
	};

	static struct bt_gatt_cb gatt_cb = {
		.att_mtu_updated = on_mtu_updated,
	};

	LOG_DBG("L%03d demo_conn_init()", __LINE__);
	bt_nus_init(&nus_cb); // Always returns 0
	bt_gatt_cb_register(&gatt_cb);

	return 0;
}

int demo_conn_start(void)
{
	int err;
	LOG_DBG("L%03d demo_conn_start()", __LINE__);

	reset_demo_states();

	err = start_adv_connectable();
	if (!err) {
		atomic_set(&is_demo_running, true);
	} else {
		LOG_ERR("L%03d start_adv_connectable() returned %d", __LINE__, err);
	}

	return err;
}

int demo_conn_stop(void)
{
	int err;
	LOG_DBG("L%03d demo_conn_stop()", __LINE__);

	if (current_conn) {
		err = bt_conn_disconnect(current_conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
		if (err == -ENOTCONN) {
			LOG_WRN("L%03d bt_conn_disconnect() returned -ENOTCONN", __LINE__);
		} else if (err) {
			LOG_ERR("L%03d bt_conn_disconnect() returned %d", __LINE__, err);
			return err;
		}
	} else {
		err = bt_le_adv_stop();
		if (err) {
			LOG_ERR("L%03d bt_le_adv_stop() returned %d", __LINE__, err);
			return err;
		}
	}
	
	atomic_set(&is_demo_running, false);
	reset_demo_states();

	return 0;
}

int demo_conn_progress(void)
{
	stage++;
	switch (stage) {
		case 0: atomic_set(&bytes_to_send, 0); bytes_per_sec = 0; break;

		// Setup for debugging
		// case 1: atomic_set(&bytes_to_send, 0); bytes_per_sec = 175000; break;
		// case 2: atomic_set(&bytes_to_send, 0); bytes_per_sec = 50000;  break;

		// Setup for trade shows
		// case 1: atomic_set(&bytes_to_send, 0); bytes_per_sec = 50000; break;
		// case 2: atomic_set(&bytes_to_send, 0); bytes_per_sec = 100000;  break;
		// case 3: atomic_set(&bytes_to_send, 0); bytes_per_sec = 175000; break;

		// Setup for DevAcademy course
		case 1: atomic_set(&bytes_to_send, 0); bytes_per_sec = 1000; break; // 8 kbps
		case 2: atomic_set(&bytes_to_send, 0); bytes_per_sec = 50000; break; // 400 kbps
		case 3: atomic_set(&bytes_to_send, 0); bytes_per_sec = 100000; break; // 800 kbps
		case 4: atomic_set(&bytes_to_send, 0); bytes_per_sec = 175000; break; // 1.4 Mbps
		default: atomic_set(&bytes_to_send, 0); bytes_per_sec = 0; stage = 0; break;
	}

	LOG_DBG("L%03d stage = %u, bytes_per_sec = %u", __LINE__, stage, bytes_per_sec);

	if (bytes_per_sec != 0) {
		k_event_post(&gen_data_flags, GEN_DATA_FLAGS_NON_ZERO_THROUGHPUT_BIT);
	}
	else {
		k_event_clear(&gen_data_flags, GEN_DATA_FLAGS_NON_ZERO_THROUGHPUT_BIT);
	}
	return 0;
}

// ================================================================================================
#define SECTION__THREADS // #define for easy navigation in IDEs
// ================================================================================================

void demo_conn_send_data_thread_entry_pt(void)
{
	int err;
	while (1)
	{
		err = k_event_wait(
			&has_data_to_send_flag,
			UTIL_K_EVENT_ALL_EVT_MSK,   // Single event, don't really care which bit is set
			false,                      // Don't clear the event flags
			K_FOREVER
		);
		incr_dummy_data();

		uint32_t curr_bytes_to_send = atomic_get(&bytes_to_send);
		// LOG_DBG("L%03d curr_bytes_to_send = %u", __LINE__, curr_bytes_to_send);
		uint32_t curr_msg_size = optimal_msg_size;

		if (curr_bytes_to_send > curr_msg_size) {
			err = bt_nus_send(NULL, nus_dummy_data, curr_msg_size);
			if (!err) {
				// Use CAS so that, if bytes_to_send was updated before this point, then just 
				// skip the subtraction. Repeating transmission due to this missed subtraction 
				// is better than losing all the bytes meant to be sent.
				atomic_cas(&bytes_to_send, curr_bytes_to_send, curr_bytes_to_send - curr_msg_size);
			} else {
				LOG_ERR("L%03d bt_nus_send() returned err %d, curr_msg_size = %u", 
					__LINE__, err, curr_msg_size);
			}
		} else {
			err = bt_nus_send(NULL, nus_dummy_data, curr_bytes_to_send);
			if (!err) {
				atomic_set(&bytes_to_send, 0);
				k_event_clear(&has_data_to_send_flag, UTIL_K_EVENT_ALL_EVT_MSK);
			} else {
				LOG_ERR("L%03d bt_nus_send() returned err %d", __LINE__, err);
			}
		}
		// k_yield();  // Ideally this thread should be the only one running.
		//             // This prevents it from hogging the CPU if something else needs to run.
		// Test shows this increases current consumption by 0.02mA in max throughput case
		// 6.49mA -> 6.51mA; 1.8V VDD.
	}
}

void demo_conn_gen_data_thread_entry_pt(void)
{
	while (1)
	{
		// Idle thread if notification isn't enabled and if no throughput is needed
		k_event_wait_all(
			&gen_data_flags,
			GEN_DATA_FLAGS_NOTIFICATION_ENABLED_BIT | GEN_DATA_FLAGS_NON_ZERO_THROUGHPUT_BIT,
			false,                      // Don't clear the event flags
			K_FOREVER
		);

		// TODO: (Maybe) Dynamic max detection

		uint32_t curr_bytes_to_send = atomic_get(&bytes_to_send);
		if (curr_bytes_to_send < 4 * bytes_per_sec) { // Throughput is not sufficient. Stop increasing.
			curr_bytes_to_send += bytes_per_sec;
			atomic_set(&bytes_to_send, curr_bytes_to_send);
			k_event_post(&has_data_to_send_flag, 1);
		} else {
			// Uncomment when needed
			// LOG_WRN("L%03d Throughput limit reached", __LINE__);
		}

		// LOG_DBG("L%03d curr_bytes_to_send = %u", __LINE__, curr_bytes_to_send);
		LOG_DBG("L%03d bytes_to_send = %lu", __LINE__, atomic_get(&bytes_to_send));
		// LOG_DBG("L%03d max = %u", __LINE__, 8 * bytes_per_sec);

		k_sleep(K_MSEC(1000));

	}
}

// ================================================================================================
// Zephyr/NCS callback macros

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = on_bt_conn_connected,
	.disconnected = on_bt_conn_disconnected,
	.recycled = on_bt_conn_recycled,
	.le_param_req = on_bt_conn_le_param_requested,
	.le_param_updated = on_bt_conn_le_param_updated,
	.le_phy_updated = on_bt_conn_le_phy_updated,
	.le_data_len_updated = on_bt_conn_le_data_len_updated,
};
