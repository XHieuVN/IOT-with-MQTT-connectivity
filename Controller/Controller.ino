//--------------khu vực khởi tạo kết nối--------
#include <PubSubClient.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include "esp_system.h" // Thư viện ESP cho phép reset
WiFiClient espClient;
PubSubClient client(espClient);
const char* mqtt_server = "10.33.92.33";  //4g
const int mqtt_port = 1883;
const char* pub_topic = "ControlCenter/ServerSubscribeData";
const char* sub_topic = "ControlCenter/ServerPublishData";
const char* ssid = "Laptop";
const char* password = "12345678";
//----------------------------------------------
// khu vuc khởi tạo các thư viện hiển thị màn hình
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

// --- THÊM TỆP TIÊU ĐỀ CỦA BẠN ---
#include "TFT_UI_IOT_PROJECT.h"

//---------------khu vuc cài đặt keyboard--------------
#include <Keypad.h>
const byte ROWS = 4;
const byte COLS = 4;
char keys[ROWS][COLS] = {
  { '1', '2', '3', 'A' },
  { '4', '5', '6', 'B' },
  { '7', '8', '9', 'C' },
  { '*', '0', '#', 'D' }
};
byte rowPins[ROWS] = { 46,3,8,18};
byte colPins[COLS] = { 17,16,15,7};
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);
//---------------------------------------------------------
void reconnect() {  // kết nối lại nếu mất kết nối với mqtt
  while (!client.connected()) {
    Serial.print("Connecting to MQTT...");
    String clientId = "ESP32-" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      Serial.println("connected");
      client.subscribe(sub_topic);
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      delay(500);
    }
  }
}
//khu vuc install MQTT client----------------
// khu vuc wifi ------------------
void wifi_connect() {
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("Connected!");
}


bool unlocked = false;
bool subData = false;
void callback(char* topic, byte* payload, unsigned int length) {
  if (String(topic) == sub_topic) {
    String msg = "";
    for (int i = 0; i < length; i++) {
      msg += (char)payload[i];
    }
    StaticJsonDocument<128> doc;
    DeserializationError error = deserializeJson(doc, msg);  // phân tích chuỗi js
    if (error) {
      Serial.println("JSON parse error");
      return;
    }
    Serial.println(msg);
    // Kiểm tra key "status"
    const char* type = doc["type"];
    if (strcmp(type, "status") == 0) {
      if (doc["value"] == "SUCCESS") {
        Serial.println("Password correct");
        unlocked = true;  // đăng nhập thành công
      } else {
        Serial.println("Wrong password, try again");
      }
    }
    // đây là phần cập nhật data để hiển thị
    if (strcmp(type, "responsedatafromClient") == 0) {
      subData = true;  // xác nhận lấy data thành công
      sensorData.nhiet_do = doc["temp"];        // Lấy data key nhiệt độ
      sensorData.do_am = doc["moisture"];     // lấy data key độ ẩm 
      sensorData.anh_sang = doc["brightness"];  // hiện độ sáng
      sensorData.mua = doc["rain"];             // mưa?

      stateData.pump1State = doc["pump1"];  // tưới cây
      stateData.pump2State = doc["pump2"];  // chống ngập =)
      stateData.ledState = doc["led"];      // on/off đèn

      settingData.batLed_level = doc["batLed"];
      settingData.batPump1_level = doc["batPump1"];

      Serial.println("--- DU LIEU TU SERVER (MQTT) ---");

      // Du lieu Cam bien
      Serial.println("  [CAM BIEN]");
      Serial.print("  Nhiet do: ");
      Serial.println(sensorData.nhiet_do);
      Serial.print("  Do am: ");
      Serial.println(sensorData.do_am);
      Serial.print("  Anh Sang: ");
      Serial.println(sensorData.anh_sang);
      Serial.print("  Mua: ");
      Serial.println(sensorData.mua);
      // Du lieu Trang thai (State)
      Serial.println("  [TRANG THAI]");
      Serial.print("  Bom 1 (Tuoi cay): ");
      Serial.println(stateData.pump1State ? "ON" : "OFF");
      Serial.print("  Bom 2 (Chong lut): ");
      Serial.println(stateData.pump2State ? "ON" : "OFF");
      Serial.print("  Den (led): ");
      Serial.println(stateData.ledState ? "ON" : "OFF");

      // Du lieu Cai dat (Setting Levels)
      Serial.println("  [CAI DAT]");
      Serial.print("  Muc Bat Led: ");
      Serial.println(settingData.batLed_level);
      Serial.print("  Muc Bat Bom 1: ");
      Serial.println(settingData.batPump1_level);
      Serial.println("----------------------------------------");
    }
  }
}

