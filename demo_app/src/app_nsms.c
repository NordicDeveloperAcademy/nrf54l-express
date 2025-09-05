


#include <zephyr/logging/log.h>
// LOG_MODULE_REGISTER(app_nsms, CONFIG_LOG_DEFAULT_LEVEL);
LOG_MODULE_REGISTER(app_nsms, LOG_LEVEL_DBG);

#include <zephyr/types.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>

#include <bluetooth/services/nsms.h>

#define MTU_MSG_SIZE 50
#define CONN_PARAMS_MSG_SIZE 75
#define DATA_LEN_MSG_SIZE 75
#define PHY_MSG_SIZE 75

BT_NSMS_DEF(nsms_mtu, "MTU", BT_NSMS_SECURITY_LEVEL_NONE, "Unknown", MTU_MSG_SIZE);
BT_NSMS_DEF(nsms_conn_params, "Connection Parameters", BT_NSMS_SECURITY_LEVEL_NONE, "Unknown", CONN_PARAMS_MSG_SIZE);
BT_NSMS_DEF(nsms_data_len, "Data Length", BT_NSMS_SECURITY_LEVEL_NONE, "Unknown", DATA_LEN_MSG_SIZE);
BT_NSMS_DEF(nsms_phy, "PHY", BT_NSMS_SECURITY_LEVEL_NONE, "Unknown", PHY_MSG_SIZE);

static volatile uint16_t tx_mtu;
static volatile uint16_t rx_mtu;
static volatile uint8_t tx_phy;
static volatile uint8_t rx_phy;
static volatile uint16_t tx_data_max_len;
static volatile uint16_t rx_data_max_len;
static volatile uint16_t tx_data_max_time;
static volatile uint16_t rx_data_max_time;
static volatile uint16_t interval;
static volatile uint16_t latency;
static volatile uint16_t timeout;

static void mtu_updated_work_handler(struct k_work *work)
{
	static char mtu_str[MTU_MSG_SIZE];
	snprintf(mtu_str, sizeof(mtu_str), "TX: %u, RX: %u", tx_mtu, rx_mtu);
	bt_nsms_set_status(&nsms_mtu, mtu_str);
}

static void conn_param_updated_work_handler(struct k_work *work)
{
	static char conn_param_str[CONN_PARAMS_MSG_SIZE];
	snprintf(conn_param_str, sizeof(conn_param_str), "Interval: %u, Latency: %u, Timeout: %u",
		interval, latency, timeout);
	bt_nsms_set_status(&nsms_conn_params, conn_param_str);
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

static void phy_updated_work_handler(struct k_work *work)
{
	static char phy_str[PHY_MSG_SIZE];
	snprintf(phy_str, sizeof(phy_str), "TX: %s, RX: %s",
		phy2str(tx_phy), phy2str(rx_phy));
	bt_nsms_set_status(&nsms_phy, phy_str);
}

static void data_len_updated_work_handler(struct k_work *work)
{
	static char data_len_str[DATA_LEN_MSG_SIZE];
	snprintf(data_len_str, sizeof(data_len_str), "TX: len: %u time: %uus, RX: len: %u time: %uus",
		tx_data_max_len, tx_data_max_time, rx_data_max_len, rx_data_max_time);
	bt_nsms_set_status(&nsms_data_len, data_len_str);
}

static K_WORK_DEFINE(mtu_updated_work, mtu_updated_work_handler);
static K_WORK_DEFINE(conn_param_updated_work, conn_param_updated_work_handler);
static K_WORK_DEFINE(phy_updated_work, phy_updated_work_handler);
static K_WORK_DEFINE(data_len_updated_work, data_len_updated_work_handler);

static void on_mtu_updated(struct bt_conn *conn, uint16_t tx, uint16_t rx)
{
	tx_mtu = tx;
	rx_mtu = rx;
	k_work_submit(&mtu_updated_work);
}

static void on_bt_conn_le_param_updated(struct bt_conn *conn, uint16_t new_interval,
			     uint16_t new_latency, uint16_t new_timeout)
{
	interval = new_interval;
	latency = new_latency;
	timeout = new_timeout;
	k_work_submit(&conn_param_updated_work);
}

static void on_bt_conn_le_phy_updated(struct bt_conn *conn,
			   struct bt_conn_le_phy_info *phy_info)
{
	tx_phy = phy_info->tx_phy;
	rx_phy = phy_info->rx_phy;
	k_work_submit(&phy_updated_work);
}

static void on_bt_conn_le_data_len_updated(struct bt_conn *conn,
				   struct bt_conn_le_data_len_info *data_len_info)
{
	tx_data_max_len = data_len_info->tx_max_len;
	rx_data_max_len = data_len_info->rx_max_len;
	tx_data_max_time = data_len_info->tx_max_time;
	rx_data_max_time = data_len_info->rx_max_time;
	k_work_submit(&data_len_updated_work);
}

void app_nsms_init(void)
{
	static struct bt_gatt_cb gatt_cb = {
		.att_mtu_updated = on_mtu_updated,
	};

	bt_gatt_cb_register(&gatt_cb);
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.le_param_updated = on_bt_conn_le_param_updated,
	.le_phy_updated = on_bt_conn_le_phy_updated,
	.le_data_len_updated = on_bt_conn_le_data_len_updated,
};
