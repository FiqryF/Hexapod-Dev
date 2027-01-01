# Laporan pengujian Hardware Diagnostic System V1.0

**PASS WITH NOTES — upload dan verifikasi USB selesai. Dashboard melalui Wi-Fi dan periferal menunggu commissioning.**

## Environment dan konfigurasi board

| Item | Hasil |
| --- | --- |
| Host | Windows x64, VS Code dan PlatformIO Core 6.2.0 |
| Port USB–UART | `COM8`, USB-Enhanced-SERIAL CH343, VID:PID `1A86:55D3` |
| Profil firmware | `esp32s3_n16r8` berdasarkan Espressif 32 6.12.0 dan Arduino-ESP32 2.0.17 |
| Memori target | Flash 16 MiB Quad SPI, PSRAM Octal 8 MiB melalui `qio_opi`, CPU 240 MHz |
| Serial | UART0 melalui CH343, esptool dan monitor 115200 baud |
| Toolchain | Xtensa GCC 8.4.0+2021r2-patch5, esptool 4.9.0, SCons 4.11.1, mklittlefs 2.3 |
| Library firmware | Pololu VL53L0X 1.3.1 dan VL53L1X 1.3.1. Wire, WiFi, WebServer, dan LittleFS versi internal 2.0.0. I2S, kamera dan server MJPEG dari SDK yang dibundel dengan framework |
| Pengenalan kata lokal | Vosk 0.3.45, `vosk-model-small-en-us-0.15` pada Python 3.13 |

`intelhex==2.3.0` dipasang di virtual environment PlatformIO untuk memperbaiki kegagalan esptool pada build awal.

## Validasi software

| Pemeriksaan | Hasil |
| --- | --- |
| `pio run` | Sukses. Tidak ada error atau warning compiler pada build final |
| Pemakaian slot aplikasi | 795.961 dari 6.553.600 byte (12,1%) |
| RAM internal statis | 46.048 dari 327.680 byte (14,1%) |
| `pio run -t buildfs` | Sukses. Image LittleFS 3.538.944 byte memuat HTML, CSS, JavaScript dan `halo.pcm` |
| Pemeriksaan servo dan GPIO | GCC host menjalankan tes C++ untuk batas pulse dan sudut, arah, netral, pin reservasi dan konfigurasi OE awal |
| Dashboard | Edge memverifikasi render desktop dan lebar ponsel, permintaan diagnostik, arm, lease, move, stop dan koneksi terputus dengan API fixture lokal |
| Audio offline | Vosk mengenali klip sintetis “Hi” 8 kHz dan menolak klip sintetis pembanding. Firmware memuat ucapan sintetis “Halo” sebagai PCM mono 16 kHz untuk MAX98357A |
| Pemeriksaan sumber | JavaScript dan Python lolos pemeriksaan sintaks. Git diff lolos pemeriksaan whitespace |

## Status fisik

Setelah pengguna menyetujui verifikasi USB, firmware dan image LittleFS diunggah melalui CH343 `COM8`. Esptool memverifikasi hash keduanya dan mendeteksi ESP32-S3 revisi v0.2 dengan embedded PSRAM 8 MB. UART0 pada 115200 baud melaporkan boot firmware, Flash 16.777.216 byte, heap PSRAM 8.386.055 byte, dan free heap internal 294.560–294.568 byte. Inisialisasi dashboard tercapai tanpa pesan error mount LittleFS. Control key dicetak di UART dan disembunyikan dari catatan verifikasi.

Header Wi-Fi lokal belum tersedia. Log firmware menunjukkan `Wi-Fi offline`. Akses dashboard lewat IP, video, audio, identifikasi ToF, IMU, dan gerakan servo berstatus **NOT TESTED**. Pengujian USB ini tidak mengirim perintah gerakan ke board.

