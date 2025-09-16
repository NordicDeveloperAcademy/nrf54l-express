This repository is the source code for the binaries and web application for lesson 5 of [nRF54L Series Express Course]( https://academy.nordicsemi.com/courses/nrf54l-series-express-course/ ) 
 
 
There are 3 directories in the repository:
 
* demo_app - contains source code  for the demo app binaries.
 
  **Hardware supported**: nRF54L15DK or nRF52840dk
 
* peer_app - contains BLE Central application when using Nordic DK board for this role.
 
  **Hardware supported**: all Nordic Semiconductor’s development kits
 
* web_app - contains BLE Central application when using PC for this role
 
 
 
The repository has 2 branches:
* main -includes standard configuration of demo_app, peer_app and web_app and requires:<br />
  **nRF Connect SDK version**: 3.1.0
 
* grtc_off - extended configuration of demo_app in a form of **west workspace**. It includes nRFConnect SDK patches which allow to disable GRTC in System OFF. GRTC is disabled in System OFF by default in prj.conf by:
 
  **CONFIG_CLOCK_CONTROL_MPSL**=n<br />
  **CONFIG_SYSTEM_OFF_GRTC_LFCLK_EN**=n
 
  This branch requires:<br />
  - **nRF Connect SDK version**: 3.1.0 - for peer_app<br />
  - **nRF Connect toolchain version**: 3.1.0 (standalone or included in SDK) - for demo_app
