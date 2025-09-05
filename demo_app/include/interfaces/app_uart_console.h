#ifndef APP_UART_CONSOLE_H
#define APP_UART_CONSOLE_H

/**
 * @brief   Suspend UART device to low power mode
 * @return  0 on success, or error code from pm_device_action_run()
 */
int app_uart_suspend_uart(void);

/**
 * @brief   Resume UART device to normal mode
 * @return  0 on success, or error code from pm_device_action_run()
 */
int app_uart_resume_uart(void);

#endif // APP_UART_CONSOLE_H
