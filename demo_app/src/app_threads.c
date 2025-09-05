#include <zephyr/kernel.h>
#include <demo_conn.h>
#include <demo_processing.h>

#define INPUT_PROCESSINGTHREAD_PRIORITY     5
#define INPUT_PROCESSINGTHREAD_STACK_SIZE   800

#define DEMO_PROCESSING_THREAD_PRIORITY     7
#define DEMO_PROCESSING_THREAD_STACK_SIZE   700

#define DEMO_CONN_SEND_DATA_THREAD_PRIORITY     7
#define DEMO_CONN_SEND_DATA_THREAD_STACK_SIZE   900
#define DEMO_CONN_GEN_DATA_THREAD_PRIORITY      6
#define DEMO_CONN_GEN_DATA_THREAD_STACK_SIZE    500

// In main.c
void input_processing_thread_entry_pt(void);

K_THREAD_DEFINE(
    app_input_processing_thread_id,
    INPUT_PROCESSINGTHREAD_STACK_SIZE,
    input_processing_thread_entry_pt,
    NULL,
    NULL,
    NULL,
    INPUT_PROCESSINGTHREAD_PRIORITY,
    0,
    0
);

K_THREAD_DEFINE(
    demo_conn_send_data_thread_id,
    DEMO_CONN_SEND_DATA_THREAD_STACK_SIZE,
    demo_conn_send_data_thread_entry_pt,
    NULL,
    NULL,
    NULL,
    DEMO_CONN_SEND_DATA_THREAD_PRIORITY,
    0,
    0
);

K_THREAD_DEFINE(
	demo_conn_gen_data_thread_id,
	DEMO_CONN_GEN_DATA_THREAD_STACK_SIZE,
	demo_conn_gen_data_thread_entry_pt,
	NULL,
	NULL,
	NULL,
	DEMO_CONN_GEN_DATA_THREAD_PRIORITY,
	0,
	0
);

K_THREAD_DEFINE(
    demo_processing_thread_id,     // Thread ID
    DEMO_PROCESSING_THREAD_STACK_SIZE,    // Stack size
    demo_processing_thread_entry_point,
    NULL,
    NULL,
    NULL,
    DEMO_PROCESSING_THREAD_PRIORITY,      // Priority
    0,
    0
);
