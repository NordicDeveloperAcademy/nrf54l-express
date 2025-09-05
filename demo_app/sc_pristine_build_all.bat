
@REM nRF54L15 release, no UART
west build -d build_54l15dk_rel -b nrf54l15dk/nrf54l15/cpuapp -p --sysbuild

@REM nRF54L15 with UART logging
west build -d build_54l15dk_log -b nrf54l15dk/nrf54l15/cpuapp -p --sysbuild -- -DEXTRA_CONF_FILE=uart_log.conf

@REM nRF52840 release, no UART
west build -d build_52840dk_rel -b nrf52840dk/nrf52840 -p --sysbuild

@REM nRF52840 with UART logging
west build -d build_52840dk_log -b nrf52840dk/nrf52840 -p --sysbuild -- -DEXTRA_CONF_FILE=uart_log.conf
