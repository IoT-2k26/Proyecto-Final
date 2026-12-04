"""
Consumidor AWS IoT Core (MQTT5 + TLS) -> MongoDB local.
Guarda:
1. Todos los datos de sensores (atm/+/sensores)
2. Retiros / cuanto se saca (atm/+/transacciones donde tipo == 'retiro')
"""
import hashlib
import json
import threading
import time
from datetime import datetime, timezone

from awscrt import mqtt5
from awsiot import mqtt5_client_builder
from pymongo import MongoClient
from pymongo.errors import PyMongoError

from config.settings import (
    ACCEL_MAX_G,
    ACCEL_MIN_G,
    COLECCION_DATOS_SUCIOS,
    COLECCION_RETIROS,
    COLECCION_SENSORES,
    CONSUMER_CLIENT_ID,
    IOT_ENDPOINT,
    MAX_DESFASE_HORAS_TS,
    MONGO_DB,
    MONGO_URI,
    PATH_TO_CERT,
    PATH_TO_KEY,
    PATH_TO_ROOT,
    SIMULATOR_KEEP_ALIVE_SECS,
    TEMP_MAX_C,
    TEMP_MIN_C,
    TOPICO_SUSCRIPCION,
)


def _es_numero(valor) -> bool:
    return isinstance(valor, (int, float)) and not isinstance(valor, bool)


def evaluar_calidad(categoria: str, doc: dict) -> list[str]:
    problemas = []

    for campo in ("atm_id", "ts"):
        if campo not in doc or doc[campo] is None or doc[campo] == "":
            problemas.append(f"falta_o_nulo_{campo}")

    ts_val = doc.get("ts")
    if isinstance(ts_val, str):
        try:
            dt = datetime.fromisoformat(ts_val.replace("Z", "+00:00"))
            if dt.tzinfo is None:
                dt = dt.replace(tzinfo=timezone.utc)
            desfase_horas = abs((datetime.now(timezone.utc) - dt).total_seconds()) / 3600
            if desfase_horas > MAX_DESFASE_HORAS_TS:
                problemas.append("timestamp_atrasado_o_desfasado")
        except ValueError:
            problemas.append("timestamp_invalido")
    elif ts_val is not None:
        problemas.append("timestamp_tipo_invalido")

    if categoria == "sensores":
        temp = doc.get("temp_c")
        accel = doc.get("accel_g")

        if not _es_numero(temp):
            problemas.append("temp_c_invalida")
        elif temp < TEMP_MIN_C or temp > TEMP_MAX_C:
            problemas.append("temp_c_fuera_de_rango")

        if not _es_numero(accel):
            problemas.append("accel_g_invalida")
        elif accel < ACCEL_MIN_G or accel > ACCEL_MAX_G:
            problemas.append("accel_g_fuera_de_rango")

    elif categoria == "retiros":
        for req in ("tipo", "monto", "billetes", "resultado"):
            if req not in doc or doc[req] is None:
                problemas.append(f"falta_o_nulo_{req}")

        for campo_num in ("monto", "billetes"):
            val = doc.get(campo_num)
            if val is not None and (not _es_numero(val) or val < 0):
                problemas.append(f"{campo_num}_invalido")

    return problemas


def main():
    conectado = threading.Event()

    mongo_client = MongoClient(MONGO_URI, serverSelectionTimeoutMS=5000)
    mongo_client.admin.command("ping")
    db = mongo_client[MONGO_DB]
    print(f"[MongoDB] Conectado a BD '{MONGO_DB}'")

    def on_publish_received(publish_packet_data: mqtt5.PublishReceivedData):
        packet = publish_packet_data.publish_packet
        topico = packet.topic
        raw_payload = packet.payload.decode("utf-8", errors="replace") if packet.payload else ""

        partes = topico.split("/")
        categoria_mqtt = partes[2] if len(partes) >= 3 else "desconocido"

        try:
            data = json.loads(raw_payload)
            if not isinstance(data, dict):
                data = {"valor_raw": data}
            json_valido = True
        except json.JSONDecodeError:
            data = {"payload_raw": raw_payload}
            json_valido = False

        if categoria_mqtt == "sensores":
            categoria_logica = "sensores"
            coleccion_objetivo = COLECCION_SENSORES
        elif categoria_mqtt == "transacciones":
            if json_valido and data.get("tipo") != "retiro":
                return
            categoria_logica = "retiros"
            coleccion_objetivo = COLECCION_RETIROS
        else:
            return

        problemas = evaluar_calidad(categoria_logica, data)
        if not json_valido:
            problemas.append("json_invalido")

        huella = hashlib.sha256(f"{topico}|{raw_payload}".encode("utf-8")).hexdigest()
        es_sucio = len(problemas) > 0

        documento = {
            **data,
            "_topico": topico,
            "_categoria": categoria_logica,
            "_recibido_en": datetime.now(timezone.utc).isoformat(),
            "_es_sucio": es_sucio,
            "_problemas_calidad": problemas,
            "_hash_mensaje": huella,
        }

        try:
            if es_sucio:
                db[COLECCION_DATOS_SUCIOS].insert_one(dict(documento))
                print(f"[{categoria_logica}] {topico} -> SUCIO ({', '.join(problemas)})")
            else:
                db[coleccion_objetivo].insert_one(documento)
                print(f"[{categoria_logica}] {topico} -> GUARDADO en '{coleccion_objetivo}'")
        except PyMongoError as exc:
            print(f"[MongoDB] Error al insertar en '{coleccion_objetivo}': {exc}")

    client = mqtt5_client_builder.mtls_from_path(
        endpoint=IOT_ENDPOINT,
        cert_filepath=PATH_TO_CERT,
        pri_key_filepath=PATH_TO_KEY,
        ca_filepath=PATH_TO_ROOT,
        client_id=CONSUMER_CLIENT_ID,
        clean_session=False,
        keep_alive_secs=SIMULATOR_KEEP_ALIVE_SECS,
        on_publish_received=on_publish_received,
        on_lifecycle_connection_success=lambda d: conectado.set(),
        on_lifecycle_connection_failure=lambda d: print(f"[MQTT5] ERROR conexion: {d.exception}"),
    )

    client.start()
    if not conectado.wait(10):
        print("[MQTT5] TIMEOUT al conectar con AWS IoT Core")
        client.stop()
        return

    print(f"[MQTT5] Conectado como '{CONSUMER_CLIENT_ID}'")
    sub_future = client.subscribe(
        subscribe_packet=mqtt5.SubscribePacket(
            subscriptions=[
                mqtt5.Subscription(
                    topic_filter=TOPICO_SUSCRIPCION,
                    qos=mqtt5.QoS.AT_LEAST_ONCE,
                )
            ]
        )
    )
    sub_future.result(10)
    print(f"[MQTT5] Suscrito a '{TOPICO_SUSCRIPCION}'. Esperando mensajes...")

    try:
        while True:
            time.sleep(1)
    except KeyboardInterrupt:
        print("\nDeteniendo consumidor...")
    finally:
        client.stop()
        mongo_client.close()


if __name__ == "__main__":
    main()