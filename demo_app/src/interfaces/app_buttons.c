#include "interfaces/app_buttons.h"

#include <zephyr/logging/log.h>
// LOG_MODULE_REGISTER(app_btn, LOG_LEVEL_NONE);
LOG_MODULE_REGISTER(app_btn, LOG_LEVEL_DBG);

K_EVENT_DEFINE(app_btn_event);

static void button_handler_cb(uint32_t button_state, uint32_t has_changed)
{
	uint32_t rising_edge_button_msk = button_state & has_changed;
	
	if (rising_edge_button_msk & DK_BTN1_MSK) 
	{
		// LOG_DBG("button_handler_cb DK_BTN1_MSK"); 
		k_event_post(&app_btn_event, DK_BTN1_MSK);
	}
	else if (rising_edge_button_msk & DK_BTN2_MSK) k_event_post(&app_btn_event, DK_BTN2_MSK);
	else if (rising_edge_button_msk & DK_BTN3_MSK) k_event_post(&app_btn_event, DK_BTN3_MSK);
	else if (rising_edge_button_msk & DK_BTN4_MSK) k_event_post(&app_btn_event, DK_BTN4_MSK);
	else /* Do nothing */;
}

int app_btn_init(void)
{
	int err;

	err = dk_buttons_init(&button_handler_cb);
	LOG_INF("dk_buttons_init() %d", err);

	return err;
}
