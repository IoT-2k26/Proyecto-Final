/*
  ============================================================
  Cajero automatico completo - Arduino UNO R4 WiFi + AWS IoT Core
  ------------------------------------------------------------
  - Teclado 4x4: Filas A0..A3 | Columnas A4, D11, D10, D13
  - Motor 28BYJ-48 + ULN2003: IN1..IN4 -> D6, D7, D8, D9
  - TMP36: VOUT -> A5
  - MPU6050: SDA / SCL (I2C)
  - LED alerta rojo: D4 (con resistencia 220 ohm)
  - Buzzer: D5
  ============================================================
*/

#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <Stepper.h>
#include <WiFiS3.h>
#include <Wire.h>

// ============================================================
// 1. CONFIGURACION WI-FI Y AWS IOT CORE (CAMBIAR)
// ============================================================
const char WIFI_SSID[]     = "UTN";
const char WIFI_PASSWORD[] = "";

const char IOT_ENDPOINT[]  = "axgm5o2a93s3y-ats.iot.us-east-1.amazonaws.com";
const int  IOT_PORT        = 8883;
const char CLIENT_ID[]     = "atm-01";
const char ATM_ID[]        = "atm-01";

const char TOPIC_RETIROS[]  = "atm/atm-01/transacciones";
const char TOPIC_SENSORES[] = "atm/atm-01/sensores";
const char TOPIC_ALERTAS[]  = "atm/atm-01/alertas";

const char DEVICE_CERT[] = R"EOF(
----BEGIN CERTIFICATE-----
MIIDWTCCAkGgAwIBAgIUZhui7Uplxj/+RJc2CFkJifC1YkowDQYJKoZIhvcNAQEL
BQAwTTFLMEkGA1UECwxCQW1hem9uIFdlYiBTZXJ2aWNlcyBPPUFtYXpvbi5jb20g
SW5jLiBMPVNlYXR0bGUgU1Q9V2FzaGluZ3RvbiBDPVVTMB4XDTI2MTIwNDE4Mjgx
NloXDTQ5MTIzMTIzNTk1OVowHjEcMBoGA1UEAwwTQVdTIElvVCBDZXJ0aWZpY2F0
ZTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBAO6KDKyW4WJPu6cBZEhf
NDdVT0uWWK5jXxOEac5yeZDiF9T4qWl1uNaIk7NUMl+IBoWS5O5wP5xLHjVnTfi4
8F3zULCHYnk8XnmfXqsyttmPKknmxQ8zzyekhZlnIZyRO2gb1pEiVsodCLIDlA28
rkhOrQgtK2qj4S4IvX4KdfgHq/vEEFWzFsN/nPhPkLNoluw5pnitvvLd9mnd1i8F
0V/wKB9iuWikvDExk9T47LXqWJwHKxCT9C6x2UBIrocdolna/T0xWZq+jfZSadUi
q81UB/rSAC2kLfETfR8+6uGaU332QKd9Z+qxT9oW7e/WEnour/dOoxtwMQDqkTvC
fksCAwEAAaNgMF4wHwYDVR0jBBgwFoAUhtjEoIPbzZIwmoyVigLP5/SkDqowHQYD
VR0OBBYEFB3+wDy1LSTgDpHxTKXSJNBYf+oUMAwGA1UdEwEB/wQCMAAwDgYDVR0P
AQH/BAQDAgeAMA0GCSqGSIb3DQEBCwUAA4IBAQBb8ZtYs8H6iuNY0O3Wyez6c53y
C1/uhIUfTACR2B3s2RPDk8OoWFTe75AeegxtAy/X3a0U1vGlg17aB3vNvrV6go/4
78/KQwNdGDjSVcCeefszVD2u6xaz7TYQLNu6Oe98jWF2em+HWstbx0IRWP8tVBGp
Q2yRcLrjH8YBeZEnawNGUBVK+YHvmuMdEft6JyyuN1dCHMmIuit19+ET1d5giUMQ
CC+I8noPwMhdK54KMj92/9qAuVcDK/REjd7M2PjVdVUxm8EMYjd9Ewz3obZf9ZT9
BoBYqhBDnbnCfN0/FcJCFJlrU1Nlu2wG1NeUWGqUqMmN7hdclDsKvRjl9hgY
-----END CERTIFICATE-----
)EOF";

