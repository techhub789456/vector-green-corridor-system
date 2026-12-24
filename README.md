# Automated Green Corridor System (AGCS)

An IoT-based emergency vehicle traffic preemption prototype developed at the Department of Electronics and Communication Engineering, **The National Institute of Engineering (NIE), Mysuru**. AGCS clears traffic ahead of an approaching ambulance by combining **long-range GPS geofencing** (`250.0 m` advance preemption) with **short-range physical IR clearance sensing** (restoring normal signals only after the vehicle passes the junction).

---

## Key Features

* **Advance Geofence Preemption:** Computes great-circle distance using the **Haversine formula** and switches an upcoming signal to **Green + blinking Blue strobe** (`100 ms` toggle / `5 Hz` blink) once the ambulance enters a **`250.0 m` perimeter**.
* **Physical Intersection Clearance Gating:** Signal overrides never expire on a hardcoded countdown—each junction stays in emergency override until a pole-mounted **IR obstacle sensor** (`D33`) detects the ambulance after a **1-second post-override lockout**, triggering a **3-second Yellow → Red** reset.
* **Lightweight MQTT Communication:** Uses publish/subscribe messaging over TCP/IP (**HiveMQ** broker, port `1883`) for low-latency telemetry and preemption commands without static IPs or port forwarding.
* **Reusable Signal Firmware:** Only one signal sketch ([`signal_1/signal_1.ino`](./signal_1/signal_1.ino)) is stored in the repository; deploy `signal_2` or any number of extra junctions by changing just two lines and registering the coordinates in [`geofence_server.py`](./geofence_server.py).
* **Hardware-in-the-Loop (HIL) Mode:** Toggle `SIMULATION_MODE` in [`ambulance_node/ambulance_node.ino`](./ambulance_node/ambulance_node.ino) to inject georeferenced route coordinates indoors where GPS signals cannot penetrate, while exercising the live Wi-Fi, MQTT, geofence server, LED, and IR pipeline.
* **Remote Wireless Dispatch:** Trigger indoor demo runs from a laptop with [`dispatch.py`](./dispatch.py) over MQTT (with the ESP32 `BOOT` button kept as a physical backup).

---

## System Architecture

```text
+--------------------------------+
|        Ambulance Node          |
|   ESP32 + NEO-6M GPS Module    |
|  (SIMULATION_MODE true/false)  |
+---------------+----------------+
                |
                | 1 Hz JSON GPS Telemetry
                | (nie_agcs_2026/ambulance/gps)
                v
+--------------------------------+         "START"
|       HiveMQ MQTT Broker       | <------------------------------ dispatch.py
|    broker.hivemq.com : 1883    |     (nie_agcs_2026/ambulance/cmd)
+-------+-----------------+------+
        |                 ^
        | GPS Updates     | OVERRIDE (dist <= 250.0 m)
        v                 |
+--------------------------------+
|     Python Geofence Server     |
|       geofence_server.py       |
|  (paho-mqtt>=2.0 + Haversine)  |
+--------------------------------+
                |
                | Routed via per-signal topics
                v
+--------------------------------+       +--------------------------------+
|        Signal 1 Node           |       |        Signal 2 Node           |
|  nie_agcs_2026/signal1/cmd     |       |  nie_agcs_2026/signal2/cmd     |
|  (ESP32 + 4 LEDs + IR on D33)  |       |  (Same sketch, 2-line change)  |
+--------------------------------+       +--------------------------------+
```

---

### Quick Documentation Links

* [`geofence_server.md`](./geofence_server.md) — Backend logic, topics, verified console output, and troubleshooting
* [`hardware.md`](./hardware.md) — Component list, wiring pinouts, power notes, and IR stability tips
* [`geofence_server.py`](./geofence_server.py) — Geofencing server source
* [`dispatch.py`](./dispatch.py) — Remote ambulance start script
* [`ambulance_node/ambulance_node.ino`](./ambulance_node/ambulance_node.ino) — Ambulance ESP32 sketch
* [`signal_1/signal_1.ino`](./signal_1/signal_1.ino) — Traffic signal ESP32 template sketch

