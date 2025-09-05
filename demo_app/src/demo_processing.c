#include <demo_processing.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(demo_processing, CONFIG_LOG_DEFAULT_LEVEL);

#include <zephyr/kernel.h>
#include <dk_buttons_and_leds.h>
#include <math.h>

#define UTIL_K_EVENT_ALL_EVT_MSK 0xFFFFFFFFU
#define NUM_TESTS_PER_LOOP  1000000
#define LOOP_PERIOD_MS      2000

// ================================================================================================
// Prototypes

static void timer_expiry_handler(struct k_timer *timer);

K_TIMER_DEFINE(loop_restart_timer, timer_expiry_handler, NULL);
K_EVENT_DEFINE(loop_restart_event);

// ================================================================================================
// Public

int demo_processing_start(void)
{
	k_timer_start(&loop_restart_timer, K_NO_WAIT, K_MSEC(LOOP_PERIOD_MS));
	return 0;
}

int demo_processing_stop(void)
{
    k_timer_stop(&loop_restart_timer);
    return 0;
}

int demo_processing_progress(void)
{
    // Do nothing
    return 0;
}

// ================================================================================================
// Static

static void solv_quad_eqn(float a, float b, float c, float* x1, float* x2, float* x1i, float* x2i)
{
    float d, sqrt_abs_d, b_div_2a, sqrt_abs_d_div_2a;
    d = b * b - 4 * a * c;

    if (d >= 0) {
        sqrt_abs_d = sqrtf(d);
    } else {
        sqrt_abs_d = sqrtf(-d);
    }

    b_div_2a = b / (2 * a);
    sqrt_abs_d_div_2a = sqrt_abs_d / (2 * a);

    if (d >= 0) {
        *x1 = -b_div_2a + sqrt_abs_d_div_2a;
        *x2 = -b_div_2a - sqrt_abs_d_div_2a;
        *x1i = 0;
        *x2i = 0;
    } else {
        *x1 = -b_div_2a;
        *x2 = -b_div_2a;
        *x1i = sqrt_abs_d_div_2a;
        *x2i = -sqrt_abs_d_div_2a;
    }

    return;
}

static void timer_expiry_handler(struct k_timer *timer)
{
    LOG_DBG("timer_expiry_handler()");
    k_event_post(&loop_restart_event, 1);
}

// ================================================================================================
// Thread entry points

void demo_processing_thread_entry_point(void)
{
    uint32_t i = 0;

    while (1)
    {
        static uint32_t start_time = 0;
        static uint32_t end_time = 0;

        k_event_wait(
            &loop_restart_event,
            UTIL_K_EVENT_ALL_EVT_MSK,   // Single event, don't really care which bit is set
            false,                      // Don't clear the event flags
            K_FOREVER
        );

        start_time = k_uptime_get_32();
        LOG_DBG("start time %d", start_time);

        float x1 = 1.0f;
        float x2 = 2.0f;
        float x1i = 3.0f;
        float x2i = 4.0f;

        for (i = 0; i < NUM_TESTS_PER_LOOP; i++) {
            solv_quad_eqn(x1 + 41.0f, x2 + 23.0f, x1i + 7.0f, &x1, &x2, &x1i, &x2i);
            // if ((i & 0x0FFF) == 0) {
            //     // Check every 4096 iterations
            //     k_yield();  // Ideally this thread should be the only one running.
            //                 // This prevents it from hogging the CPU if something else needs to run.
            // }
        }
        
        end_time = k_uptime_get_32();
        LOG_DBG("end time %d, delta %d", end_time, end_time - start_time);

        k_event_clear(&loop_restart_event, UTIL_K_EVENT_ALL_EVT_MSK);
    }
}
