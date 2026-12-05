/*
  ============================================================
  Prueba 03 - Motor paso a paso 28BYJ-48 con driver ULN2003
  Proyecto ATM - Arduino UNO R4 WiFi
  ------------------------------------------------------------
  Conexiones:
    ULN2003 IN1 -> D6      ULN2003 +  -> 5V
    ULN2003 IN2 -> D7      ULN2003 -  -> GND
    ULN2003 IN3 -> D8      Motor      -> conector blanco del ULN2003
    ULN2003 IN4 -> D9

  Libreria: Stepper (ya viene instalada en el Arduino IDE)

  Que hace: 1 vuelta hacia adelante, pausa, 1 vuelta hacia atras,
            pausa, y se repite. Entre movimientos apaga las bobinas.

  Monitor Serie: 115200 baudios
  ============================================================
*/

#include <Stepper.h>

const int PASOS_POR_VUELTA = 2048;  // 28BYJ-48 en modo de paso completo

// IMPORTANTE: con la libreria Stepper, el 28BYJ-48 necesita el orden
// IN1, IN3, IN2, IN4 (pines 6, 8, 7, 9). Si se pone 6, 7, 8, 9
// el motor solo vibra y no gira.
Stepper motor(PASOS_POR_VUELTA, 6, 8, 7, 9);

const uint8_t PINES_MOTOR[4] = {6, 7, 8, 9};

// Corta la corriente de las bobinas para que el motor y el driver
// no se calienten mientras el motor esta quieto
void apagarBobinas() {
  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(PINES_MOTOR[i], LOW);
  }
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}

  motor.setSpeed(10);  // RPM. El 28BYJ-48 funciona bien entre 5 y 15
  apagarBobinas();

  Serial.println(F("=== Prueba del motor 28BYJ-48 ==="));
}

void loop() {
  Serial.println(F("Adelante: 1 vuelta"));
  motor.step(PASOS_POR_VUELTA);
  apagarBobinas();
  delay(2000);

  Serial.println(F("Atras: 1 vuelta"));
  motor.step(-PASOS_POR_VUELTA);
  apagarBobinas();
  delay(2000);
}
