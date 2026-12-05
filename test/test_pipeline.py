"""
Pruebas por capas del pipeline ATM IoT.

Copiar a la raiz del proyecto (junto a config/ y consumers/) y ejecutar:

  python test_pipeline.py offline            # 1) logica pura, sin hardware ni red
  python test_pipeline.py serial COM8        # 2) solo puerto serial (sin MQTT)
  python test_pipeline.py publicar           # 3) simula lineas del Arduino -> AWS IoT
  python test_pipeline.py mongo              # 4) revisa lo que llego a MongoDB
"""
import json
import sys
import threading
import time

# ---------------------------------------------------------------
# Lineas de ejemplo EXACTAS al formato que imprime ATM_01.ino
# ---------------------------------------------------------------
LINEAS_ARDUINO = [
    '{"atm_id":"atm-01","ts_ms":5000,"evento":"sensores","temperatura_c":27.35,'
    '"aceleracion_g":1.02,"alerta_temperatura":false,"alerta_movimiento":false}',
    '{"atm_id":"atm-01","ts_ms":9000,"evento":"transaccion","resultado":"completada",'
    '"monto":300,"billetes":3,"billetes_restantes":17}',
    '{"atm_id":"atm-01","ts_ms":12000,"evento":"transaccion","resultado":"pin_incorrecto",'
    '"monto":0,"billetes":0,"billetes_restantes":17}',
    '{"atm_id":"atm-01","ts_ms":15000,"evento":"alerta","tipo":"temperatura","estado":"activa"}',
    # Casos sucios: deben terminar en datos_sucios
    '{"atm_id":"atm-01","ts_ms":18000,"evento":"sensores","temperatura_c":999.0,'
    '"aceleracion_g":1.0,"alerta_temperatura":false,"alerta_movimiento":false}',
    '{"atm_id":"atm-01","ts_ms":19000,"evento":"sensores","temperatura_c":null,'
    '"aceleracion_g":1.0,"alerta_temperatura":false,"alerta_movimiento":false}',
]


def prueba_offline():
    from consumers.mqtt_mongodb import evaluar_calidad
    from consumers.bridge_serial import transformar_mensaje

    esperado = [
        ("atm/atm-01/sensores", "sensores", []),
        ("atm/atm-01/transacciones", "retiros", []),
        ("atm/atm-01/alertas", None, None),
        ("atm/atm-01/alertas", None, None),
        ("atm/atm-01/sensores", "sensores", ["temp_c_fuera_de_rango"]),
        ("atm/atm-01/sensores", "sensores", ["temp_c_invalida"]),
    ]
    fallos = 0
    for linea, (topico_esp, cat, prob_esp) in zip(LINEAS_ARDUINO, esperado):
        topico, payload = transformar_mensaje(linea)
        ok = topico == topico_esp
        detalle = ""
        if cat:
            problemas = evaluar_calidad(cat, payload)
            ok = ok and problemas == prob_esp
            detalle = f"calidad={problemas}"
        print(("OK   " if ok else "FALLO"), topico, detalle)
        fallos += 0 if ok else 1

    # Basura que NO debe reenviarse
    for basura in ["[JSON activado]", "{roto", "[1,2]", '{"evento":"efectivo"}']:
        t, p = transformar_mensaje(basura)
        ok = t is None
        print(("OK   " if ok else "FALLO"), f"ignora: {basura}")
        fallos += 0 if ok else 1

    print("\nRESULTADO:", "TODO BIEN" if fallos == 0 else f"{fallos} fallos")


def prueba_serial(puerto):
    import serial

    print(f"Abriendo {puerto} @115200... (Ctrl+C para salir)")
    print("Recuerda: cerrar el Monitor Serie del Arduino IDE y presionar A en el teclado.")
    with serial.Serial(puerto, 115200, timeout=1) as ser:
        while True:
            linea = ser.readline().decode("utf-8", errors="replace").strip()
            if not linea:
                continue
            if linea.startswith("{"):
                try:
                    json.loads(linea)
                    print("[JSON valido]  ", linea)
                except json.JSONDecodeError:
                    print("[JSON ROTO]    ", linea)
            else:
                print("[texto]        ", linea)


def prueba_publicar():
    from awscrt import mqtt5
    from awsiot import mqtt5_client_builder
    from config.settings import (IOT_ENDPOINT, PATH_TO_CERT, PATH_TO_KEY,
                                 PATH_TO_ROOT, SIMULATOR_KEEP_ALIVE_SECS)
    from consumers.bridge_serial import transformar_mensaje

    conectado = threading.Event()
    client = mqtt5_client_builder.mtls_from_path(
        endpoint=IOT_ENDPOINT, cert_filepath=PATH_TO_CERT,
        pri_key_filepath=PATH_TO_KEY, ca_filepath=PATH_TO_ROOT,
        client_id="atm-01-serial-bridge",  # detener el puente real antes de correr esto
        clean_session=True, keep_alive_secs=SIMULATOR_KEEP_ALIVE_SECS,
        on_lifecycle_connection_success=lambda d: conectado.set(),
        on_lifecycle_connection_failure=lambda d: print("ERROR conexion:", d.exception),
    )
    client.start()
    if not conectado.wait(10):
        print("No conecto a AWS: revisa endpoint, certs, politica IoT, internet.")
        client.stop()
        return
    print("Conectado a AWS IoT Core")
    for linea in LINEAS_ARDUINO:
        topico, payload = transformar_mensaje(linea)
        if not topico:
            continue
        client.publish(mqtt5.PublishPacket(
            topic=topico, payload=json.dumps(payload).encode(),
            qos=mqtt5.QoS.AT_LEAST_ONCE)).result(5)
        print("Publicado:", topico)
        time.sleep(0.5)
    client.stop()
    print("Listo. Ahora corre: python test_pipeline.py mongo")


def prueba_mongo():
    from pymongo import MongoClient
    from config.settings import (COLECCION_DATOS_SUCIOS, COLECCION_RETIROS,
                                 COLECCION_SENSORES, MONGO_DB, MONGO_URI)

    db = MongoClient(MONGO_URI, serverSelectionTimeoutMS=5000)[MONGO_DB]
    db.client.admin.command("ping")
    print("MongoDB OK\n")
    for nombre in (COLECCION_SENSORES, COLECCION_RETIROS, COLECCION_DATOS_SUCIOS):
        col = db[nombre]
        print(f"== {nombre}: {col.count_documents({})} docs (atm-01: "
              f"{col.count_documents({'atm_id': 'atm-01'})})")
        for d in col.find({"atm_id": "atm-01"}).sort("_id", -1).limit(2):
            d.pop("_id", None)
            print("  ", {k: v for k, v in d.items() if not k.startswith("_hash")})


if __name__ == "__main__":
    modo = sys.argv[1] if len(sys.argv) > 1 else ""
    if modo == "offline":
        prueba_offline()
    elif modo == "serial":
        prueba_serial(sys.argv[2] if len(sys.argv) > 2 else "COM8")
    elif modo == "publicar":
        prueba_publicar()
    elif modo == "mongo":
        prueba_mongo()
    else:
        print(__doc__)