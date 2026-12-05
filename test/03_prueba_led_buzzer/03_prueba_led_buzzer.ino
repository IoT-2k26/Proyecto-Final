void setup() {
  pinMode(A2, OUTPUT);  // LED rojo
  pinMode(A3, OUTPUT);  // LED verde
  pinMode(A1, OUTPUT);  // Buzzer
}

void loop() {

  // El bucle se repite exactamente 6 veces
  for (int i = 0; i < 6; i++) {

    // PASO 1: Buzzer suena, rojo enciende y verde se apaga
    tone(A1, 1000);
    digitalWrite(A2, HIGH);
    digitalWrite(A3, LOW);
    delay(500);

    // PASO 2: Buzzer se calla, rojo se apaga y verde enciende
    noTone(A1);
    digitalWrite(A2, LOW);
    digitalWrite(A3, HIGH);
    delay(500);
  }

  // Apagar ambos LED y el buzzer
  digitalWrite(A2, LOW);
  digitalWrite(A3, LOW);
  noTone(A1);

  // Detener el programa definitivamente
  while (true) {
  }
}