const char PRIVATE_KEY[] = R"EOF(
-----BEGIN RSA PRIVATE KEY-----
MIIEpQIBAAKCAQEA7ooMrJbhYk+7pwFkSF80N1VPS5ZYrmNfE4RpznJ5kOIX1Pip
aXW41oiTs1QyX4gGhZLk7nA/nEseNWdN+LjwXfNQsIdieTxeeZ9eqzK22Y8qSebF
DzPPJ6SFmWchnJE7aBvWkSJWyh0IsgOUDbyuSE6tCC0raqPhLgi9fgp1+Aer+8QQ
VbMWw3+c+E+Qs2iW7DmmeK2+8t32ad3WLwXRX/AoH2K5aKS8MTGT1PjstepYnAcr
EJP0LrHZQEiuhx2iWdr9PTFZmr6N9lJp1SKrzVQH+tIALaQt8RN9Hz7q4ZpTffZA
p31n6rFP2hbt79YSei6v906jG3AxAOqRO8J+SwIDAQABAoIBADbvWg3hTZSrkiba
/jJgopDft7xLqq62ue2vwAJIgNCqERz+C137O49EsudIy7UOiZn3g3uaJDwlXJal
7OIMDWdFot6Uv0v2aDeQSWgZ7NxbyTxtxhJDN0EE9bOneakqFUlbp+WSx/QSDa+Z
fV5Qhr6mR9krNeWASlqkrqc5V4PAJrrnyVZ76+msWltKvg27V7JR58Fyud3ZTB6V
mb4yxbMn/H6xZJ6wq+BdXjS0/MqCLHbQ+uwucRo1Fwsz8CJyL2QthENUKyF0UBRn
3MTSMmHyyHXGS7O1Yq2fBdUyT+V+ep6Vme7SseLPgFKMLZYeFigTOawn80XvMy5f
JUDgObECgYEA+VviR+sGK0KZTyLEEjJONH26OwFQ0z1ldjb2KXisPfo3CSOaz+o3
qEOqg7IzXg2FAZ/KkRos7iaUNhV0zY3wcOoarxFj8c1opvFRMMG3NTTq2jfY2Za7
1U3CqmID1K54pILrfDS87hi/0E7iT7VWQhRvvrBWFm539m71elA+V/kCgYEA9ORl
zp651n69spvFt5a0jqxHPfPaLRXx6Wm/C9pRB2X3Rh6AxS2IHzCOKQRfl9wG+7/h
Uat6L2x5RrAt552hPxnxyqMi3eClricDedLDWrVLIgx4uiM2MWfnlhkb2+gFCJqp
vSFx2OXQz6byMc44+miJvRAxDtcYEEaBzvxigWMCgYEAvVRmmvR32qDWhp9+/9Hy
TyinHeYB2GHlh7xza0mUffpdjzLZeMP9PmUiMpw7JE5fjrwksceOFcR1BBuGdAwx
Y4pceFBb8lxj+V2Ap+Rtlph3OPjuTUeFlo9UHsoM3o8aSs6cvdHNIXrpKOC8NIka
1VFvBvocYyu9Kf9Vo2kJ7QECgYEAmxHBcbvKm4s33dCLu3v/q1Rl7FHsdp4tyArB
AeVlZ9TmZo1MJw904aMicdCmI4gdF+7h45A816jNhrhq6P5Eq6tnE1SH8I2e/A8S
QWL3dwnToKTbEarYVyKfX8lYfcCG53LgRrXV3G1x8vuY43bdV5s4lPKazfXf8/Zh
nkrsqVcCgYEAu/3os23y6gNXJFYc6K+e/eMVXYvLD/DVcecUtjVHsaQpnP6+0459
5QHjRLVBq/KN7hMA1lQi1bW87ugGQELrh1CUmUN1Ciw9iT5GHU9HfMMGU0fnY2Lw
+Xzl+BO2fAYEsqUMsxtffOuj2mqjl/aQldhi+nLgGCT9vbJ5Akgrptc=
-----END RSA PRIVATE KEY-----
)EOF";

