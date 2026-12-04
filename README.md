# Proyecto-Final# ATM IoT — Monitoreo y Operación de Cajeros Automáticos

**Institución:** Universidad Técnica Nacional (UTN) – Sede del Pacífico  
**Carrera:** Bachillerato en Ingeniería en Tecnologías de Información  
**Curso:** Internet of Things (Project IoT) – 2026  

---

## 1. Descripción General
Sistema IoT para monitorear y operar cajeros automáticos (ATMs) combinando un **prototipo físico (`atm-01`)** en **Arduino UNO R4 WiFi** y un **simulador multihilo en Python (`atm-02` a `atm-06`)**. Ambos envían eventos JSON vía **MQTT sobre TLS** a **AWS IoT Core**, donde un consumidor en Python (`consumers/mqtt_mongodb.py`) valida los datos y los almacena en **MongoDB (`atm_iot`)** para visualizarlos en **Power BI**.

---

## 2. Arquitectura y Flujo de Datos

```text
[Arduino UNO R4 WiFi (atm-01)] ──┐
                                 ├──► AWS IoT Core (MQTT5 + TLS) ──► consumers/mqtt_mongodb.py ──► MongoDB (atm_iot) ──► Power BI
[Simulador Python (atm-02..06)] ─┘
```

### Colecciones en MongoDB (`atm_iot`)
* **`sensores`**: Lecturas válidas de temperatura (`temp_c`) y aceleración (`accel_g`).
* **`retiros`**: Transacciones de tipo `retiro` (monto dispensado, cantidad de billetes y resultado).
* **`datos_sucios`**: Mensajes con valores nulos, tipos erróneos (`"ERR"`), rangos inválidos o *timestamps* desfasados ($\ge 1.5\text{ h}$).

---

## 3. Estructura del Proyecto

```text
atm-iot/
├── .env-atm/              # Entorno virtual de Python
├── certs/                 # Certificados TLS de AWS IoT Core (cert, private key, Root CA)
├── config/
│   └── settings.py        # Configuración centralizada (AWS, MongoDB, umbrales)
├── consumers/
│   └── mqtt_mongodb.py    # Suscriptor MQTT5 -> Validación -> Inserción en MongoDB
├── simulador_atm.py       # Simulador multihilo de cajeros (opcional para volumen)
├── requirements.txt       # Dependencias (awscrt, awsiotsdk, pymongo)
└── README.md
```

---

## 4. Hardware del Prototipo Físico (`atm-01`)

* **Placa:** Arduino UNO R4 WiFi (`CLIENT_ID = "atm-01"`, puerto `8883` TLS).
* **Funcionalidades:**
  1. **Dispensación y conteo de efectivo:** Teclado 4x4 (PIN `2026`) + motor paso a paso `28BYJ-48` (`2048` pasos = 1 billete de `100`).
  2. **Monitoreo térmico y movimiento:** Sensor **TMP36** (`temp_c`) y acelerómetro **MPU6050** (`accel_g`).
  3. **Alertas de intrusión/anomalías:** **LED rojo** y **buzzer** ante golpes, sobrecalentamiento o 3 intentos fallidos.

### Conexiones (Pinout)

| Componente | Pines en Arduino UNO R4 WiFi |
| :--- | :--- |
| **Teclado 4x4** | Filas `F1..F4`: `A0, A1, A2, A3` \| Columnas `C1..C4`: `A4, D11, D10, D13` |
| **Motor 28BYJ-48 (ULN2003)** | `IN1..IN4`: `D6, D7, D8, D9` \| `+`: `5V` \| `-`: `GND` |
| **Sensor TMP36** | `VOUT`: `A5` |
| **Sensor MPU6050** | `SDA` / `SCL` (bus I2C) |
| **LED Rojo / Buzzer** | LED (+220 Ω): `D4` \| Buzzer: `D5` |

---

## 5. Guía Rápida de Ejecución

### 1. Preparar entorno en PowerShell
```powershell
cd C:\UTN\2026\TercerCuatri\IoT\atm-iot
.\.env-atm\Scripts\Activate.ps1
pip install -r requirements.txt
```

### 2. Iniciar consumidor hacia MongoDB (Terminal 1)
*(Asegúrate de tener el servicio de MongoDB activo en `localhost:27017`)*
```powershell
python -m consumers.mqtt_mongodb
```

### 3. Probar el prototipo físico (`atm-01`)
1. Configura tu `WIFI_SSID`, `WIFI_PASSWORD`, `DEVICE_CERT` y `PRIVATE_KEY` en el sketch de Arduino UNO R4 WiFi.
2. Súbelo desde Arduino IDE y abre el **Monitor Serie** a `115200` baudios.
3. Presiona `*` → digita `2026` → `#` → digita un múltiplo de `100` → `#` para dispensar y guardar el retiro en MongoDB.

### 4. (Opcional) Iniciar simulador de cajeros (Terminal 2)
```powershell
python .\simulador_atm.py
```