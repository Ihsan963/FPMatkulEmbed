# Termometer Hemat Daya ESP32-S3 (Deep-Sleep & Light-Sleep)

Laporan Tugas Final Mata Kuliah Sistem Tertanam — Alternatif E

| Identitas | Keterangan |
| :--- | :--- |
| **Nama** | Ilan Hawwari Prasojo |
| **NRP** | 5024241039 |
| **Board** | ESP32-S3 Dev Module (Arduino-ESP32 Core 3.x) |
| **Sensor & Display** | DS18B20 + OLED SSD1306 128×64 (I2C) |

---

## 1. Gambaran Umum

Proyek ini berupa termometer digital berbasis ESP32-S3 yang hanya aktif saat tombol ditekan. Begitu selesai menampilkan suhu di layar OLED, layar langsung dimatikan dan mikrokontroler masuk ke mode **deep-sleep** supaya konsumsi dayanya sangat rendah.

Saat sedang mengukur suhu pun, CPU tidak dibiarkan menunggu kosong selama sensor melakukan konversi data. ESP32-S3 dialihkan sebentar ke mode **light-sleep** selama 800 ms, lalu bangun kembali untuk mengambil hasil pembacaan dan menampilkannya ke layar.

---

## 2. Komponen & Rangkaian

### Daftar Komponen
- 1× ESP32-S3 Dev Module
- 1× Sensor Suhu DS18B20
- 1× Resistor 4,7 kΩ (pull-up jalur data DS18B20)
- 1× Layar OLED SSD1306 128×64 I2C (alamat `0x3C`)
- 1× Push Button
- Kabel jumper & breadboard

### Konfigurasi Pin (Wiring)

| Komponen | Pin Komponen | Pin ESP32-S3 | Keterangan |
| :--- | :--- | :--- | :--- |
| **Push Button** | Kaki 1 | `GPIO 4` | Menggunakan pull-up internal (`INPUT_PULLUP` & RTC pull-up) |
| **Push Button** | Kaki 2 | `GND` | Menarik `GPIO 4` ke `LOW` saat ditekan |
| **DS18B20** | `VCC` | `3V3` | Catu daya 3,3 V |
| **DS18B20** | `GND` | `GND` | Ground |
| **DS18B20** | `DATA` | `GPIO 5` | Dipasang resistor pull-up 4,7 kΩ ke `3V3` |
| **OLED SSD1306** | `VCC` | `3V3` | Catu daya 3,3 V |
| **OLED SSD1306** | `GND` | `GND` | Ground |
| **OLED SSD1306** | `SDA` | `GPIO 8` | Jalur data I2C |
| **OLED SSD1306** | `SCL` | `GPIO 9` | Jalur clock I2C |

### Skema Rangkaian (Cirkit Designer)

![Rangkaian Termometer ESP32-S3](docs/rangkaian-cirkit.png)

---

## 3. Cara Kerja Sistem

Alur kerja alat berjalan berulang dalam satu siklus setiap kali tombol ditekan:

1. **Kondisi Awal (Deep-Sleep)**  
   Layar OLED dalam keadaan mati dan ESP32-S3 tidur nyenyak menunggu sinyal bangun dari tombol pada `GPIO 4`.
2. **Tombol Ditekan (Wake-Up EXT0)**  
   Saat push button ditekan, `GPIO 4` terhubung ke `GND` (berlogika `LOW`). Sinyal ini memicu wake-up eksternal (`EXT0`) sehingga ESP32-S3 menyala dan mulai menjalankan `setup()` dari awal.
3. **Inisialisasi & Pesan Awal**  
   Nilai `bootCount` bertambah 1, pin tombol dikembalikan ke mode digital biasa, lalu komunikasi I2C dan OLED diinisialisasi. Layar menampilkan tulisan `"Mengukur suhu..."`.
4. **Permintaan Suhu & Light-Sleep**  
   ESP32-S3 mengirim perintah pembacaan suhu ke DS18B20 secara non-blocking (`setWaitForConversion(false)`), lalu masuk ke **light-sleep** selama 800 ms sambil menunggu konversi selesai.
5. **Menampilkan Suhu**  
   Setelah timer light-sleep selesai, ESP32-S3 langsung membaca hasil suhu dari DS18B20 dan menampilkannya di layar OLED selama 5 detik (`SHOW_MS = 5000`). Jika sensor terlepas atau kabel bermasalah, layar menampilkan `"Sensor?"`.
6. **Cetak Ringkasan ke Serial**  
   Sebelum tidur lagi, program mencetak nomor boot dan suhu terbaca ke Serial Monitor. Cara ini dipakai karena port USB native pada ESP32-S3 sempat terputus saat bangun dari sleep, sehingga teks di akhir siklus lebih aman terbaca.
7. **Matikan Layar & Kembali ke Deep-Sleep**  
   Panel OLED dimatikan lewat perintah `SSD1306_DISPLAYOFF`, program memastikan tombol sudah dilepas terlebih dahulu, lalu ESP32-S3 kembali masuk ke **deep-sleep**.

