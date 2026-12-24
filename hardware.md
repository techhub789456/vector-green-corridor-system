# Hardware & Wiring Guide

Component list, ESP32 pinout assignments, power guidelines, and IR sensor tuning notes for the **Automated Green Corridor System (AGCS)**.

---

## Bill of Materials

* `3 ×` ESP32 development boards (`1 ×` Ambulance Node, `2 ×` Traffic Signal Nodes)
* `1 ×` NEO-6M GPS module
* `2 ×` IR obstacle avoidance sensor modules (active `LOW` output)
* `8 ×` 5 mm LEDs (`2` Blue, `2` Red, `2` Yellow, `2` Green)
* `8 ×` `330 Ω` current-limiting resistors
* Breadboards, jumper wires, and `5 V` USB power supplies / power bank

---

## Pinout Connections

| ESP32 Node | Component / Pin | ESP32 Pin | Notes |
| :--- | :--- | :--- | :--- |
| **Signal Node** *(each junction)* | Blue Strobe LED (`+`) | `D27` (`GPIO 27`) | Via `330 Ω` resistor; cathode (`-`) to `GND` |
| **Signal Node** | Red LED (`+`) | `D26` (`GPIO 26`) | Via `330 Ω` resistor; cathode (`-`) to `GND` |
| **Signal Node** | Yellow LED (`+`) | `D14` (`GPIO 14`) | Via `330 Ω` resistor; cathode (`-`) to `GND` |
| **Signal Node** | Green LED (`+`) | `D25` (`GPIO 25`) | Via `330 Ω` resistor; cathode (`-`) to `GND` |
| **Signal Node** | All LED Cathodes (`-`) | `GND` | Common ground rail |
| **Signal Node** | IR Sensor `VCC` | `3V3` | `3.3 V` logic-safe supply |
| **Signal Node** | IR Sensor `GND` | `GND` | Common ground |
| **Signal Node** | IR Sensor `OUT` | `D33` (`GPIO 33`) | Active `LOW` (`INPUT_PULLUP`); resets after `1 s` lockout |
| **Ambulance Node** | NEO-6M GPS `VCC` | `3V3` | Power supply |
| **Ambulance Node** | NEO-6M GPS `GND` | `GND` | Common ground |
| **Ambulance Node** | NEO-6M GPS `TX` | `D16` (`RX2` / `GPIO 16`) | UART2 crossed receive (`9600` baud) |
| **Ambulance Node** | NEO-6M GPS `RX` | `D17` (`TX2` / `GPIO 17`) | UART2 crossed transmit (`9600` baud) |
| **Ambulance Node** | Onboard `BOOT` Button | `GPIO 0` | Physical backup start/reset trigger in HIL mode |

---

## Power Safety Notes

* Power each ESP32 with a regulated **`5 V` USB** adapter or power bank.
* Do **not** connect a raw `3.7 V` Li-ion cell directly to `VIN` without a `5 V` boost converter, as Wi-Fi transmit current spikes will cause brownout resets.

---

## IR Sensor Stability Tips (Indoor Lighting)

Bright auditorium lighting and sunlight contain ambient IR energy that can false-trigger the receiver once the `1-second` post-override lockout expires:

* Wrap a **`1.5–2 cm` black electrical-tape blinder** around the dark IR receiver bulb to block angled glare.
* Dial the module's blue potentiometer down to a **`2–4 cm`** detection range.
* **Optional Firmware Upgrade:** Add a sustained **`150 ms` `LOW` debounce** check in [`signal_1/signal_1.ino`](./signal_1/signal_1.ino) if brief glare spikes still occur under strong hall lights.

---

## Related Files

* [`README.md`](./README.md) — Main project overview and setup guide
* [`geofence_server.md`](./geofence_server.md) — Backend logic and Haversine formula
* [`ambulance_node/ambulance_node.ino`](./ambulance_node/ambulance_node.ino) — Ambulance ESP32 firmware
* [`signal_1/signal_1.ino`](./signal_1/signal_1.ino) — Reusable traffic signal ESP32 firmware template
