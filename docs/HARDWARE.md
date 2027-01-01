# Inventaris hardware

Unit bench dilaporkan memiliki carrier ESP32-S3-WROOM-1 N16R8 CAM dan satu kaki Front Left dengan tiga MG90S yang terhubung. Windows dan PlatformIO mendeteksi bridge USB–UART CH343 di COM8. Label, revisi, wiring dan kondisi kelistrikan unit fisik masih memerlukan verifikasi.

| Jumlah | Komponen | Detail untuk dikonfirmasi |
| ---: | --- | --- |
| 1 | ESP32-S3 N16R8 | Model carrier, revisi, label modul dan tipe konektor USB |
| 18 | Servo MG90S | Tiga terhubung pada Front Left sesuai laporan. Ukur suplai, arus dan rentang mekanis |
| 2 | PCA9685 | Varian breakout, strap alamat, pull-up dan akses pin OE |
| 1 | MPU6050 | Varian breakout, level logika dan strap alamat |
| 1 | VL53L0X atau VL53L1X | Cocokkan SKU atau label breakout dengan dokumentasi penjual atau produsen sebelum memilih library |
| 1 | MAX98357A I2S Amplifier | Varian breakout, suplai dan pengaturan gain |
| 1 | Mikrofon analog | Tegangan suplai, bias dan rentang keluaran |
| 1 | Mini speaker | Impedansi dan daya nominal |
| 1 | Kamera RHYX M21-45 | Sensor gambar, pin FPC dan revisi PCB |
| 6 | SY8205 | 5 V sesuai laporan. Verifikasi batas masukan, arus dan suhu |
| 1 | XL4015 | 5,0 V terukur sesuai laporan. Kabel OUT+ dilepas selama development dan upload |
| 1 | MP1584 | 3,33 V terukur sesuai laporan. Verifikasi level logika dan beban |
| 1 | LiPo SMC 3S 11,1 V 2200 mAh 80C | Kondisi pack dan konektor. LiPo dilepas selama development dan upload |
| 1 | Fuse 7,5 A | Tipe, rating DC dan karakteristik waktu-arus |
| 2 | Kapasitor 1000 µF 16 V | Belum dipasang sesuai laporan. Verifikasi polaritas dan penempatan |
| 2 | Resistor 10 kΩ dan 4,7 kΩ | Konfirmasi peran dan koneksi pada skematik aktual |

## Profil build

`esp32-s3-devkitc-1` dipakai sebagai basis generik PlatformIO. Profil proyek menetapkan Flash Quad SPI 16 MiB dan Octal PSRAM 8 MiB melalui `qio_opi`, partisi `default_16MB.csv`, serta batas 6.553.600 byte per slot aplikasi. Konfigurasi mengikuti target N16R8. Identitas unit fisik dan ukuran memori aktual menunggu verifikasi. [Datasheet modul ESP32-S3-WROOM-1/1U](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf) · [Panduan DevKitC-1 v1.1](https://documentation.espressif.com/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html)

## Dependensi diagnostik

Firmware memakai Arduino-ESP32 2.0.17. Kedua driver ToF terpasang dan dibangun. Firmware membaca register identitas pada alamat 0x29 sebelum memilih salah satu driver, sehingga label model pada dashboard berasal dari probe aktual. PCA9685 dan MPU6050 memakai operasi register terbatas melalui Wire. Kamera, I2S, Wi-Fi, LittleFS dan HTTP memakai framework atau SDK bawaan.

| Fungsi | Paket atau API | Dasar kompatibilitas |
| --- | --- | --- |
| PCA9685 | `Wire.h` dan operasi register | Set prescale 50 Hz, konfigurasi OE dan FULL_OFF. [Datasheet NXP](https://www.nxp.com/docs/en/data-sheet/PCA9685.pdf) |
| MPU6050 | `Wire.h` dan operasi register | WHO_AM_I, data burst, offset dan tilt statis. [Register map TDK](https://invensense.tdk.com/wp-content/uploads/2015/02/MPU-6000-Register-Map1.pdf) |
| VL53L0X | `pololu/VL53L0X@1.3.1` | Library Arduino I²C untuk sensor VL53L0X melalui `Wire`. [PlatformIO Registry](https://registry.platformio.org/libraries/pololu/VL53L0X) |
| VL53L1X | `pololu/VL53L1X@1.3.1` | Library Arduino I²C untuk sensor VL53L1X melalui `Wire`. [PlatformIO Registry](https://registry.platformio.org/libraries/pololu/VL53L1X) · [Repositori Pololu](https://github.com/pololu/vl53l1x-arduino) |
| I2S Audio | `driver/i2s.h` | Driver SDK ESP-IDF 4.4 yang dibundel dengan Arduino-ESP32 2.0.17. [API I2S ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/peripherals/i2s.html) |
| Kamera | `esp_camera.h` | SDK Arduino-ESP32 sudah membawa komponen `esp32-camera`. Dukungan sensor dan pin bergantung pada modul yang dipilih. [Driver Espressif](https://github.com/espressif/esp32-camera) |
| Wi-Fi dan Bluetooth LE | `WiFi.h`, `BLEDevice.h` | Library Arduino-ESP32. ESP32-S3 mendukung Bluetooth LE. [Arduino-ESP32 2.0.17](https://github.com/espressif/arduino-esp32/tree/2.0.17/libraries) · [Datasheet modul](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf) |
| I²C | `Wire.h` | Library `Wire` sudah termasuk dalam Arduino-ESP32. [Arduino-ESP32 2.0.17](https://github.com/espressif/arduino-esp32/tree/2.0.17/libraries/Wire) |
| Pengenalan kata di laptop | `vosk==0.3.45` dan model `vosk-model-small-en-us-0.15` | Pengenalan kata dari WAV mono yang direkam ESP32, dengan resampling ke 16 kHz bila perlu. [Model resmi Vosk](https://alphacephei.com/vosk/models) |
