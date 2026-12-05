#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Stepper.h>
#include <math.h>

// Los JSON salen por Serial1 (pines D1/TX y GND -> adaptador USB-TTL).
// Serial (USB) queda libre para los pasos del cajero en el Monitor Serie.
#define JSON_PORT Serial1

// ======================================================
// IDENTIFICACION Y CONFIGURACION
// ======================================================

const char ATM_ID[] = "atm-01";
const char CODIGO_UNICO[] = "2026";

const byte MAX_INTENTOS = 3;
const int VALOR_BILLETE = 100;

int billetesDisponibles = 20;

// Los JSON salen por Serial1 desde el inicio. Tecla A los activa/desactiva.
bool mostrarJson = true;

// ======================================================
// PINES - ARDUINO UNO R4 WIFI
// ======================================================

// Teclado 4x4
const byte FILAS = 4;
const byte COLUMNAS = 4;

const byte pinesFilas[FILAS] = {2, 3, 4, 5};
const byte pinesColumnas[COLUMNAS] = {10, 11, 12, 13};

const char teclas[FILAS][COLUMNAS] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

// Sensores y actuadores
const byte PIN_TERMISTOR = A0;
const byte PIN_BUZZER = A1;
const byte PIN_LED_ROJO = A2;
const byte PIN_LED_VERDE = A3;

// Motor 28BYJ-48 + ULN2003
const int PASOS_POR_VUELTA = 2048;
const int VELOCIDAD_RPM = 10;

Stepper motor(PASOS_POR_VUELTA, 6, 8, 7, 9);
const byte PINES_MOTOR[4] = {6, 7, 8, 9};

// ======================================================
// TERMISTOR NTC
// ======================================================

// Resistencia fija del divisor (la de 10k)
const float RESISTENCIA_REFERENCIA = 10000.0;

// Termistor de 100k a 25 C (marca 104). Si fuera de 10k, poner 10000.
const float RESISTENCIA_NOMINAL = 100000.0;
const float TEMPERATURA_NOMINAL = 25.0;
const float BETA = 3950.0;

// ======================================================
// MPU6050
// ======================================================

Adafruit_MPU6050 mpu;
bool mpuDisponible = false;

// ======================================================
// UMBRALES DE SEGURIDAD
// ======================================================

// La alerta (buzzer) salta cuando la temperatura llega a 40 C o mas
// y se apaga cuando baja a 38 C
const float TEMP_MAXIMA = 40.0;
const float TEMP_RETORNO = 38.0;

const float MOVIMIENTO_MAXIMO = 1.8;
const float MOVIMIENTO_RETORNO = 1.4;

const unsigned long TIEMPO_ESTABILIDAD = 2000;
const unsigned long INTERVALO_SENSORES = 250;
const unsigned long INTERVALO_REPORTE = 5000;

// ======================================================
// VARIABLES DE ESTADO
// ======================================================

bool alertaTemperatura = false;
bool alertaMovimiento = false;

bool sistemaEnAlerta = false;

unsigned long inicioEstabilidad = 0;
unsigned long ultimaLectura = 0;
unsigned long ultimoReporte = 0;

float temperaturaActual = 25.0;
float aceleracionActual = 1.0;

// ======================================================
// COMUNICACION SERIAL JSON
// (si mostrarJson es false, no se imprime nada)
// ======================================================

void inicioEvento(const char* evento) {
  JSON_PORT.print("{\"atm_id\":\"");
  JSON_PORT.print(ATM_ID);
  JSON_PORT.print("\",\"ts_ms\":");
  JSON_PORT.print(millis());
  JSON_PORT.print(",\"evento\":\"");
  JSON_PORT.print(evento);
  JSON_PORT.print("\"");
}

void enviarEventoSistema(const char* evento) {
  if (!mostrarJson) return;

  inicioEvento(evento);
  JSON_PORT.println("}");
}

void enviarEventoSensor() {
  if (!mostrarJson) return;

  inicioEvento("sensores");

  JSON_PORT.print(",\"temperatura_c\":");
  JSON_PORT.print(temperaturaActual, 2);

  JSON_PORT.print(",\"aceleracion_g\":");
  JSON_PORT.print(aceleracionActual, 2);

  JSON_PORT.print(",\"alerta_temperatura\":");
  JSON_PORT.print(alertaTemperatura ? "true" : "false");

  JSON_PORT.print(",\"alerta_movimiento\":");
  JSON_PORT.print(alertaMovimiento ? "true" : "false");

  JSON_PORT.println("}");
}

