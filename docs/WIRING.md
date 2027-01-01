# Wiring dan commissioning

Board dilaporkan memakai ESP32-S3-WROOM-1 N16R8 CAM. USB–UART di bawah tombol BOOT terdeteksi sebagai CH343 `COM8`. UART0 memakai GPIO43 dan GPIO44. Verifikasi label, revisi PCB, level logika, dan koneksi pada unit aktual sebelum mengubah sakelar konfirmasi di `include/config/hardware.h`.

| Blok | Pemetaan kandidat | Verifikasi fisik |
| --- | --- | --- |
| I²C eksternal | SDA 41, SCL 42 | Jalur, pull-up 3,3 V, suplai logika dan ground pada semua breakout yang terhubung |
| Mikrofon | GPIO1, ADC1 | Tegangan modul, bias DC, amplitudo pada GPIO, dan noise floor |
| MAX98357A | BCLK 21, LRC 14, DIN 47 | Suplai, ground, impedansi speaker dan konfigurasi gain perangkat |
| Kamera | XCLK 15, PCLK 13, VSYNC 6, HREF 7, SIOD 4, SIOC 5 | Label RHYX M21-45, sensor aktual, orientasi konektor dan pinout revisi PCB |
| Data kamera | D0–D7 → 11, 9, 8, 10, 12, 18, 17, 16. PWDN dan RESET kandidat `-1` | Telusuri semua jalur FPC. Verifikasi apakah PWDN atau RESET terhubung |
| PCA9685 OE | GPIO belum ditentukan | OE kedua board harus terhubung ke pin output yang sama, dengan pull-up eksternal 3,3 V dan tanpa jalur yang memaksa OE rendah saat reset |
| Flash, PSRAM, USB native | GPIO26–37 untuk bus memori dan GPIO19/20 untuk USB native | Firmware mengecualikan pin bus memori, USB, UART0 dan pin strapping dari pemetaan periferal |

