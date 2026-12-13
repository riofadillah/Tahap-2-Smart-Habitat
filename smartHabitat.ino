// definisi template Blynk harus berada sebelum include BlynkSimpleEsp32.h
#define BLYNK_TEMPLATE_ID   "TMPL66fIFAlYf"
#define BLYNK_TEMPLATE_NAME "Habitat Reptil"
#define BLYNK_AUTH_TOKEN    "JnK06S4Ikjw5NbCgL69bST0Kdm2mXD9-"

#define BLYNK_PRINT Serial

const char WIFI_SSID[] = "Galaxy Andromeda";
const char WIFI_PASS[] = "holmes789";

#include <Arduino.h>
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include <DHT.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>
#include "model_habitat_reptil.h"

#define USE_RANDOM_FOREST 1  // 1 = Random Forest, 0 = Decision Tree

constexpr int PIN_DHT22      = 4;
constexpr int PIN_SOIL_ADC   = 34;
constexpr int PIN_RELAY_HUM  = 25;
constexpr int PIN_RELAY_FANS = 26;
constexpr int PIN_BUZZER     = 27;
constexpr int PIN_OLED_SDA   = 21;
constexpr int PIN_OLED_SCL   = 22;

constexpr bool RELAY1_ACTIVE_LOW   = true;
constexpr bool RELAY2_ACTIVE_LOW   = true;
constexpr bool RELAY_USE_HIGHZ_OFF = true;
constexpr bool BUZZER_PASSIVE      = true;

constexpr bool  USE_ESP32_ADC_MAPPING = true;
constexpr float ESP32_ADC_DRY   = 832.0f;
constexpr float ESP32_ADC_WET   = 340.0f;
constexpr float DHT_TEMP_OFFSET = 0.0f;

constexpr int SCREEN_WIDTH  = 128;
constexpr int SCREEN_HEIGHT = 64;
constexpr uint8_t OLED_ADDR = 0x3C;

constexpr unsigned long SAMPLE_INTERVAL_MS = 3000UL;
constexpr unsigned long BUZZER_REPEAT_MS   = 15000UL;
constexpr unsigned long BLYNK_RECONNECT_MS = 10000UL;

constexpr float SUBSTRAT_BATAS_KERING = 20.0f;
constexpr float SUBSTRAT_BATAS_BASAH  = 75.0f;

constexpr float SUHU_PANAS_ON      = 33.5f;
constexpr float SUHU_PANAS_OFF     = 32.0f;
constexpr float SUHU_DARURAT_PANAS = 35.0f;
constexpr float SUHU_MIN_AMAN      = 21.0f;
constexpr float RH_MIN_EKSTREM     = 35.0f;

#define DHTTYPE DHT22
DHT dht(PIN_DHT22, DHTTYPE);
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
bool oled_ready = false;

float suhu_buf[3] = {0.0f, 0.0f, 0.0f};
float rh_buf[3]   = {0.0f, 0.0f, 0.0f};
float sub_buf[3]  = {0.0f, 0.0f, 0.0f};
int   buf_count   = 0;

unsigned long last_sample_ms    = 0;
unsigned long last_buzzer_ms    = 0;
unsigned long last_reconnect_ms = 0;
int  last_alert_code = 0;
bool manual_override = false;
bool overheat_active = false;

struct HabitatState {
  float suhu          = 0.0f;
  float rh            = 0.0f;
  float adc_esp_raw   = 0.0f;
  float adc_ai_mapped = 0.0f;
  float substrat_pct  = 0.0f;
  float vpd_kpa       = 0.0f;
  int   pred_cls      = CLASS_IDEAL;
  float confidence    = 0.0f;
  bool  relay_hum_on  = false;
  bool  relay_fans_on = false;
  const char* status_label = "Ideal";
  const char* info_oled    = "Menyiapkan...";
  const char* info_blynk   = "Menyiapkan sistem...";
};
HabitatState currentState;

// samakan skala ADC ESP32 ke rentang dataset tahap 1
float mapEsp32KeSkalaUno(float adc_esp) {
  if (!USE_ESP32_ADC_MAPPING) return adc_esp;
  float denom = ESP32_ADC_DRY - ESP32_ADC_WET;
  if (fabsf(denom) < 1.0f) return adc_esp;

  float mapped = SUBSTRAT_ADC_WET +
                 (adc_esp - ESP32_ADC_WET) * (SUBSTRAT_ADC_DRY - SUBSTRAT_ADC_WET) / denom;
  return constrain(mapped, 0.0f, 1023.0f);
}

