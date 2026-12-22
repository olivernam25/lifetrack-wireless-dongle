# LIFETRACK Wireless Dongle – BLE/USB Gateway

[![ECAD](https://img.shields.io/badge/ECAD-Altium%20Designer-blue.svg)]()
[![RTOS](https://img.shields.io/badge/RTOS-Zephyr%20RTOS-purple.svg)]()
[![MCU](https://img.shields.io/badge/MCU-nRF52840%20(E73)-green.svg)]()

**LIFETRACK Wireless Dongle** is a compact hardware and **Zephyr RTOS** firmware gateway designed to provide low-latency wireless bridging between wearable medical sensors (such as LIFETRACK ECG Holter) and host workstations / LIFEHUB portable stations.

---

## System Architecture

```text
┌─────────────────────────────────────────────────────────────────────────┐
│                       WEARABLE MEDICAL SENSORS                          │
│                  (e.g., LIFETRACK 3-Lead ECG Holter)                    │
└──────────────────────────────────┬──────────────────────────────────────┘
                                   │ BLE 5.0 (Nordic UART Service - NUS)
┌──────────────────────────────────▼──────────────────────────────────────┐
│               LIFETRACK WIRELESS DONGLE (nRF52840 E73)                  │
│  - Zephyr RTOS Core (main.c): Semaphore-driven Event & 5s Heartbeat     │
│  - Exclusive Routing: Priority 1 USB CDC-ACM -> Priority 2 BLE NUS      │
│  - PMIC Subsystem (mp2731.c): I2C0 Telemetry (VBatt, VIN, ChgStat)      │
│  - Power Rails: MP2731 Charger, AP2112 3.3V LDO, MCP1640 5V Boost       │
└──────────────────────────────────┬──────────────────────────────────────┘
                                   │ USB CDC-ACM / USB-A 5V Peripheral
┌──────────────────────────────────▼──────────────────────────────────────┐
│                 HOST WORKSTATION / LIFEHUB STATION                      │
│          Virtual COM Port Receiver & Real-Time Telemetry GUI            │
└─────────────────────────────────────────────────────────────────────────┘
```

---

## Key Hardware & Firmware Features

* **RF-Optimized Hardware (`hardware/`):**
  * Built around the **nRF52840** (`E73-2G4M08S1C`) module with dedicated antenna keep-out zone and differential USB routing.
  * Dual **USB-C** and **USB-A** connectors protected by `USBLC6-2SC6` low-capacitance ESD arrays.
  * Integrated **MP2731** I2C Li-ion charger with NTC thermal monitoring, **AP2112** `3.3V` LDO, and **MCP1640** `5V` boost converter (`5V_BOOST` controlled via `P1.13`).
* **Modular Zephyr RTOS Firmware (`firmware/`):**
  * **Exclusive Telemetry Routing:** Prioritizes high-speed **USB CDC-ACM** (`usb_comm.c`) when plugged into a host, seamlessly falling back to **BLE NUS** (`ble_comm.c`).
  * **Live PMIC Diagnostics (`mp2731.c`):** Non-blocking I2C0 polling of battery voltage (`mV`), input voltage (`mV`), charge state, and fault registers every 5 seconds.
  * **Hardware Event Handling (`io_control.c`):** Interrupt-driven user button (`P0.31`) waking the main loop immediately via Zephyr `k_sem`, plus status LED (`P0.29`).

Flashing and RTT debugging instructions are available in [`firmware/FLASH_AND_DEBUG.md`](firmware/FLASH_AND_DEBUG.md).

---

## PCB Hardware Previews (2D & 3D)

| PCB 2D Layout | PCB 3D Render |
| :---: | :---: |
| ![Dongle PCB 2D](docs/images/pcb_2d.jpg) | ![Dongle PCB 3D](docs/images/pcb_3d.png) |

---

## Repository Structure

```text
lifetrack-wireless-dongle/
├── docs/
│   └── images/                  # PCB 2D & 3D preview images
├── firmware/                    # Zephyr RTOS firmware (nRF52840 E73)
│   ├── src/                     # main.c, ble_comm.c, usb_comm.c, mp2731.c, io_control.c, uart_comm.c
│   ├── include/                 # Module headers
│   ├── scripts/                 # RTT debug viewer scripts
│   ├── CMakeLists.txt / prj.conf / app.overlay / build.ps1
│   └── FLASH_AND_DEBUG.md
├── hardware/                    # Full Altium Designer project files
│   ├── Dongle.PrjPcb / Dongle.SchDoc / Dongle.PcbDoc
│   ├── Schlib.SchLib / PcbLib.PcbLib / USB1061-XX-X-X_REVA.IntLib
│   └── Project Outputs for Dongle/
└── README.md
```