// ============================================================
// 2. CONFIGURACION DEL CAJERO Y UMBRALES
// ============================================================
const char CODIGO_UNICO[]      = "2026";
const byte MAX_INTENTOS        = 3;
const int  VALOR_BILLETE       = 100;
int        billetesDisponibles = 20;

const int PASOS_POR_VUELTA     = 2048;
const int VELOCIDAD_RPM        = 10;

const float UMBRAL_TEMP_C      = 45.0;   // sobrecalentamiento
const float UMBRAL_GOLPE_G     = 1.80;   // movimiento anormal / golpe
const unsigned long INTERVALO_SENSORES_MS = 5000;

// ============================================================
// 3. HARDWARE Y RED
// ============================================================
const uint8_t PIN_LED_ALERTA = 4;
const uint8_t PIN_BUZZER     = 5;
const uint8_t PIN_TMP36      = A5;

Stepper motor(PASOS_POR_VUELTA, 6, 8, 7, 9);
const uint8_t PINES_MOTOR[4] = {6, 7, 8, 9};

Adafruit_MPU6050 mpu;
bool mpuDisponible = false;

WiFiSSLClient wifiClient;
PubSubClient  mqttClient(wifiClient);
unsigned long ultimoEnvioSensor = 0;

// ============================================================
// 4. TECLADO 4x4
// ============================================================
const byte FILAS    = 4;
const byte COLUMNAS = 4;
const byte pinesFilas[FILAS]       = {A0, A1, A2, A3};
const byte pinesColumnas[COLUMNAS] = {A4, 11, 10, 13};

const char teclas[FILAS][COLUMNAS] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

void apagarBobinas() {
  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(PINES_MOTOR[i], LOW);
  }
}

void activarAlertaLocal(const char* tipo, float valor) {
  Serial.print(F("[ALERTA] "));
  Serial.print(tipo);
  Serial.print(F(" -> "));
  Serial.println(valor);

  digitalWrite(PIN_LED_ALERTA, HIGH);
  tone(PIN_BUZZER, 1200, 400);
  delay(450);
  digitalWrite(PIN_LED_ALERTA, LOW);
}

char escanearTeclado() {
  for (byte f = 0; f < FILAS; f++) {
    digitalWrite(pinesFilas[f], LOW);
    for (byte c = 0; c < COLUMNAS; c++) {
      if (digitalRead(pinesColumnas[c]) == LOW) {
        digitalWrite(pinesFilas[f], HIGH);
        return teclas[f][c];
      }
    }
    digitalWrite(pinesFilas[f], HIGH);
  }
  return '\0';
}

float leerTemperaturaC() {
  int lectura = analogRead(PIN_TMP36);
  float voltaje = lectura * (5.0 / 1023.0);
  return (voltaje - 0.5) * 100.0;
}

float leerAceleracionG() {
  if (!mpuDisponible) return 1.0;
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  float mag = sqrt(
    a.acceleration.x * a.acceleration.x +
    a.acceleration.y * a.acceleration.y +
    a.acceleration.z * a.acceleration.z
  ) / 9.80665;
  return mag;
}

// ============================================================
// 5. CONEXION Y PUBLICACION MQTT
// ============================================================
void conectarWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.print(F("Conectando Wi-Fi: "));
  Serial.println(WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - inicio < 15000) {
    delay(500);
    Serial.print('.');
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print(F("Wi-Fi listo. IP: "));
    Serial.println(WiFi.localIP());
  }
}

void conectarMQTT() {
  if (WiFi.status() != WL_CONNECTED) conectarWiFi();
  if (WiFi.status() != WL_CONNECTED || mqttClient.connected()) return;

  wifiClient.setX509Certificate(DEVICE_CERT, PRIVATE_KEY);
  mqttClient.setServer(IOT_ENDPOINT, IOT_PORT);

  Serial.print(F("Conectando AWS IoT como "));
  Serial.println(CLIENT_ID);
  if (mqttClient.connect(CLIENT_ID)) {
    Serial.println(F("Conectado a AWS IoT Core!"));
  } else {
    Serial.print(F("Error MQTT rc="));
    Serial.println(mqttClient.state());
  }
}

