
#define BLYNK_TEMPLATE_ID   "TMPL6sQEz6iOP"
#define BLYNK_TEMPLATE_NAME "Smart Garden ESP32"
#define BLYNK_AUTH_TOKEN    "aeKCgAscgHUSQh3IfSwdc3_wsAE75H_j"

// ================= LIBRARY =================
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <DHT.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// ================= WIFI =================
char ssid[] = "AKBAR";
char pass[] = "Rioaisyah";

// ================= PIN SENSOR =================
#define SOIL_PIN      34
#define DHT_PIN       5
#define DS18B20_PIN   4
#define RELAY_PIN     23

#define DHT_TYPE DHT22

// ================= KONFIGURASI RELAY =================
// Relay aktif LOW
#define RELAY_ON  LOW
#define RELAY_OFF HIGH

// ================= OBJEK SENSOR =================
DHT dht(DHT_PIN, DHT_TYPE);

OneWire oneWire(DS18B20_PIN);
DallasTemperature soilSensor(&oneWire);

BlynkTimer timer;

// ================= KALIBRASI SOIL MOISTURE =================
const int SOIL_DRY_RAW = 3000;
const int SOIL_WET_RAW = 1400;

// ================= DURASI SISTEM =================
const unsigned long WATERING_DURATION = 10000UL;
const unsigned long SOAKING_DURATION  = 30000UL;
const unsigned long SENSOR_INTERVAL   = 3000UL;

// ================= PRESET TANAMAN =================
struct PlantPreset {
  const char* name;

  int moistureMin;
  int moistureMax;

  float temperatureMin;
  float temperatureMax;

  float temperatureWarning;
  float temperatureCritical;
};

// Indeks:
// 0 = Cabai
// 1 = Tomat
// 2 = Selada
// 3 = Bonsai Beringin

PlantPreset plants[] = {

  {
    "Cabai",
    40, 60,
    18, 30,
    30, 35
  },

  {
    "Tomat",
    40, 60,
    18, 30,
    30, 35
  },

  {
    "Selada",
    50, 65,
    15, 22,
    25, 30
  },

  {
    "Bonsai Beringin",
    40, 60,
    18, 30,
    30, 35
  }

};

const int PLANT_COUNT = 4;

// ================= PARAMETER SISTEM =================
int moistureMin = 40;
int moistureMax = 60;

float temperatureMin = 18;
float temperatureMax = 30;

// Status pengaturan
bool presetMode = true;

int selectedPlant = 0;

// ================= STATUS SISTEM =================
enum SystemState {
  MONITORING,
  AUTO_WATERING,
  AUTO_SOAKING
};

SystemState systemState = MONITORING;

bool automaticMode = true;
bool manualPump = false;
bool pumpOn = false;

unsigned long stateStartTime = 0;

// ================= DATA SENSOR =================
int soilPercent = 0;
int soilRaw = 0;

float airTemperature = NAN;
float airHumidity = NAN;
float soilTemperature = NAN;

bool soilValid = false;
bool dhtValid = false;
bool ds18b20Valid = false;

// ================= STATUS SUHU =================
int temperatureStatus = 0;

// 0 = Normal
// 1 = Peringatan
// 2 = Sangat tinggi
// 3 = Suhu rendah

// ================= FUNGSI STATUS SISTEM =================
void printSystemStatus() {

  Serial.println();
  Serial.println("========== SMART GARDEN ==========");

  Serial.print("Mode Pompa       : ");
  Serial.println(automaticMode ? "OTOMATIS" : "MANUAL");

  Serial.print("Mode Parameter   : ");
  Serial.println(presetMode ? "PRESET" : "MANUAL");

  Serial.print("Jenis Tanaman    : ");
  Serial.println(plants[selectedPlant].name);

  Serial.print("Status Pompa     : ");
  Serial.println(pumpOn ? "MENYALA" : "MATI");

  Serial.println("----------------------------------");

  Serial.print("Kelembapan Tanah : ");

  if (soilValid) {
    Serial.print(soilPercent);
    Serial.println(" %");
  } else {
    Serial.println("Tidak tersedia");
  }

  Serial.print("Suhu Udara       : ");

  if (dhtValid) {
    Serial.print(airTemperature);
    Serial.println(" C");
  } else {
    Serial.println("Tidak tersedia");
  }

  Serial.print("Kelembapan Udara : ");

  if (dhtValid) {
    Serial.print(airHumidity);
    Serial.println(" %");
  } else {
    Serial.println("Tidak tersedia");
  }

  Serial.print("Suhu Tanah       : ");

  if (ds18b20Valid) {
    Serial.print(soilTemperature);
    Serial.println(" C");
  } else {
    Serial.println("Tidak tersedia");
  }

  Serial.println("----------------------------------");

  Serial.print("Batas Kelembapan : ");
  Serial.print(moistureMin);
  Serial.print(" - ");
  Serial.print(moistureMax);
  Serial.println(" %");

  Serial.print("Batas Suhu Tanah : ");
  Serial.print(temperatureMin);
  Serial.print(" - ");
  Serial.print(temperatureMax);
  Serial.println(" C");

  Serial.println("==================================");
}

