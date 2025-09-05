
@REM nRF54L15 release, no UART
west build -d build_54l15dk_rel

@REM nRF54L15 with UART logging
west build -d build_54l15dk_log
