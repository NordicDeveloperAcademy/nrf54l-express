#ifndef DEMO_CONN_H
#define DEMO_CONN_H

// Requires BLE stack being enabled before initializing

int demo_conn_init(void);
int demo_conn_start(void);
int demo_conn_stop(void);
int demo_conn_progress(void);

// Two threads have to be defined with these entry point functions.
// Send data thread should have higher priority than gen data thread.
// Recommend 1024 bytes stack size for send_data thread (max 528 in tests)
// Recommend 512 bytes stack size for gen_data thread (max 232 in tests)
void demo_conn_send_data_thread_entry_pt(void);
void demo_conn_gen_data_thread_entry_pt(void);

#endif // DEMO_CONN_H
