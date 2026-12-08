// AlarmTokenListrik.ino — Alarm sisa token listrik dari kedipan LED meteran
//
// Cara kerja:
//   Meteran token PLN (prabayar) punya LED pulsa yang berkedip setiap kali
//   energi terpakai mencapai 1 / PULSES_PER_KWH kWh. Konstanta pulsa umum
//   meteran 1 fasa adalah 1000 imp/kWh (beberapa meteran 1600 imp/kWh —
//   cek tulisan di bodi meteranmu, lalu ubah PULSES_PER_KWH bila perlu).
//   LDR ditempel rapat di depan LED meteran (tutup dengan lakban hitam
//   supaya cahaya ruangan tidak mengganggu). Setiap kedipan LED dibaca
//   ESP32 sebagai satu pulsa, dijumlahkan jadi kWh terpakai, lalu
//   dikurangkan dari sisa token yang dimasukkan user. Saat sisa token
//   tinggal LOW_THRESHOLD_KWH, buzzer berbunyi dan LED merah berkedip,
//   jadi kamu sempat isi token SEBELUM lampu rumah padam.
//
// Pin (ESP32 DevKit):
//   GPIO34 (ADC1, input only) : titik tengah pembagi tegangan LDR + 10k
//   GPIO26                    : buzzer aktif (HIGH = bunyi)
//   GPIO25                    : LED merah via resistor 220 ohm ke GND
//   GPIO32                    : tombol tambah token (INPUT_PULLUP, aktif LOW)
//   GPIO21 / GPIO22           : LCD 16x2 I2C (SDA / SCL, alamat 0x27)
//
// Perhatian: alat ini hanya MEMBACA kedipan LED di luar meteran.
// Jangan pernah membuka segel atau membongkar meteran PLN.

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ---------- pin ----------
const uint8_t PIN_LDR     = 34;  // ADC1, hanya input
const uint8_t PIN_BUZZER  = 26;  // buzzer aktif, HIGH = bunyi
const uint8_t PIN_LED     = 25;  // LED merah via resistor 220 ohm
const uint8_t PIN_BUTTON  = 32;  // tombol tambah token, aktif LOW

// ---------- konstanta (tanpa magic number) ----------
const uint16_t PULSES_PER_KWH   = 1000;  // konstanta pulsa meteran (imp/kWh)
const float    KWH_PER_PULSE    = 1.0f / PULSES_PER_KWH;  // 0,001 kWh/pulsa
const float    INITIAL_TOKEN_KWH = 20.0f; // token awal yang dimasukkan (kWh)
const float    LOW_THRESHOLD_KWH = 2.0f;  // alarm saat sisa tinggal segini
const float    BUTTON_ADD_KWH    = 5.0f;  // sekali tekan tombol = tambah 5 kWh
const uint16_t PULSE_ON_ADC      = 2500;  // ADC di atas ini = LED meteran menyala
const uint16_t PULSE_OFF_ADC     = 1800;  // ADC di bawah ini = LED meteran padam
const uint32_t MIN_PULSE_GAP_MS = 80;     // lebar pulsa LED ~90 ms, tolak flicker
const uint32_t BUTTON_DEBOUNCE_MS = 200;  // debounce tombol (ms)
const uint32_t LCD_UPDATE_MS      = 500;  // refresh LCD tiap 500 ms
const uint32_t ALARM_BEEP_MS      = 300;  // durasi tiap bunyi alarm (ms)
const uint32_t ALARM_PAUSE_MS     = 700;  // jeda antar bunyi alarm (ms)
const uint8_t  LCD_I2C_ADDRESS    = 0x27; // alamat backpack LCD I2C
const uint8_t  LCD_COLUMNS        = 16;
const uint8_t  LCD_ROWS           = 2;

// ---------- state ----------
LiquidCrystal_I2C lcd(LCD_I2C_ADDRESS, LCD_COLUMNS, LCD_ROWS);
volatile uint32_t pulseCount = 0;   // jumlah kedipan LED yang terhitung
float tokenKwh = INITIAL_TOKEN_KWH; // sisa token yang dimasukkan user
bool  pulseSeen = false;            // LED sedang menyala (histeresis)
uint32_t lastPulseMs = 0;           // waktu pulsa terakhir (anti flicker)
uint32_t lastButtonMs = 0;          // waktu tekan tombol terakhir
uint32_t lastLcdMs = 0;             // waktu refresh LCD terakhir
uint32_t alarmPhaseStartMs = 0;     // awal fase bunyi/jeda alarm
bool  alarmBeeping = false;         // sedang dalam fase bunyi alarm