---

## 4. Cara Kerja Mode Sleep

### A. Deep-Sleep
Mode **deep-sleep** mematikan CPU, sebagian besar RAM, serta periferal utama, dan hanya menyisakan domain RTC agar konsumsi arus turun drastis.

- **Sumber Wake-Up (`EXT0`)**: Program memakai `esp_sleep_enable_ext0_wakeup(PIN_BUTTON, 0)` pada `GPIO 4`. Pin ini dipilih karena termasuk pin RTC (GPIO 0–21 pada ESP32-S3). Angka `0` berarti sistem akan bangun ketika pin bernilai `LOW` (tombol ditekan).
- **Menjaga Level Pin saat Tidur**: Fungsi `rtc_gpio_pullup_en(PIN_BUTTON)` mengaktifkan resistor pull-up RTC agar `GPIO 4` tetap stabil di `HIGH` selama tidur dan tidak salah terpicu oleh noise. Saat bangun, `rtc_gpio_deinit(PIN_BUTTON)` dipanggil agar pin kembali berfungsi sebagai GPIO digital biasa.
- **Menghindari Bangun Berulang**: Sebelum masuk deep-sleep, fungsi `waitButtonRelease()` menahan program sampai tombol benar-benar dilepas (ditambah debounce 50 ms). Tanpa langkah ini, jika pengguna masih menahan tombol saat `esp_deep_sleep_start()` dipanggil, `GPIO 4` yang masih `LOW` akan langsung membangunkan ESP32-S3 lagi.
- **Penyimpanan Data di RTC Memory**: Variabel `bootCount` diberi atribut `RTC_DATA_ATTR` supaya nilainya disimpan di memori RTC dan tidak hilang walaupun CPU mengalami reset setiap kali bangun dari deep-sleep.
- **Mengapa `loop()` Kosong**: Setiap kali bangun dari deep-sleep, ESP32-S3 selalu memulai eksekusi dari `setup()`. Karena ujung `setup()` langsung memanggil `goDeepSleep()`, fungsi `loop()` tidak pernah tercapai.

### B. Light-Sleep
Mode **light-sleep** menghentikan clock CPU untuk sementara, tetapi isi RAM dan status program tetap dipertahankan. Saat bangun, eksekusi langsung berlanjut ke baris kode berikutnya tanpa reboot.

- **Alasan Pemakaian**: Pada resolusi 12-bit, sensor DS18B20 membutuhkan waktu sekitar 750 ms untuk menyelesaikan konversi suhu. Jika menggunakan `delay()` atau mode blocking bawaan library, CPU hanya diam menghabiskan daya.
- **Implementasi**: Program memanggil `sensors.setWaitForConversion(false)` lalu `sensors.requestTemperatures()`, kemudian langsung tidur dengan `lightSleepMs(800)` menggunakan `esp_sleep_enable_timer_wakeup()` dan `esp_light_sleep_start()`. Margin 800 ms (50 ms lebih lama dari 750 ms) memastikan data suhu sudah siap ketika CPU bangun.

### Perbandingan Singkat

| Aspek | Light-Sleep | Deep-Sleep |
| :--- | :--- | :--- |
| **Dipakai saat** | Menunggu konversi suhu DS18B20 (800 ms) | Idle menunggu tombol ditekan kembali |
| **Sumber bangun** | Timer internal (800 ms) | Eksternal `EXT0` pada `GPIO 4` (`LOW`) |
| **Status RAM & program** | Tetap tersimpan, lanjut ke baris berikutnya | Reset (kecuali variabel `RTC_DATA_ATTR`), mulai dari `setup()` |
| **Layar OLED** | Menyala menampilkan `"Mengukur suhu..."` | Dimatikan (`SSD1306_DISPLAYOFF`) |

---

## 5. Cara Kerja Sensor Temperatur DS18B20

DS18B20 adalah sensor suhu digital yang berkomunikasi lewat protokol **1-Wire**, sehingga hanya membutuhkan satu jalur data (`GPIO 5`) di luar jalur daya `3V3` dan `GND`.

- **Resistor Pull-Up 4,7 kΩ**: Jalur 1-Wire bekerja dengan sistem open-drain. Resistor 4,7 kΩ antara pin `DATA` dan `3V3` wajib dipasang agar garis data kembali ke kondisi `HIGH` saat tidak ada perangkat yang menariknya ke `LOW`.
- **Resolusi 12-Bit**: Diatur melalui `sensors.setResolution(12)`, yang memberikan ketelitian hingga 0,0625 °C dengan waktu konversi maksimal 750 ms.
- **Deteksi Kesalahan**: Jika sensor tidak terpasang atau resistor pull-up bermasalah, library `DallasTemperature` mengembalikan konstanta `DEVICE_DISCONNECTED_C` (-127 °C). Program mendeteksi nilai ini untuk menampilkan peringatan `"Sensor?"` di OLED dan pesan pengecekan di Serial Monitor.