---

## MQTT Protocol & Geofence Formula

* **Broker:** `broker.hivemq.com` (port `1883`, unencrypted public TCP)
* **Ambulance Telemetry Topic:** `nie_agcs_2026/ambulance/gps` — publishes every `1000 ms`:
  ```json
  {"lat":12.280500,"lon":76.637500}
  ```
* **Ambulance Dispatch Topic:** `nie_agcs_2026/ambulance/cmd` — accepts `"START"` or `"RESET"` when `SIMULATION_MODE = true` (`dispatch.py` sends `"START"`)
* **Signal Command Topics:** `nie_agcs_2026/signal1/cmd` (`signal_1`), `nie_agcs_2026/signal2/cmd` (`signal_2`) — server publishes `"OVERRIDE"` when `dist <= 250.0 m`

### Haversine Distance Formula

For Earth radius $R = 6{,}371{,}000\text{ m}$, latitudes $\phi_1, \phi_2$ in radians, and coordinate deltas $\Delta\phi, \Delta\lambda$ in radians:

$$
a = \sin^2\left(\frac{\Delta \phi}{2}\right) + \cos(\phi_1)\cos(\phi_2)\sin^2\left(\frac{\Delta \lambda}{2}\right)
$$

$$
d = 2R \cdot \mathrm{atan2}\left(\sqrt{a}, \sqrt{1 - a}\right)
$$

When $d \le 250.0\text{ m}$ and the intersection is not already latched active, [`geofence_server.py`](./geofence_server.py) publishes `"OVERRIDE"`. The server never publishes a reset command; each ESP32 handles **Green → 3 s Yellow → Red** locally when its IR sensor triggers.

---

## Setup & Usage

### 1. Prerequisites

* **Arduino IDE** with ESP32 board support and libraries: `WiFi`, `PubSubClient`, `TinyGPSPlus`
* **Python 3** with `paho-mqtt>=2.0.0` (required for `mqtt.CallbackAPIVersion.VERSION2`):
  ```bash
  pip install -r requirements.txt
  ```

### 2. Configure & Flash the ESP32 Boards

