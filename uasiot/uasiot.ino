#include <WiFi.h>
#include <HTTPClient.h>
#include <BluetoothSerial.h>
#include <DHT.h>

// ----------- Konfigurasi Pin dan Sensor -----------
#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);
const int tanahPin = 34;

// ----------- Konfigurasi WiFi & Telegram -----------
const char* ssid = "mamat";
const char* password = "12345678";
const String botToken = "8437517787:AAEl9Q2rn1t4n8UDQ9GGNVooCgMC0OSt3QU";
const String chatId = "7459957874";

// ----------- Bluetooth dan Status -----------
BluetoothSerial SerialBT;
bool bluetoothAktif = true;
bool sedangKirimTelegram = false;

unsigned long lastBluetoothSend = 0;
unsigned long lastBluetoothConnected = 0;
unsigned long lastTelegramSend = 0;

const unsigned long bluetoothTimeout = 10000;        // 10 detik
const unsigned long bluetoothInterval = 5000;       // 5 detik
const unsigned long telegramCooldown = 30000;       // 30 detik

void setup() {
  Serial.begin(115200);
  dht.begin();

  WiFi.begin(ssid, password);
  Serial.print("Connecting WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  Serial.println("\n✅ WiFi Terhubung");

  SerialBT.begin("ESP32Tanaman");
  bluetoothAktif = true;
  lastBluetoothConnected = millis();
  Serial.println("🔗 Bluetooth diaktifkan");
}

void sendTelegramMessage(String message) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    String url = "https://api.telegram.org/bot" + botToken + "/sendMessage";
    http.begin(url);
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");

    String postData = "chat_id=" + chatId + "&text=" + message;
    int httpResponseCode = http.POST(postData);
    Serial.println("📩 Telegram response: " + String(httpResponseCode));
    http.end();
  } else {
    Serial.println("❌ Gagal kirim Telegram: WiFi tidak terhubung.");
  }
}

void loop() {
  float suhu = dht.readTemperature();
  float kelembapan = dht.readHumidity();
  int nilaiTanahAnalog = analogRead(tanahPin);
  float kelembapanTanah = map(nilaiTanahAnalog, 0, 4095, 100, 0); // nilai 0-100%

  String statusTanah = (kelembapanTanah < 40) ? "Kering" : "Basah";

  // === Kirim data ke Android via Bluetooth ===
  if (bluetoothAktif && millis() - lastBluetoothSend >= bluetoothInterval && !sedangKirimTelegram) {
    if (SerialBT.hasClient()) {
      String data = "suhu=" + String(suhu) + "&kelembapan=" + String(kelembapan) + "&tanah=" + statusTanah;
      SerialBT.println(data);
      Serial.println("📡 Kirim ke Android: " + data);
      lastBluetoothConnected = millis(); // reset timeout
    } else {
      Serial.println("⚠️ Tidak ada koneksi Bluetooth aktif...");
    }
    lastBluetoothSend = millis();
  }

  // === Timeout Bluetooth ===
  if (bluetoothAktif && (millis() - lastBluetoothConnected > bluetoothTimeout)) {
    SerialBT.end();
    bluetoothAktif = false;
    Serial.println("⏱️ Timeout: Bluetooth dimatikan.");
  }

  // === Kirim status tanah ke Telegram setiap 30 detik ===
  if (!sedangKirimTelegram && millis() - lastTelegramSend > telegramCooldown) {
    sedangKirimTelegram = true;

    String msg = (kelembapanTanah < 40) ?
      "🚨 Peringatan: Tanah masih kering! Siram tanaman segera." :
      "✅ Tanah cukup basah. Tidak perlu disiram.";

    sendTelegramMessage(msg);
    lastTelegramSend = millis();

    if (bluetoothAktif) {
      SerialBT.end();
      bluetoothAktif = false;
      Serial.println("📴 Bluetooth dimatikan saat kirim Telegram.");
    }
  }

  // === Aktifkan kembali Bluetooth setelah selesai kirim Telegram ===
  if (!bluetoothAktif && sedangKirimTelegram && millis() - lastTelegramSend > 5000) {
    SerialBT.begin("ESP32Tanaman");
    bluetoothAktif = true;
    sedangKirimTelegram = false;
    lastBluetoothConnected = millis();
    Serial.println("🔁 Bluetooth diaktifkan kembali setelah kirim Telegram.");
  }

  delay(1000);
}