void setRelay(int pin, bool on, bool activeLow) {
  if (activeLow) {
    if (on) {
      pinMode(pin, OUTPUT);
      digitalWrite(pin, LOW);
    } else {
      if (RELAY_USE_HIGHZ_OFF) {
        pinMode(pin, INPUT);
      } else {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, HIGH);
      }
    }
  } else {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, on ? HIGH : LOW);
  }
}

void terapkanRelayFisik() {
  setRelay(PIN_RELAY_HUM, currentState.relay_hum_on, RELAY1_ACTIVE_LOW);
  setRelay(PIN_RELAY_FANS, currentState.relay_fans_on, RELAY2_ACTIVE_LOW);
}

void bunyiBuzzerPola(int jumlah_beep, int durasi_ms, int freq_hz = 2000) {
  for (int i = 0; i < jumlah_beep; i++) {
    if (BUZZER_PASSIVE) {
      tone(PIN_BUZZER, freq_hz);
      delay(durasi_ms);
      noTone(PIN_BUZZER);
    } else {
      digitalWrite(PIN_BUZZER, HIGH);
      delay(durasi_ms);
      digitalWrite(PIN_BUZZER, LOW);
    }
    if (i < jumlah_beep - 1) delay(100);
  }
}

void tampilkanOled(const HabitatState& st) {
  if (!oled_ready) return;
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(0, 0);
  display.print(manual_override ? "HABITAT [MANUAL]" : "HABITAT REPTIL");
  display.setCursor(114, 0);
  display.print(Blynk.connected() ? "ON" : "--");
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  display.setCursor(0, 14);
  display.printf("T:%.1fC  RH:%.1f%%", st.suhu, st.rh);

  display.setCursor(0, 24);
  display.printf("Sub:%.0f%%  VPD:%.2f", st.substrat_pct, st.vpd_kpa);

  display.setCursor(0, 36);
  display.printf("Kondisi: %s", st.status_label);

  display.setCursor(0, 47);
  display.printf("HUM:%-3s  EXH:%-3s", st.relay_hum_on ? "ON" : "OFF", st.relay_fans_on ? "ON" : "OFF");

  display.setCursor(0, 56);
  display.print(st.info_oled);

  display.display();
}

void kirimDataKeBlynk() {
  if (!Blynk.connected()) return;

  Blynk.virtualWrite(V0, roundf(currentState.suhu * 10.0f) / 10.0f);
  Blynk.virtualWrite(V1, roundf(currentState.rh * 10.0f) / 10.0f);
  Blynk.virtualWrite(V2, roundf(currentState.substrat_pct * 10.0f) / 10.0f);
  Blynk.virtualWrite(V3, roundf(currentState.vpd_kpa * 100.0f) / 100.0f);
  Blynk.virtualWrite(V4, currentState.status_label);
  Blynk.virtualWrite(V5, currentState.info_blynk);
  Blynk.virtualWrite(V6, currentState.relay_hum_on ? 1 : 0);
  Blynk.virtualWrite(V7, currentState.relay_fans_on ? 1 : 0);
  Blynk.virtualWrite(V8, manual_override ? 1 : 0);
  Blynk.virtualWrite(V9, (int)roundf(currentState.adc_ai_mapped));
}

BLYNK_CONNECTED() {
  Serial.println("[BLYNK] Terhubung ke server Blynk.Cloud!");
  kirimDataKeBlynk();
}

BLYNK_WRITE(V8) {
  manual_override = (param.asInt() == 1);
  if (manual_override) {
    currentState.info_oled  = "Kontrol Manual";
    currentState.info_blynk = "Mode manual aktif";
    Serial.println("[BLYNK] Beralih ke Mode MANUAL.");
  } else {
    currentState.info_oled  = "Mode Otomatis";
    currentState.info_blynk = "Kembali ke pengaturan otomatis";
    Serial.println("[BLYNK] Beralih ke Mode OTOMATIS.");
  }
  tampilkanOled(currentState);
  kirimDataKeBlynk();
}

BLYNK_WRITE(V6) {
  bool req = (param.asInt() == 1);
  if (!manual_override) {
    Blynk.virtualWrite(V6, currentState.relay_hum_on ? 1 : 0);
    return;
  }
  currentState.relay_hum_on = req;
  currentState.info_oled  = req ? "Manual: Hum ON" : "Manual: Hum OFF";
  currentState.info_blynk = req ? "Manual: Humidifier dinyalakan" : "Manual: Humidifier dimatikan";
  terapkanRelayFisik();
  tampilkanOled(currentState);
  Blynk.virtualWrite(V5, currentState.info_blynk);
}

