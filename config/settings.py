"""
Configuracion centralizada del proyecto ATM IoT (AWS IoT Core -> MongoDB).
"""

# ==========================================
# AWS IoT Core (MQTT5 + TLS)
# ==========================================
IOT_ENDPOINT = "axgm5o2a93s3y-ats.iot.us-east-1.amazonaws.com"
PATH_TO_CERT = "certs/certificate.pem.crt"
PATH_TO_KEY = "certs/private.pem.key"
PATH_TO_ROOT = "certs/AmazonRootCA1.pem"

SIMULATOR_KEEP_ALIVE_SECS = 30
CONSUMER_CLIENT_ID = "atm-mongo-consumer"
TOPICO_SUSCRIPCION = "atm/+/+"

# ==========================================
# Simulador de ATMs
# ==========================================
NUM_ATMS = 5              # atm-02 ... atm-06 (atm-01 es el fisico)
INTERVALO_SENSORES = 5    # segundos entre ciclos
PROB_DIRTY = 0.08         # probabilidad de ensuciar un mensaje
PROB_DUPLICADO = 0.02     # probabilidad de enviar duplicado
DENOMINACION = 100
CAPACIDAD_BILLETES = 200

# ==========================================
# MongoDB Local
# ==========================================
MONGO_URI = "mongodb://admin:esteban2511@localhost:27017/?authSource=admin"
MONGO_DB = "atm_iot"
COLECCION_SENSORES = "sensores"
COLECCION_RETIROS = "retiros"
COLECCION_DATOS_SUCIOS = "datos_sucios"

# ==========================================
# Reglas de calidad de datos
# ==========================================
MAX_DESFASE_HORAS_TS = 1.5
TEMP_MIN_C = -20.0
TEMP_MAX_C = 120.0
ACCEL_MIN_G = 0.0
ACCEL_MAX_G = 15.0