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

| Komponen | Pin ESP32-S3 |
|---|---|
| DHT11 data | GPIO 4 |
| Tombol | GPIO 5 ke 3.3V (pulldown internal) |
| OLED SDA | GPIO 8 |
| OLED SCL | GPIO 9 |

## Build

ESP-IDF v5.5:

```
idf.py set-target esp32s3
idf.py build flash monitor
```

## Pengukuran arus tiap fase

Multimeter (mode mA / uA) dipasang seri di jalur 3.3V. Setiap pindah fase program mencetak penanda di serial monitor, contoh:

```
I (312) fp_embed: [FASE] LIGHT SLEEP (fase sebelumnya 48 ms)
I (1315) fp_embed: [FASE] AKTIF (fase sebelumnya 1003 ms)
```

Angka "fase sebelumnya" itu durasi fase, dipakai untuk menghitung umur baterai.

Catatan: kalau diukur di devkit, arus deep sleep biasanya jadi beberapa mA karena LED power, regulator, dan chip USB-UART ikut makan arus. Untuk angka yang benar ukur langsung di pin 3.3V modul, atau sebutkan di laporan bahwa angkanya termasuk board.

## Perhitungan umur baterai 2000 mAh

Kolom estimasi diambil dari datasheet (ESP32-S3, SSD1306, DHT11). Kolom ukur diisi dari hasil multimeter.

| Fase | Durasi per tekan | Arus estimasi | Arus ukur |
|---|---|---|---|
| Aktif (boot, baca sensor, kirim ke OLED) | ~0,55 s | ~55 mA | |
| Light sleep, layar nyala | ~21 s | ~15,4 mA | |
| Deep sleep, layar mati | sisa waktu | ~0,12 mA | |

Asumsi tombol ditekan 20 kali sehari.

Muatan per tekan:

```
aktif       = 0,55 s x 55 mA   = 30,3 mAs
light sleep = 21 s   x 15,4 mA = 323,4 mAs
total       = 353,7 mAs = 0,098 mAh
```

Per hari:

```
20 tekan    = 20 x 0,098 mAh  = 1,97 mAh
deep sleep  = 24 h x 0,12 mA  = 2,88 mAh
total       = 4,85 mAh/hari
```

Umur baterai:

```
2000 mAh / 4,85 mAh per hari = 413 hari
dengan faktor 0,8 (baterai tidak bisa dipakai sampai habis) = 330 hari
```

Dari hitungan ini terlihat yang paling makan baterai justru deep sleep (karena waktunya paling lama) dan layar saat nyala. Arus standby DHT11 (~0,1 mA) mendominasi arus deep sleep, jadi kalau mau lebih hemat VCC DHT11 bisa diambil dari GPIO dan dimatikan sebelum deep sleep.