GPIO1 berada di ADC1. SCCB kamera pada SDK yang digunakan memakai pengendali I²C 1. Bus eksternal `Wire` memakai pengendali 0. Audit pin di firmware mendeteksi konflik dalam pemetaan kandidat. Pemetaan hubungan fisik tetap mengikuti skematik dan pemeriksaan kontinuitas. [Pin ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/peripherals/gpio.html) · [Driver kamera](https://github.com/espressif/esp32-camera)

Diagram `Wiring_Hexapod_18DOF_SY8205_Direct.png` menunjukkan OE kedua PCA9685 terhubung ke GND. Ikatan tersebut membuat OE selalu rendah, sehingga GPIO ESP32 tidak dapat menggunakan OE untuk memutus keluaran saat timeout atau reset. Jika unit fisik mengikuti diagram, pengujian gerak tetap terkunci. Diagram juga menunjukkan MAX98357A disuplai oleh MP1584 dari LiPo. Verifikasi suplai amplifier pada unit fisik sebelum mengaktifkan I2S.

### Audit GPIO untuk commissioning

| Grup | GPIO kandidat | Hasil pemeriksaan konfigurasi |
| --- | --- | --- |
| Kamera DVP dan SCCB | 4–13 dan 15–18, dengan urutan persis di `hardware.h` | Tidak bertabrakan dengan I²C, ADC atau I2S pada konfigurasi ini. Telusuri pin FPC, termasuk PWDN dan RESET, pada revisi PCB aktual |
| I²C eksternal | 41, 42 | Tidak bertabrakan dengan kandidat kamera. Verifikasi SDA dan SCL fisik, pull-up serta suplai kedua PCA9685, IMU, dan ToF |
| Mikrofon | 1 | ADC1, terpisah dari blok lain. Verifikasi skala dan bias ADC pada titik setelah pembagi tegangan |
| MAX98357A | 21, 14, 47 | Tidak bertabrakan dengan kandidat kamera, I²C atau ADC. Uji suplai amplifier sebelum menginisialisasi I2S |
| OE bersama | GPIO2 sebagai kandidat pertama untuk diperiksa | Mendukung output dan kosong pada peta firmware saat ini. Ketersediaannya bergantung pada pin yang diekspos dan sambungan onboard PCB aktual |

Untuk mengesahkan GPIO2, cocokkan pin header dengan skematik revisi yang tepat atau telusuri kontinuitas saat daya terputus. Periksa konektor kamera, LED, tombol, kartu SD jika ada dan fungsi onboard lain. Jika GPIO2 tidak tersedia, ulangi audit pada pin lain yang diekspos. Pertahankan `servoOe = -1` sampai satu pin lulus pemeriksaan. [Datasheet modul ESP32-S3-WROOM-1/1U](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf) · [Panduan GPIO ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/peripherals/gpio.html)

OE PCA9685 aktif rendah. Dengan seluruh daya terputus, lepaskan ikatan OE langsung ke GND sebelum menyiapkan jalur OE bersama. Tarik OE bersama ke VCC logika 3,3 V PCA9685 dengan pull-up eksternal 10 kΩ. GPIO terverifikasi memakai open-drain, melepas jalur agar HIGH saat reset dan menariknya LOW hanya ketika firmware mengizinkan PWM. Jika breakout memiliki pull-down, periksa atau lepaskan sesuai skematiknya agar OE benar-benar HIGH saat reset. Ukur OE pada kedua board saat power-up, reset, putus koneksi, dan timeout dengan catu servo terisolasi. Jika suplai logika PCA dan ESP32 dapat hidup terpisah, validasi jalur backfeed sebelum menghubungkan OE ke GPIO. [Datasheet PCA9685](https://www.nxp.com/docs/en/data-sheet/PCA9685.pdf)

## Pemetaan joint

| Kaki | Alamat | Coxa | Femur | Tibia |
| --- | --- | ---: | ---: | ---: |
| Front Left | 0x40 | 0 | 1 | 2 |
| Middle Left | 0x40 | 3 | 4 | 5 |
| Rear Left | 0x40 | 6 | 7 | 8 |
| Front Right | 0x41 | 0 | 1 | 2 |
| Middle Right | 0x41 | 3 | 4 | 5 |
| Rear Right | 0x41 | 6 | 7 | 8 |

`hardware.h` menyediakan tiga entri kalibrasi per kaki. Entri default belum terisi. Hanya konfigurasi Front Left yang dibaca oleh pengendali servo pada tahap ini.

## Daya dan urutan pengujian

1. Saat development dan upload yang disetujui, gunakan daya USB laptop. Pertahankan LiPo terlepas dan kabel positif OUT+ XL4015 terisolasi. Ukur suplai pada tiap modul sebelum mengaktifkan grup yang terhubung ke GPIO. Seluruh modul pada bus I²C eksternal harus memiliki logika, pull-up dan suplai yang kompatibel sebelum `i2cConfirmed` diaktifkan.
2. Catat polaritas, level logika, ground referensi, kemungkinan backfeed, tegangan regulator dengan dan tanpa beban, transien, pemasangan kapasitor, serta rating sekring, kabel dan konektor. Kondisi output 5,0 V XL4015 dan 3,33 V MP1584 berasal dari laporan pengguna.
3. Sebelum menguji servo, ukur OE high saat reset, suplai servo dan perilaku PWM **dengan daya servo terisolasi**. Cek strap A0 pada PCA9685 B, konfigurasi OE dan kondisi output low saat OE high. Setelah semua sesuai, set `servoOe` serta `servoWiringConfirmed`. Gunakan pemutus daya fisik yang dapat dijangkau. [Datasheet PCA9685](https://www.nxp.com/docs/en/data-sheet/PCA9685.pdf)
4. Dengan posisi mekanik aman dan jangkauan yang sudah dikonfirmasi, isi min/neutral/max serta arah tiap joint. Firmware menyimpan kalibrasi selama satu boot, membatasi pulse 1.000–2.000 µs dan sudut sampai 15° dari netral. Set clock PCA sesuai pengukuran bila ada penyimpangan. Pulsa pertama dapat menarik servo menuju posisi netral dari posisi mekanik sebenarnya.
5. Pilih **Arm Front Left** setelah konfirmasi bench dan mulai dari **Test** pada satu joint. Urutan pengujian bergerak sampai +3° dari netral bila batas memungkinkan, lalu kembali ke netral dan melepas OE. Lakukan **Test one leg** setelah setiap joint lulus. Tanpa heartbeat, OE naik dalam sekitar 1,6 detik. Batas perintah gerak 8 detik tetap berlaku apabila heartbeat terus berjalan. Gunakan Stop atau pemutusan daya fisik sesuai kondisi.