---

## 6. Program Utama

File program tersedia di [`termometer_sleep.ino`](termometer_sleep.ino). Library yang digunakan: `Wire`, `OneWire`, `DallasTemperature`, `Adafruit GFX`, dan `Adafruit SSD1306`.

```cpp
#include <Wire.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "driver/rtc_io.h"
#include "esp_sleep.h"

#define PIN_BUTTON GPIO_NUM_4
#define PIN_DS18B20 5
#define PIN_SDA 8
#define PIN_SCL 9

#define OLED_W 128
#define OLED_H 64
#define OLED_ADDR 0x3C
Adafruit_SSD1306 display(OLED_W, OLED_H, &Wire, -1);

OneWire oneWire(PIN_DS18B20);
DallasTemperature sensors(&oneWire);

const uint32_t CONVERSION_MS = 800;
const uint32_t SHOW_MS = 5000;

RTC_DATA_ATTR uint32_t bootCount = 0;

void lightSleepMs(uint32_t ms) {
  Serial.flush();
  esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000ULL);
  esp_light_sleep_start();
}

void waitButtonRelease() {
  while (digitalRead(PIN_BUTTON) == LOW) {
    delay(10);
  }
  delay(50);
}

void goDeepSleep() {
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_sleep_enable_ext0_wakeup(PIN_BUTTON, 0);
  rtc_gpio_pullup_en(PIN_BUTTON);
  rtc_gpio_pulldown_dis(PIN_BUTTON);
  Serial.println("Masuk deep-sleep...");
  Serial.flush();
  esp_deep_sleep_start();
}

void setup() {
  Serial.begin(115200);
  delay(100);
  bootCount++;

  rtc_gpio_deinit(PIN_BUTTON);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  Serial.printf("\nBoot ke-%lu (cause: %d)\n", (unsigned long)bootCount, (int)cause);

  Wire.begin(PIN_SDA, PIN_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("OLED Disconnect.");
    waitButtonRelease();
    goDeepSleep();
  }
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("Mengukur suhu...");
  display.display();

  sensors.begin();
  sensors.setResolution(12);
  sensors.setWaitForConversion(false);
  sensors.requestTemperatures();
  lightSleepMs(CONVERSION_MS);
  float tempC = sensors.getTempCByIndex(0);

  display.clearDisplay();
  display.setCursor(0, 0);
  display.setTextSize(1);
  display.println("Suhu sekarang:");
  display.setTextSize(3);
  display.setCursor(0, 24);
  if (tempC == DEVICE_DISCONNECTED_C) {
    display.setTextSize(2);
    display.println("Sensor?");
  } else {
    display.printf("%.1f", tempC);
    display.setTextSize(2);
    display.print(" C");
  }
  display.display();
  delay(SHOW_MS);

  if (tempC == DEVICE_DISCONNECTED_C) {
    Serial.printf("Boot ke-%lu, sensor error\n", (unsigned long)bootCount);
  } else {
    Serial.printf("Boot ke-%lu, suhu: %.2f C\n", (unsigned long)bootCount, tempC);
  }

  display.ssd1306_command(SSD1306_DISPLAYOFF);

  waitButtonRelease();
  goDeepSleep();
}

void loop() {
}
```

---

## 7. Hasil Pengujian Serial Monitor

Pengujian dilakukan dengan menekan tombol beberapa kali secara bergantian, termasuk saat sensor diberi perubahan suhu. Hasil log pada Serial Monitor (baudrate `115200`) menunjukkan nilai `bootCount` terus bertambah di setiap siklus bangun dari deep-sleep:

![Hasil Serial Monitor](docs/serial-monitor.png)

Terlihat dari `Boot ke-3` hingga `Boot ke-8`, sistem selalu berhasil membaca suhu dari DS18B20 (termasuk penurunan suhu hingga `13.56 C` pada `Boot ke-4` dan kembali ke sekitar `19–20 C` pada pengujian berikutnya), lalu mencetak `"Masuk deep-sleep..."` sebelum tidur kembali.

---

## 8. Dokumentasi

> Tambahkan foto hasil perakitan fisik dan video demo di bagian ini.

### Foto Rangkaian Fisik
<!-- Simpan gambar di folder docs/ lalu ubah nama filenya jika diperlukan -->
![Foto Rangkaian Fisik](docs/rangkaian.jpg)

### Tampilan OLED Saat Pengukuran & Hasil Suhu
| Saat Mengukur (Light-Sleep) | Saat Menampilkan Suhu |
| :---: | :---: |
| ![OLED Mengukur](docs/oled-mengukur.jpg) | ![OLED Hasil Suhu](docs/oled-suhu.jpg) |

### Video Demo
- Tautan video demo: `(https://drive.google.com/file/d/1KElmgjZKfW0a3a-NSyzRSPPJBie1Cuuz/view?usp=drivesdk)`
