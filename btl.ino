// kết nối blynk: Tú
#define BLYNK_TEMPLATE_ID "TMPL6mSXEmYTO"
#define BLYNK_TEMPLATE_NAME "btl"
#define BLYNK_AUTH_TOKEN "y3hAEcixGcEBam3SDUgKCqu0zSTJs8Wg" //gửi đến máy chủ Blynk để chứng minh danh tính, cho phép giao tiếp an toàn.
#include <BlynkSimpleEsp32.h> // thư viện cho phép ESP32 giao tiếp với Blynk Cloud qua WiFi, nhận lệnh điều khiển, gửi dữ liệu cảm biến.
// Huy
#include "WiFi.h" //quản lý kết nối WiFi của ESP32
#include <Firebase_ESP_Client.h> //Hỗ trợ đọc/ghi dữ liệu vào Firebase Realtime Database, xác thực bằng token.
#include <Wire.h> //Thư viện giao tiếp I2C.
#include <LiquidCrystal_I2C.h> //điều khiển màn hình LCD qua giao tiếp I2C.
#include "DHTesp.h" //đọc cảm biến DHT (DHT11/DHT22) cho ESP32.
#include <time.h> //đồng bộ thời gian thực (NTP) và định dạng thời gian khi gửi lên Firebase

// Hùng: tên mạng WiFi (SSID) mà ESP32 sẽ kết nối.
const char* ssid = "atu"; 
const char* password = "12341234";

// Hùng: WiFi Access Point (ESP32 phát ra) 
const char* ap_ssid = "ESP32_Blynk";
const char* ap_password = "12345678";

// Huy: Firebase 
#define FIREBASE_HOST "https://btnhom-644a9-default-rtdb.asia-southeast1.firebasedatabase.app/" //Dùng để gửi yêu cầu HTTP tới database.
#define FIREBASE_SECRET "tpVmEne26iBUvJSrfr6ipJ9c4erKTbVCDJh66G7W" //Chuỗi bí mật (database secret) để xác thực Firebase.

// Dương,Ánh Chân kết nối ---
#define DHT_PIN 23 //Cảm biến DHT11 được nối vào chân GPIO23.(D23)
#define GAS_ANALOG_PIN 35
#define LED_XANH_PIN 27
#define LED_DO_PIN 26
#define LED_VANG_PIN 25
#define BUZZER_PIN 32

// Huy: --- Ngưỡng ---
#define TEMP_THRESHOLD 30.0
#define GAS_THRESHOLD 40

// --- Đối tượng ---
LiquidCrystal_I2C lcd(0x27, 16, 2); //Tạo đối tượng LCD với địa chỉ I2C 0x27, kiểu 16 cột, 2 dòng.
DHTesp dht;
FirebaseData fbdo; // lưu trữ kết quả giao tiếp Firebase (dữ liệu, trạng thái, lỗi).
FirebaseAuth auth; //xác thực
FirebaseConfig config; //Cấu hình kết nối Firebase (URL, secret).

// --- Biến ---
float temp, humi;
int gasPPM = 0;
bool wifiConnected = false; //Cờ báo ESP32 đã kết nối WiFi thành công hay chưa.
unsigned long lastSendTime = 0; //ưu millis() của lần đọc cảm biến cuối cùng (mỗi giây).
unsigned long lastFirebaseSend = 0; //Giới hạn tần suất gửi (5 giây/lần) tránh quá tải.

// Tú: Biến cho Blynk ---
BlynkTimer blynkTimer;
bool manualMode = false;

// === Biến điều khiển thủ công riêng cho từng thiết bị ===
bool manualLedXanh = false, stateLedXanh = false; //manual true nếu LED = đang bị điều khiển thủ công (từ Blynk/Firebase).state: giá trị mong muốn cho LED (bật/tắt) khi ở chế độ manual.
bool manualLedDo = false, stateLedDo = false;
bool manualLedVang = false, stateLedVang = false;
bool manualBuzzer = false, stateBuzzer = false;
unsigned long lastControlRead = 0;

// ===  Biến theo dõi trạng thái cảnh báo để tránh gửi thông báo liên tục ===
bool lastAlertState = false;
// =======================================================================

// Dương, Ánh: Đảm bảo khi in lên LCD, các giá trị không bị lệch cột.
String dataForm(float value, int leng, int decimal) {
  String str = String(value, decimal);
  while (str.length() < leng) str = " " + str;
  return str;
}