void enviarAlerta(const char* tipo, bool activa) {
  if (!mostrarJson) return;

  inicioEvento("alerta");

  JSON_PORT.print(",\"tipo\":\"");
  JSON_PORT.print(tipo);

  JSON_PORT.print("\",\"estado\":\"");
  JSON_PORT.print(activa ? "activa" : "normal");

  JSON_PORT.println("\"}");
}

void enviarTransaccion(
  const char* resultado,
  int monto,
  int billetes
) {
  if (!mostrarJson) return;

  inicioEvento("transaccion");

  JSON_PORT.print(",\"resultado\":\"");
  JSON_PORT.print(resultado);

  JSON_PORT.print("\",\"monto\":");
  JSON_PORT.print(monto);

  JSON_PORT.print(",\"billetes\":");
  JSON_PORT.print(billetes);

  JSON_PORT.print(",\"billetes_restantes\":");
  JSON_PORT.print(billetesDisponibles);

  JSON_PORT.println("}");
}

void enviarEfectivo() {
  if (!mostrarJson) return;

  inicioEvento("efectivo");

  JSON_PORT.print(",\"billetes_disponibles\":");
  JSON_PORT.print(billetesDisponibles);

  JSON_PORT.print(",\"valor_billete\":");
  JSON_PORT.print(VALOR_BILLETE);

  JSON_PORT.println("}");
}

// ======================================================
// LED Y BUZZER
// ======================================================

void actualizarIndicadores() {
  if (sistemaEnAlerta) {
    digitalWrite(PIN_LED_VERDE, LOW);
    digitalWrite(PIN_LED_ROJO, HIGH);
    tone(PIN_BUZZER, 1000);
  } else {
    digitalWrite(PIN_LED_ROJO, LOW);
    digitalWrite(PIN_LED_VERDE, HIGH);
    noTone(PIN_BUZZER);
  }
}

// ======================================================
// LECTURA DEL TERMISTOR
// ======================================================

float leerTemperatura() {
  // Promedio de 10 lecturas para quitar ruido
  long suma = 0;
  for (byte i = 0; i < 10; i++) {
    suma += analogRead(PIN_TERMISTOR);
    delayMicroseconds(500);
  }
  float lectura = suma / 10.0;

  // Sensor desconectado o en corto: se conserva la ultima
  // temperatura valida para no disparar una alerta falsa.
  if (lectura < 1.0 || lectura > 1022.0) {
    return temperaturaActual;
  }

  // Termistor del lado de GND, resistencia fija del lado de 5V
  float resistencia = RESISTENCIA_REFERENCIA *
                      lectura / (1023.0 - lectura);

  float temperaturaK = 1.0 /
    (1.0 / (TEMPERATURA_NOMINAL + 273.15) +
    (1.0 / BETA) * log(resistencia / RESISTENCIA_NOMINAL));

  return temperaturaK - 273.15;
}

// ======================================================
// LECTURA DEL MPU6050
// ======================================================

float leerMovimiento() {
  if (!mpuDisponible) {
    return 1.0;
  }

  sensors_event_t aceleracion;
  sensors_event_t giro;
  sensors_event_t temperaturaMPU;

  mpu.getEvent(
    &aceleracion,
    &giro,
    &temperaturaMPU
  );

  float x = aceleracion.acceleration.x;
  float y = aceleracion.acceleration.y;
  float z = aceleracion.acceleration.z;

  // Magnitud total de aceleracion, expresada en g.
  float magnitud = sqrt(x * x + y * y + z * z);

  return magnitud / 9.80665;
}

// ======================================================
// MONITOREO DE SEGURIDAD
// ======================================================

