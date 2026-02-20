#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "TFT_UI_IOT_PROJECT.h"
#include <Adafruit_Sensor.h>
#include <DHT.h>
// ==== WiFi & MQTT Config ====
const char* ssid = "Laptop";
const char* password = "12345678";
const char* mqtt_server = "10.33.92.33";  // địa chỉ máy chủ MQTT
const char* pub_topic = "Client1/ServerSubscribeData";
const char* sub_topic = "Client1/ServerPublishData";

WiFiClient espClient;
PubSubClient client(espClient);

#define LED_PIN 25
#define PUMP1_PIN 14
#define PUMP2_PIN 13

#define CAMBIEN_ANHSANG_PIN 33
#define CAMBIEN_DOAM_PIN 34
#define CAMBIEN_NGAP_PIN 35
#define CAMBIEN_MUA_PIN 36  //digital VP pin

#define CAMBIEN_NHIETDO_PIN 32
DHT dht(CAMBIEN_NHIETDO_PIN, DHT11);

void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected, IP: ");
  Serial.println(WiFi.localIP());
}
void reconnect() {
  while (!client.connected()) {
    Serial.print("Connecting to MQTT...");
    String clientId = "ESP32-" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      Serial.println("connected");
      client.subscribe(sub_topic);
    } else {
      Serial.println("retry in 5s");
      delay(5000);
    }
  }
}
// hàm callback tu dong duoc goi khi nhan dc 1 goi tin


void mqttCallback(char* topic, byte* message, unsigned int length) {

  Serial.print("Received from topic: ");
  Serial.println(topic);
  if (String(topic) == sub_topic) {
    String msg;
    for (int i = 0; i < length; i++) msg += (char)message[i];
    Serial.println("Message: " + msg);

    StaticJsonDocument<128> doc;
    DeserializationError error = deserializeJson(doc, msg);
    if (error) {
      Serial.println("JSON parse error");
      return;
    }
    // lấy dữ liệu rồi trả về server
    const char* type = doc["type"];
    if (strcmp(type, "requestdatafromCtrl") == 0) {
      String resp;
      doc["temp"] = sensorData.nhiet_do;
      doc["moisture"] = sensorData.do_am;
      doc["brightness"] = sensorData.anh_sang;
      doc["rain"] = sensorData.mua;
      doc["pump1"] = stateData.pump1State;
      doc["pump2"] = stateData.pump2State;
      doc["led"] = stateData.ledState;
      doc["type"] = "responsedatafromClient";
      settingData.batLed_level = doc["batLed"];
      settingData.batPump1_level = doc["batPump1"];
      serializeJson(doc, resp);
      client.publish(pub_topic, resp.c_str());
      Serial.print("Response: ");
      Serial.println(resp.c_str());
    }
    // thực hiện yêu cầu thay đổi setting
    if (strcmp(type, "requestchangefromCtrl") == 0) {
      settingData.batLed_level = doc["batLed"];
      settingData.batPump1_level = doc["batPump1"];
      Serial.println("========================================");
      Serial.println("  Cap nhat Setting Data thanh cong:");
      Serial.print("  batLed_level: ");
      Serial.println(settingData.batLed_level);

      Serial.print("  batPump1_level: ");
      Serial.println(settingData.batPump1_level);
      Serial.println("========================================");
    }
  }
}

void setup() {
  pinMode(CAMBIEN_ANHSANG_PIN, INPUT);
  pinMode(CAMBIEN_NGAP_PIN, INPUT);
  pinMode(CAMBIEN_MUA_PIN, INPUT);
  //
  pinMode(LED_PIN, OUTPUT);
  pinMode(PUMP1_PIN, OUTPUT);
  pinMode(PUMP2_PIN, OUTPUT);
  //
  Serial.begin(115200);
  setup_wifi();
  client.setServer(mqtt_server, 1883);
  client.setCallback(mqttCallback);
  Serial.println("Running...");
  dht.begin();  // Khởi động cảm biến

  stateData.pump1State = true;
  stateData.pump2State = true;
  stateData.ledState = true;
}
unsigned long lastMsg = 0;

