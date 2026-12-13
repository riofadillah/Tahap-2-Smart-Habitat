# Smart Habitat Reptil - Firmware Final (Tahap 2)

Firmware ESP32 DevKit V1 untuk kendali iklim mikro kandang reptil (*Blue-Tongue Skink*). Menjalankan inferensi AI *on-device* (Random Forest 15 pohon / opsi Decision Tree), proteksi suhu berhisteresis, kendali relay aktuator 5V DC, tampilan OLED 0,96", dan monitoring/kontrol lewat Blynk.

## Isi Repo

- `smartHabitat.ino` — firmware utama ESP32 (interval baca 3 detik, sliding window `W = 3`, proteksi suhu/substrat, OLED, Blynk IoT, dan kontrol manual).
- `model_habitat_reptil.h` — header model AI hasil export `01_train_evaluate.py` beserta ekstraksi fitur dan rumus VPD Tetens.

## Pin ESP32

| Komponen | Pin ESP32 | Keterangan |
| :--- | :--- | :--- |
| DHT22 | GPIO 4 | Suhu & RH udara |
| Capacitive Soil Moisture v2.0 | GPIO 34 | ADC 10-bit (`ADC_11db`), rata-rata 10 sampel |
| Relay 1 (Humidifier + Kipas Embun) | GPIO 25 | Active-LOW, High-Z saat OFF |
| Relay 2 (2 Kipas Exhaust) | GPIO 26 | Active-LOW, High-Z saat OFF |
| Passive Buzzer | GPIO 27 | Pola nada via `tone()` |
| OLED 0,96" SSD1306 (I2C `0x3C`) | GPIO 21 (SDA), GPIO 22 (SCL) | 128×64 |

## Library Arduino IDE

- Board: `ESP32 Dev Module`
- `Blynk` (`BlynkSimpleEsp32.h`)
- `DHT sensor library` (Adafruit)
- `Adafruit GFX Library`
- `Adafruit SSD1306`

## Cara Pakai

1. Simpan `smartHabitat.ino` dan `model_habitat_reptil.h` di folder yang sama (`smartHabitat/`).
2. Sesuaikan `WIFI_SSID`, `WIFI_PASS`, dan kredensial Blynk di bagian atas `smartHabitat.ino`.
3. Pilih model lewat `#define USE_RANDOM_FOREST 1` (`1` = Random Forest, `0` = Decision Tree), lalu upload ke ESP32.
4. Pantau log lewat Serial Monitor (`115200` bps). Perintah tes manual via Serial:
   - `0` — semua relay OFF (masuk mode manual)
   - `1` — Humidifier ON (mode manual)
   - `2` — Kipas Exhaust ON (mode manual)
   - `a` — kembali ke mode otomatis

## Mapping Virtual Pin Blynk

- `V0`: Suhu (°C)
- `V1`: Kelembapan udara (%RH)
- `V2`: Kelembapan substrat (%)
- `V3`: VPD (kPa)
- `V4`: Status kondisi (`Basah` / `Ideal` / `Kering` / `Panas` / `Dingin`)
- `V5`: Keterangan aksi sistem
- `V6`: Status / kontrol Humidifier (`0`/`1`, kontrol aktif saat mode manual)
- `V7`: Status / kontrol Kipas Exhaust (`0`/`1`, kontrol aktif saat mode manual)
- `V8`: Switch mode (`0` = Otomatis, `1` = Manual)
- `V9`: Nilai ADC substrat terpetakan