String timestampISO() {
  unsigned long segs = millis() / 1000;
  char buf[32];
  snprintf(buf, sizeof(buf), "2026-12-04T15:09:%02lu+00:00", segs % 60);
  return String(buf);
}

void publicarAlerta(const char* tipo, float valor) {
  conectarMQTT();
  if (!mqttClient.connected()) return;

  JsonDocument doc;
  doc["atm_id"] = ATM_ID;
  doc["ts"]     = timestampISO();
  doc["tipo"]   = tipo;
  doc["valor"]  = round(valor * 100.0) / 100.0;

  char out[256];
  serializeJson(doc, out);
  mqttClient.publish(TOPIC_ALERTAS, out);
}

void publicarRetiro(int billetes, int monto) {
  conectarMQTT();
  if (!mqttClient.connected()) {
    Serial.println(F("[MQTT] Sin conexion para publicar retiro."));
    return;
  }

  JsonDocument doc;
  doc["atm_id"]    = ATM_ID;
  doc["ts"]        = timestampISO();
  doc["tipo"]      = "retiro";
  doc["monto"]     = monto;
  doc["billetes"]  = billetes;
  doc["resultado"] = "ok";

  char out[256];
  serializeJson(doc, out);
  if (mqttClient.publish(TOPIC_RETIROS, out)) {
    Serial.print(F("[MQTT] Retiro guardado/enviado -> "));
    Serial.println(out);
  }
}

void monitorearSensoresYSeguridad() {
  float tempC  = leerTemperaturaC();
  float accelG = leerAceleracionG();

  if (accelG > UMBRAL_GOLPE_G) {
    activarAlertaLocal("movimiento_anormal_o_golpe", accelG);
    publicarAlerta("golpe", accelG);
  }
  if (tempC > UMBRAL_TEMP_C) {
    activarAlertaLocal("sobrecalentamiento", tempC);
    publicarAlerta("sobrecalentamiento", tempC);
  }

  unsigned long ahora = millis();
  if (ahora - ultimoEnvioSensor < INTERVALO_SENSORES_MS) return;
  ultimoEnvioSensor = ahora;

  conectarMQTT();
  if (!mqttClient.connected()) return;

  JsonDocument doc;
  doc["atm_id"]  = ATM_ID;
  doc["ts"]      = timestampISO();
  doc["temp_c"]  = round(tempC * 100.0) / 100.0;
  doc["accel_g"] = round(accelG * 1000.0) / 1000.0;

  char out[256];
  serializeJson(doc, out);
  if (mqttClient.publish(TOPIC_SENSORES, out)) {
    Serial.print(F("[MQTT] Sensores -> "));
    Serial.println(out);
  }
}

char esperarTecla() {
  char tecla = '\0';
  while (tecla == '\0') {
    mqttClient.loop();
    monitorearSensoresYSeguridad();
    tecla = escanearTeclado();
    delay(5);
  }
  delay(30);
  while (escanearTeclado() != '\0') {
    mqttClient.loop();
    delay(5);
  }
  delay(30);
  return tecla;
}

bool leerNumero(String &resultado, byte maxDigitos, bool oculto) {
  resultado = "";
  while (true) {
    char tecla = esperarTecla();
    if (tecla >= '0' && tecla <= '9') {
      if (resultado.length() < maxDigitos) {
        resultado += tecla;
        Serial.print(oculto ? '*' : tecla);
      }
    } else if (tecla == 'D') {
      if (resultado.length() > 0) {
        resultado.remove(resultado.length() - 1);
        Serial.print(F(" [borrado] "));
      }
    } else if (tecla == '#') {
      if (resultado.length() > 0) {
        Serial.println();
        return true;
      }
    } else if (tecla == '*') {
      Serial.println();
      return false;
    }
  }
}

