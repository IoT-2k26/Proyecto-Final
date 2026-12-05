"""
Carga las colecciones de MongoDB (atm_iot) como tablas listas para Power BI.

USO 1 - Dentro de Power BI Desktop:
  Obtener datos > Script de Python > pegar TODO este archivo.
  En el Navegador marca: sensores, retiros, datos_sucios.

USO 2 - Respaldo en CSV (si Power BI no acepta Python):
  1) Pon EXPORTAR_CSV = True y la ruta CARPETA_CSV.
  2) Ejecuta:  python datos_powerbi.py
  3) En Power BI: Obtener datos > Texto/CSV (los 3 archivos).
"""
import pandas as pd
from pymongo import MongoClient

# ----------------------------------------------------------------
# CONFIGURACION (cambia la contrasena por la real)
# ----------------------------------------------------------------
MONGO_URI = "mongodb://admin:esteban2511@localhost:27017/?authSource=admin"
MONGO_DB = "atm_iot"
ZONA_HORARIA = "America/Costa_Rica"

EXPORTAR_CSV = False
CARPETA_CSV = r"C:\UTN\2026\TercerCuatri\IoT\atm-iot\powerbi_csv"

TEMP_ALERTA_C = 40.0   # igual que TEMP_MAXIMA del Arduino
ACCEL_ALERTA_G = 1.8   # igual que MOVIMIENTO_MAXIMO del Arduino


# ----------------------------------------------------------------
# Utilidades
# ----------------------------------------------------------------
def _fecha_local(serie):
    """Texto ISO (UTC) -> fecha/hora local sin zona (Power BI la muestra bien)."""
    try:
        # ISO8601: acepta fechas con y sin microsegundos en la misma columna
        f = pd.to_datetime(serie, errors="coerce", utc=True, format="ISO8601")
    except (ValueError, TypeError):  # pandas antiguo (< 2.0)
        f = pd.to_datetime(serie, errors="coerce", utc=True)
    return f.dt.tz_convert(ZONA_HORARIA).dt.tz_localize(None)


def _asegurar(df, columnas):
    for c in columnas:
        if c not in df.columns:
            df[c] = None
    return df


def _quitar_duplicados(df):
    # El simulador reenvia algunos mensajes (2%): mismo contenido = mismo hash.
    if "_hash_mensaje" in df.columns:
        con_hash = df["_hash_mensaje"].notna()
        df = df[~(con_hash & df.duplicated(subset="_hash_mensaje"))]
    return df


# ----------------------------------------------------------------
# Transformaciones (reciben una lista de documentos de Mongo)
# ----------------------------------------------------------------
def preparar_sensores(docs):
    df = pd.DataFrame(docs)
    cols = ["atm_id", "ts", "temp_c", "accel_g", "alerta_temperatura",
            "alerta_movimiento", "_recibido_en", "_hash_mensaje"]
    df = _asegurar(df, cols)
    df = _quitar_duplicados(df)

    out = pd.DataFrame()
    out["atm_id"] = df["atm_id"].astype(str)
    out["fecha_hora"] = _fecha_local(df["ts"])
    out["fecha"] = out["fecha_hora"].dt.date
    out["hora"] = out["fecha_hora"].dt.hour
    out["temp_c"] = pd.to_numeric(df["temp_c"], errors="coerce")
    out["accel_g"] = pd.to_numeric(df["accel_g"], errors="coerce")
    out["alerta_temperatura"] = df["alerta_temperatura"].fillna(False).astype(bool)
    out["alerta_movimiento"] = df["alerta_movimiento"].fillna(False).astype(bool)
    out["en_alerta"] = (
        out["alerta_temperatura"] | out["alerta_movimiento"]
        | (out["temp_c"] >= TEMP_ALERTA_C) | (out["accel_g"] >= ACCEL_ALERTA_G)
    )
    out["es_fisico"] = out["atm_id"] == "atm-01"
    return out.sort_values("fecha_hora").reset_index(drop=True)


def preparar_retiros(docs):
    df = pd.DataFrame(docs)
    cols = ["atm_id", "ts", "tipo", "monto", "billetes", "resultado",
            "billetes_restantes", "_recibido_en", "_hash_mensaje"]
    df = _asegurar(df, cols)
    df = _quitar_duplicados(df)

    out = pd.DataFrame()
    out["atm_id"] = df["atm_id"].astype(str)
    out["fecha_hora"] = _fecha_local(df["ts"])
    out["fecha"] = out["fecha_hora"].dt.date
    out["hora"] = out["fecha_hora"].dt.hour
    out["tipo"] = df["tipo"].astype(str)
    out["resultado"] = df["resultado"].astype(str)
    out["monto"] = pd.to_numeric(df["monto"], errors="coerce")
    out["billetes"] = pd.to_numeric(df["billetes"], errors="coerce")
    out["billetes_restantes"] = pd.to_numeric(df["billetes_restantes"], errors="coerce")
    out["es_fisico"] = out["atm_id"] == "atm-01"
    return out.sort_values("fecha_hora").reset_index(drop=True)


def preparar_sucios(docs):
    df = pd.DataFrame(docs)
    cols = ["atm_id", "ts", "_categoria", "_topico", "_problemas_calidad", "_recibido_en"]
    df = _asegurar(df, cols)

    def a_texto(lista):
        if isinstance(lista, (list, tuple)):
            return ", ".join(str(x) for x in lista)
        return "" if lista is None else str(lista)

    problemas = df["_problemas_calidad"].apply(a_texto)
    out = pd.DataFrame()
    out["atm_id"] = df["atm_id"].astype(str)
    out["fecha_hora_recibido"] = _fecha_local(df["_recibido_en"])
    out["fecha"] = out["fecha_hora_recibido"].dt.date
    out["categoria"] = df["_categoria"].astype(str)
    out["problemas"] = problemas
    out["problema_principal"] = problemas.str.split(", ").str[0]
    out["ts_original"] = df["ts"].astype(str)   # puede venir danado, por eso va como texto
    out["topico"] = df["_topico"].astype(str)
    out["es_fisico"] = out["atm_id"] == "atm-01"
    return out.sort_values("fecha_hora_recibido").reset_index(drop=True)


# ----------------------------------------------------------------
# Lectura de MongoDB
# ----------------------------------------------------------------
def _leer(db, nombre):
    return list(db[nombre].find({}, {"_id": 0}))


_db = MongoClient(MONGO_URI, serverSelectionTimeoutMS=5000)[MONGO_DB]

# Estas tres variables son las tablas que Power BI mostrara en el Navegador
sensores = preparar_sensores(_leer(_db, "sensores"))
retiros = preparar_retiros(_leer(_db, "retiros"))
datos_sucios = preparar_sucios(_leer(_db, "datos_sucios"))

if EXPORTAR_CSV:
    import os
    os.makedirs(CARPETA_CSV, exist_ok=True)
    for nombre, tabla in (("sensores", sensores), ("retiros", retiros),
                          ("datos_sucios", datos_sucios)):
        ruta = os.path.join(CARPETA_CSV, f"{nombre}.csv")
        tabla.to_csv(ruta, index=False, encoding="utf-8-sig")
        print(f"{nombre}: {len(tabla)} filas -> {ruta}")