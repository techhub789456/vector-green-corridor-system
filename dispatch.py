import paho.mqtt.publish as publish

publish.single("nie_agcs_2026/ambulance/cmd", "START", hostname="broker.hivemq.com", port=1883)
print("[DISPATCH] Ambulance started!")