void waitForPasswordUnlock() {
  while (!unlocked) {  // Lặp cho đến khi server trả SUCCESS (unlocked = true)
    String input = "";
    char key;

    // 1. VẼ LẠI MÀN HÌNH LOGIN KHI BẮT ĐẦU VÒNG LẶP MỚI
    drawLoginScreen();
    updateInputDisplay(input.c_str());  // Hiển thị chuỗi rỗng ("") ban đầu

    Serial.println("Enter password on keypad:");

    while (true) {  // Vòng lặp nhập password
      key = keypad.getKey();
      client.loop();  // Giữ kết nối MQTT hoạt động

      if (key) {
        if (key == '#') {
          // Kết thúc nhập
          break;
        } else if (key == '*') {
          // Xóa ký tự cuối
          if (input.length() > 0) {
            input.remove(input.length() - 1);
            Serial.println(input);
          }
        } else {
          // Thêm ký tự (Giới hạn độ dài nhập, ví dụ 6 ký tự)
          if (input.length() < 6) {
            input += key;
            Serial.print(key);
          }
        }
        // CẬP NHẬT HIỂN THỊ TRÊN TFT
        // Tạo chuỗi dấu * để che mật khẩu
        String maskedInput = "";
        for (int i = 0; i < input.length(); i++) {
          maskedInput += "*";
        }
        updateInputDisplay(maskedInput.c_str());  // Cập nhật màn hình TFT(chuyển str về char)
      }
      delay(50);  // Độ trễ giữa các lần kiểm tra phím
    }

    // --- BƯỚC XỬ LÝ SAU KHI NHẬP (#) ---

    if (input.length() > 0) {
      Serial.print("Password entered: ");
      Serial.println(input);
      // Hiển thị thông báo "Đang gửi..." trên màn hình
      // (Bạn có thể tự thêm hàm vẽ thông báo nhỏ tại đây)
      Serial.println();
      // tạo JSON và gửi lên server
      StaticJsonDocument<128> doc;
      doc["type"] = "password";
      doc["value"] = input;
      String jsonString;
      serializeJson(doc, jsonString);

      // đảm bảo kết nối MQTT
      if (!client.connected()) reconnect();
      client.loop();
      client.publish(pub_topic, jsonString.c_str());
      Serial.println("Password sent, waiting for server response...");

      // chờ server phản hồi (sẽ cập nhật biến 'unlocked')
      unsigned long startTime = millis();
      while (!unlocked && millis() - startTime < 7000) {  // timeout 10s
        client.loop();                                    // nhận callback
        delay(50);
      }

      if (!unlocked) {
        Serial.println("No response or wrong password, try again.");
      }
    } else {
      // Nếu nhập rỗng và nhấn #, có thể vẽ lại màn hình login ngay lập tức
      drawLoginScreen();
      delay(500);
    }
  }
  Serial.println("Password correct! Starting inference...");
  currentScreen = TRANG1_SCREEN;
  displayScreen(currentScreen, true);
}

bool isInputting = true;
String passChange = "";

void changePassword(char customKey) {

  // Đảm bảo client.loop() được gọi thường xuyên (rất quan trọng cho ESP32)
  client.loop();

  // Nếu đang trong quá trình nhập liệu
  if (isInputting) {
    if (customKey == '#') {
      // PHÍM #: KẾT THÚC NHẬP VÀ XÁC NHẬN
      isInputting = false;  // Thoát khỏi chế độ nhập
      // gửi về server
      StaticJsonDocument<128> doc;
      doc["type"] = "changePassword";
      doc["value"] = passChange;
      String jsonString;
      serializeJson(doc, jsonString);
      // đảm bảo kết nối MQTT
      if (!client.connected()) reconnect();
      client.loop();
      client.publish(pub_topic, jsonString.c_str());
      Serial.println("Sent!");
      // --- LỆNH RESET CỦA ESP32 ---
      delay(1000);
      esp_restart();
    } else if (customKey == '*') {
      // PHÍM *: XÓA KÝ TỰ CUỐI
      if (passChange.length() > 0) {
        passChange.remove(passChange.length() - 1);
        Serial.print("password now: " + passChange);
      }
    } else {
      // PHÍM KHÁC: THÊM KÝ TỰ
      if (passChange.length() < 6) {
        passChange += customKey;
        Serial.print(customKey);  // In ký tự vừa nhập
      }
    }
    // Cập nhật hiển thị sau mỗi lần nhấn phím
    inputChangePassword(passChange.c_str());
    delay(100);
  }
}

