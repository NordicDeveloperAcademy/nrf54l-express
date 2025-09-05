#ifndef DEMO_PROCESSING_H
#define DEMO_PROCESSING_H

int demo_processing_start(void);
int demo_processing_stop(void);
int demo_processing_progress(void);

// A thread shall be defined with this entry point function
// Recommend 512 bytes stack size for send_data thread (max 216 in tests)
void demo_processing_thread_entry_point(void);

#endif // DEMO_PROCESSING_H
