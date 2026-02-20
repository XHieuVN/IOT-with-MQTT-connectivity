# IOT-with-MQTT-connectivity
This project is for the IOT201 course at FPT University and is suitable for groups of 7-8 members. If you have any questions or suggestions, please contact me.

How to run this project?

Step 1: <>Open port 1883 on the Firewall (for ESP32 connection)<>

1.Run PowerShell as Administrator and enter:
netsh advfirewall firewall add rule name="Mosquitto MQTT" dir=in action=allow protocol=TCP localport=1883

Step 2: <>Run Mosquitto Broker<>

Open CMD as Administrator and run:
net start mosquitto

Step 3: <>Run the local IOT service on the machine<>

1.Start the Mosquitto broker first:
mosquitto -c "D:\Program Files\mosquitto\mosquitto.conf" -v

2.Run the server:
python ServiceIOT.py
