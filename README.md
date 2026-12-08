# Alarm Token Listrik — ESP32 + LDR + Buzzer + LCD I2C

Token listrik habis tengah malam, lampu rumah padam mendadak? Alat kecil
ini membaca kedipan LED pulsa di meteran token PLN, menghitung kWh yang
sudah terpakai, dan membunyikan buzzer jauh sebelum tokenmu benar-benar
habis — supaya kamu sempat isi token selagi warung masih buka.

Video penjelasan (60 detik):
https://youtube.com/shorts/F01KKMLHjA4

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit | Otak alat |
| LDR (photoresistor) | Sensor cahaya, ditempel di depan LED meteran |
| Resistor 10k | Pembagi tegangan LDR ke GND |
| LCD 16x2 I2C (0x27) | Tampil sisa token + kWh terpakai |
| Buzzer aktif | Bunyi saat sisa token tinggal 2 kWh |
| LED merah + resistor 220 ohm | Berkedip bersama buzzer saat token menipis |
| Tombol | Tambah 5 kWh ke sisa token tiap tekan (INPUT_PULLUP) |
| Adaptor 5V 2A | Catu ESP32 + LCD |

## Wiring

| Dari | Ke |
|---|---|
| LDR (kaki atas) | ESP32 3V3 |
| LDR (titik tengah) | ESP32 GPIO34 (ADC) |
| Resistor 10k | GPIO34 → GND |
| LCD SDA | ESP32 GPIO21 |
| LCD SCL | ESP32 GPIO22 |
| LCD VCC | ESP32 VIN 5V |
| LCD GND | GND |
| Buzzer (+) | ESP32 GPIO26 (aktif HIGH) |
| Buzzer (-) | GND |
| LED merah (anoda) | ESP32 GPIO25 via resistor 220 ohm |
| LED merah (katoda) | GND |
| Tombol | ESP32 GPIO32 → GND |
| Adaptor 5V (+) | ESP32 VIN 5V + LCD VCC |
| Adaptor 5V (-) | GND |
| Semua GND | Digabung |

Skema lengkap: [schematic.png](schematic.png)

## Cara kerja

1. Tempel LDR rapat-rapat di depan LED pulsa meteran token, lalu tutup
   sekelilingnya dengan lakban hitam supaya cahaya ruangan tidak masuk.
   LED meteran berkedip 1000 kali untuk setiap 1 kWh yang terpakai
   (konstanta pulsa umum meteran 1 fasa; beberapa meteran 1600 imp/kWh —
   cek tulisan di bodi meteranmu, lalu ubah `PULSES_PER_KWH` bila perlu).
2. Setiap kedipan LED membuat tegangan di titik tengah pembagi LDR naik
   melewati ambang, dan ESP32 menghitungnya sebagai satu pulsa.
3. ESP32 mengubah jumlah pulsa jadi kWh terpakai (1 pulsa = 0,001 kWh),
   lalu mengurangkannya dari token awal 20 kWh.
4. Sisa token tampil terus di LCD, diperbarui tiap 500 ms.
5. Saat sisa token tinggal 2 kWh atau kurang, buzzer berbunyi
   berpola bip-bip dan LED merah berkedip, sampai token ditambah.
6. Tekan tombol sekali untuk menambah 5 kWh ke sisa token — misalnya
   setelah kamu isi token baru di meteran.
7. Alat ini hanya MEMBACA kedipan LED dari luar meteran. Jangan pernah
   membuka segel atau membongkar meteran PLN.

## Konfigurasi (di awal sketch)

- `PULSES_PER_KWH` (1000) — konstanta pulsa meteran (imp/kWh).
- `INITIAL_TOKEN_KWH` (20.0) — token awal yang dimasukkan (kWh).
- `LOW_THRESHOLD_KWH` (2.0) — alarm bunyi saat sisa tinggal segini.
- `BUTTON_ADD_KWH` (5.0) — tambah token per sekali tekan tombol.
- `PULSE_ON_ADC` (2500) / `PULSE_OFF_ADC` (1800) — ambang deteksi
  kedipan dengan histeresis (ADC 0–4095).
- `MIN_PULSE_GAP_MS` (80) — lebar pulsa LED sekitar 90 ms; jeda ini
  menolak flicker supaya satu kedipan tidak terhitung dua kali.

## Library yang dibutuhkan

| Library | Versi | Keterangan |
|---|---|---|
| LiquidCrystal_I2C | 1.1.2 | LCD 16x2 I2C |

Library di atas juga tersedia sebagai ZIP di folder [`libraries/`](libraries/)
— install lewat Arduino IDE: Sketch → Include Library → Add .ZIP Library.

## Compile

```sh
arduino-cli compile --fqbn esp32:esp32:esp32 AlarmTokenListrik
```

Terverifikasi 8 Des 2026: sketch 302.237 byte (23% flash),
RAM 24.504 byte (7%), ESP32 core 4.0.0.

## Lisensi

MIT — lihat [LICENSE](LICENSE).