1. Open [`ambulance_node/ambulance_node.ino`](./ambulance_node/ambulance_node.ino) and [`signal_1/signal_1.ino`](./signal_1/signal_1.ino) in the Arduino IDE (each `.ino` is already placed in a matching folder).
2. Replace `"YOUR_WIFI_SSID"` and `"YOUR_WIFI_PASSWORD"` with your local Wi-Fi or mobile hotspot credentials **locally**—do not commit real passwords to GitHub.
3. Confirm `SIMULATION_MODE` in `ambulance_node.ino` is `true` for indoor testing or `false` for outdoor NEO-6M field tests.
4. Flash each ESP32 node. For `signal_2` (and additional signals), see [Adding More Signals](#adding-more-signals-signal_2-signal_3-).
5. Power each node via a stable `5 V` USB source or power bank (see [`hardware.md`](./hardware.md) for wiring and power safety).

### 3. Run the Geofence Server First

Connect your laptop to the internet (same hotspot or any network with access to `broker.hivemq.com`), then start:

```bash
python geofence_server.py
```

Both signal nodes hold solid **Red** while the server listens on `nie_agcs_2026/ambulance/gps`.

### 4. Dispatch the Ambulance (Indoor HIL Mode)

In a second terminal window, trigger the simulated route:

```bash
python dispatch.py
```

*(Backup: press the onboard **`BOOT`** button / `GPIO 0` on the Ambulance ESP32.)*

---

## Adding More Signals (`signal_2`, `signal_3`, ...)

Only [`signal_1/signal_1.ino`](./signal_1/signal_1.ino) is committed because every traffic signal ESP32 runs identical code. To deploy `signal_2` or add more intersections, leave `ambulance_node.ino`, `dispatch.py`, and all other logic unchanged—just update two lines per new node `N`:

1. **Copy `signal_1/signal_1.ino`** into a new Arduino sketch folder (for example, `signal_2/signal_2.ino`) and change **only**:
   ```cpp
   const char* CMD_TOPIC = "nie_agcs_2026/signal2/cmd";            // Change 2 -> N
   String clientId = "NIE_Signal2_" + String(random(0xffff), HEX); // Change 2 -> N
   ```
   *(Set your local Wi-Fi `SSID` and `PASSWORD` before flashing.)*
2. **Register the intersection** in `INTERSECTIONS` inside [`geofence_server.py`](./geofence_server.py) (`signal_2` is already pre-registered at `12.2885, 76.6450`):
   ```python
   "signal_N": {"lat": 12.2900, "lon": 76.6470, "topic": "nie_agcs_2026/signalN/cmd", "active": False},
   ```

---

## HIL Simulation Route Verification

In `SIMULATION_MODE = true`, the ambulance starts at `(12.280500, 76.637500)` and advances `(+0.00035°, +0.00033°)` every second (~`52.9 m/s`) until `lat > 12.2920`.

| Step (s) | Coordinates `(lat, lon)` | Dist. to `signal_1` | Dist. to `signal_2` | Event |
| :---: | :--- | :---: | :---: | :--- |
| `0` | `(12.280500, 76.637500)` | `567.7 m` | `1206.4 m` | Start position; signals hold solid **Red** |
| `6` | `(12.282600, 76.639480)` | `250.3 m` | `888.9 m` | Still just outside `250.0 m` trigger |
| `7` | `(12.282950, 76.639810)` | `197.4 m` | `836.0 m` | **`OVERRIDE` sent to `signal_1`** (Green + blinking Blue) |
| `11` | `(12.284350, 76.641130)` | `17.0 m` | `624.3 m` | Closest simulated pass to `signal_1` |
| `16` | `(12.286100, 76.642780)` | `279.2 m` | `359.7 m` | `signal_1` re-armed in server (`> 250.0 m`) |
| `19` | `(12.287150, 76.643770)` | `437.9 m` | `201.0 m` | **`OVERRIDE` sent to `signal_2`** (Green + blinking Blue) |
| `23` | `(12.288550, 76.645090)` | `649.5 m` | `11.2 m` | Closest simulated pass to `signal_2` |
| `28` | `(12.290300, 76.646740)` | `914.1 m` | `275.3 m` | `signal_2` re-armed in server (`> 250.0 m`) |
| `33` | `(12.292050, 76.648390)` | `1178.7 m` | `539.9 m` | Route stops (`lat > 12.2920`); ready for next `START` |

*(During a physical tabletop run, each signal resets to Yellow for `3 s` → Red only when the model ambulance actually breaks its IR sensor beam on `D33` after the `1 s` lockout.)*

---

## Limitations & Future Scope

* **Public Broker & Security:** `broker.hivemq.com:1883` is public and unencrypted. Production deployments should use a private broker (such as Eclipse Mosquitto) with TLS, authentication, and ACLs over 4G/LTE.
* **Heading / Bearing Filter:** Pure radial geofencing can trigger junctions on parallel streets within `250.0 m`; future revisions can filter using `gps.course.deg()`.
* **IR Debounce & Glare:** Current firmware uses a `1-second` post-override lockout before accepting `LOW` on `D33`. Adding a sustained `150 ms` `LOW` debounce protects against brief ambient-light spikes; production systems should use inductive loops, radar, or exit geofences.
* **Delivery & Firmware Hardening:** Optional upgrades include `qos=1` for `"OVERRIDE"` publishes, `message.trim()` in the signal callback, `esp_random()` or MAC-suffixed MQTT client IDs (instead of unseeded `random(0xffff)`), non-blocking `millis()` timing for the `3 s` yellow phase, and `try/except KeyboardInterrupt` in `geofence_server.py`.
