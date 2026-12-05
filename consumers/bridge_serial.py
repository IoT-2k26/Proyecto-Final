"""
Puente Serial (Arduino UNO R4 WiFi) -> AWS IoT Core (MQTT5 + TLS).
Lee las lineas JSON emitidas por el Arduino, normaliza el esquema
y publica en los topicos esperados por consumers/mqtt_mongodb.py.
"""
import json
import threading
from datetime import datetime, timezone

import serial
from awscrt import mqtt5
from awsiot import mqtt5_client_builder

from config.settings import (
    IOT_ENDPOINT,
    PATH_TO_CERT,
    PATH_TO_KEY,
    PATH_TO_ROOT,
    SIMULATOR_KEEP_ALIVE_SECS,
)

# Cambia "COM3" por el puerto COM real de tu Arduino UNO R4 WiFi
PUERTO_SERIAL = "COM9"
BAUDIOS = 115200
BRIDGE_CLIENT_ID = "atm-01-serial-bridge"


def ts_ahora_iso() -> str:
    return datetime.now(timezone.utc).isoformat()


def transformar_mensaje(raw_line: str) -> tuple[str | None, dict | None]:
    """
    Convierte el JSON del Arduino al formato esperado por mqtt_mongodb.py.
    Retorna (topico, payload_dict) o (None, None) si el mensaje no se reenvia.
    """
    try:
        msg = json.loads(raw_line)
    except json.JSONDecodeError:
        return None, None

    if not isinstance(msg, dict):
        return None, None

    atm_id = msg.get("atm_id", "atm-01")
    evento = msg.get("evento")
    ts_real = ts_ahora_iso()

    if evento == "sensores":
        payload = {
            "atm_id": atm_id,
            "ts": ts_real,
            "temp_c": msg.get("temperatura_c"),
            "accel_g": msg.get("aceleracion_g"),
            "alerta_temperatura": msg.get("alerta_temperatura", False),
            "alerta_movimiento": msg.get("alerta_movimiento", False),
        }
        return f"atm/{atm_id}/sensores", payload

    if evento == "transaccion":
        resultado = msg.get("resultado")
        if resultado == "completada":
            payload = {
                "atm_id": atm_id,
                "ts": ts_real,
                "tipo": "retiro",
                "monto": msg.get("monto"),
                "billetes": msg.get("billetes"),
                "resultado": "ok",
                "billetes_restantes": msg.get("billetes_restantes"),
            }
            return f"atm/{atm_id}/transacciones", payload

        payload = {
            "atm_id": atm_id,
            "ts": ts_real,
            "tipo": f"transaccion_{resultado}",
            "monto": msg.get("monto", 0),
            "billetes": msg.get("billetes", 0),
            "resultado": resultado,
        }
        return f"atm/{atm_id}/alertas", payload

    if evento == "alerta":
        payload = {
            "atm_id": atm_id,
            "ts": ts_real,
            "tipo": msg.get("tipo"),
            "estado": msg.get("estado"),
        }
        return f"atm/{atm_id}/alertas", payload

    return None, None


def main():
    conectado = threading.Event()

    client = mqtt5_client_builder.mtls_from_path(
        endpoint=IOT_ENDPOINT,
        cert_filepath=PATH_TO_CERT,
        pri_key_filepath=PATH_TO_KEY,
        ca_filepath=PATH_TO_ROOT,
        client_id=BRIDGE_CLIENT_ID,
        clean_session=True,
        keep_alive_secs=SIMULATOR_KEEP_ALIVE_SECS,
        on_lifecycle_connection_success=lambda d: conectado.set(),
        on_lifecycle_connection_failure=lambda d: print(f"[MQTT5] Error conexion: {d.exception}"),
    )

    client.start()
    if not conectado.wait(10):
        print("[MQTT5] No se pudo conectar a AWS IoT Core.")
        client.stop()
        return

    print(f"[MQTT5] Conectado como '{BRIDGE_CLIENT_ID}'")
    print(f"[Serial] Abriendo {PUERTO_SERIAL} a {BAUDIOS} baudios...")

    try:
        with serial.Serial(PUERTO_SERIAL, BAUDIOS, timeout=1) as ser:
            print("[Puente] Escuchando Arduino... (Ctrl+C para salir)")
            while True:
                linea_bytes = ser.readline()
                if not linea_bytes:
                    continue

                linea = linea_bytes.decode("utf-8", errors="replace").strip()
                if not linea.startswith("{"):
                    continue

                topico, payload = transformar_mensaje(linea)
                if not topico or not payload:
                    continue

                raw_out = json.dumps(payload).encode("utf-8")
                pub_future = client.publish(
                    mqtt5.PublishPacket(
                        topic=topico,
                        payload=raw_out,
                        qos=mqtt5.QoS.AT_LEAST_ONCE,
                    )
                )
                pub_future.result(5)
                print(f"[Publicado] {topico} -> {payload}")
    except serial.SerialException as exc:
        print(f"[Serial] Error en {PUERTO_SERIAL}: {exc}")
    except KeyboardInterrupt:
        print("\nDeteniendo puente serial...")
    finally:
        client.stop()


if __name__ == "__main__":
    main()