# Geofence Server (`geofence_server.py`)

A lightweight Python MQTT backend for the **Automated Green Corridor System (AGCS)**. It subscribes to live ambulance GPS coordinates, computes the real-time great-circle distance to each registered traffic intersection using the Haversine formula, and publishes an `OVERRIDE` command whenever the ambulance enters the trigger perimeter.

---

## How It Works

1. **Connect & Subscribe:** Connects to the HiveMQ MQTT broker (`broker.hivemq.com:1883`) using `paho-mqtt` (`CallbackAPIVersion.VERSION2`) and subscribes to `nie_agcs_2026/ambulance/gps`.
2. **Parse Telemetry:** On every incoming message, decodes the JSON payload to extract `lat` and `lon` as floating-point coordinates.
3. **Calculate Distance:** Runs `haversine_meters()` against every intersection stored in `INTERSECTIONS`.
4. **State-Latched Override:**
   * If `dist <= TRIGGER_RADIUS_M` (`250.0 m`) and `active` is `False`, publishes `"OVERRIDE"` to that signal's command topic and sets `active = True` (preventing duplicate MQTT spam while the ambulance remains inside the zone).
   * Once `dist > TRIGGER_RADIUS_M`, resets `active = False` so the intersection is re-armed for future runs.
   * **Reset Note:** `geofence_server.py` never publishes a Red/reset command—the actual **Green → 3 s Yellow → Red** transition is handled locally by each signal ESP32 once its IR sensor (`D33`) reads `LOW` after the 1-second post-override lockout.

---

## Configuration

| Parameter | Current Value | Description |
| :--- | :--- | :--- |
| `BROKER` | `broker.hivemq.com` | MQTT broker hostname |
| `PORT` | `1883` | Standard unencrypted MQTT TCP port |
| `TOPIC_GPS` | `nie_agcs_2026/ambulance/gps` | Subscribed topic for incoming ambulance coordinates |
| `TRIGGER_RADIUS_M` | `250.0` | Geofence trigger radius in meters |

### Registered Intersections (`INTERSECTIONS`)

| Signal ID | Latitude | Longitude | Command Topic |
| :--- | :--- | :--- | :--- |
| `signal_1` | `12.2842` | `76.6411` | `nie_agcs_2026/signal1/cmd` |
| `signal_2` | `12.2885` | `76.6450` | `nie_agcs_2026/signal2/cmd` |

---

## Expected MQTT Payloads

* **Incoming GPS Telemetry** (`nie_agcs_2026/ambulance/gps`):

  ```json
  {"lat": 12.280500, "lon": 76.637500}
  ```

* **Outgoing Signal Override** (`nie_agcs_2026/signal1/cmd` or `nie_agcs_2026/signal2/cmd`):

  ```text
  OVERRIDE
  ```

---

## Haversine Distance Formula

`haversine_meters(lat1, lon1, lat2, lon2)` computes the spherical great-circle distance $d$ on Earth ($R = 6{,}371{,}000\text{ m}$):

$$
a = \sin^2\left(\frac{\Delta \phi}{2}\right) + \cos(\phi_1)\cos(\phi_2)\sin^2\left(\frac{\Delta \lambda}{2}\right)
$$

$$
d = 2R \cdot \mathrm{atan2}\left(\sqrt{a}, \sqrt{1 - a}\right)
$$

Where $\phi_1, \phi_2$ are the latitudes in radians, and $\Delta \phi, \Delta \lambda$ are the differences in latitude and longitude in radians.

---

## Prerequisites & Setup

1. Install **Python 3** (if not already installed).
2. Install **`paho-mqtt` v2.0+**:

   ```bash
   pip install -r requirements.txt
   ```

   *(Or run `pip install "paho-mqtt>=2.0.0"`. Required because the script uses `mqtt.CallbackAPIVersion.VERSION2`, which is not available in `paho-mqtt` 1.x.)*

---

## Running the Server