// Energi terpakai (kWh) dari jumlah pulsa
float hitungKwhTerpakai() {
  return pulseCount * KWH_PER_PULSE;
}

// Sisa token (kWh), tidak pernah negatif di tampilan
float hitungSisaKwh() {
  float sisa = tokenKwh - hitungKwhTerpakai();
  return (sisa < 0.0f) ? 0.0f : sisa;
}

// Baca LDR, deteksi tepi naik (LED meteran menyala) dengan histeresis
void bacaPulsaLed() {
  uint16_t nilaiAdc = analogRead(PIN_LDR);
  uint32_t sekarang = millis();
  if (!pulseSeen && nilaiAdc >= PULSE_ON_ADC) {
    // Tepi naik: LED baru menyala
    if (sekarang - lastPulseMs >= MIN_PULSE_GAP_MS) {
      pulseCount++;
      lastPulseMs = sekarang;
    }
    pulseSeen = true;
  } else if (pulseSeen && nilaiAdc <= PULSE_OFF_ADC) {
    // LED padam lagi, siap deteksi kedipan berikut
    pulseSeen = false;
  }
}

// Tombol: sekali tekan tambah BUTTON_ADD_KWH ke sisa token
void bacaTombolTambah() {
  if (digitalRead(PIN_BUTTON) != LOW) {
    return;
  }
  uint32_t sekarang = millis();
  if (sekarang - lastButtonMs < BUTTON_DEBOUNCE_MS) {
    return;
  }
  lastButtonMs = sekarang;
  tokenKwh += BUTTON_ADD_KWH;
  tampilkanLcd();  // langsung perbarui tampilan setelah tambah token
}

// Bunyi alarm berpola (bip-bip) + LED merah berkedip saat token menipis
void jalankanAlarm(bool tokenMenipis) {
  if (!tokenMenipis) {
    digitalWrite(PIN_BUZZER, LOW);
    digitalWrite(PIN_LED, LOW);
    alarmBeeping = false;
    return;
  }
  uint32_t sekarang = millis();
  uint32_t durasiFase = alarmBeeping ? ALARM_BEEP_MS : ALARM_PAUSE_MS;
  if (sekarang - alarmPhaseStartMs >= durasiFase) {
    alarmBeeping = !alarmBeeping;
    alarmPhaseStartMs = sekarang;
  }
  digitalWrite(PIN_BUZZER, alarmBeeping ? HIGH : LOW);
  digitalWrite(PIN_LED, alarmBeeping ? HIGH : LOW);
}

// Tampilkan sisa token + kWh terpakai di LCD
void tampilkanLcd() {
  float sisa = hitungSisaKwh();
  lcd.setCursor(0, 0);
  lcd.print("Sisa: ");
  lcd.print(sisa, 1);
  lcd.print(" kWh   ");
  lcd.setCursor(0, 1);
  if (sisa <= LOW_THRESHOLD_KWH) {
    lcd.print("TOKEN MAU HABIS! ");
  } else {
    lcd.print("Pakai: ");
    lcd.print(hitungKwhTerpakai(), 1);
    lcd.print(" kWh   ");
  }
}

void setup() {
  pinMode(PIN_LDR, INPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED, LOW);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Alarm Token Listrik");
  lcd.setCursor(0, 1);
  lcd.print("Sisa: 20.0 kWh");
  delay(1500);
  tampilkanLcd();
}

void loop() {
  bacaPulsaLed();
  bacaTombolTambah();

  bool tokenMenipis = hitungSisaKwh() <= LOW_THRESHOLD_KWH;
  jalankanAlarm(tokenMenipis);

  if (millis() - lastLcdMs >= LCD_UPDATE_MS) {
    lastLcdMs = millis();
    tampilkanLcd();
  }
}