void revisarSeguridad() {
  unsigned long ahora = millis();

  if (ahora - ultimaLectura < INTERVALO_SENSORES) {
    return;
  }

  ultimaLectura = ahora;

  temperaturaActual = leerTemperatura();
  aceleracionActual = leerMovimiento();

  bool temperaturaAnterior = alertaTemperatura;
  bool movimientoAnterior = alertaMovimiento;

  // Temperatura con histéresis
  if (!alertaTemperatura && temperaturaActual >= TEMP_MAXIMA) {
    alertaTemperatura = true;
  }

  if (alertaTemperatura && temperaturaActual <= TEMP_RETORNO) {
    alertaTemperatura = false;
  }

  // Movimiento con histéresis
  if (!alertaMovimiento && aceleracionActual >= MOVIMIENTO_MAXIMO) {
    alertaMovimiento = true;
  }

  if (alertaMovimiento && aceleracionActual <= MOVIMIENTO_RETORNO) {
    alertaMovimiento = false;
  }

  // Reportar cambios de estado
  if (temperaturaAnterior != alertaTemperatura) {
    enviarAlerta("temperatura", alertaTemperatura);
  }

  if (movimientoAnterior != alertaMovimiento) {
    enviarAlerta("movimiento", alertaMovimiento);
  }

  bool nuevaAlerta = alertaTemperatura || alertaMovimiento;

  if (nuevaAlerta != sistemaEnAlerta) {
    sistemaEnAlerta = nuevaAlerta;
    actualizarIndicadores();

    if (sistemaEnAlerta) {
      enviarEventoSistema("sistema_en_alerta");
    } else {
      enviarEventoSistema("sistema_normal");
      inicioEstabilidad = ahora;
    }
  }

  // Reporte periódico de sensores
  if (ahora - ultimoReporte >= INTERVALO_REPORTE) {
    ultimoReporte = ahora;
    enviarEventoSensor();
  }
}

// Espera a que las condiciones vuelvan a la normalidad.
// El cajero no acepta operaciones ni dispensa durante la alerta.
void esperarSistemaNormal() {
  while (sistemaEnAlerta) {
    revisarSeguridad();
    delay(10);
  }
}

// ======================================================
// TECLADO
// ======================================================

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

char esperarTecla() {
  while (true) {
    revisarSeguridad();
    esperarSistemaNormal();

    char tecla = escanearTeclado();

    if (tecla != '\0') {
      delay(30);

      if (escanearTeclado() == tecla) {
        while (escanearTeclado() != '\0') {
          revisarSeguridad();
          esperarSistemaNormal();
          delay(5);
        }

        // Tecla A: mostrar u ocultar los JSON
        if (tecla == 'A') {
          mostrarJson = !mostrarJson;
          Serial.println(mostrarJson ? "[JSON activado]" : "[JSON oculto]");
          continue;
        }

        return tecla;
      }
    }

    delay(5);
  }
}

// ======================================================
// LECTURA DE NUMEROS
// ======================================================

bool leerNumero(String &resultado, byte maxDigitos, bool oculto) {
  resultado = "";

  while (true) {
    char tecla = esperarTecla();

    if (tecla >= '0' && tecla <= '9') {
      if (resultado.length() < maxDigitos) {
        resultado += tecla;

        Serial.print(oculto ? '*' : tecla);
      }
    }

    else if (tecla == 'D') {
      if (resultado.length() > 0) {
        resultado.remove(resultado.length() - 1);
        Serial.print(" [borrado] ");
      }
    }

    else if (tecla == '#') {
      if (resultado.length() > 0) {
        Serial.println();
        return true;
      }
    }

    else if (tecla == '*') {
      Serial.println();
      return false;
    }
  }
}

// ======================================================
// AUTENTICACION
// ======================================================

bool pedirCodigo() {
  for (byte intento = 1; intento <= MAX_INTENTOS; intento++) {
    Serial.println("Ingrese su codigo y presione #.");
    Serial.print("> ");

    String codigo;

    if (!leerNumero(codigo, 4, true)) {
      enviarTransaccion("cancelada", 0, 0);
      return false;
    }

    if (codigo == CODIGO_UNICO) {
      Serial.println("Codigo correcto.");
      return true;
    }

    Serial.println("Codigo incorrecto.");

    enviarTransaccion("pin_incorrecto", 0, 0);
  }

  Serial.println("Demasiados intentos.");
  enviarTransaccion("bloqueada", 0, 0);

  return false;
}

// ======================================================
// SOLICITUD DEL MONTO
// ======================================================

int pedirMonto() {
  while (true) {
    Serial.print("Billetes disponibles: ");
    Serial.println(billetesDisponibles);

    Serial.println("Digite el monto, multiplo de 100.");
    Serial.println("Presione # para confirmar o * para cancelar.");
    Serial.print("> ");

    String texto;

    if (!leerNumero(texto, 4, false)) {
      enviarTransaccion("cancelada", 0, 0);
      return 0;
    }

    long monto = texto.toInt();

    if (monto <= 0 || monto % VALOR_BILLETE != 0) {
      Serial.println("Monto invalido.");
    }

    else if (monto / VALOR_BILLETE > billetesDisponibles) {
      Serial.println("Efectivo insuficiente.");
      enviarTransaccion("fondos_insuficientes", monto, 0);
    }

    else {
      return monto / VALOR_BILLETE;
    }
  }
}

