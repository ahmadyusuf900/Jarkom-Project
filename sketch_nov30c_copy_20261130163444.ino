// Pintu / tempat sampah otomatis - Versi 3 (buka dan tutup otomatis)
// Board   : ESP32 Dev Module
// Library : ESP32Servo (Library Manager)
// Sensor  : HC-SR04 (Trig 25, Echo 26)
// Servo   : sinyal di GPIO 27
//
// Cara kerja:
// - Ada benda lebih dekat dari batasJarak  -> servo BUKA
// - Benda menjauh selama waktuBuka          -> servo TUTUP otomatis
// - Jika ada benda yang "diam" di depan sensor lebih dari waktuBukaMaks,
//   servo tetap menutup, lalu menunggu benda itu menjauh sebelum bisa membuka lagi.

#include <ESP32Servo.h>

// ===== Pin =====
const int trigPin  = 25;
const int echoPin  = 26;
const int servoPin = 27;

// ===== Pengaturan (silakan diubah) =====
const int sudutTutup = 0;                    // sudut servo saat tertutup
const int sudutBuka  = 80;                  // sudut servo saat terbuka
const float batasJarak = 10.0;               // buka jika benda lebih dekat dari ini (cm)
const float jarakLepas = batasJarak + 5.0;   // benda dianggap sudah menjauh jika lebih jauh dari ini (cm)
const unsigned long waktuBuka      = 5000;   // tetap terbuka sekian ms setelah benda menjauh
const unsigned long waktuBukaMaks  = 10000;  // batas paling lama terbuka (ms), walau masih ada benda
const unsigned long jedaSetelahTutup = 100; // jeda sebelum boleh membuka lagi (ms)

// ===== Mode =====
const bool modeTesSensor = false;            // true: hanya tampilkan data sensor, servo tidak bergerak
const bool tesServoAwal  = true;             // true: servo digerakkan sekali saat start

// ===== Variabel =====
Servo myServo;
bool terbuka = false;
bool terkunci = false;                       // true: menunggu benda menjauh dulu
unsigned long waktuMulaiBuka = 0;
unsigned long waktuTerakhirTerdeteksi = 0;
unsigned long waktuTutup = 0;

// Mengukur lama pulsa Echo (mikrodetik). Hasil 0 berarti tidak ada pantulan.
long ukurDurasi() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(5);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  return pulseIn(echoPin, HIGH, 38000);
}

// Jarak (cm) memakai nilai tengah dari 3 bacaan. -1 jika tidak ada pantulan valid.
float bacaJarak() {
  float hasil[3];
  int jumlah = 0;

  for (int i = 0; i < 3; i++) {
    long d = ukurDurasi();
    if (d > 0) {
      float cm = d * 0.0343 / 2;
      if (cm >= 2 && cm <= 400) {
        hasil[jumlah++] = cm;
      }
    }
    delay(30);
  }

  if (jumlah == 0) {
    return -1;
  }

  for (int i = 0; i < jumlah - 1; i++) {
    for (int j = i + 1; j < jumlah; j++) {
      if (hasil[j] < hasil[i]) {
        float t = hasil[i];
        hasil[i] = hasil[j];
        hasil[j] = t;
      }
    }
  }
  return hasil[jumlah / 2];
}

void bukaServo() {
  myServo.write(sudutBuka);
  terbuka = true;
  waktuMulaiBuka = millis();
  waktuTerakhirTerdeteksi = millis();
  Serial.println(">> Servo BUKA");
}

void tutupServo() {
  myServo.write(sudutTutup);
  terbuka = false;
  waktuTutup = millis();
  Serial.println(">> Servo TUTUP");
}

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  digitalWrite(trigPin, LOW);

  ESP32PWM::allocateTimer(0);
  myServo.setPeriodHertz(50);
  myServo.attach(servoPin, 500, 2400);
  myServo.write(sudutTutup);

  Serial.println();
  Serial.println("=== Pintu otomatis v3 ===");

  if (tesServoAwal && !modeTesSensor) {
    Serial.println("Tes servo: buka...");
    myServo.write(sudutBuka);
    delay(1000);
    Serial.println("Tes servo: tutup...");
    myServo.write(sudutTutup);
    delay(1000);
  }

  waktuTutup = millis();
  Serial.println(modeTesSensor ? "MODE TES SENSOR: servo tidak bergerak." : "Sistem siap.");
}

void loop() {
  float jarak = bacaJarak();

  if (jarak < 0) {
    Serial.println("Jarak: tidak ada pantulan");
  } else {
    Serial.print("Jarak: ");
    Serial.print(jarak, 1);
    Serial.println(" cm");
  }

  if (modeTesSensor) {
    delay(300);
    return;
  }

  unsigned long sekarang = millis();
  bool dekat = (jarak > 0 && jarak <= batasJarak);
  bool jauh  = (jarak < 0 || jarak > jarakLepas);

  // Buka kunci jika benda sudah menjauh
  if (terkunci && jauh) {
    terkunci = false;
    Serial.println("Benda sudah menjauh, siap membuka lagi.");
  }

  if (!terbuka) {
    // Kondisi tertutup: buka jika ada benda dekat
    if (dekat && !terkunci && (sekarang - waktuTutup >= jedaSetelahTutup)) {
      bukaServo();
    }
  } else {
    // Kondisi terbuka: perpanjang waktu selama masih ada benda dekat
    if (dekat) {
      waktuTerakhirTerdeteksi = sekarang;
    }

    bool tanpaBendaCukupLama = (sekarang - waktuTerakhirTerdeteksi >= waktuBuka);
    bool terlaluLama = (sekarang - waktuMulaiBuka >= waktuBukaMaks);

    if (tanpaBendaCukupLama || terlaluLama) {
      if (terlaluLama && !tanpaBendaCukupLama) {
        terkunci = true;
        Serial.println("Terbuka terlalu lama, menutup paksa.");
      }
      tutupServo();
    }
  }

  delay(100);
}