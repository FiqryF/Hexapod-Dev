# Panduan proyek Hexapod

- Gunakan VS Code, PlatformIO, Arduino Framework, dan C++ dengan profil `esp32s3_n16r8`. Jalankan `pio run` untuk verifikasi build.
- Jaga konfigurasi perangkat keras di `include/config/`. Tetapkan GPIO setelah model, revisi, skematik board, dan wiring dikonfirmasi.
- Jangan upload firmware tanpa persetujuan pengguna. Jangan aktifkan keluaran servo saat boot atau menggerakkannya sebelum wiring, suplai, dan kalibrasi dikonfirmasi.
- Verifikasi model ToF dan kamera sebelum memilih driver atau membuat pemetaan pin. Tambahkan library hanya untuk fitur yang menggunakan library tersebut dan verifikasi versi serta kompatibilitasnya.
- Catat hasil build dan hasil pengujian fisik secara terpisah. Berhenti pada Phase 1 sampai pengguna menyetujui fase selanjutnya.
