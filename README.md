# FP Sistem Tertanam: Termometer Tampil Saat Ditekan (Alternatif E)

Abrar Rafi Dwianto (5024241046)
Yuke Brilliant Hestiavin (5024241016)

## Cara kerja

1. ESP32-S3 deep sleep, layar OLED mati. Yang bisa membangunkan cuma tombol (ext0, GPIO 5).
2. Tombol ditekan, ESP32 bangun dan layar nyala.
3. Suhu dibaca 5 kali. Jeda antar baca (1 s lalu 5 s) dipakai untuk light sleep.
4. Setelah itu layar dimatikan dan ESP32 balik ke deep sleep.

### Kenapa deep sleep dan light sleep

- **Deep sleep** dipakai saat layar mati dan menunggu tombol. Fase ini paling lama (bisa berjam-jam), jadi harus pakai mode yang arusnya paling kecil. Kehilangan isi RAM tidak masalah karena tiap bangun program cukup mulai dari awal. Jumlah bangun disimpan di RTC memory (`RTC_DATA_ATTR`).
- **Light sleep** dipakai saat layar nyala dan menunggu sensor siap (DHT11 butuh jeda minimal 2 s antar baca). Di sini tidak bisa deep sleep karena deep sleep sama dengan reboot: driver I2C, data, dan status program harus diulang dari awal, dan boot ulang tiap 5 detik justru lebih boros. Light sleep cuma menghentikan CPU, lalu program lanjut dari baris berikutnya. OLED tetap menampilkan gambar karena punya RAM sendiri.


## Wiring

Skematik lengkap ada di [laporan/gambar/skematik.pdf](laporan/gambar/skematik.pdf).

| Komponen | Sambungan |
|---|---|
| DHT11 data | GPIO 4 |
| Tombol | GPIO 5 ke 3.3V (pulldown internal) |
| OLED SDA / SCL | GPIO 8 / GPIO 9 |
| Baterai 18650 2S | IN LM2596S |
| LM2596S (disetel 5,0 V) | OUT ke pin 5V dan GND board |

Cabut USB selama board pakai baterai.

## Build

ESP-IDF v5.5:

```
idf.py set-target esp32s3
idf.py build flash monitor
```

`PAKAI_SLEEP` di `main/main.c` bisa diganti ke `0` untuk versi tanpa sleep (pembanding arus).

Selama deep sleep port USB hilang, jadi untuk flash ulang tahan BOOT, tekan RST, lalu lepas BOOT.

## Hasil ukur arus

Multimeter DT-830B range 200 mA. A1 dipasang antara baterai dan LM2596S, A2 antara LM2596S dan pin 5V board. Fase dikenali dari layar: nyala berarti light sleep, mati berarti deep sleep.

| Fase | Durasi per tekan | A1 (baterai) | A2 (5V) |
|---|---|---|---|
| Aktif | ~0,55 s | 48,5 mA (lonjakan) | 37,3 mA (lonjakan) |
| Light sleep, layar nyala | 21 s | 18,5 mA | 12,6 mA |
| Deep sleep, layar mati | sisa waktu | 11,7 mA | 3,9 mA |

Deep sleep masih 11,7 mA karena LM2596S dan LED/regulator di board. ESP32-S3 sendiri cuma sekitar 10 uA. Dengan tegangan baterai 7,4 V, saat deep sleep sekitar 77% daya baterai habis di LM2596S.

## Umur baterai 2000 mAh

Asumsi tombol ditekan 20 kali sehari, kapasitas terpakai 80%.

```
per tekan   = 0,55 s x 48,5 mA + 21 s x 18,5 mA = 415,2 mAs = 0,115 mAh
per hari    = 20 x 0,115 + 24 h x 11,7 mA      = 2,31 + 280,8 = 283,1 mAh
umur        = 2000 x 0,8 / 283,1                = 5,7 hari
```

Tanpa sleep tidak sempat diukur. Kalau diperkirakan dari data di atas (48,5 mA saat layar nyala, 41,7 mA saat nunggu tombol), umurnya sekitar 38 jam.

Perhitungan lengkap dan pembahasannya ada di [laporan/laporan_fp.pdf](laporan/laporan_fp.pdf).
