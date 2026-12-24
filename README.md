# Hexapod 18 DOF

Firmware C++ untuk ESP32-S3 N16R8. Phase 1 menyediakan proyek PlatformIO dan diagnostik memori melalui USB serial. Firmware mencetak laporan setiap lima detik dan tidak menginisialisasi servo, PWM, sensor, kamera, atau audio.

## Build di Visual Studio Code

1. Buka folder proyek di VS Code dan gunakan ekstensi **PlatformIO IDE**.
2. Pilih **PlatformIO → Project Tasks → esp32s3_n16r8 → General → Build**. PlatformIO menyiapkan paket yang diperlukan saat build pertama.
3. Terminal PlatformIO juga menerima perintah berikut.

```powershell
pio run
pio device list
```

Jika `pio` belum ada di PATH PowerShell biasa dan ekstensi memakai lokasi default Windows, jalankan `& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run`. Buka folder yang berisi `platformio.ini` sebagai root workspace.

Jika esptool 4.9.0 melaporkan `No module named 'intelhex'` pada instalasi baru, pasang `intelhex==2.3.0` di environment Python yang menjalankan PlatformIO. Untuk lokasi default ekstensi Windows, jalankan `& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" -m pip install intelhex==2.3.0`.

## Verifikasi serial setelah persetujuan upload

Konfirmasi model board, jalur USB, dan port COM dengan membandingkan `pio device list` sebelum dan sesudah menyambungkan board. Gunakan kabel data dan konektor USB native ESP32-S3 sesuai skematik board. Profil ini merutekan `Serial` ke USB Serial/JTAG. Jika board hanya menyediakan bridge USB–UART, konfirmasi jalurnya dan sesuaikan profil serial terlebih dahulu.

Setelah firmware diunggah dengan persetujuan, buka monitor menggunakan `pio device monitor --port <COM_TERKONFIRMASI> --baud 115200`. Ganti placeholder dengan port yang teridentifikasi. Laporan yang diharapkan berisi model dan revisi chip, versi Arduino-ESP32, ESP-IDF dan GCC, Flash 16.777.216 byte, PSRAM 8.388.608 byte, serta free heap internal dan PSRAM. Nilai heap dapat berubah saat runtime.

## Struktur dan dokumentasi

- `include/config/` menampung parameter diagnostik dan menjadi lokasi konfigurasi pin setelah pemetaan disetujui.
- `include/` dan `src/` memasangkan header dan implementasi modul driver, locomotion, sensor, audio, vision, dan communication.
- `lib/` disiapkan untuk library internal dan `test/` untuk pengujian PlatformIO.
- [HARDWARE.md](docs/HARDWARE.md) mencatat inventaris dan dependensi.
- [WIRING.md](docs/WIRING.md) mencatat pemetaan dan pemeriksaan suplai yang masih diperlukan.
- [DEVELOPMENT_STATUS.md](docs/DEVELOPMENT_STATUS.md) mencatat hasil verifikasi Phase 1.
