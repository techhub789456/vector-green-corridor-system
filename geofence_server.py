import json
import math
import paho.mqtt.client as mqtt

BROKER = "broker.hivemq.com"
PORT = 1883
TOPIC_GPS = "nie_agcs_2026/ambulance/gps"

# Fixed coordinates for two intersections along your demo route
INTERSECTIONS = {
    "signal_1": {"lat": 12.2842, "lon": 76.6411, "topic": "nie_agcs_2026/signal1/cmd", "active": False},
    "signal_2": {"lat": 12.2885, "lon": 76.6450, "topic": "nie_agcs_2026/signal2/cmd", "active": False},
}
TRIGGER_RADIUS_M = 250.0  # Override threshold in meters


def haversine_meters(lat1, lon1, lat2, lon2):
    r = 6371000.0
    phi1, phi2 = math.radians(lat1), math.radians(lat2)
    dphi = math.radians(lat2 - lat1)
    dlambda = math.radians(lon2 - lon1)
    a = math.sin(dphi / 2) ** 2 + math.cos(phi1) * math.cos(phi2) * math.sin(dlambda / 2) ** 2
    return 2 * r * math.atan2(math.sqrt(a), math.sqrt(1 - a))


def on_connect(client, userdata, flags, reason_code, properties):
    print(f"[CONNECTED] Broker status: {reason_code}")
    client.subscribe(TOPIC_GPS)
    print(f"[LISTENING] Subscribed to {TOPIC_GPS}")


def on_message(client, userdata, msg):
    try:
        data = json.loads(msg.payload.decode())
        amb_lat = float(data["lat"])
        amb_lon = float(data["lon"])
        print(f"\n[GPS] Ambulance at ({amb_lat:.6f}, {amb_lon:.6f})")

        for name, info in INTERSECTIONS.items():
            dist = haversine_meters(amb_lat, amb_lon, info["lat"], info["lon"])
            print(f"  -> Distance to {name}: {dist:.1f} m")

            if dist <= TRIGGER_RADIUS_M and not info["active"]:
                client.publish(info["topic"], "OVERRIDE")
                info["active"] = True
                print(f"  [!] OVERRIDE sent to {name}")
            elif dist > TRIGGER_RADIUS_M and info["active"]:
                info["active"] = False
    except Exception as e:
        print(f"[ERROR] Invalid payload: {e}")


client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
client.on_connect = on_connect
client.on_message = on_message

client.connect(BROKER, PORT, 60)
client.loop_forever()