// Hùng: Nếu manual == true (đang điều khiển tay) → xuất state (bật/tắt theo ý muốn người dùng).Ngược lại (tự động) → xuất autoCondition (kết quả so sánh với ngưỡng).
void applyDevice(int pin, bool manual, bool state, bool autoCondition) {
  if (manual) digitalWrite(pin, state ? HIGH : LOW);
  else digitalWrite(pin, autoCondition ? HIGH : LOW);
}

//Hàm điều khiển LED, vàng luôn sáng để chứng tỏ hệ thống hoạt động hay o
void controlLeds() {
  if (manualMode) return;

  applyDevice(LED_XANH_PIN, manualLedXanh, stateLedXanh, temp > TEMP_THRESHOLD);
  applyDevice(LED_DO_PIN, manualLedDo, stateLedDo, gasPPM > GAS_THRESHOLD);
  if (manualLedVang) digitalWrite(LED_VANG_PIN, stateLedVang ? HIGH : LOW);
  else digitalWrite(LED_VANG_PIN, HIGH);

  if (temp > TEMP_THRESHOLD && !manualLedXanh) Serial.println(F("🔥 LED Xanh ON (Temp > 30)"));
  if (gasPPM > GAS_THRESHOLD && !manualLedDo) Serial.println(F("⚠️ LED Do ON (Gas > 40ppm)"));
}

// Tú Đọc lệnh từ Firebase /controls 
void readFirebaseControls() {
  if (!Firebase.ready()) return;

  if (Firebase.RTDB.getBool(&fbdo, "/controls/ledXanh/manual")) {
    manualLedXanh = fbdo.boolData();
  }
  if (Firebase.RTDB.getBool(&fbdo, "/controls/ledXanh/state")) {
    stateLedXanh = fbdo.boolData();
  }

  if (Firebase.RTDB.getBool(&fbdo, "/controls/ledDo/manual")) {
    manualLedDo = fbdo.boolData();
  }
  if (Firebase.RTDB.getBool(&fbdo, "/controls/ledDo/state")) {
    stateLedDo = fbdo.boolData();
  }

  if (Firebase.RTDB.getBool(&fbdo, "/controls/ledVang/manual")) {
    manualLedVang = fbdo.boolData();
  }
  if (Firebase.RTDB.getBool(&fbdo, "/controls/ledVang/state")) {
    stateLedVang = fbdo.boolData();
  }

  if (Firebase.RTDB.getBool(&fbdo, "/controls/buzzer/manual")) {
    manualBuzzer = fbdo.boolData();
  }
  if (Firebase.RTDB.getBool(&fbdo, "/controls/buzzer/state")) {
    stateBuzzer = fbdo.boolData();
  }

  Serial.print("Controls: LedXanh manual="); Serial.print(manualLedXanh);
  Serial.print(" state="); Serial.print(stateLedXanh);
  Serial.print(" | LedDo manual="); Serial.print(manualLedDo);
  Serial.print(" state="); Serial.print(stateLedDo);
  Serial.print(" | LedVang manual="); Serial.print(manualLedVang);
  Serial.print(" state="); Serial.println(stateLedVang);
}

// === Hàm đặt lại về chế độ tự động hoàn toàn ===
void resetToAutoMode() {
  manualMode = false;
  manualLedXanh = false;
  manualLedDo = false;
  manualLedVang = false;
  manualBuzzer = false;
  if (Firebase.ready()) {
    Firebase.RTDB.setBool(&fbdo, "/controls/ledXanh/manual", false);
    Firebase.RTDB.setBool(&fbdo, "/controls/ledDo/manual", false);
    Firebase.RTDB.setBool(&fbdo, "/controls/ledVang/manual", false);
    Firebase.RTDB.setBool(&fbdo, "/controls/buzzer/manual", false);
  }
  Serial.println(">>> Da chuyen sang che do AUTO");
}