BLYNK_WRITE(V7) {
  bool req = (param.asInt() == 1);
  if (!manual_override) {
    Blynk.virtualWrite(V7, currentState.relay_fans_on ? 1 : 0);
    return;
  }
  currentState.relay_fans_on = req;
  currentState.info_oled  = req ? "Manual: Kipas ON" : "Manual: Kipas OFF";
  currentState.info_blynk = req ? "Manual: Kipas sirkulasi dinyalakan" : "Manual: Kipas sirkulasi dimatikan";
  terapkanRelayFisik();
  tampilkanOled(currentState);
  Blynk.virtualWrite(V5, currentState.info_blynk);
}

void kelolaKoneksiBlynk() {
  static bool wifi_logged = false;

  if (WiFi.status() == WL_CONNECTED) {
    if (!wifi_logged) {
      wifi_logged = true;
      Serial.print("[WIFI] Terhubung! IP ESP32: ");
      Serial.println(WiFi.localIP());
    }
    if (Blynk.connected()) {
      Blynk.run();
    } else if (millis() - last_reconnect_ms >= BLYNK_RECONNECT_MS) {
      last_reconnect_ms = millis();
      Serial.println("[BLYNK] Mencoba terhubung ke sgp1.blynk.cloud...");
      Blynk.connect(3000);
    }
  } else {
    wifi_logged = false;
    if (millis() - last_reconnect_ms >= BLYNK_RECONNECT_MS) {
      last_reconnect_ms = millis();
      Serial.printf("[WIFI] Belum terhubung (status=%d), mengulang koneksi...\n", WiFi.status());
      WiFi.disconnect(true);
      delay(100);
      WiFi.begin(WIFI_SSID, WIFI_PASS);
    }
  }
}

void cekPerintahSerial() {
  while (Serial.available() > 0) {
    char cmd = Serial.read();
    if (cmd == '\n' || cmd == '\r' || cmd == ' ') continue;

    if (cmd == '0') {
      manual_override = true;
      currentState.relay_hum_on  = false;
      currentState.relay_fans_on = false;
      currentState.info_oled     = "Manual: Semua OFF";
      currentState.info_blynk    = "Mode manual: Semua perangkat mati";
      terapkanRelayFisik();
      tampilkanOled(currentState);
      kirimDataKeBlynk();
    } else if (cmd == '1') {
      manual_override = true;
      currentState.relay_hum_on  = true;
      currentState.relay_fans_on = false;
      currentState.info_oled     = "Manual: Hum ON";
      currentState.info_blynk    = "Mode manual: Humidifier menyala";
      terapkanRelayFisik();
      tampilkanOled(currentState);
      kirimDataKeBlynk();
    } else if (cmd == '2') {
      manual_override = true;
      currentState.relay_hum_on  = false;
      currentState.relay_fans_on = true;
      currentState.info_oled     = "Manual: Kipas ON";
      currentState.info_blynk    = "Mode manual: Kipas sirkulasi menyala";
      terapkanRelayFisik();
      tampilkanOled(currentState);
      kirimDataKeBlynk();
    } else if (cmd == 'a' || cmd == 'A') {
      manual_override = false;
      currentState.info_oled  = "Mode Otomatis";
      currentState.info_blynk = "Kembali ke pengaturan otomatis";
      tampilkanOled(currentState);
      kirimDataKeBlynk();
    }
  }
}

bool bacaSensorValid(float& suhu_out, float& rh_out, float& adc_esp_out, float& adc_ai_out) {
  float t = dht.readTemperature();
  float h = dht.readHumidity();

  long sum_adc = 0;
  for (int i = 0; i < 10; i++) {
    sum_adc += analogRead(PIN_SOIL_ADC);
    delay(5);
  }
  float adc_esp = (float)sum_adc / 10.0f;

  if (isnan(t) || isnan(h)) {
    Serial.println("[WARN] DHT22 gagal dibaca (NaN). Menjaga posisi aman.");
    return false;
  }

  t += DHT_TEMP_OFFSET;

  if (t < -10.0f || t > 65.0f || h < 0.0f || h > 100.0f || adc_esp < 0.0f || adc_esp > 1023.0f) {
    return false;
  }

  suhu_out    = t;
  rh_out      = h;
  adc_esp_out = adc_esp;
  adc_ai_out  = mapEsp32KeSkalaUno(adc_esp);
  return true;
}

