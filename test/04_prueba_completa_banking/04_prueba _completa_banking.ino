
/*
  ============================================================
  Cajero automatico - version Monitor Serie
  Proyecto ATM - Arduino UNO R4 WiFi
  ------------------------------------------------------------
  Entradas: teclado 4x4
  Salidas: Monitor Serie (115200)

  Flujo:
    1. Se coloca la tarjeta ficticia en el huequito.
    2. Se presiona * para comenzar.
    3. Pide el codigo unico (2026) y se confirma con #.
    4. Pide el monto a retirar (billetes de 100).
    5. El motor da 1 vuelta completa por cada billete.
    6. Imprime "Retiro completado, Muchas gracias".

  Teclas:
    0-9 = digitar
    #   = confirmar
    *   = cancelar y regresar al inicio
    D   = borrar el ultimo digito

  IMPORTANTE:
    La tarjeta es ficticia.
    El programa no detecta ni expulsa la tarjeta.

  Conexiones:
    Teclado: F1..F4 -> A0, A1, A2, A3
             C1..C4 -> A4, A5, D10, D13

    ULN2003: IN1..IN4 -> D6, D7, D8, D9
             + -> 5V
             - -> GND
  ============================================================
*/

#include <Stepper.h>

// ============================================================
// CONFIGURACION
// ============================================================

const char CODIGO_UNICO[] = "2026";
const byte MAX_INTENTOS = 3;
const int VALOR_BILLETE = 100;

int billetesDisponibles = 20;

const int PASOS_POR_VUELTA = 2048;
const int VELOCIDAD_RPM = 10;

// ============================================================
// MOTOR
// ============================================================

// Orden de conexiones para el motor 28BYJ-48
Stepper motor(PASOS_POR_VUELTA, 6, 8, 7, 9);

const uint8_t PINES_MOTOR[4] = {6, 7, 8, 9};

// Apaga las bobinas del motor
void apagarBobinas() {
  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(PINES_MOTOR[i], LOW);
  }
}

// ============================================================
// TECLADO
// ============================================================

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

// Escanea el teclado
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

// Espera una tecla y evita repeticiones
char esperarTecla() {

  char tecla = '\0';

  while (tecla == '\0') {
    tecla = escanearTeclado();
    delay(5);
  }

  delay(30);

  while (escanearTeclado() != '\0') {
    delay(5);
  }

  delay(30);

  return tecla;
}

// ============================================================
// ENTRADA DE NUMEROS POR EL TECLADO
// ============================================================

// Lee digitos hasta presionar #.
// oculto = true muestra * en lugar del digito.
// Devuelve true si confirma y false si cancela.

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

      // Borra el ultimo digito
      if (resultado.length() > 0) {

        resultado.remove(resultado.length() - 1);

        Serial.print(F("\b \b"));
        Serial.print(F(" [borrado] "));
      }
    }

    else if (tecla == '#') {

      // Confirma el numero
      if (resultado.length() > 0) {

        Serial.println();

        return true;
      }
    }

    else if (tecla == '*') {

      // Cancela la operacion
      Serial.println();

      return false;
    }
  }
}

// ============================================================
// PASOS DEL CAJERO
// ============================================================

// Solicita el codigo unico
bool pedirCodigo() {

  for (byte intento = 1; intento <= MAX_INTENTOS; intento++) {

    Serial.println();
    Serial.println(F("Ingrese su codigo y presione #."));
    Serial.println(F("Presione * para cancelar."));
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
    Serial.print(F(" de "));
    Serial.println(MAX_INTENTOS);
  }

  Serial.println();
  Serial.println(F("Demasiados intentos."));
  Serial.println(F("Operacion cancelada."));

  return false;
}

// ============================================================
// SOLICITAR MONTO
// ============================================================

// Devuelve la cantidad de billetes.
// Devuelve 0 si se cancela.

int pedirMonto() {

  while (true) {

    Serial.println();

    Serial.print(F("Billetes disponibles: "));
    Serial.print(billetesDisponibles);

    Serial.print(F(" (maximo "));
    Serial.print(billetesDisponibles * VALOR_BILLETE);
    Serial.println(F(")"));

    Serial.println(F("Digite el monto a retirar (multiplo de 100)."));
    Serial.println(F("Presione # para confirmar o * para cancelar."));
    Serial.print(F("> "));

    String texto;

    if (!leerNumero(texto, 4, false)) {

      Serial.println(F("Operacion cancelada."));

      return 0;
    }

    long monto = texto.toInt();

    if (monto <= 0 || monto % VALOR_BILLETE != 0) {

      Serial.println(F("Monto invalido. Debe ser un multiplo de 100."));
    }

    else if (monto / VALOR_BILLETE > billetesDisponibles) {

      Serial.println(F("No hay suficientes billetes en el cajero."));
    }

    else {

      return (int)(monto / VALOR_BILLETE);
    }
  }
}

// ============================================================
// DISPENSAR BILLETES
// ============================================================

void dispensar(int billetes) {

  Serial.println();

  Serial.print(F("Dispensando "));
  Serial.print(billetes);
  Serial.println(F(" billete(s)..."));

  for (int i = 1; i <= billetes; i++) {

    Serial.print(F("Billete "));
    Serial.print(i);
    Serial.print(F(" de "));
    Serial.println(billetes);

    // Una vuelta completa por cada billete
    motor.step(-PASOS_POR_VUELTA);

    apagarBobinas();

    delay(500);
  }

  billetesDisponibles -= billetes;

  Serial.println();
  Serial.println(F("Retiro completado, Muchas gracias."));

  Serial.print(F("Billetes que quedan en el cajero: "));
  Serial.println(billetesDisponibles);
}

// ============================================================
// CONFIGURACION INICIAL
// ============================================================

void setup() {

  Serial.begin(115200);

  while (!Serial && millis() < 3000) {}

  // Configurar teclado
  for (byte f = 0; f < FILAS; f++) {

    pinMode(pinesFilas[f], OUTPUT);

    digitalWrite(pinesFilas[f], HIGH);
  }

  for (byte c = 0; c < COLUMNAS; c++) {

    pinMode(pinesColumnas[c], INPUT_PULLUP);
  }

  // Configurar motor
  motor.setSpeed(VELOCIDAD_RPM);

  apagarBobinas();

  Serial.println(F("=== CAJERO AUTOMATICO ==="));
}

// ============================================================
// PROGRAMA PRINCIPAL
// ============================================================

void loop() {

  Serial.println();
  Serial.println(F("--------------------------------------------"));

  if (billetesDisponibles == 0) {

    Serial.println(F("Cajero sin efectivo. Fuera de servicio."));

    while (true) {
      delay(1000);
    }
  }

  Serial.println(F("Tarjeta colocada."));
  Serial.println(F("Presione * para iniciar una nueva operacion."));

  // Esperar que presionen *
  while (esperarTecla() != '*') {

    Serial.println(F("Presione * para comenzar."));
  }

  // Solicitar codigo
  if (!pedirCodigo()) {

    return;
  }

  // Solicitar monto
  int billetes = pedirMonto();

  if (billetes == 0) {

    return;
  }

  // Dispensar billetes
  dispensar(billetes);
}