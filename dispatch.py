# Sends "START" over MQTT to launch the ambulance HIL demo run (run geofence_server.py first)

import paho.mqtt.publish as publish

publish.single("nie_agcs_2026/ambulance/cmd", "START", hostname="broker.hivemq.com", port=1883)
print("[DISPATCH] Ambulance started!")
