#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// =====================================================
// 1. PENGATURAN WIFI (WAJIB DIISI — HARUS 2.4 GHz)
// =====================================================
const char* WIFI_SSID = "ROBOTECH TADULAKO 2026";
const char* WIFI_PASS = "AkhirKepengurusan2026";

// =====================================================
// 2. PENGATURAN SUPABASE (TABEL: sensor_data)
// =====================================================
const char* SUPABASE_ENDPOINT = "https://asdgsqpdtgccgeldsuls.supabase.co/rest/v1/sensor_data";
const char* SUPABASE_KEY      = "sb_publishable_Gqk_mHGPyZ9Ut3gjrUlkJA_rmoTQB3z";

// =====================================================
// 3. KONFIGURASI PIN & KALIBRASI SENSOR
// =====================================================
LiquidCrystal_I2C lcd(0x27, 16, 2); // SDA = D21, SCL = D22

const int ENC_A    = 32; // Hijau Encoder (via Level Shifter TXI atas)
const int ENC_B    = 33; // Putih Encoder (via Level Shifter TXI bawah)
const int FLOW_PIN = 27; // Kuning YF-S201 (langsung ke D27)

// Sesuaikan PPR asli encoder Anda (umumnya 100, 360, 400, atau 600)
const float ENCODER_PPR = 100.0;
// Konstanta standar YF-S201: Frekuensi(Hz) = 7.5 x Debit(L/menit)
const float FLOW_FACTOR = 7.5;

const unsigned long LCD_INTERVAL_MS  = 1000; // Update LCD tiap 1 detik
const unsigned long SEND_INTERVAL_MS = 3000; // Kirim data ke Supabase tiap 3 detik

// =====================================================
// 4. VARIABEL GLOBAL & INTERRUPT
// =====================================================
volatile long encoderCount = 0;
volatile uint8_t lastState = 0;
volatile unsigned long flowPulseCount = 0;

DRAM_ATTR const int8_t encTable[16] = {
  0,  1, -1,  0,
 -1,  0,  0,  1,
  1,  0,  0, -1,
  0, -1,  1,  0
};

portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

unsigned long lastLcdUpdate = 0;
unsigned long lastSendTime  = 0;
unsigned long lastWifiCheck = 0;

float latestRpm   = 0.0;
float latestDebit = 0.0;

void IRAM_ATTR readEncoderISR() {
  uint8_t state = (digitalRead(ENC_A) << 1) | digitalRead(ENC_B);
  int8_t delta = encTable[(lastState << 2) | state];

  if (delta != 0) {
    portENTER_CRITICAL_ISR(&mux);
    encoderCount += delta;
    portEXIT_CRITICAL_ISR(&mux);
  }
  lastState = state;
}

void IRAM_ATTR flowISR() {
  portENTER_CRITICAL_ISR(&mux);
  flowPulseCount++;
  portEXIT_CRITICAL_ISR(&mux);
}

// =====================================================
// 5. FUNGSI KIRIM DATA KE SUPABASE (TABEL sensor_data)
// =====================================================
void sendToSupabase(float debit, float rpm, float torsi) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[WiFi] Belum terhubung, pengiriman dilewati.");
    return;
  }

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.begin(client, SUPABASE_ENDPOINT);
  http.setTimeout(5000);
  http.addHeader("apikey", SUPABASE_KEY);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Prefer", "return=minimal");

  char payload[128];
  snprintf(payload, sizeof(payload),
           "{\"debit_air\":%.2f,\"rpm\":%.1f,\"torsi\":%.2f}",
           debit, rpm, torsi);

  int httpCode = http.POST(payload);
  if (httpCode == 201 || httpCode == 200 || httpCode == 204) {
    Serial.printf("[Supabase] Terkirim OK (HTTP %d): %s\n", httpCode, payload);
  } else {
    Serial.printf("[Supabase] Gagal (HTTP %d): %s\n", httpCode, http.getString().c_str());
  }
  http.end();
}

// =====================================================
// 6. SETUP
// =====================================================
void setup() {
  Serial.begin(115200);

  // Inisialisasi LCD 16x2 di D21 (SDA) & D22 (SCL)
  Wire.begin(21, 22);
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Hubungkan WiFi..");
  lcd.setCursor(0, 1);
  lcd.print("Mohon tunggu... ");

  // Koneksi ke WiFi 2.4 GHz (timeout 15 detik agar tetap jalan jika offline)
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 15000) {
    delay(300);
    Serial.print(".");
  }

  lcd.setCursor(0, 1);
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n[WiFi] Terhubung! IP: %s\n", WiFi.localIP().toString().c_str());
    lcd.print("WiFi Terhubung! ");
  } else {
    Serial.println("\n[WiFi] Gagal terhubung, lanjut mode lokal.");
    lcd.print("WiFi Gagal!     ");
  }
  delay(1000);

  // Setup Rotary Encoder (D32 & D33)
  pinMode(ENC_A, INPUT_PULLUP);
  pinMode(ENC_B, INPUT_PULLUP);
  lastState = (digitalRead(ENC_A) << 1) | digitalRead(ENC_B);
  attachInterrupt(digitalPinToInterrupt(ENC_A), readEncoderISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_B), readEncoderISR, CHANGE);

  // Setup Water Flow YF-S201 (D27, Open-Collector)
  pinMode(FLOW_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(FLOW_PIN), flowISR, FALLING);

  lastLcdUpdate = millis();
  lastSendTime  = millis();
  lastWifiCheck = millis();
}

// =====================================================
// 7. LOOP UTAMA
// =====================================================
void loop() {
  unsigned long now = millis();

  // Reconnect WiFi otomatis jika terputus (cek tiap 15 detik)
  if (WiFi.status() != WL_CONNECTED && now - lastWifiCheck >= 15000) {
    lastWifiCheck = now;
    Serial.println("[WiFi] Mencoba menghubungkan ulang...");
    WiFi.reconnect();
  }

  // 1. Hitung RPM & Debit Air + update LCD setiap 1 detik
  unsigned long dt = now - lastLcdUpdate;
  if (dt >= LCD_INTERVAL_MS) {
    lastLcdUpdate = now;

    long deltaCount;
    unsigned long flowPulses;
    portENTER_CRITICAL(&mux);
    deltaCount     = encoderCount;
    encoderCount   = 0;
    flowPulses     = flowPulseCount;
    flowPulseCount = 0;
    portEXIT_CRITICAL(&mux);

    float rpm = ((float)deltaCount / (4.0 * ENCODER_PPR)) * (60000.0 / (float)dt);
    const char* arah = "   ";
    if (deltaCount > 0)      arah = "CW ";
    else if (deltaCount < 0) arah = "CCW";

    float flowFreq = (float)flowPulses * (1000.0 / (float)dt);
    float debit    = flowFreq / FLOW_FACTOR;

    latestRpm   = fabs(rpm);
    latestDebit = debit;

    char baris1[17];
    char baris2[17];
    snprintf(baris1, sizeof(baris1), "RPM  :%6.1f %-3s", latestRpm, arah);
    snprintf(baris2, sizeof(baris2), "Debit:%6.2f L/m", latestDebit);

    lcd.setCursor(0, 0);
    lcd.print(baris1);
    lcd.setCursor(0, 1);
    lcd.print(baris2);

    Serial.printf("RPM: %.1f %s | Debit: %.2f L/m\n", latestRpm, arah, latestDebit);
  }

  // 2. Kirim data ke Supabase setiap 3 detik
  if (now - lastSendTime >= SEND_INTERVAL_MS) {
    lastSendTime = now;
    sendToSupabase(latestDebit, latestRpm, 0.0);
  }
}