Pemetaan kamera RHYX M21-45 dan model sensor belum terkonfirmasi. GPIO OE belum ditetapkan. Firmware menahan inisialisasi I²C eksternal, kamera, ADC mikrofon, speaker dan servo sampai grup masing-masing dikonfirmasi. Servo hanya dapat diarm setelah dua alamat PCA merespons dan ketiga joint memiliki kalibrasi valid. Logika fail-safe menonaktifkan OE saat lease atau batas waktu perintah terlampaui. Perilaku OE saat reset dan kegagalan catu memerlukan pengukuran pada bench. Regulator, LiPo, kabel, sekring dan kapasitor tetap memerlukan verifikasi manual.

## Verifikasi yang tersisa

1. Isi SSID dan kata sandi di header Wi-Fi lokal sambil mempertahankan sakelar periferal pada posisi semula. Build dan upload firmware baru setelah disetujui.
2. Buka monitor UART 115200, lalu gunakan IP dan control key yang tercetak untuk membuka dashboard.
3. Verifikasi allowlist pin, kelistrikan dan output OE. Lakukan pemeriksaan tiap grup dahulu dan kalibrasikan Front Left sebelum uji servo. Ukur video, validitas sensor ToF, kualitas rekaman mikrofon, hasil pengenalan kata dan suara yang keluar dari speaker.

Perintah upload dan cara membuka dashboard tersedia di [README.md](../README.md). Prosedur daya dan wiring tersedia di [WIRING.md](WIRING.md).

## Phase 2 · Dashboard dan video kamera

Prioritas saat ini adalah membuka dashboard dari ESP32 yang sebenarnya dan menggunakan video untuk memeriksa kamera. Pengujian periferal dilakukan terpisah setelah kesiapan masing-masing dikonfirmasi.

| Pemeriksaan | Status | Bukti atau prasyarat |
| --- | --- | --- |
| Header Wi-Fi lokal | PASS | SSID dan kata sandi terisi. File diabaikan Git dan hasil pemeriksaan hanya melaporkan keberadaan nilainya |
| Jaringan 2,4 GHz | NOT TESTED | Pengguna mengonfirmasi ketersediaan 2,4 GHz. Koneksi aktual ESP32 ke jaringan masih menunggu verifikasi |
| Enumerasi USB–UART | WARNING | CH343 awalnya terdeteksi pada COM8, hilang saat Windows melaporkan `USB Device Descriptor Request Failed` (Code 43), lalu muncul kembali setelah penggantian kabel |
| Respons UART ESP32 | FAIL | Tidak ada data UART saat dibaca pada 115200 baud, termasuk setelah reset melalui RTS |
| Build firmware Phase 2 | PASS | `pio run` sukses. Flash 795.929 byte (12,1%) dan RAM statis 46.048 byte (14,1%). Kedua nilai konfigurasi Wi-Fi diverifikasi pada image lokal tanpa ditampilkan |
| Peta kandidat GPIO | PASS | Tes host meluluskan pemeriksaan konflik dan pengunci servo default. Pemetaan fisik PCB belum diverifikasi |
| PCB kamera dan GPIO OE | WARNING | Diagram memperlihatkan OE ke GND. GPIO2 baru kandidat. Pinout FPC dan revisi PCB aktual perlu dicocokkan sebelum mengaktifkan kamera atau menetapkan OE |
| Upload Phase 2 | FAIL | Dua percobaan reset otomatis dan satu percobaan BOOT manual berhenti sebelum penulisan dengan `No serial data received`. Dengan kabel pengganti esptool sempat mendeteksi ESP32-S3 v0.2, tetapi sesi terputus sebelum penulisan. Upaya bootloader ROM tanpa stub pada 115200 dan 57600 mengalami `Write timeout`. Windows menolak restart perangkat CH343 dengan `Access is denied`. Pengguna memilih untuk tetap memakai COM8 |
| DHCP, dashboard dan telemetri HTTP | NOT TESTED | Menunggu firmware Phase 2 berjalan pada ESP32 |
| Video kamera | NOT TESTED | Setelah pinout dan daya kamera terverifikasi, mulai di QVGA. Lulus bila gambar bergerak terlihat, FPS aktual terbaca, dan tombol Stop mengakhiri stream |
| PCA9685 A/B, MPU6050, ToF | NOT TESTED | Setelah suplai logika dikonfirmasi, mulai dengan scan I²C. Periksa ACK 0x40 dan 0x41, sampel IMU saat diam, lalu identitas dan jarak ToF |
| Mikrofon dan speaker | NOT TESTED | Periksa waveform dan WAV pada mikrofon lebih dahulu. Uji nada I2S terpisah setelah memastikan amplifier memperoleh suplai |
| Front Left dan lima kaki lain | NOT TESTED | Uji Front Left menunggu konfirmasi suplai, kalibrasi, dan pengukuran OE saat reset. Keluaran lima kaki lain tetap terkunci dalam firmware |

