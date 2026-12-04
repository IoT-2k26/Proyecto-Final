"""
Simulador de ATMs -> AWS IoT Core (MQTT5 + TLS).
Cada ATM simulado corre en su propio hilo con su CLIENT_ID (atm-02, atm-03, ...).
Topicos: atm/{id}/sensores | transacciones | alertas | efectivo
"""
import json
import random
import threading
import time
from datetime import datetime, timedelta, timezone

from awscrt import mqtt5
from awsiot import mqtt5_client_builder

from config.settings import (
    CAPACIDAD_BILLETES,
    DENOMINACION,
    INTERVALO_SENSORES,
    IOT_ENDPOINT,
    NUM_ATMS,
    PATH_TO_CERT,
    PATH_TO_KEY,
    PATH_TO_ROOT,
    PROB_DIRTY,
    PROB_DUPLICADO,
    SIMULATOR_KEEP_ALIVE_SECS,
)


class AtmSimulado(threading.Thread):
    def __init__(self, numero: int):
        super().__init__(daemon=True)
        self.atm_id = f"atm-{numero:02d}"
        self.billetes = CAPACIDAD_BILLETES
        self.conectado = threading.Event()
        self.client = mqtt5_client_builder.mtls_from_path(
            endpoint=IOT_ENDPOINT,
            cert_filepath=PATH_TO_CERT,
            pri_key_filepath=PATH_TO_KEY,
            ca_filepath=PATH_TO_ROOT,
            client_id=self.atm_id,
            clean_session=False,
            keep_alive_secs=SIMULATOR_KEEP_ALIVE_SECS,
            on_lifecycle_connection_success=lambda d: self.conectado.set(),
            on_lifecycle_connection_failure=lambda d: print(
                f"[{self.atm_id}] ERROR conexion: {d.exception}"
            ),
        )

    def ts(self) -> str:
        return datetime.now(timezone.utc).isoformat()

    def ensuciar(self, payload: dict) -> dict:
        p = dict(payload)
        tipo = random.choice(["nulo", "rango", "retraso", "texto", "falta"])
        claves = [k for k in p if k != "atm_id"]
        if not claves:
            return p
        clave = random.choice(claves)

        if tipo == "nulo":
            p[clave] = None
        elif tipo == "rango" and isinstance(p.get(clave), (int, float)) and not isinstance(p.get(clave), bool):
            p[clave] = p[clave] * random.choice([-1, 10, 100])
        elif tipo == "retraso":
            p["ts"] = (
                datetime.now(timezone.utc) - timedelta(hours=random.randint(1, 48))
            ).isoformat()
        elif tipo == "texto":
            p[clave] = "ERR"
        else:
            p.pop(clave, None)
        return p

    def publicar(self, tema: str, payload: dict):
        """Publica un mensaje y aplica opcionalmente suciedad o duplicado."""
        if random.random() < PROB_DIRTY:
            payload = self.ensuciar(payload)

        mensajes = [payload]
        if random.random() < PROB_DUPLICADO:
            mensajes.append(payload)

        for msg in mensajes:
            self.client.publish(
                mqtt5.PublishPacket(
                    topic=f"atm/{self.atm_id}/{tema}",
                    payload=json.dumps(msg),
                    qos=mqtt5.QoS.AT_LEAST_ONCE,
                )
            )
            print(f"[{self.atm_id}] {tema} -> {json.dumps(msg)}")

    def sensores(self):
        sobrecalentando = random.random() < 0.01
        temp = random.uniform(45, 80) if sobrecalentando else random.gauss(30, 3)
        golpe = random.random() < 0.01
        accel = random.uniform(2.5, 6.0) if golpe else random.gauss(1.0, 0.03)

        self.publicar(
            "sensores",
            {
                "atm_id": self.atm_id,
                "ts": self.ts(),
                "temp_c": round(temp, 2),
                "accel_g": round(accel, 3),
            },
        )
        if sobrecalentando:
            self.alerta("sobrecalentamiento", round(temp, 2))
        if golpe:
            self.alerta("golpe", round(accel, 3))

    def alerta(self, tipo: str, valor):
        self.publicar(
            "alertas",
            {
                "atm_id": self.atm_id,
                "ts": self.ts(),
                "tipo": tipo,
                "valor": valor,
            },
        )

    def transaccion(self):
        tipo = random.choices(["retiro", "consulta"], weights=[7, 3])[0]
        resultado, monto, billetes = "ok", 0, 0

        if random.random() < 0.10:
            resultado = "fallida_codigo"
        elif tipo == "retiro":
            billetes = random.randint(1, 10)
            monto = billetes * DENOMINACION
            if billetes > self.billetes:
                resultado, billetes, monto = "fallida_sin_efectivo", 0, 0
            else:
                self.billetes -= billetes

        self.publicar(
            "transacciones",
            {
                "atm_id": self.atm_id,
                "ts": self.ts(),
                "tipo": tipo,
                "monto": monto,
                "billetes": billetes,
                "resultado": resultado,
            },
        )

        if resultado == "fallida_codigo" and random.random() < 0.3:
            self.alerta("intento_no_autorizado", 3)

        self.efectivo("retiro" if billetes else "consulta")

    def efectivo(self, motivo: str):
        self.publicar(
            "efectivo",
            {
                "atm_id": self.atm_id,
                "ts": self.ts(),
                "motivo": motivo,
                "billetes": self.billetes,
                "saldo": self.billetes * DENOMINACION,
            },
        )

    def run(self):
        self.client.start()
        if not self.conectado.wait(10):
            print(f"[{self.atm_id}] TIMEOUT: revise endpoint, certificados y politica IoT")
            self.client.stop()
            return

        print(f"[{self.atm_id}] conectado")
        while True:
            self.sensores()
            for _ in range(random.randint(0, 2)):
                self.transaccion()
            if self.billetes <= 5:
                self.billetes = CAPACIDAD_BILLETES
                self.efectivo("carga")
            time.sleep(INTERVALO_SENSORES)


def main():
    atms = [AtmSimulado(n) for n in range(2, 2 + NUM_ATMS)]
    for atm in atms:
        atm.start()
        time.sleep(0.5)

    try:
        while True:
            time.sleep(1)
    except KeyboardInterrupt:
        print("\nDesconectando simuladores...")
        for atm in atms:
            atm.client.stop()


if __name__ == "__main__":
    main()