nRF54L15 Demo
#############

Requirements
************

Build
************
- west init -l .
- cd ../ && west update
- west build -b <BOARD> demo_app

Demo devices
============

=========================== =========== =============== ============================
Hardware platforms          PCA         Board name      Board target
=========================== =========== =============== ============================
nRF54L15 DK 0.8.1-1.0.0     PCA10156    nRF54l15 DK     `nrf54l15dk/nrf54l15/cpuapp`
nRF52840 DK                 PCA10056    nRF52840 DK     `nrf52840dk_nrf52840`
=========================== =========== =============== ============================

Peer devices
============
The following peers have been tested
- nRF52840 DK running modified version of Central UART sample, found in ../peer_app.
- DevAcademy web apps

The nRF Connect mobile apps should also work. However, throughput can't be guaranteed.

Behavior
********
For simplicity, the 4 buttons on each DK are hereby numbered from 0 to 3 (The numbering is different between nRF54L15 DK and nRF52840 DK).

The demo app boot into the System ON Idle state.

Button 0 puts the device into Advertising demo state. If it is already in Advertising demo, it cycles through three advertising intervals, 30ms, 200ms, and 2000ms.

Button 1 puts the device into Connection demo state. If it is already in Connection demo, it cycles through several throughput levels.
There are two main setups for the throughput levels, one intended for trade shows, and one intended for DevAcademy
See demo_conn_progress() in src/demo_conn.c for the levels currently setup.

Button 2 puts the device into Processing demo state, where the device solves 1M quadratic equations every 2 seconds.

Button 3 puts the device into Sleep Modes demo state.
If the device is already in System ON Idle, it enters System OFF.
If the device is running some other demo, it enters System ON Idle.



