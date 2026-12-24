# Pemetaan dan validasi wiring

Semua sambungan periferal masih menunggu identifikasi board, skematik, serta pemeriksaan level logika. Simpan pemetaan yang disetujui di `include/config/`.

| Antarmuka | Yang perlu dikonfirmasi |
| --- | --- |
| USB dan UART | Konektor USB native atau bridge USB–UART serta port COM. Cadangkan GPIO19 (D−) dan GPIO20 (D+) untuk USB native. Cek jalur UART sesuai skematik carrier. |
| Flash dan PSRAM | Keluarkan GPIO26–32 dari kandidat pin karena bus memori SPI0/1. Cadangkan GPIO33–37 untuk Octal PSRAM N16R8. Tinjau fungsi strap GPIO0, GPIO3, GPIO45, dan GPIO46 saat reset. |
| I²C | Pilih SDA/SCL setelah audit pin. Periksa pull-up, level logika, dan alamat masing-masing PCA9685, MPU6050, serta ToF. |
| Servo | Cocokkan kanal PCA9685 dengan setiap joint. Rencanakan kondisi keluaran disable saat reset melalui OE dan catu servo yang dapat diisolasi, sesuai skematik breakout. |
| Audio | Konfirmasi sinyal BCLK, LRCLK, DIN amplifier, serta input ADC dan rentang tegangan mikrofon analog. |
| Kamera | Verifikasi topologi, sensor, pin data/clock/kontrol serta konflik pin board sebelum mengalokasikan GPIO. |

Rujukan pin. [Panduan GPIO ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/peripherals/gpio.html) · [Panduan DevKitC-1 v1.1](https://documentation.espressif.com/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html)

## Sebelum memberi daya

1. Untuk diagnostik Phase 1, gunakan board terisolasi melalui USB dengan LiPo, periferal, dan catu servo terlepas.
2. Sebelum integrasi, validasi polaritas, isolasi jalur daya, ground referensi, tegangan keluaran regulator, dan kemungkinan backfeed dari USB. Gunakan batas masukan masing-masing modul untuk seluruh rentang tegangan baterai.
3. Ukur beban dan transien. Konfirmasi kapasitas regulator, konektor dan kabel, rating sekring, serta rating tegangan dan polaritas kapasitor. Tunda pemberian daya servo sampai wiring dan kalibrasi disetujui.