// ================= KIRIM PARAMETER KE BLYNK =================
void sendParameters() {

  if (!Blynk.connected()) {
    return;
  }

  Blynk.virtualWrite(V7, moistureMin);
  Blynk.virtualWrite(V8, moistureMax);

  Blynk.virtualWrite(V9, temperatureMin);
  Blynk.virtualWrite(V10, temperatureMax);
}

// ================= TERAPKAN PRESET =================
void applyPreset() {

  if (selectedPlant < 0 ||
      selectedPlant >= PLANT_COUNT) {
    return;
  }

  PlantPreset p = plants[selectedPlant];

  moistureMin = p.moistureMin;
  moistureMax = p.moistureMax;

  temperatureMin = p.temperatureMin;
  temperatureMax = p.temperatureMax;

  Serial.println();
  Serial.println(">>> PRESET TANAMAN DITERAPKAN");

  Serial.print("Tanaman           : ");
  Serial.println(p.name);

  Serial.print("Kelembapan        : ");
  Serial.print(moistureMin);
  Serial.print(" - ");
  Serial.print(moistureMax);
  Serial.println(" %");

  Serial.print("Suhu Tanah        : ");
  Serial.print(temperatureMin);
  Serial.print(" - ");
  Serial.print(temperatureMax);
  Serial.println(" C");

  sendParameters();

  printSystemStatus();
}

// ================= BATAS PERINGATAN SUHU =================
float getTemperatureWarning() {

  if (presetMode) {
    return plants[selectedPlant].temperatureWarning;
  }

  // Mode manual:
  // Peringatan 5 C di atas batas maksimum.
  return temperatureMax + 5.0;
}

float getTemperatureCritical() {

  if (presetMode) {
    return plants[selectedPlant].temperatureCritical;
  }

  // Mode manual:
  // Suhu sangat tinggi 10 C di atas batas maksimum.
  return temperatureMax + 10.0;
}

// ================= STATUS SUHU TANAH =================
void checkSoilTemperature() {

  if (!ds18b20Valid) {
    temperatureStatus = 0;
    return;
  }

  float warning = getTemperatureWarning();
  float critical = getTemperatureCritical();

  if (soilTemperature < temperatureMin) {

    temperatureStatus = 3;

    Serial.println(">>> SUHU TANAH RENDAH!");

  }

  else if (soilTemperature > critical) {

    temperatureStatus = 2;

    Serial.println(">>> SUHU TANAH SANGAT TINGGI!");

  }

  else if (soilTemperature > warning) {

    temperatureStatus = 1;

    Serial.println(">>> PERINGATAN SUHU TANAH TINGGI!");

  }

  else {

    temperatureStatus = 0;

  }

  if (Blynk.connected()) {

    Blynk.virtualWrite(
      V14,
      temperatureStatus == 1 ||
      temperatureStatus == 2 ||
      temperatureStatus == 3
    );

  }
}

// ================= KONTROL POMPA =================
void setPump(bool state) {

  pumpOn = state;

  digitalWrite(
    RELAY_PIN,
    state ? RELAY_ON : RELAY_OFF
  );

  if (Blynk.connected()) {
    Blynk.virtualWrite(V6, pumpOn ? 1 : 0);
  }

  Serial.print(">>> POMPA: ");
  Serial.println(pumpOn ? "ON" : "OFF");
}

// ================= SENSOR BOLEH MEMBACA =================
bool sensorEnabled() {

  return (
    !pumpOn &&
    !(automaticMode &&
      systemState == AUTO_SOAKING)
  );
}

// ================= MULAI PENYIRAMAN =================
void startAutomaticWatering() {

  if (!automaticMode || !soilValid) {
    return;
  }

  Serial.println();
  Serial.println(">>> TANAH TERDETEKSI KERING");
  Serial.println(">>> PENYIRAMAN OTOMATIS DIMULAI");

  systemState = AUTO_WATERING;

  stateStartTime = millis();

  setPump(true);
}