// Tú:  BLYNK HANDLERS : điều khiển LED qua blynk
BLYNK_WRITE(V3) { // LED Đỏ
  manualMode = true;
  manualLedDo = true;
  stateLedDo = param.asInt();
  digitalWrite(LED_DO_PIN, stateLedDo);
  if (Firebase.ready()) {
    Firebase.RTDB.setBool(&fbdo, "/controls/ledDo/manual", true);
    Firebase.RTDB.setBool(&fbdo, "/controls/ledDo/state", stateLedDo);
  }
}
BLYNK_WRITE(V4) { // LED Xanh
  manualMode = true;
  manualLedXanh = true;
  stateLedXanh = param.asInt();
  digitalWrite(LED_XANH_PIN, stateLedXanh);
  if (Firebase.ready()) {
    Firebase.RTDB.setBool(&fbdo, "/controls/ledXanh/manual", true);
    Firebase.RTDB.setBool(&fbdo, "/controls/ledXanh/state", stateLedXanh);
  }
}
BLYNK_WRITE(V5) { // LED Vàng
  manualMode = true;
  manualLedVang = true;
  stateLedVang = param.asInt();
  digitalWrite(LED_VANG_PIN, stateLedVang);
  if (Firebase.ready()) {
    Firebase.RTDB.setBool(&fbdo, "/controls/ledVang/manual", true);
    Firebase.RTDB.setBool(&fbdo, "/controls/ledVang/state", stateLedVang);
  }
}
BLYNK_WRITE(V8) { // Nút AUTO
  if (param.asInt() == 1) {
    resetToAutoMode();
  }
}
// =====================================

