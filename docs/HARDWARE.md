# Inventaris hardware

Daftar ini mengikuti spesifikasi proyek. Model dan revisi komponen fisik masih perlu dicocokkan dengan label serta dokumentasi produsennya.

| Jumlah | Komponen | Detail untuk dikonfirmasi |
| ---: | --- | --- |
| 1 | ESP32-S3 N16R8 | Model carrier, revisi, label modul dan tipe konektor USB |
| 18 | Servo MG90S | Tegangan nominal, arus dan rentang mekanis unit yang tersedia |
| 2 | PCA9685 | Varian breakout, strap alamat, pull-up dan akses pin OE |
| 1 | MPU6050 | Varian breakout, level logika dan strap alamat |
| 1 | VL53L0X atau VL53L1X | Cocokkan SKU atau label breakout dengan dokumentasi penjual atau produsen sebelum memilih library |
| 1 | MAX98357A I2S Amplifier | Varian breakout, suplai dan pengaturan gain |
| 1 | Mikrofon analog | Tegangan suplai, bias dan rentang keluaran |
| 1 | Mini speaker | Impedansi dan daya nominal |
| 1 | Kamera ESP32-S3 | Model board, sensor gambar dan apakah kamera terhubung ke MCU utama atau memiliki MCU sendiri |
| 6 | SY8205 | Varian modul, spesifikasi masukan/keluaran dan batas termal |
| 1 | XL4015 | Varian modul, spesifikasi masukan/keluaran dan batas termal |
| 1 | MP1584 | Varian modul, spesifikasi masukan/keluaran dan batas termal |
| 1 | LiPo 3S 11,1 V 2200 mAh | Rating pelepasan, kondisi pack dan konektor |
| 1 | Fuse 7,5 A | Tipe, rating DC dan karakteristik waktu-arus |
| 2 | Kapasitor 1000 µF 16 V | Polaritas, toleransi dan penempatan pada rail yang disetujui |

## Profil build

`esp32-s3-devkitc-1` dipakai sebagai basis generik PlatformIO. Profil proyek menetapkan Flash Quad SPI 16 MiB dan Octal PSRAM 8 MiB melalui `qio_opi`, partisi `default_16MB.csv`, serta batas 6.553.600 byte per slot aplikasi. Konfigurasi mengikuti target N16R8. Identitas unit fisik dan ukuran memori aktual menunggu verifikasi. [Datasheet modul ESP32-S3-WROOM-1/1U](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf) · [Panduan DevKitC-1 v1.1](https://documentation.espressif.com/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html)

## Kandidat library

Phase 1 menggunakan Arduino-ESP32 2.0.17 dan tidak menambahkan `lib_deps`. Tabel mencatat kompatibilitas berdasarkan paket, API, dan framework. Library kandidat periferal akan diuji bersama driver dan hardware pada fase yang disetujui.

| Fungsi | Paket atau API | Dasar kompatibilitas |
| --- | --- | --- |
| PCA9685 | `adafruit/Adafruit PWM Servo Driver Library@3.0.3` | Arduino I²C melalui `Wire` dan Adafruit BusIO. [PlatformIO Registry](https://registry.platformio.org/libraries/adafruit/Adafruit%20PWM%20Servo%20Driver%20Library) |
| MPU6050 | `adafruit/Adafruit MPU6050@2.2.9` | Arduino I²C melalui BusIO, dengan Adafruit Unified Sensor di metadata paket. [PlatformIO Registry](https://registry.platformio.org/libraries/adafruit/Adafruit%20MPU6050) |
| VL53L0X | `pololu/VL53L0X@1.3.1` | Library Arduino I²C untuk sensor VL53L0X melalui `Wire`. [PlatformIO Registry](https://registry.platformio.org/libraries/pololu/VL53L0X) |
| VL53L1X | `pololu/VL53L1X@1.3.1` | Library Arduino I²C untuk sensor VL53L1X melalui `Wire`. [PlatformIO Registry](https://registry.platformio.org/libraries/pololu/VL53L1X) · [Repositori Pololu](https://github.com/pololu/vl53l1x-arduino) |
| I2S Audio | `driver/i2s.h` | Driver SDK ESP-IDF 4.4 yang dibundel dengan Arduino-ESP32 2.0.17. [API I2S ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/peripherals/i2s.html) |
| Kamera | `esp_camera.h` | SDK Arduino-ESP32 sudah membawa komponen `esp32-camera`. Dukungan sensor dan pin bergantung pada modul yang dipilih. [Driver Espressif](https://github.com/espressif/esp32-camera) |
| Wi-Fi dan Bluetooth LE | `WiFi.h`, `BLEDevice.h` | Library Arduino-ESP32. ESP32-S3 mendukung Bluetooth LE. [Arduino-ESP32 2.0.17](https://github.com/espressif/arduino-esp32/tree/2.0.17/libraries) · [Datasheet modul](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf) |
| I²C | `Wire.h` | Library `Wire` sudah termasuk dalam Arduino-ESP32. [Arduino-ESP32 2.0.17](https://github.com/espressif/arduino-esp32/tree/2.0.17/libraries/Wire) |