// ================= SELESAI PENYIRAMAN =================
void finishAutomaticWatering() {

  Serial.println(">>> PENYIRAMAN SELESAI");
  Serial.println(">>> POMPA DIMATIKAN");

  systemState = AUTO_SOAKING;

  stateStartTime = millis();

  setPump(false);

  Serial.println(">>> MASA PENYERAPAN 30 DETIK");
}

// ================= SELESAI PENYERAPAN =================
void finishSoaking() {

  Serial.println(">>> MASA PENYERAPAN SELESAI");
  Serial.println(">>> SENSOR AKTIF KEMBALI");

  systemState = MONITORING;

  stateStartTime = 0;
}

// ================= MENGELOLA SIKLUS =================
void manageSystem() {

  if (!automaticMode) {
    return;
  }

  unsigned long currentTime = millis();

  if (systemState == AUTO_WATERING) {

    if (currentTime - stateStartTime >=
        WATERING_DURATION) {

      finishAutomaticWatering();

    }

  }

  else if (systemState == AUTO_SOAKING) {

    if (currentTime - stateStartTime >=
        SOAKING_DURATION) {

      finishSoaking();

    }

  }
}

// ================= MEMBACA SENSOR =================
void sendSensorData() {

  if (!sensorEnabled()) {
    return;
  }

  Serial.println();
  Serial.println(">>> MEMBACA SENSOR...");

  // -------- SOIL MOISTURE --------
  soilRaw = analogRead(SOIL_PIN);

  soilValid = (
    soilRaw >= 100 &&
    soilRaw <= 4000
  );

  if (soilValid) {

    soilPercent = map(
      soilRaw,
      SOIL_DRY_RAW,
      SOIL_WET_RAW,
      0,
      100
    );

    soilPercent = constrain(
      soilPercent,
      0,
      100
    );

  }

  // -------- DHT22 --------
  airHumidity = dht.readHumidity();

  airTemperature = dht.readTemperature();

  dhtValid = (
    !isnan(airTemperature) &&
    !isnan(airHumidity)
  );

  // -------- DS18B20 --------
  soilSensor.requestTemperatures();

  soilTemperature = soilSensor.getTempCByIndex(0);

  ds18b20Valid = (
    soilTemperature != DEVICE_DISCONNECTED_C &&
    soilTemperature >= -55 &&
    soilTemperature <= 125
  );

  // -------- KIRIM DATA BLYNK --------
  if (Blynk.connected()) {

    if (soilValid) {
      Blynk.virtualWrite(V0, soilPercent);
    }

    if (dhtValid) {

      Blynk.virtualWrite(V1, airTemperature);

      Blynk.virtualWrite(V2, airHumidity);

    }

    if (ds18b20Valid) {

      Blynk.virtualWrite(V3, soilTemperature);

    }

    Blynk.virtualWrite(V13, soilValid ? 1 : 0);

  }

  // -------- STATUS SUHU --------
  checkSoilTemperature();

  // -------- TAMPILKAN STATUS --------
  printSystemStatus();

  // -------- LOGIKA PENYIRAMAN --------
  if (
    automaticMode &&
    soilValid &&
    systemState == MONITORING
  ) {

    if (soilPercent < moistureMin) {

      startAutomaticWatering();

    }

    else if (soilPercent <= moistureMax) {

      Serial.println(">>> KELEMBAPAN TANAH NORMAL");

    }

    else {

      Serial.println(">>> TANAH CUKUP BASAH");

    }

  }

}

// ================= BLYNK V4 =================
// Switch kontrol pompa manual
BLYNK_WRITE(V4) {

  manualPump = (param.asInt() == 1);

  if (automaticMode) {

    Serial.println(
      "Kontrol manual ditolak: mode otomatis aktif."
    );

    manualPump = false;

    if (Blynk.connected()) {
      Blynk.virtualWrite(V4, 0);
    }

    return;
  }

  setPump(manualPump);

}

// ================= BLYNK V5 =================
// 0 = OTOMATIS
// 1 = MANUAL
BLYNK_WRITE(V5) {

  bool newMode = (param.asInt() == 0);

  if (newMode == automaticMode) {
    return;
  }

  automaticMode = newMode;

  // Reset siklus
  systemState = MONITORING;

  stateStartTime = 0;

  manualPump = false;

  setPump(false);

  if (Blynk.connected()) {
    Blynk.virtualWrite(V4, 0);
  }

  Serial.println(">>> MODE POMPA BERUBAH");

  printSystemStatus();

}