//khu vuc keyboard and password--------------

void setup() {
  // put your setup code here, to run once:
  Serial.begin(115200);
  wifi_connect();
  // Khởi tạo màn hình
  tft.init(240, 240);
  displayScreen(LOGIN_SCREEN, true);
  // cài đặt gốc
  settingData.batLed_level = 0;    // bật led khi ánh sáng yếu tới 1 mức độ nhất định
  settingData.batPump1_level = 0;  // mở máy bơm khi độ ẩm đất dưới 1 mức nhất định
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
 
  waitForPasswordUnlock();
}
unsigned long lastRequestTime = 0;
static unsigned long lastUpdate = 0;
void subscribeData() {  //lấy data từ server

  StaticJsonDocument<128> update;
  update["type"] = "requestdatafromCtrl";
  String update_data;
  serializeJson(update, update_data);
  client.publish(pub_topic, update_data.c_str());

  // đảm bảo kết nối MQTT
  if (!client.connected()) reconnect();
  client.loop();
  lastRequestTime = millis();
  Serial.println("Taking data, Waiting for server response...");
}


void loop() {
  unsigned long currentTime = millis();
  //-- kiểm tra kết nối với mqtt
  while (WiFi.status() != WL_CONNECTED) wifi_connect();
  if (!client.connected()) reconnect();
  client.loop();

  // 1. Cập nhật Dữ liệu Cảm biến và Giao diện Trang 1 

  if (currentTime - lastUpdate > 2000) {
    // --- Logic Cập nhật Data ---
    subscribeData();
    //cập nhật các giá trị số và LED mà không xóa nền.
    if (currentScreen == TRANG1_SCREEN) displayScreen(currentScreen, false);
    lastUpdate = currentTime;  // Đặt lại thời gian cập nhật cuối
  }
  if (subData) {
    subData = false;
    lastRequestTime = 0;  // Đặt lại bộ đếm khi nhận được data
  }
  // 2. Xử lý Input từ Keypad 4x4 

  char customKey = keypad.getKey();  // Đọc phím 
  if (customKey) {                   // Nếu có phím được nhấn
    Serial.println(customKey);
    bool screenChanged = false;
    bool settingValueChanged = false;

    // Logic Phím A: CHUYỂN TRANG 
    if (customKey == 'A') {
      if (currentScreen == TRANG1_SCREEN) {
        currentScreen = TRANG2_SCREEN;
      } else {
        currentScreen = TRANG1_SCREEN;
      }
      screenChanged = true;
    }
    // --- Logic Phím B, C, D Chỉ hoạt động ở Trang 2
    else if (currentScreen == TRANG2_SCREEN) { 
      if (customKey == 'B') {
        // PHÍM B: CHỌN MỤC CÀI ĐẶT
        selectedSetting = (SettingItem)((selectedSetting + 1) % SETTING_COUNT);
        settingValueChanged = true;  // Cần vẽ lại để cập nhật viền 

      } else if (customKey == 'C' && selectedSetting != CHANGE_PASSWORD) {
        //tăng giá trị
        settingValueChanged = adjustSettingValue(selectedSetting, ADJUST_STEP);
  
      } else if (customKey == 'D' && selectedSetting != CHANGE_PASSWORD) {
        //giảm giá trị
        settingValueChanged = adjustSettingValue(selectedSetting, -ADJUST_STEP);
      }

      if (selectedSetting == CHANGE_PASSWORD && customKey != 'B') changePassword(customKey);
      else passChange = ""; //ko phải setting pass thì reset
    }
    // --- Cập nhật màn hình ---
    if (screenChanged) {
      displayScreen(currentScreen, true);  // Vẽ lại toàn bộ trang mới
    } else if (settingValueChanged) {
      drawTrang2(false);  // Chỉ cập nhật thanh trượt viền
      StaticJsonDocument<128> changeSet;
      String msg = "";
      changeSet["type"] = "requestchangefromCtrl";
      changeSet["batLed"] = settingData.batLed_level;
      changeSet["batPump1"] = settingData.batPump1_level;
      serializeJson(changeSet, msg);  //tạo chuỗi 

      if (!client.connected()) reconnect();
      client.loop();
      client.publish(pub_topic, msg.c_str());
      Serial.println("Setting sent...");
    }
  }
  delay(50);
}