// ======================================================
// MOTOR
// ======================================================

void apagarBobinas() {
  for (byte i = 0; i < 4; i++) {
    digitalWrite(PINES_MOTOR[i], LOW);
  }
}

// Movimiento por segmentos para poder revisar los sensores.
bool moverMotorSeguro(int pasos) {
  const int TAMANO_SEGMENTO = 32;

  int restante = pasos;
  int direccion = pasos >= 0 ? 1 : -1;

  while (restante != 0) {
    revisarSeguridad();
    esperarSistemaNormal();

    int segmento;

    if (abs(restante) > TAMANO_SEGMENTO) {
      segmento = TAMANO_SEGMENTO * direccion;
    } else {
      segmento = restante;
    }

    motor.step(segmento);

    restante -= segmento;
  }

  apagarBobinas();
  return true;
}

// ======================================================
// ENTREGA DE BILLETES
// ======================================================

void dispensar(int cantidad) {
  int monto = cantidad * VALOR_BILLETE;

  Serial.println("Iniciando entrega de billetes.");

  enviarTransaccion("iniciada", monto, cantidad);

  for (int i = 1; i <= cantidad; i++) {
    revisarSeguridad();
    esperarSistemaNormal();

    Serial.print("Entregando billete ");
    Serial.print(i);
    Serial.print(" de ");
    Serial.println(cantidad);

    if (!moverMotorSeguro(-PASOS_POR_VUELTA)) {
      apagarBobinas();
      return;
    }

    delay(500);
  }

  billetesDisponibles -= cantidad;

  Serial.println("Retiro completado. Muchas gracias.");

  Serial.print("Billetes restantes: ");
  Serial.println(billetesDisponibles);

  enviarTransaccion("completada", monto, cantidad);
  enviarEfectivo();
}

// ======================================================
// CONFIGURACION INICIAL
// ======================================================

void setup() {
  Serial.begin(115200);   // Cajero (Monitor Serie)
  Serial1.begin(115200);  // JSON (adaptador USB-TTL)
  Wire.begin();

  // ADC a 10 bits, igual que en la prueba del sensor
  analogReadResolution(10);

  // Teclado
  for (byte f = 0; f < FILAS; f++) {
    pinMode(pinesFilas[f], OUTPUT);
    digitalWrite(pinesFilas[f], HIGH);
  }

  for (byte c = 0; c < COLUMNAS; c++) {
    pinMode(pinesColumnas[c], INPUT_PULLUP);
  }

  // LEDs y buzzer
  pinMode(PIN_LED_ROJO, OUTPUT);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);

  // Motor
  motor.setSpeed(VELOCIDAD_RPM);
  apagarBobinas();

  // Termistor
  pinMode(PIN_TERMISTOR, INPUT);

  // MPU6050
  delay(200);

  if (mpu.begin()) {
    mpuDisponible = true;

    mpu.setAccelerometerRange(MPU6050_RANGE_4_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
  } else {
    mpuDisponible = false;
  }

  digitalWrite(PIN_LED_VERDE, HIGH);

  enviarEventoSistema("cajero_iniciado");
  enviarEfectivo();

  Serial.println("=== CAJERO ATM-01 ===");
  Serial.println("(Tecla A: mostrar/ocultar JSON)");
}

// ======================================================
// PROGRAMA PRINCIPAL
// ======================================================

void loop() {
  revisarSeguridad();
  esperarSistemaNormal();

  if (billetesDisponibles <= 0) {
    Serial.println("Cajero sin efectivo.");

    enviarEventoSistema("sin_efectivo");

    while (true) {
      revisarSeguridad();
      delay(10);
    }
  }

  Serial.println();
  Serial.println("--------------------------------");
  Serial.println("Tarjeta colocada.");
  Serial.println("Presione * para iniciar.");

  while (esperarTecla() != '*') {
    Serial.println("Presione * para comenzar.");
  }

  if (!pedirCodigo()) {
    return;
  }

  int cantidad = pedirMonto();

  if (cantidad <= 0) {
    return;
  }

  dispensar(cantidad);
}