void pushWindowSample(float suhu, float rh, float adc_ai) {
  if (buf_count < 3) {
    suhu_buf[buf_count] = suhu;
    rh_buf[buf_count]   = rh;
    sub_buf[buf_count]  = adc_ai;
    buf_count++;
  } else {
    suhu_buf[0] = suhu_buf[1]; suhu_buf[1] = suhu_buf[2]; suhu_buf[2] = suhu;
    rh_buf[0]   = rh_buf[1];   rh_buf[1]   = rh_buf[2];   rh_buf[2]   = rh;
    sub_buf[0]  = sub_buf[1];  sub_buf[1]  = sub_buf[2];  sub_buf[2]  = adc_ai;
  }
}

void prosesKeputusan(int pred_cls_ai, float confidence, const SensorFeatures& f, float adc_esp_raw) {
  int final_cls = pred_cls_ai;
  bool guardrail_used = false;
  if (f.substrat_pct_mean <= SUBSTRAT_BATAS_KERING) {
    final_cls = CLASS_KERING;
    guardrail_used = (pred_cls_ai != CLASS_KERING);
  } else if (f.substrat_pct_mean >= SUBSTRAT_BATAS_BASAH) {
    final_cls = CLASS_BASAH;
    guardrail_used = (pred_cls_ai != CLASS_BASAH);
  }

  currentState.suhu          = f.suhu_mean;
  currentState.rh            = f.rh_mean;
  currentState.adc_esp_raw   = adc_esp_raw;
  currentState.adc_ai_mapped = f.substrat_raw_mean;
  currentState.substrat_pct  = f.substrat_pct_mean;
  currentState.vpd_kpa       = f.vpd_kpa;
  currentState.pred_cls      = final_cls;
  currentState.confidence    = confidence;

  if (manual_override) {
    currentState.status_label = habitatClassName(final_cls);
    tampilkanOled(currentState);
    kirimDataKeBlynk();
    return;
  }

  if (!overheat_active && f.suhu_mean >= SUHU_PANAS_ON) {
    overheat_active = true;
  } else if (overheat_active && f.suhu_mean <= SUHU_PANAS_OFF) {
    overheat_active = false;
  }

  bool relay_hum_on  = false;
  bool relay_fans_on = false;
  int  alert_code    = 0;
  int  buzzer_beeps  = 0;
  int  buzzer_dur    = 150;
  int  buzzer_freq   = 2000;
  const char* status_label = habitatClassName(final_cls);
  const char* info_oled    = "Kondisi Ideal";
  const char* info_blynk   = "Lingkungan kandang stabil";

  if (final_cls == CLASS_KERING) {
    relay_hum_on  = true;
    relay_fans_on = false;
    alert_code    = 1;
    buzzer_beeps  = 1;
    buzzer_dur    = 220;
    buzzer_freq   = 1500;
    info_oled     = "Humidifier Aktif";
    info_blynk    = "Substrat kering - Melembapkan kandang";
  } else if (final_cls == CLASS_BASAH) {
    relay_hum_on  = false;
    relay_fans_on = true;
    alert_code    = 2;
    buzzer_beeps  = 2;
    buzzer_dur    = 120;
    buzzer_freq   = 2200;
    info_oled     = "Sirkulasi Aktif";
    info_blynk    = "Substrat terlalu basah - Kipas sirkulasi menyala";
  }

  if (overheat_active) {
    if (final_cls == CLASS_KERING) {
      // pendinginan evaporatif saat kering + panas
      relay_hum_on = true;
      if (f.suhu_mean >= SUHU_DARURAT_PANAS) {
        relay_fans_on = true;
        status_label  = "Panas";
        info_oled     = "Panas+Kering: ALL";
        info_blynk    = "Peringatan: Suhu darurat (>35 C) & kering - Humidifier & kipas aktif";
      } else {
        relay_fans_on = false;
        status_label  = "Kering";
        info_oled     = "Kering+Hangat->Hum";
        info_blynk    = "Substrat kering & suhu tinggi - Humidifier mendinginkan";
      }
      alert_code   = 3;
      buzzer_beeps = 2;
      buzzer_dur   = 100;
      buzzer_freq  = 2400;
    } else {
      relay_hum_on  = false;
      relay_fans_on = true;
      status_label  = (final_cls == CLASS_BASAH) ? "Basah" : "Panas";
      alert_code    = 3;
      buzzer_beeps  = 3;
      buzzer_dur    = 80;
      buzzer_freq   = 2800;
      info_oled     = "Suhu Terlalu Panas";
      info_blynk    = "Peringatan: Suhu di atas 33.5 C, pendinginan aktif";
    }
  } else if (f.suhu_mean < SUHU_MIN_AMAN) {
    relay_fans_on = false;
    status_label  = "Dingin";
    alert_code    = 4;
    buzzer_beeps  = 3;
    buzzer_dur    = 80;
    buzzer_freq   = 1200;
    info_oled     = "Suhu Terlalu Dingin";
    info_blynk    = "Peringatan: Suhu di bawah 21 C, kipas dimatikan";
  } else if (final_cls == CLASS_IDEAL && f.rh_mean < RH_MIN_EKSTREM) {
    relay_hum_on = true;
    status_label = "Kering";
    info_oled    = "Udara Kering -> Hum";
    info_blynk   = "Udara kering (<35%) - Humidifier membantu";
  }

  currentState.relay_hum_on  = relay_hum_on;
  currentState.relay_fans_on = relay_fans_on;
  currentState.status_label  = status_label;
  currentState.info_oled     = info_oled;
  currentState.info_blynk    = info_blynk;

  terapkanRelayFisik();
  tampilkanOled(currentState);
  kirimDataKeBlynk();

  unsigned long now = millis();
  if (buzzer_beeps > 0) {
    if (alert_code != last_alert_code || (now - last_buzzer_ms >= BUZZER_REPEAT_MS)) {
      bunyiBuzzerPola(buzzer_beeps, buzzer_dur, buzzer_freq);
      last_buzzer_ms = now;
    }
  }
  last_alert_code = alert_code;

  Serial.printf("   -> AKTUATOR | Status:%s%s | Hum(D25):%s | Kipas(D26):%s | Blynk:%s | [%s]\n",
                status_label,
                guardrail_used ? " (Guardrail)" : "",
                relay_hum_on ? "ON " : "OFF",
                relay_fans_on ? "ON " : "OFF",
                Blynk.connected() ? "ONLINE" : "OFFLINE",
                info_blynk);
}