Start `geofence_server.py` **before** launching [`dispatch.py`](./dispatch.py) or pressing `BOOT` on the Ambulance ESP32:

```bash
python geofence_server.py
```

Press `Ctrl + C` to stop the server.

### Sample Console Output

```text
[CONNECTED] Broker status: Success
[LISTENING] Subscribed to nie_agcs_2026/ambulance/gps

[GPS] Ambulance at (12.282950, 76.639810)
  -> Distance to signal_1: 197.4 m
  [!] OVERRIDE sent to signal_1
  -> Distance to signal_2: 836.0 m
```

---

## Related Files

* [`README.md`](./README.md) — Main project overview and setup guide
* [`hardware.md`](./hardware.md) — Hardware components, pinout, and IR setup guide
* [`dispatch.py`](./dispatch.py) — Remote MQTT trigger for indoor HIL simulation runs
* [`geofence_server.py`](./geofence_server.py) — Backend source code
* [`ambulance_node/ambulance_node.ino`](./ambulance_node/ambulance_node.ino) — Ambulance ESP32 firmware
* [`signal_1/signal_1.ino`](./signal_1/signal_1.ino) — Reusable traffic signal ESP32 firmware template

---

## Adding More Signals (`signal_2`, `signal_3`, ...)

Only **one** signal firmware file ([`signal_1/signal_1.ino`](./signal_1/signal_1.ino)) is kept in this repository because every intersection node runs identical code. To deploy `signal_2` or scale to any number of additional intersections, keep `ambulance_node.ino`, `dispatch.py`, and all other logic unchanged—just do the following for each new junction `N`:

1. **Duplicate `signal_1/signal_1.ino`** for the new ESP32 board (for example, `signal_2/signal_2.ino`) and update **only these two lines** (along with your local Wi-Fi `SSID` / `PASSWORD`):

   ```cpp
   const char* CMD_TOPIC = "nie_agcs_2026/signal2/cmd";            // Change 2 -> N
   String clientId = "NIE_Signal2_" + String(random(0xffff), HEX); // Change 2 -> N
   ```

2. **Register the new intersection** inside the `INTERSECTIONS` dictionary in [`geofence_server.py`](./geofence_server.py) with its GPS coordinates and matching command topic:

   ```python
   "signal_N": {"lat": 12.2900, "lon": 76.6470, "topic": "nie_agcs_2026/signalN/cmd", "active": False},
   ```

*(Replace `N`, latitude, and longitude with your junction's values; `signal_2` is already pre-registered in `geofence_server.py`.)*

---

## Notes & Troubleshooting

* **`Invalid payload` error:** Ensure the publisher sends valid JSON containing numeric `lat` and `lon` keys. *(Because the script uses a broad `except Exception as e:` block, unrelated runtime errors will also print under this label.)*
* **No incoming messages:** Confirm both your laptop and the Ambulance ESP32 have internet access and use the exact same `TOPIC_GPS` on `broker.hivemq.com`.
* **Traceback on `Ctrl + C`:** `client.loop_forever()` is not wrapped in a `try/except KeyboardInterrupt` block, so Python prints a standard interrupt traceback on exit.
* **Adjusting the perimeter:** Modify `TRIGGER_RADIUS_M` to tighten or widen the preemption distance (keep `README.md` and `geofence_server.md` synced with the value in code).

---

## Limitations & Production Notes

* **Public Broker & Encryption:** `broker.hivemq.com:1883` is public and unencrypted. Real deployments should use a private broker (such as Eclipse Mosquitto) with TLS, authentication, and Access Control Lists (ACLs).
* **Quality of Service (QoS):** `client.publish()` currently uses `paho-mqtt`'s default **QoS 0** (*at most once*); `qos=1` is recommended for critical preemption commands.
* **Radial Distance Only:** No heading/bearing filter is applied yet, so an ambulance traveling within `250.0 m` on a parallel road can still trigger the intersection.
* **Connection Status Check:** `on_connect()` currently subscribes to `TOPIC_GPS` without verifying that `reason_code == 0`.