bool pedirCodigo() {
  for (byte intento = 1; intento <= MAX_INTENTOS; intento++) {
    Serial.println();
    Serial.println(F("Ingrese codigo y presione # (* cancelar):"));
    Serial.print(F("> "));
    String codigo;
    if (!leerNumero(codigo, 4, true)) {
      Serial.println(F("Operacion cancelada."));
      return false;
    }
    if (codigo == CODIGO_UNICO) {
      Serial.println(F("Codigo correcto."));
      return true;
    }
    Serial.print(F("Codigo incorrecto. Intento "));
    Serial.print(intento);
    Serial.print(F("/"));
    Serial.println(MAX_INTENTOS);
  }
  activarAlertaLocal("intento_no_autorizado", MAX_INTENTOS);
  publicarAlerta("intento_no_autorizado", MAX_INTENTOS);
  Serial.println(F("Demasiados intentos. Alerta enviada."));
  return false;
}

int pedirMonto() {
  while (true) {
    Serial.println();
    Serial.print(F("Billetes disponibles: "));
    Serial.print(billetesDisponibles);
    Serial.print(F(" (max "));
    Serial.print(billetesDisponibles * VALOR_BILLETE);
    Serial.println(F(")"));
    Serial.println(F("Digite monto (multiplo de 100) y presione #:"));
    Serial.print(F("> "));

    String texto;
    if (!leerNumero(texto, 4, false)) {
      Serial.println(F("Operacion cancelada."));
      return 0;
    }

    long monto = texto.toInt();
    if (monto <= 0 || monto % VALOR_BILLETE != 0) {
      Serial.println(F("Monto invalido. Debe ser multiplo de 100."));
    } else if (monto / VALOR_BILLETE > billetesDisponibles) {
      Serial.println(F("Sin suficientes billetes."));
    } else {
      return (int)(monto / VALOR_BILLETE);
    }
  }
}

void dispensar(int billetes) {
  Serial.println();
  Serial.print(F("Dispensando "));
  Serial.print(billetes);
  Serial.println(F(" billete(s)..."));

  for (int i = 1; i <= billetes; i++) {
    Serial.print(F("  Billete "));
    Serial.print(i);
    Serial.print(F("/"));
    Serial.println(billetes);
    motor.step(PASOS_POR_VUELTA);
    apagarBobinas();
    delay(500);
  }

  billetesDisponibles -= billetes;
  int montoRetirado = billetes * VALOR_BILLETE;

  Serial.println(F("Retiro completado, Muchas gracias."));
  Serial.print(F("Billetes restantes: "));
  Serial.println(billetesDisponibles);

  publicarRetiro(billetes, montoRetirado);
}

// ============================================================
// 6. SETUP Y LOOP
// ============================================================
void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}

  pinMode(PIN_LED_ALERTA, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_LED_ALERTA, LOW);

  for (byte f = 0; f < FILAS; f++) {
    pinMode(pinesFilas[f], OUTPUT);
    digitalWrite(pinesFilas[f], HIGH);
  }
  for (byte c = 0; c < COLUMNAS; c++) {
    pinMode(pinesColumnas[c], INPUT_PULLUP);
  }

  motor.setSpeed(VELOCIDAD_RPM);
  apagarBobinas();

  Wire.begin();
  if (mpu.begin()) {
    mpuDisponible = true;
    mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
    mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
    Serial.println(F("MPU6050 iniciado."));
  } else {
    Serial.println(F("MPU6050 no detectado (se usara valor base 1.0g)."));
  }

  conectarWiFi();
  conectarMQTT();
  Serial.println(F("=== CAJERO ATM-01 LISTO ==="));
}

void loop() {
  mqttClient.loop();
  monitorearSensoresYSeguridad();

  Serial.println();
  Serial.println(F("--------------------------------------------"));

  if (billetesDisponibles == 0) {
    Serial.println(F("Cajero sin efectivo."));
    while (true) {
      mqttClient.loop();
      monitorearSensoresYSeguridad();
      delay(1000);
    }
  }

  Serial.println(F("Presione * para iniciar retiro."));
  while (esperarTecla() != '*') {
    Serial.println(F("Presione * para iniciar."));
  }

  if (!pedirCodigo()) return;

  int billetes = pedirMonto();
  if (billetes == 0) return;

  dispensar(billetes);
}