void setup() {
  Serial.begin(115200);
  delay(400);

  currentState.relay_hum_on  = false;
  currentState.relay_fans_on = false;
  terapkanRelayFisik();

  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);

  analogReadResolution(10);
  analogSetPinAttenuation(PIN_SOIL_ADC, ADC_11db);

  dht.begin();

  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  if (display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    oled_ready = true;
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 14);
    display.println("HABITAT REPTIL");
    display.setCursor(0, 30);
    display.println("Menyambung Wi-Fi...");
    display.setCursor(0, 44);
    display.println("Menyiapkan sensor...");
    display.display();
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Blynk.config(BLYNK_AUTH_TOKEN, "sgp1.blynk.cloud", 80);

  bunyiBuzzerPola(1, 100, 1800);

  Serial.println("=================================================================");
  Serial.println("SMART HABITAT REPTIL - AI ON-DEVICE + GUARDRAIL + BLYNK IOT");
  Serial.println("Serial Tes: '0'=All OFF | '1'=Hum ON | '2'=Kipas ON | 'a'=Auto");
  Serial.println("=================================================================");
}

void loop() {
  kelolaKoneksiBlynk();
  cekPerintahSerial();

  unsigned long now = millis();
  if (now - last_sample_ms < SAMPLE_INTERVAL_MS) return;
  last_sample_ms = now;

  float suhu = 0.0f, rh = 0.0f, adc_esp = 0.0f, adc_ai = 0.0f;
  if (!bacaSensorValid(suhu, rh, adc_esp, adc_ai)) {
    if (!manual_override) {
      currentState.relay_hum_on = false;
      terapkanRelayFisik();
    }
    return;
  }

  pushWindowSample(suhu, rh, adc_ai);
  if (buf_count < 3) {
    Serial.printf("[INIT %d/3] T=%.1fC | RH=%.1f%% | ADC_ESP=%.0f -> ADC_AI=%.0f\n",
                  buf_count, suhu, rh, adc_esp, adc_ai);
    return;
  }

  SensorFeatures feat = extractWindowFeatures(suhu_buf, rh_buf, sub_buf);

  float confidence = 1.0f;
  int pred_cls = CLASS_IDEAL;
#if USE_RANDOM_FOREST
  pred_cls = predictHabitatRandomForest(feat, &confidence);
#else
  pred_cls = predictHabitatDecisionTree(feat);
#endif

  Serial.printf("[ENV] T=%.1fC RH=%.1f%% | Sub=%.0f%% (ESP:%.0f->AI:%.0f) | VPD=%.2f => AI:%s (%.0f%%)\n",
                feat.suhu_mean,
                feat.rh_mean,
                feat.substrat_pct_mean,
                adc_esp,
                feat.substrat_raw_mean,
                feat.vpd_kpa,
                habitatClassName(pred_cls),
                confidence * 100.0f);

  prosesKeputusan(pred_cls, confidence, feat, adc_esp);
}