ff
bool flooded = false;
void loop() {
  if (!client.connected()) reconnect();
  client.loop();
  if (WiFi.status() != WL_CONNECTED) setup_wifi();
  if (millis() - lastMsg > 2000) {
    lastMsg = millis();
    // cảm biến độ ẩm
    int rawValue = analogRead(CAMBIEN_DOAM_PIN);
    // sử dụng trở kéo lên
    // chuyển sang tỷ lệ % 0-100% , 4095-0%
    int moisture = map(rawValue, 4095, 0, 0, 100);
    sensorData.do_am = moisture;

    //cảm biến ánh sáng
    rawValue = analogRead(CAMBIEN_ANHSANG_PIN);
    int brightness = map(rawValue, 3700, 1000, 0, 100);
    sensorData.anh_sang = constrain(brightness, 0, 100);

    //cảm biến lũ
    rawValue = analogRead(CAMBIEN_NGAP_PIN);
    int numFlood = map(rawValue, 4095, 0, 0, 100);
    // nếu vượt quá thì đặt về mốc 0 or 100
    numFlood = constrain(numFlood, 0, 100);

    if (numFlood > 10) flooded = true;
    else flooded = false;

    //cảm biến mưa, trả về LOW khi có mưa
    sensorData.mua = !digitalRead(CAMBIEN_MUA_PIN);
    // cảm biến nhiệt độ
    sensorData.nhiet_do = dht.readTemperature();
    // khu vực điều khiển
    // Bóng đèn
    if (sensorData.anh_sang < settingData.batLed_level - 3) {
      if (!stateData.ledState) {
        digitalWrite(LED_PIN, LOW);
        Serial.println("LED ON");
        stateData.ledState = true;
      }
    } else if (sensorData.anh_sang > settingData.batLed_level + 3) {
      if (stateData.ledState) {
        digitalWrite(LED_PIN, HIGH);
        Serial.println("LED OFF");
        stateData.ledState = false;
      }
    }
    //Máy bơm nước - độ ẩm ít hơn thì bật
    if (sensorData.do_am < settingData.batPump1_level - 3) {
      if (!stateData.pump1State) {
        digitalWrite(PUMP1_PIN, LOW);
        Serial.println("Pump1 On");
        stateData.pump1State = true;
      }
    } else if (sensorData.do_am > settingData.batPump1_level + 3) {
      if (stateData.pump1State) {
        digitalWrite(PUMP1_PIN, HIGH);
        Serial.println("Pump1 Off");
        stateData.pump1State = false;
      }
    }
    //Máy bơm chống lụt
    if (flooded) {
      if (!stateData.pump2State) {
        digitalWrite(PUMP2_PIN, LOW);
        Serial.println("PumpOn");
        stateData.pump2State = true;
      }
    } else {
      if (stateData.pump2State) {
        digitalWrite(PUMP2_PIN, HIGH);
        Serial.println("PumpOff");
        stateData.pump2State = false;
      }
    }
    Serial.println("----------------------------------------");
    Serial.println("Cap nhat Du lieu Cam bien:");

    Serial.print("1. Do am Dat: ");
    Serial.print(sensorData.do_am);
    Serial.println(" %");

    Serial.print("2. Anh sang: ");
    Serial.print(sensorData.anh_sang);
    Serial.println(" %");

    Serial.print("3. Nhiet do: ");
    Serial.print(sensorData.nhiet_do, 1);  // In voi 1 chu so sau dau thap phan
    Serial.println(" do C");

    Serial.print("4. Mua ?: ");
    Serial.println(sensorData.mua ? "co mua" : "khong mua");

    Serial.print("5. Canh bao Lut: ");
    Serial.print(numFlood);
    Serial.print(" % (Trang thai: ");
    Serial.print(flooded ? "CO ngap)" : "KHONG ngap)");
    Serial.println();
    Serial.println("----------------------------------------");

    Serial.println("--- Đọc Dữ Liệu Setting ---");

    // Lệnh in giá trị batLed_level
    Serial.print("batLed_level: ");
    Serial.println(settingData.batLed_level);

    // Lệnh in giá trị batPump1_level
    Serial.print("batPump1_level: ");
    Serial.println(settingData.batPump1_level);

    Serial.println("--------------------------");
  }
  delay(100);
}
