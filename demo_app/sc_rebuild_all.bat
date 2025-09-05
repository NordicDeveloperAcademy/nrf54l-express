
@REM nRF54L15 release, no UART
west build -d build_54l15dk_rel

@REM nRF54L15 with UART logging
west build -d build_54l15dk_log

@REM nRF52840 release, no UART
west build -d build_52840dk_rel

@REM nRF52840 with UART logging
west build -d build_52840dk_log
