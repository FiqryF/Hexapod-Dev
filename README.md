# HEXAPOD — Hardware Diagnostic System

Firmware ESP32-S3 dan dashboard satu halaman untuk pengujian elektronik serta tiga joint Front Left. Firmware melayani dashboard di port 80 dan video MJPEG di port 81 pada jaringan Wi-Fi lokal.

## Diagnostik lewat Serial Monitor

Profil default `esp32s3_n16r8_serial` memakai USB–UART tanpa konfigurasi Wi-Fi. Jalankan `pio run` untuk build. Setelah upload firmware disetujui, gunakan perintah berikut pada port CH343 yang terdeteksi. Profil serial memakai nada uji internal sehingga tidak memerlukan upload LittleFS.

```powershell
pio run -e esp32s3_n16r8_serial -t upload --upload-port COM8
pio device monitor -e esp32s3_n16r8_serial --port COM8 --baud 115200
```

Ketik perintah dan tekan Enter. Pemeriksaan periferal tetap memerlukan pinout dan suplai yang terverifikasi pada [hardware.h](include/config/hardware.h).

| Perintah | Hasil |
| --- | --- |
| `status` | Flash, PSRAM, heap, audit konflik GPIO, dan status komponen |
| `scan` lalu `watch` | Alamat I²C, status kedua PCA9685, data MPU6050 dan jarak ToF. Ketik `watch` lagi untuk berhenti |
| `camera` | Probe sensor, ambil satu frame JPEG, lalu tampilkan ID, resolusi, ukuran, atau kode error |
| `mic` / `mic floor` | Mulai pengukuran level ADC atau kalibrasi noise floor. Gunakan `watch` untuk melihat perubahan level |
| `speaker` | Nada uji singkat melalui MAX98357A. Konfirmasi suara pada speaker secara langsung |
| `servo coxa confirm`, `servo femur confirm`, `servo tibia confirm` | Uji satu joint Front Left setelah suplai, OE, posisi mekanik, dan kalibrasi dikonfirmasi |
| `servo leg confirm` / `stop` | Uji tiga joint Front Left bersama setelah setiap joint diuji atau hentikan keluaran |

Isi kalibrasi Front Left di `hardware.h` berdasarkan unit yang telah diperiksa. Perintah servo menjalankan satu siklus hingga +3° dari netral sesuai batas kalibrasi lalu kembali ke netral dan menonaktifkan OE. Lease hardware tetap membatasi durasi keluaran. Log mengonfirmasi eksekusi PWM, sedangkan gerakan fisik diperiksa secara visual. Lima kaki lain tetap disabled. Ukur regulator dan jalur kuasa secara manual. Pertahankan LiPo terlepas saat ESP32 masih diberi daya USB sampai proteksi dan skema daya diverifikasi. [Prosedur wiring dan OE](docs/WIRING.md)

## Persiapan dan build

Buka workspace di VS Code dengan ekstensi PlatformIO IDE. Untuk dashboard web, pilih environment `esp32s3_n16r8`. Isi header lokal `include/config/wifi.local.h` dengan jaringan 2,4 GHz yang dapat dijangkau laptop dan board. Git mengabaikan file ini.

```cpp
#pragma once
constexpr char wifiSsid[] = "SSID_LOKAL";
constexpr char wifiPassword[] = "PASSWORD_WIFI";
```

Pemetaan kandidat dan sakelar konfirmasi periferal berada di `include/config/hardware.h`. Aktifkan hanya grup yang pin dan catu logikanya sudah diverifikasi. Prosedur commissioning tercatat di [WIRING.md](docs/WIRING.md).

```powershell
pio device list
pio run -e esp32s3_n16r8
pio run -e esp32s3_n16r8 -t buildfs
```

Jika `pio` di luar terminal PlatformIO belum ada di PATH, jalankan `& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run`. Bila esptool gagal mengimpor `intelhex`, gunakan Python PlatformIO untuk memasangnya, misalnya `& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" -m pip install intelhex==2.3.0`.

## Setelah upload disetujui

Untuk tahap USB-only, pertahankan LiPo terputus dan OUT+ XL4015 dilepas sebagaimana kondisi bench yang dilaporkan. Pastikan periferal yang belum memiliki suplai terverifikasi tetap dinonaktifkan pada konfigurasi. Tutup monitor sebelum upload dan cocokkan kembali port CH343 jika berpindah.

```powershell
pio run -e esp32s3_n16r8 -t upload --upload-port COM8
pio run -e esp32s3_n16r8 -t uploadfs --upload-port COM8
pio device monitor --port COM8 --baud 115200
```

Gunakan IP dan control key yang dicetak UART0 saat boot. Jika log boot terlewat, tekan RESET pada board saat monitor terbuka setelah memastikan catu servo terisolasi. Buka `http://<IP-ESP32>/` dan masukkan key di kolom **Control key**. Key berubah saat reset. HTTP dan video ditujukan untuk jaringan bench tepercaya. Jalankan **Run all safe diagnostics** untuk ESP32 dan periferal yang sudah dikonfirmasi. **Start stream**, **Test speaker**, dan kontrol servo menggunakan perintah eksplisit.

Status PCA menunjukkan ACK pada alamat yang diminta. Status speaker menunjukkan pengiriman digital melalui I2S. Verifikasi sinyal PWM dan suara fisik secara manual. Status regulator, LiPo, kabel, sekring, dan kapasitor memerlukan pengukuran manual.

## Pengenalan “Hi” secara offline

Di workspace Windows ini Vosk 0.3.45 dan model Inggris kecil sudah tersedia di `.venv`. Pada mesin baru, pasang `vosk==0.3.45` di virtual environment Python dan ekstrak `vosk-model-small-en-us-0.15`. [Model resmi Vosk](https://alphacephei.com/vosk/models)

```powershell
.venv\Scripts\python.exe tools/voice_bridge.py --model .venv/vosk-model-small-en-us-0.15 --url http://<IP-ESP32>
```

Ganti placeholder IP, masukkan key saat diminta, lalu pilih **Listen for “Hi”** pada dashboard. Ucapkan “Hi” selama jendela rekaman dua detik. ESP32 merekam dari mikrofon hexapod. Laptop mengenali kata menggunakan model lokal dan mengirim hasilnya ke ESP32. Hasil yang cocok memicu audio “Halo” dari LittleFS ke MAX98357A jika amplifier sudah dikonfirmasi dan tersedia. Kontrol **Download WAV** menyimpan sampel mikrofon untuk diagnosis.

## API dan laporan

`GET /api/status` mengembalikan telemetri JSON. `POST /api/action` menerima parameter form `command` dan argumennya. `GET /api/recording?id=…` memberikan WAV rekaman terbaru. Aksi dan unduhan WAV memakai header `X-Hexapod-Key`. `GET :81/stream` dan `GET :81/capture` menyediakan video dan JPEG saat kamera diaktifkan. Kamera melayani satu klien video. Dashboard melepas stream sementara saat mengambil foto.

Inventaris, kondisi suplai yang dilaporkan, dan library firmware tercatat di [HARDWARE.md](docs/HARDWARE.md). Hasil software dan status hardware tercatat di [TEST_REPORT.md](docs/TEST_REPORT.md).
