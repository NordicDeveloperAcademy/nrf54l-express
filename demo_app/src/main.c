
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(main, CONFIG_LOG_DEFAULT_LEVEL);
#include <zephyr/logging/log_ctrl.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/bluetooth/bluetooth.h>

#include "demo_conn.h"
#include "demo_adv.h"
#include "demo_processing.h"
#include "demo_sleep_modes.h"
#include "app_nsms.h"
#include "interfaces/app_buttons.h"
#include "interfaces/app_leds.h"
#include "interfaces/app_uart_console.h"

#if defined(CONFIG_BOARD_NRF54L15DK_NRF54L15_CPUAPP) || defined(CONFIG_BOARD_NRF54L15DK_NRF54L10_CPUAPP) || defined(CONFIG_BOARD_NRF54L15DK_NRF54L05_CPUAPP)
#include <hal/nrf_memconf.h>
#endif

// ================================================================================================

#define UTIL_K_EVENT_ALL_EVT_MSK 0xFFFFFFFFU

#if defined(CONFIG_BOARD_NRF54L15DK_NRF54L15_CPUAPP) || defined(CONFIG_BOARD_NRF54L15DK_NRF54L10_CPUAPP) || defined(CONFIG_BOARD_NRF54L15DK_NRF54L05_CPUAPP)
#define RAM_96KB_BITMASK 0xF8
#define RAM_192KB_BITMASK 0xC0
#endif

// ================================================================================================
typedef enum {
	STATE_ADV_DEMO,
	STATE_CONN_DEMO,
	STATE_PROCESSING_DEMO,
	STATE_SLEEP_MODES_DEMO,
	// STATE_IDLE,
} m_state_t;

// ================================================================================================

static m_state_t m_state = STATE_SLEEP_MODES_DEMO; // The application starts in System ON Idle

// ================================================================================================

// static const char* state2str(m_state_t state)
// {
// 	switch (state) {
// 		case STATE_ADV_DEMO: return "STATE_ADV_DEMO";
// 		case STATE_CONN_DEMO: return "STATE_CONN_DEMO";
// 		case STATE_PROCESSING_DEMO: return "STATE_PROCESSING_DEMO";
// 		case STATE_SLEEP_MODES_DEMO: return "STATE_SLEEP_MODES_DEMO";
// 		// case STATE_IDLE: return "STATE_IDLE";
//         default: return "Invalid or no 2str support";
// 	}
// }

// ================================================================================================

static int init(void)
{
	int err;
	err = app_btn_init();
	if (err) {
		LOG_ERR("app_btn_init() failed %d", err);
		return err;
	}

	err = app_leds_init();
	if (err) {
		LOG_ERR("app_leds_init() failed %d", err);
		return err;
	}

	err = bt_enable(NULL);
	if (err) {
		LOG_ERR("bt_enable() failed %d", err);
		return err;
	}

	err = demo_conn_init();
	if (err) {
		LOG_ERR("demo_conn_init() failed %d", err);
		return err;
	}

	app_nsms_init();
	
#if defined(CONFIG_BOARD_NRF54L15DK_NRF54L15_CPUAPP) || defined(CONFIG_BOARD_NRF54L15DK_NRF54L10_CPUAPP) || defined(CONFIG_BOARD_NRF54L15DK_NRF54L05_CPUAPP)
	#if defined(CONFIG_RAM_256KB)
	// Do nothing
	#elif defined(CONFIG_RAM_192KB)
	nrf_memconf_ramblock_control_mask_enable_set(NRF_MEMCONF, 0,RAM_192KB_BITMASK , false);
	nrf_memconf_ramblock_ret_mask_enable_set(NRF_MEMCONF,0,RAM_192KB_BITMASK, false);
	#elif defined(CONFIG_RAM_96KB)
	nrf_memconf_ramblock_control_mask_enable_set(NRF_MEMCONF, 0, RAM_96KB_BITMASK, false);
	nrf_memconf_ramblock_ret_mask_enable_set(NRF_MEMCONF,0,RAM_96KB_BITMASK,false);
	#endif
#endif

	return 0;
}

static void stop_current_state(void)
{
	switch (m_state) {
		case STATE_ADV_DEMO:
			demo_adv_stop();
			break;
		case STATE_CONN_DEMO:
			demo_conn_stop();
			break;
		case STATE_PROCESSING_DEMO:
			demo_processing_stop();
			break;
		case STATE_SLEEP_MODES_DEMO:
			demo_sleep_modes_stop();
			break;
		default:
			LOG_ERR("Invalid state %d", m_state);
			m_state = STATE_SLEEP_MODES_DEMO;
			// TODO: Revisit this if sleep modes demo implementation changes
			demo_adv_stop();
			demo_conn_stop();
			demo_processing_stop();
			break;
	}
}

/**
 * Entry point for input processing thread
 * Not to be called directly.
 */
void input_processing_thread_entry_pt(void)
{
	while(1)
	{
		k_event_wait(
			&app_btn_event, 
			DK_ALL_LEDS_MSK, 	// Wait for any of the buttons
			false, 				// Don't clear the event flags
			K_FOREVER
			);
		// TODO: Skip processing if the event is too soon after the previous one
		
		// TODO: Handle return value

		if (app_btn_event.events & DK_BTN1_MSK) {
			// Advertising demo button
			if (m_state == STATE_ADV_DEMO) {
				demo_adv_progress();
			} else {
				stop_current_state();
				demo_adv_start();
				m_state = STATE_ADV_DEMO;
			}
		}
		else if (app_btn_event.events & DK_BTN2_MSK) {
			// Connection demo button
			if (m_state == STATE_CONN_DEMO) {
				demo_conn_progress();
			} else {
				stop_current_state();
				demo_conn_start();
				m_state = STATE_CONN_DEMO;
			}
		}
		else if (app_btn_event.events & DK_BTN3_MSK) {
			// Processing demo button
			if (m_state == STATE_PROCESSING_DEMO) {
				demo_processing_progress();
			} else {
				stop_current_state();
				demo_processing_start();
				m_state = STATE_PROCESSING_DEMO;
			}
		}
		else if (app_btn_event.events & DK_BTN4_MSK) {
			// Sleep modes demo button
			if (m_state == STATE_SLEEP_MODES_DEMO) {
				demo_sleep_modes_progress();
			} else {
				stop_current_state();
				demo_sleep_modes_start();
				m_state = STATE_SLEEP_MODES_DEMO;
			}
		}

		k_event_clear(&app_btn_event, UTIL_K_EVENT_ALL_EVT_MSK);
	}
}

int main(void)
{
	int err;
	err = init();

	if (err) 
	{
		app_leds_set_error();
		// Nothing to do if an error happens here...
		k_msleep(3000);
		sys_reboot(0);
		return err;
	}

	return 0;
}
