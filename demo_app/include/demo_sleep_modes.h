#ifndef DEMO_SLEEP_MODES_H
#define DEMO_SLEEP_MODES_H

// Do nothing. Fully expecting the rest of the system to cleanly go idle.
int demo_sleep_modes_start(void);

// Do nothing. After the demo progresses to System OFF stage, the system can only reset.
int demo_sleep_modes_stop(void);

// Put the device in System OFF mode.
int demo_sleep_modes_progress(void);

#endif // DEMO_SLEEP_MODES_H
