/*
  ============================================================
  Prueba 02 - Teclado matricial 4x4 HX-543 (Sin librería)
  Proyecto ATM - Arduino UNO R4 WiFi
  ------------------------------------------------------------
  Teclado con las teclas hacia ustedes y la cinta hacia abajo,
  pines de izquierda a derecha:
    Pin 1 F1 -> A0      Pin 5 C1 -> A4
    Pin 2 F2 -> A1      Pin 6 C2 -> A5
    Pin 3 F3 -> A2      Pin 7 C3 -> D10
    Pin 4 F4 -> A3      Pin 8 C4 -> D13

  Monitor Serie: 115200 baudios
  ============================================================
*/

const byte FILAS    = 4;
const byte COLUMNAS = 4;

// Pines analógicos usados como digitales + pines digitales normales
const byte pinesFilas[FILAS]       = {A0, A1, A2, A3};  // F1..F4 (Salidas)
const byte pinesColumnas[COLUMNAS] = {A4, A5, 10, 13};  // C1..C4 (Entradas con Pull-Up)

char teclas[FILAS][COLUMNAS] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}

  // 1. Declarar las FILAS como OUTPUT y dejarlas en estado alto (HIGH)
  for (byte f = 0; f < FILAS; f++) {
    pinMode(pinesFilas[f], OUTPUT);
    digitalWrite(pinesFilas[f], HIGH);
  }

  // 2. Declarar las COLUMNAS como INPUT_PULLUP (incluyendo A4 y A5)
  for (byte c = 0; c < COLUMNAS; c++) {
    pinMode(pinesColumnas[c], INPUT_PULLUP);
  }

  Serial.println(F("=== Prueba del teclado 4x4 (Manual) ==="));
  Serial.println(F("Presione las 16 teclas, una por una."));
}

void loop() {
  char tecla = leerTeclado();

  if (tecla != '\0') {
    Serial.print("Tecla detectada: ");
    Serial.println(tecla);
    delay(250); // Antirrebote (debounce) para evitar lecturas duplicadas
  }
}

// Función que escanea la matriz manualmente
char leerTeclado() {
  for (byte f = 0; f < FILAS; f++) {
    // Activa una fila enviando señal baja (LOW)
    digitalWrite(pinesFilas[f], LOW);

    // Revisa todas las columnas para ver cuál recibió la señal baja
    for (byte c = 0; c < COLUMNAS; c++) {
      if (digitalRead(pinesColumnas[c]) == LOW) {
        digitalWrite(pinesFilas[f], HIGH); // Restaura la fila antes de salir
        return teclas[f][c];               // Devuelve la tecla presionada
      }
    }

    // Desactiva la fila antes de pasar a la siguiente
    digitalWrite(pinesFilas[f], HIGH);
  }
  return '\0'; // Ninguna tecla presionada
}