void setup() {
  Serial.begin(115200); // chọn serial monitor để debug code
  Serial.println(F("\nStarting..."));

  WiFi.softAP(ap_ssid, ap_password);
  Serial.print("Access Point IP: ");
  Serial.println(WiFi.softAPIP());

  //Cấu hình các chân: gas là đầu vào analog, các LED/buzzer là đầu ra.
  dht.setup(DHT_PIN, DHTesp::DHT11);
  pinMode(GAS_ANALOG_PIN, INPUT);
  pinMode(LED_XANH_PIN, OUTPUT);
  pinMode(LED_DO_PIN, OUTPUT);
  pinMode(LED_VANG_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(LED_XANH_PIN, LOW);
  digitalWrite(LED_DO_PIN, LOW);
  digitalWrite(LED_VANG_PIN, HIGH);
  digitalWrite(BUZZER_PIN, LOW);
  lcd.init();
  lcd.backlight();
  lcd.print(F("Connecting WiFi"));

  //wifi
  WiFi.begin(ssid, password);
  int timeWait = 20;
  while (WiFi.status() != WL_CONNECTED && timeWait--) {
    delay(1000);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    Serial.println(F("\nWiFi OK!"));
    lcd.clear();
    lcd.print(F("WiFi OK!"));
    delay(1500);

    configTime(7 * 3600, 0, "pool.ntp.org", "time.nist.gov");
    Serial.print("Dang dong bo thoi gian...");
    struct tm timeinfo;
    while (!getLocalTime(&timeinfo)) {
      Serial.print(".");
      delay(500);
    }
    Serial.println(" OK!");
    char timeStr[30];
    strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", &timeinfo);
    Serial.print("Thoi gian hien tai: ");
    Serial.println(timeStr);
  } else {
    Serial.println(F("\nWiFi FAILED!"));
    lcd.print(F("WiFi FAILED!"));
    while(1);
  }

  config.database_url = FIREBASE_HOST;
  config.signer.tokens.legacy_token = FIREBASE_SECRET;
  Firebase.begin(&config, &auth);

  if (Firebase.ready()) {
    if (!Firebase.RTDB.getBool(&fbdo, "/controls/init")) {
      FirebaseJson json;
      json.set("ledXanh/manual", false); json.set("ledXanh/state", false);
      json.set("ledDo/manual", false); json.set("ledDo/state", false);
      json.set("ledVang/manual", false); json.set("ledVang/state", false);
      json.set("buzzer/manual", false); json.set("buzzer/state", false);
      json.set("init", true);
      Firebase.RTDB.setJSON(&fbdo, "/controls", &json);
      Serial.println("Đã khởi tạo /controls");
    }
  }

  //in lên lcd
  lcd.clear();
  lcd.setCursor(0, 0); lcd.print("T:");
  lcd.setCursor(10, 0); lcd.print("H:");
  lcd.setCursor(0, 1); lcd.print("Gas:");

  digitalWrite(LED_XANH_PIN, HIGH); delay(300); digitalWrite(LED_XANH_PIN, LOW);
  digitalWrite(LED_DO_PIN, HIGH); delay(300); digitalWrite(LED_DO_PIN, LOW);

  Blynk.config(BLYNK_AUTH_TOKEN, "blynk.cloud", 80);
  Blynk.connect();
  //đọc dl lên blynk
  blynkTimer.setInterval(1000L, []() {
    Blynk.virtualWrite(V2, gasPPM);
    Blynk.virtualWrite(V6, temp);
    Blynk.virtualWrite(V7, humi);
  });
}

void loop() {
  static bool lastBlynkState = false;
  bool connected = Blynk.connected();
  if (connected != lastBlynkState) {
    if (connected) Serial.println("Blynk connected");
    else Serial.println("Blynk disconnected");
    lastBlynkState = connected;
  }

  if (millis() - lastControlRead > 1500) {
    readFirebaseControls();
    lastControlRead = millis();
  }

  if (millis() - lastSendTime > 1000) {
    float h = dht.getHumidity();
    float t = dht.getTemperature();
    gasPPM = map(analogRead(GAS_ANALOG_PIN), 0, 4095, 0, 1000);
    if (gasPPM > 1000) gasPPM = 1000;

    if (dht.getStatusString() == "OK") {
      temp = t; humi = h;

      if (manualBuzzer) {
        digitalWrite(BUZZER_PIN, stateBuzzer ? HIGH : LOW);
        if (stateBuzzer) Serial.println(F("🔔 Buzzer ON (Manual)"));
      } else {
        bool alarm = (temp > TEMP_THRESHOLD) || (gasPPM > GAS_THRESHOLD);
        digitalWrite(BUZZER_PIN, alarm ? HIGH : LOW);
        if (alarm) Serial.println(F("🔔 Buzzer ON (Canh bao!)"));
        else       Serial.println(F("🔔 Buzzer OFF"));

        // === THÊM MỚI: Gửi thông báo qua Blynk khi trạng thái cảnh báo thay đổi ===
        if (Blynk.connected()) {
          if (alarm != lastAlertState) {
            if (alarm) {
              if (temp > TEMP_THRESHOLD && gasPPM > GAS_THRESHOLD) {
                Blynk.logEvent("canh_bao_nhiet_gas", "Cảnh báo: Nhiệt độ cao và rò rỉ gas!");
              } else if (temp > TEMP_THRESHOLD) {
                Blynk.logEvent("nhiet_do_cao", "Nhiệt độ vượt ngưỡng!");
              } else if (gasPPM > GAS_THRESHOLD) {
                Blynk.logEvent("ro_ri_gas", "Phát hiện rò rỉ gas!");
              }
              Serial.println("📲 Đã gửi thông báo Blynk");
            }
            lastAlertState = alarm;
          }
        }
        // ================================================================
      }

      controlLeds();

      lcd.setCursor(2, 0); lcd.print("    "); lcd.setCursor(2, 0);
      lcd.print(dataForm(t, 4, 1)); lcd.print((char)223); lcd.print("C");
      lcd.setCursor(12, 0); lcd.print("   "); lcd.setCursor(12, 0);
      lcd.print(dataForm(h, 3, 0)); lcd.print("%");
      lcd.setCursor(5, 1); lcd.print("     "); lcd.setCursor(5, 1);
      lcd.print(gasPPM); lcd.print("ppm");
      lcd.setCursor(11, 1);
      lcd.print("     "); 
      lcd.setCursor(11, 1);
      if (temp > TEMP_THRESHOLD && gasPPM > GAS_THRESHOLD) lcd.print("BOOM!");
      else if (gasPPM > GAS_THRESHOLD) lcd.print("GAS!");
      else if (temp > TEMP_THRESHOLD) lcd.print("HOT!");
      else lcd.print("OK  ");

      Serial.print(F("T: ")); Serial.print(t); Serial.print(F("C H: "));
      Serial.print(h); Serial.print(F("% G: ")); Serial.print(gasPPM); Serial.println(F("ppm"));
    }
    lastSendTime = millis();
  }

  if (wifiConnected && (millis() - lastFirebaseSend > 5000) && Firebase.ready()) {
    lastFirebaseSend = millis();
    Serial.println(F("Sending to Firebase..."));

    FirebaseJson json;
    json.set("nhietdo(C)", temp);
    json.set("doam(%)", humi);
    json.set("khigas(ppm)", gasPPM);
    int warn = (temp > TEMP_THRESHOLD || gasPPM > GAS_THRESHOLD) ? 1 : 0;
    json.set("canhbao", warn);

    struct tm timeinfo;
    if (getLocalTime(&timeinfo)) {
      char buffer[25];
      strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeinfo);
      json.set("thoigian", String(buffer));
    } else {
      json.set("thoigian", String(millis()));
    }

    if (Firebase.RTDB.pushJSON(&fbdo, "/sensorData", &json)) {
      Serial.println("✓ Da them ban ghi moi (key: " + fbdo.payload() + ")");
    } else {
      Serial.println("✗ Loi khi ghi Firebase: " + fbdo.errorReason());
    }
  }

  Blynk.run();
  blynkTimer.run();
  if (!Blynk.connected()) Blynk.connect();
}