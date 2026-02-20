import paho.mqtt.client as mqtt
import json

MQTT_BROKER = "10.33.92.33"
MQTT_PORT = 1883 
# ESP32 1 (Center Controller)
TOPIC_SUB_CLIENT1 = "Client1/ServerSubscribeData" #Subscribe topic esp32/data để nhận dữ liệu từ ESP32 
TOPIC_PUB_CLIENT1 = "Client1/ServerPublishData" # Publish topic esp32/control để gửi lệnh điều khiển ESP32
# ESP32 2 (Cleint)
TOPIC_SUB_CONTROL = "ControlCenter/ServerSubscribeData" # server nhận data
TOPIC_PUB_CONTROL = "ControlCenter/ServerPublishData"   # server gửi data

# callback – hàm sẽ được MQTT client tự gọi khi có sự kiện kết nối xảy ra.
def on_connect(client, userdata, flags, rc):
    if rc == 0:
        print("Connected to MQTT broker")
        #Subscribe cả 2 topic để nhận dữ liệu từ 2 ESP32
        client.subscribe([(TOPIC_SUB_CLIENT1, 0), (TOPIC_SUB_CONTROL, 0)])
    else:
        print(f"Connection failed, return code {rc}")
        

# dữ liệu control gốc 
password = "123"
batLed = 20
batPump1 = 20

# callback
def on_message(client, userdata, msg):
    global batLed, batPump1, password #khai báo đây là biến Global 
    Jsdata = msg.payload.decode()
    msgTopic = msg.topic
    print(f" Received from {msgTopic}: {Jsdata}")
    try:
        data = json.loads(Jsdata)  # Chuyển chuỗi JSON → Python dict
        if msgTopic == TOPIC_SUB_CONTROL :
            if data["type"] == "password": # check mật khẩu
                if data["value"] == password:
                    print("SUCCESS login")
                    data["value"] = "SUCCESS"
                    # Chuyển dict trở lại JSON để gửi
                else:
                    print("FAIL login")
                    data["value"] = "FAIL"
                data["type"] = "status"
                resp = json.dumps(data)
                mqtt_client.publish(TOPIC_PUB_CONTROL, resp)
            if data["type"] == "requestdatafromCtrl":  #yêu cầu data từ controller
                data["batLed"] = batLed
                data["batPump1"] = batPump1
                resp = json.dumps(data)
                print(f" Send to {TOPIC_PUB_CLIENT1}: {resp}")
                mqtt_client.publish(TOPIC_PUB_CLIENT1, resp) # gửi thẳng tới client
            if data["type"] == "requestchangefromCtrl":  #yêu cầu thay đổi setting tại server từ controller
                batLed = data["batLed"]
                batPump1= data["batPump1"] 
                resp = json.dumps(data)
                print(f" Send to {TOPIC_PUB_CLIENT1}: {resp}")
                mqtt_client.publish(TOPIC_PUB_CLIENT1, resp) # gửi thẳng tới client
            if data["type"] == "changePassword": # yêu cầu thay đổi mật khẩu
                password = data["value"]
        if msgTopic == TOPIC_SUB_CLIENT1:
            if data["type"] == "responsedatafromClient": # phản hồi data từ Client
                resp = json.dumps(data)
                print(f" Send to {TOPIC_PUB_CONTROL}: {resp}")
                mqtt_client.publish(TOPIC_PUB_CONTROL, resp) #gửi thẳng về Control
    except json.JSONDecodeError as e:
        print(f"Loi JSONDecodeError: {e}")
        print(f"Chuoi JSON bi loi: '{Jsdata}'")
        # Thường xuyên xảy ra khi server gửi chuỗi không đúng định dạng
        return
    except Exception as e:
        print(f"Loi khac trong on_message: {e}")
        return
mqtt_client = mqtt.Client()

mqtt_client.on_connect = on_connect
mqtt_client.on_message = on_message

mqtt_client.connect(MQTT_BROKER, MQTT_PORT, 60)
mqtt_client.loop_start()

print(" MQTT server running...")
while True:

    cmd =  int(input("Command > ").upper())
    target = input("Target ESP32 (UP/DOWN) > ").upper()
    # 2. Tạo một dictionary để chứa dữ liệu
    payload = {
    }
    if cmd == 1:
        payload["type"] = "status"
        payload["value"] = "SUCCESS"
    # 3. Chuyển dictionary thành chuỗi JSON
    json_payload = json.dumps(payload)

    if target in ["UP", "DOWN"]:
        if target == "UP":
            mqtt_client.publish(TOPIC_PUB_CLIENT1, json_payload)
        else:
            mqtt_client.publish(TOPIC_PUB_CONTROL, json_payload)
        print(f"Sent to {target} ESP32: {json_payload}")
    else:
        print("Invalid input. Command must be ON/OFF and target must be UP/DOWN")