Pemeriksaan ulang setelah kabel dipasang ke port kanan di bawah BOOT mengonfirmasi CH343 aktif di COM8 pada Windows dan PlatformIO. Percobaan upload ulang pada 115200 baud kembali mengalami `Write timeout` saat koneksi, sebelum penulisan flash. Pembacaan UART setelah reset tidak menghasilkan log atau IP dashboard.

## Diagnostik Serial Monitor

Profil `esp32s3_n16r8_serial` menggunakan UART0 115200 baud melalui CH343. Mode ini membaca dan menguji komponen lewat perintah lokal yang dikirim menggunakan Enter. Status Flash, PSRAM, heap, GPIO, dan kondisi komponen tersedia melalui `status`. Pemeriksaan elektronik memakai `scan`, `watch`, `camera`, `mic`, dan `speaker`. Gerak terukur Front Left hanya tersedia melalui perintah servo dengan konfirmasi eksplisit setelah kalibrasi, catu dan OE terverifikasi. [Perintah dan cara penggunaan](../README.md#diagnostik-lewat-serial-monitor)

| Pemeriksaan | Status | Hasil |
| --- | --- | --- |
| Build serial dan web | PASS | Kedua profil dikompilasi. Mode serial memakai 291.937 byte slot aplikasi (4,5%) dan 19.828 byte RAM statis (6,1%) |
| Parser serial dan batas servo | PASS | Tes GCC host memverifikasi CRLF, penolakan baris terlalu panjang atau rusak, pemulihan perintah Stop, kalibrasi, arah, batas pulsa dan pengunci OE default |
| Akses bootloader COM8 | PASS | Setelah kabel dipindahkan ke port USB laptop yang berbeda, `flash_id` mengidentifikasi ESP32-S3 v0.2 dan Flash 16 MiB |
| Upload mode serial | PASS | Esptool menulis 292.304 byte ke slot aplikasi pada 0x10000 dan memverifikasi hash |
| Boot dan Serial Monitor fisik | PASS | UART 115200 merespons perintah `help` dan `status`. Firmware melaporkan Flash 16.777.216 byte dan PSRAM 8.388.608 byte |
| Periferal dan gerakan servo | NOT TESTED | ESP32 diuji dalam kondisi terisolasi. Sensor, kamera, mikrofon, speaker dan servo belum terhubung untuk verifikasi fisik |

## Verifikasi dashboard web langsung dari ESP32

Profil web `esp32s3_n16r8` kembali diunggah ke slot aplikasi melalui COM8 atas permintaan pengguna. Esptool memverifikasi hash firmware. ESP32 bergabung ke Wi-Fi dan mengumumkan IP `192.168.100.113` serta control key pada UART. Nilai control key dan kredensial jaringan tidak dicatat.

| Pemeriksaan | Status | Hasil |
| --- | --- | --- |
| DHCP dan HTTP | PASS | ESP32 mendapat IP. Halaman, JavaScript dan CSS dari LittleFS masing-masing mengembalikan HTTP 200 |
| Telemetri langsung | PASS | Tiga sampel `/api/status` menunjukkan uptime 7, 8 dan 10 detik, Flash 16 MiB, PSRAM 8 MiB, dan RSSI −44 sampai −42 dBm |
| Dashboard di browser laptop | PASS | Chrome membuka halaman ESP32 dan menampilkan status Connected, IP, dan pembacaan memori |
| Kamera, sensor, audio dan gerakan servo | NOT TESTED | Board diuji tanpa periferal. Label visual Front Left bukan deteksi sambungan servo |

Setelah semua periferal dilepas, Windows dan PlatformIO tetap mendeteksi CH343 pada COM8. Probe `flash_id` dan tes membuka UART tanpa mengirim data sama-sama gagal saat konfigurasi port dengan error Windows 31 (`A device attached to the system is not functioning`). Pengujian berhenti sebelum operasi flash.

## Verifikasi kamera RHYX M21-45 (GC2145)

Atas persetujuan pengguna setelah kamera dipasang ke konektor FPC, `cameraConfirmed` diubah menjadi `true` pada `include/config/hardware.h` dengan pin kandidat tetap dipertahankan. Sakelar periferal lain (`i2cConfirmed`, `microphoneConfirmed`, `speakerConfirmed`, `servoWiringConfirmed`) tetap `false` dan `servoOe = -1`.

### Temuan awal dan perbaikan

1. Probe awal dengan `PIXFORMAT_JPEG` mengembalikan error `0x106` (`ESP_ERR_NOT_SUPPORTED`). Log UART0 melaporkan `camera: JPEG format is not supported on this sensor`, yang sesuai dengan karakteristik modul RHYX M21-45 (GalaxyCore GC2145, PID `0x2145`) tanpa encoder JPEG hardware.
2. Setelah fallback `PIXFORMAT_RGB565` dan konversi software `frame2jpg()` ditambahkan pada `src/vision/bench_camera.cpp`, inisialisasi berhasil (`HTTP 200 Camera started`), tetapi Core 0 mengalami panic `Stack canary watchpoint triggered (cam_task)`.
3. Analisis backtrace dan `sdkconfig.h` Arduino-ESP32 2.0.17 menemukan dua penyebab: inisialisasi sebelumnya mematok `FRAMESIZE_VGA` lalu mengganti ukuran ke `QVGA` (memicu mismatch `FB-SIZE` pada mode RGB565), serta stack `cam_task` default hanya `2048` byte dengan hook `esp_insights` aktif sehingga log `ESP_LOGE` di dalam `cam_hal` meluapkan stack.
4. Perbaikan pada `src/vision/bench_camera.cpp`: inisialisasi langsung sesuai resolusi yang diminta (`FRAMESIZE_QVGA` / `FRAMESIZE_VGA`) tanpa `set_framesize` terpisah, re-init saat resolusi berubah, dan `esp_log_level_set("cam_hal", ESP_LOG_NONE)`.

### Build dan komunikasi board

| Pemeriksaan | Status | Hasil |
| --- | --- | --- |
| Build `esp32s3_n16r8` | PASS | Sukses tanpa error. Flash `889.145` / `6.553.600` byte (13,6%), RAM statis `58.416` / `327.680` byte (17,8%) |
| Build `esp32s3_n16r8_serial` | PASS | Sukses tanpa error. Flash `454.889` / `6.553.600` byte (6,9%), RAM statis `34.464` / `327.680` byte (10,5%) |
| Upload web firmware (`COM8`) | PASS | Esptool menulis `889.504` byte ke slot aplikasi `0x10000` dan memverifikasi hash |
| Boot UART0 & Wi-Fi | PASS | Flash `16.777.216` byte, PSRAM `8.385.895–8.386.039` byte, IP `192.168.100.113`, RSSI `−63` dBm. Control key dan kredensial tidak dicatat |
| Telemetri `/api/status` | PASS | HTTP 200. `status.esp = PASS`, `status.pins = PASS`, `flash = 16777216`, `psram = 8388608` |

### Hasil pengujian fisik kamera (QVGA)

| Pemeriksaan | Status | Hasil |
| --- | --- | --- |
| Probe kamera (`command=safe`) | PASS | `status.camera = PASS`, Sensor PID `0x2145` (`8517`, GC2145), resolusi `320 × 240`, `error = 0` |
| Start stream (`camera-start`, QVGA) | PASS | HTTP 200 (`Camera started`), tanpa panic atau reboot |
| Capture JPEG (`:81/capture`) | PASS | HTTP 200, `Content-Type: image/jpeg`. Sampel pertama `2.696` byte, sampel kedua `5.792` byte, header `ffd8` dan footer `ffd9` valid. Gambar sampel tampak gelap polos (kemungkinan menghadap permukaan gelap/kurang cahaya — verifikasi visual objek bergerak di browser masih diperlukan) |
| Stream MJPEG (`:81/stream`) | PASS | HTTP 200, `multipart/x-mixed-replace;boundary=frame`. Menerima `10` frame (`54.875` byte) dalam `7,08` detik. Telemetri melaporkan `streaming = 1` dan FPS `1,7–2,8` |
| Stop stream (`camera-stop`) | PASS | HTTP 200 (`Camera stream stopped`). `enabled = 0`, `streaming = 0`, `uptime` berlanjut tanpa reset (`48 → 54 → 56 → 86` s) |
| Verifikasi visual objek & mode VGA | NOT TESTED | Menunggu pengecekan gambar bergerak langsung di dashboard Chrome |
| PCA9685 A/B, MPU6050, ToF, mikrofon, speaker, servo | NOT TESTED | Tetap dinonaktifkan di firmware dan menunggu commissioning terpisah |

## Perbaikan stabilitas Wi-Fi dan polling dashboard

Saat kamera aktif pada pengujian sebelumnya, log UART0 tetap melaporkan `Wi-Fi connected` dan `uptime` naik normal (bukan reboot), tetapi latensi `GET /api/status` melonjak ke `1.271–3.590 ms` dengan beberapa timeout `> 4 s` sehingga indikator dashboard berkedip `Offline`/`Connected`.

Perubahan yang diterapkan:
- `src/main.cpp`: menambahkan `WiFi.setSleep(false)` saat inisialisasi dan setelah reconnect untuk mematikan Wi-Fi modem sleep.
- `src/vision/bench_camera.cpp`: memindahkan task HTTP server kamera port `81` ke Core 1 (`task_priority = 1`, `stack_size = 6144`), memperpanjang jeda antar frame menjadi `35 ms + 1 tick`, dan menurunkan `xclk_freq_hz` menjadi `12 MHz` untuk sensor RGB565 (GC2145).
- `data/app.js`: menaikkan timeout polling `/api/status` ke `3,5 s` dan menambah toleransi `3` kegagalan beruntun (`pollFailures`) sebelum mengubah status ke `Offline` dan memutus stream.

| Pemeriksaan | Status | Hasil |
| --- | --- | --- |
| Sintaks JS (`node --check data/app.js`) | PASS | Lolos tanpa error |
| Build `esp32s3_n16r8` | PASS | Flash `889.377` / `6.553.600` byte (13,6%), RAM statis `58.416` / `327.680` byte (17,8%) |
| Build `esp32s3_n16r8_serial` | PASS | Flash `454.913` / `6.553.600` byte (6,9%), RAM statis `34.464` / `327.680` byte (10,5%) |
| Build & upload LittleFS (`COM8`) | PASS | `3.538.944` byte (`39.590` byte terkompresi) terunggah dan hash terverifikasi; `/`, `/app.js`, dan `/style.css` mengembalikan HTTP 200 |
| Upload web firmware (`COM8`) | PASS | `889.744` byte terunggah dan hash terverifikasi (sempat retry otomatis satu kali saat penulisan 58% lalu selesai normal) |
| Polling `/api/status` idle (`8` sampel) | PASS | `8/8` HTTP 200, `0` timeout. Latensi min `12 ms`, rata-rata `68 ms`, maks `283 ms`, RSSI `−71` s/d `−59` dBm |
| Polling `/api/status` saat stream QVGA (`8` sampel) | PASS | `8/8` HTTP 200, `0` timeout. Latensi min `45 ms`, rata-rata `222 ms`, maks `631 ms`, RSSI `−66` s/d `−60` dBm, `streaming = 1`, `error = 0` |
| Stream MJPEG QVGA (`:81/stream`) | PASS | HTTP 200, `69` frame (`288.179` byte) dalam `8,9` detik, FPS telemetri `4,6–9,5` |
| Stop kamera (`camera-stop`) | PASS | HTTP 200 (`71 ms` setelah stop). `enabled = 0`, `streaming = 0`, `uptime` stabil tanpa reset (`16 → 32` s) |