// ================= BLYNK V7 =================
// Kelembapan minimum
BLYNK_WRITE(V7) {

  if (presetMode) {
    Blynk.virtualWrite(V7, moistureMin);
    return;
  }

  moistureMin = constrain(param.asInt(), 0, 99);

  if (moistureMin >= moistureMax) {
    moistureMax = moistureMin + 1;
  }

  sendParameters();

  printSystemStatus();

}

// ================= BLYNK V8 =================
// Kelembapan maksimum
BLYNK_WRITE(V8) {

  if (presetMode) {
    Blynk.virtualWrite(V8, moistureMax);
    return;
  }

  moistureMax = constrain(param.asInt(), 1, 100);

  if (moistureMax <= moistureMin) {
    moistureMin = moistureMax - 1;
  }

  sendParameters();

  printSystemStatus();

}

// ================= BLYNK V9 =================
// Suhu minimum
BLYNK_WRITE(V9) {

  if (presetMode) {
    Blynk.virtualWrite(V9, temperatureMin);
    return;
  }

  temperatureMin = constrain(
    param.asDouble(),
    0.0,
    49.0
  );

  if (temperatureMin >= temperatureMax) {
    temperatureMax = temperatureMin + 1.0;
  }

  sendParameters();

  printSystemStatus();

}

// ================= BLYNK V10 =================
// Suhu maksimum
BLYNK_WRITE(V10) {

  if (presetMode) {
    Blynk.virtualWrite(V10, temperatureMax);
    return;
  }

  temperatureMax = constrain(
    param.asDouble(),
    1.0,
    50.0
  );

  if (temperatureMax <= temperatureMin) {
    temperatureMin = temperatureMax - 1.0;
  }

  sendParameters();

  printSystemStatus();

}

// ================= BLYNK V11 =================
// Pilihan jenis tanaman
// 0 = Cabai
// 1 = Tomat
// 2 = Selada
// 3 = Bonsai Beringin
BLYNK_WRITE(V11) {

  int newPlant = param.asInt();

  if (
    newPlant < 0 ||
    newPlant >= PLANT_COUNT
  ) {
    return;
  }

  selectedPlant = newPlant;

  Serial.print(">>> TANAMAN DIPILIH: ");

  Serial.println(plants[selectedPlant].name);

  if (presetMode) {
    applyPreset();
  }

}

// ================= BLYNK V12 =================
// 0 = MANUAL
// 1 = PRESET
BLYNK_WRITE(V12) {

  bool newPresetMode = (param.asInt() == 1);

  if (newPresetMode == presetMode) {
    return;
  }

  presetMode = newPresetMode;

  Serial.println();
  Serial.println(">>> METODE PENGATURAN BERUBAH");

  if (presetMode) {

    applyPreset();

  }

  else {

    Serial.println(">>> MODE MANUAL AKTIF");

    Serial.println(
      "Silakan atur parameter V7 - V10."
    );

    printSystemStatus();

  }

}

// ================= KETIKA TERHUBUNG BLYNK =================
BLYNK_CONNECTED() {

  Serial.println(">>> BLYNK TERHUBUNG");

  // Sinkronisasi nilai dari server
  Blynk.syncVirtual(
    V5,
    V12,
    V11,
    V7,
    V8,
    V9,
    V10,
    V4
  );

}

// ================= SETUP =================
void setup() {

  Serial.begin(115200);

  // -------- RELAY --------
  pinMode(RELAY_PIN, OUTPUT);

  digitalWrite(RELAY_PIN, RELAY_OFF);

  // -------- ADC --------
  analogReadResolution(12);

  // -------- SENSOR --------
  dht.begin();

  soilSensor.begin();

  soilSensor.setResolution(12);

  // -------- STATUS AWAL --------
  pumpOn = false;

  automaticMode = true;

  presetMode = true;

  selectedPlant = 0;

  systemState = MONITORING;

  // Terapkan preset awal Cabai
  applyPreset();

  Serial.println();
  Serial.println("====================================");
  Serial.println("       SMART GARDEN ESP32");
  Serial.println("====================================");

  printSystemStatus();

  // -------- BLYNK --------
  Blynk.begin(
    BLYNK_AUTH_TOKEN,
    ssid,
    pass
  );

  // -------- TIMER --------
  timer.setInterval(
    SENSOR_INTERVAL,
    sendSensorData
  );

  timer.setInterval(
    100L,
    manageSystem
  );

  Serial.println(">>> SMART GARDEN SIAP");

}

// ================= LOOP =================
void loop() {

  Blynk.run();

  timer.run();

}
