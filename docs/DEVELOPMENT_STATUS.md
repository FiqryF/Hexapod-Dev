# Phase 1 · Development status

**PASS WITH NOTES**

## Environment

| Komponen | Hasil |
| --- | --- |
| Sistem operasi | Windows 11 x64 26H2, build 26300.10253 |
| Git | 2.53.0.windows.2, repositori lokal diinisialisasi pada branch `main` |
| VS Code | 1.151.1 x64, ekstensi PlatformIO IDE 3.3.4 |
| Python | 3.13.2 sistem dan 3.11.7 pada environment PlatformIO |
| PlatformIO | Core 6.1.18 dan Espressif 32 6.12.0 |
| Framework | Arduino-ESP32 2.0.17, paket `3.20017.241212+sha.dcc1105b` |
| Toolchain | Xtensa ESP32-S3 GCC 8.4.0+2021r2-patch5, esptool 4.9.0, SCons 4.8.1 |

Setup memasang toolchain Xtensa ESP32-S3 dan RISC-V versi `8.4.0+2021r2-patch5`, serta OpenOCD ESP32 paket `2.1100.20220706` sesuai resolusi paket platform. Build pertama berhenti karena environment Python PlatformIO belum memiliki `intelhex` yang dibutuhkan esptool. Pemasangan `intelhex==2.3.0` memperbaiki build. Library periferal belum diperlukan. Nama dan versi kandidat lulus pemeriksaan metadata registry Arduino, dan header bawaan diverifikasi di framework terpasang. [Inventaris dan dependensi](HARDWARE.md)

## Validasi firmware

- `pio run` berhasil mengompilasi dan menautkan firmware diagnostik untuk `esp32s3_n16r8`. Hasil build memakai 18.852 / 327.680 byte RAM internal statis (5,8%) dan 266.197 / 6.553.600 byte pada satu slot aplikasi (4,1%).
- Build final verbose tidak melaporkan error atau warning compiler. Output PlatformIO berlabel `6.25MB Flash` menggunakan ukuran slot aplikasi sebagai batas build. Tabel partisi biner terverifikasi memiliki dua slot dan mencakup 16 MiB.
- Profil menggunakan Flash Quad SPI 16 MiB, PSRAM Octal 8 MiB melalui SDK `qio_opi`, USB Serial/JTAG dengan CDC saat boot, uploader esptool, serta monitor dan upload speed 115200.
- `esptool image_info` mengonfirmasi header bootloader ESP32-S3 dengan Flash 16 MB dan 80 MHz. Header memakai DIO saat boot ROM, lalu bootloader perangkat lunak menangani pengaktifan Quad I/O. [Mode boot ESP32-S3](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/boot-mode-selection.html)
- Firmware mencetak informasi chip, versi toolchain, kapasitas fisik Flash, status dan kapasitas PSRAM, dan ukuran free heap. Program tidak menginisialisasi aktuator atau periferal proyek.
- Struktur modul, konfigurasi VS Code, dokumentasi inventaris, dan dokumentasi wiring tersedia di root proyek.

## Status hardware

PlatformIO dan Windows belum menemukan port COM. Label modul, tipe carrier, konektor USB, kapasitas memori aktual, keluaran diagnostik, wiring, dan suplai daya masih memerlukan verifikasi pada unit fisik. Belum ada firmware yang diunggah atau pengujian runtime yang dijalankan.

## Pekerjaan tersisa

1. Identifikasi board utama dari label modul dan revisi carrier, lalu cocokkan konektor dan port COM menggunakan board terisolasi melalui USB.
2. Setelah persetujuan upload, jalankan firmware diagnostik pada board dan catat hasil serial, Flash, PSRAM, dan heap.
3. Konfirmasi model ToF serta kamera, lalu validasi wiring dan distribusi daya sebelum pekerjaan integrasi. Tunggu persetujuan pengguna untuk mulai fase berikutnya.
