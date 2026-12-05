# ATM IoT — Monitoreo y Operación de Cajeros Automáticos

**Proyecto académico:** ATM IoT — Monitoreo y Operación de Cajeros Automáticos.

**Universidad Técnica Nacional (UTN)**  
Sede del Pacífico  
Ingeniería en Tecnologías de Información

Curso: Internet of Things — 2026

## Integrantes: 
          
    - Laura Montero Carvajal
    - Marco Campos Torres
    - Esteban Amores Barrantes
    - Jorjan Álvarez Alvarado
    - Karina Selles

---

## 1. Descripción general

Sistema IoT para el monitoreo y operación de cajeros automáticos (ATM), desarrollado mediante la integración de hardware, comunicación MQTT, procesamiento de datos, almacenamiento y visualización.

El proyecto cuenta con un prototipo físico (`atm-01`), desarrollado utilizando una placa Arduino UNO R4 WiFi. Este dispositivo permite simular operaciones de retiro de efectivo, monitorear variables ambientales y detectar movimientos anómalos mediante sensores.

Los eventos generados por el dispositivo se transmiten mediante MQTT sobre TLS hacia AWS IoT Core. Posteriormente, un consumidor desarrollado en Python recibe los mensajes, realiza validaciones de calidad y almacena la información en MongoDB (`atm_iot`).

El sistema también incorpora un puente serial para facilitar la comunicación entre el prototipo físico y los servicios desarrollados en Python.

Finalmente, los datos almacenados se utilizan para generar reportes y dashboards mediante Power BI Desktop.

## 2. Arquitectura y flujo de datos

```text
       [Arduino UNO R4 WiFi]
                │
                ▼
         [Puente Serial]
        bridge_serial.py
                │
                ▼
          [AWS IoT Core]
             MQTT + TLS
                │
                ▼
        [Consumidor Python]
         mqtt_mongodb.py
                │
                ▼
             MongoDB
             atm_iot
                │
       ┌────────┼─────────┐
       ▼        ▼         ▼
    sensores  retiros  datos_sucios
       │        │         │
       └────────┼─────────┘
                │
                ▼
          [Power BI]
          Power BI Desktop
                │
                ▼
            Dashboards
```

### Tecnologías utilizadas

| Tecnología | Función |
|---|---|
| Arduino UNO R4 WiFi | Controlador del prototipo físico |
| Python | Comunicación, procesamiento y validación |
| AWS IoT Core | Gestión de comunicación IoT |
| MQTT 5 | Protocolo de comunicación |
| TLS | Protección de las comunicaciones |
| MongoDB | Almacenamiento de documentos |
| PyMongo | Conexión entre Python y MongoDB |
| Power BI Desktop | Visualización y análisis de datos |

## 3. Estructura del proyecto

```text
atm-iot/
│
├── .env-atm/                  # Entorno virtual de Python
│
├── ATM_01/
│   └── ATM_01.ino             # Código del prototipo físico
│
├── certs/                     # Certificados de AWS IoT Core
│
├── config/
│   └── settings.py            # Configuración centralizada
│
├── consumers/
│   ├── bridge_serial.py       # Puente de comunicación serial
│   └── mqtt_mongodb.py        # Consumidor MQTT y MongoDB
│
├── power_bi/
│   ├── datos_powerbi.py       # Preparación de datos para Power BI
│   └── power_push.py          # Integración con Power BI
│
├── test/
│   ├── 01_prueba_teclado/
│   ├── 02_prueba_motor/
│   ├── 03_prueba_led/
│   └── 04_prueba_componentes/
│
├── README.md
├── requirements.txt
├── simulador_atm.py           # Simulador de cajeros adicionales
└── test_pipeline.py           # Pruebas del flujo del proyecto
```

## 4. Hardware del prototipo físico

El prototipo físico corresponde al cajero `atm-01`, implementado mediante una placa Arduino UNO R4 WiFi.

### Componentes utilizados

| Componente | Funcionalidad |
|---|---|
| Arduino UNO R4 WiFi | Controlador principal y comunicación inalámbrica |
| Teclado matricial 4x4 | Autenticación del usuario y solicitud de retiros |
| Motor paso a paso 28BYJ-48 | Simulación de dispensación de billetes |
| Controlador ULN2003 | Control del motor paso a paso |
| Sensor TMP36 | Medición de temperatura |
| Sensor MPU6050 | Detección de aceleración y movimiento |
| LED rojo | Indicador visual de alertas |
| Buzzer | Notificaciones sonoras ante anomalías |

### Funcionalidades del prototipo

1. **Autenticación:** el usuario introduce un PIN para acceder al sistema.
2. **Operaciones financieras:** permite solicitar retiros de efectivo.
3. **Dispensación simulada:** utiliza un motor paso a paso para representar la entrega de billetes.
4. **Monitoreo térmico:** recopila información de temperatura mediante el sensor TMP36.
5. **Detección de movimiento:** utiliza el MPU6050 para identificar movimientos o golpes.
6. **Sistema de alertas:** activa indicadores visuales y sonoros ante determinadas anomalías.
7. **Comunicación IoT:** transmite eventos y lecturas para su procesamiento y almacenamiento.

## 5. Almacenamiento y procesamiento de datos

La información recibida se almacena en la base de datos `atm_iot`, organizada en tres colecciones principales.

### 5.1. Colección `sensores`

Almacena las lecturas válidas de los sensores.

| Campo | Descripción |
|---|---|
| `atm_id` | Identificador del cajero |
| `ts` | Fecha y hora original |
| `temp_c` | Temperatura en grados Celsius |
| `accel_g` | Aceleración en G |
| `alerta_temperatura` | Indicador de alerta térmica |
| `alerta_movimiento` | Indicador de movimiento anómalo |

### 5.2. Colección `retiros`

Almacena las transacciones realizadas por los cajeros.

| Campo | Descripción |
|---|---|
| `atm_id` | Identificador del cajero |
| `ts` | Fecha y hora de la transacción |
| `tipo` | Tipo de operación |
| `monto` | Dinero dispensado |
| `billetes` | Cantidad de billetes dispensados |
| `resultado` | Resultado de la operación |
| `billetes_restantes` | Billetes disponibles después de la operación |

### 5.3. Colección `datos_sucios`

Almacena mensajes que presentan problemas de calidad.

Se consideran, entre otros:

- Valores nulos.
- Tipos de datos incorrectos, por ejemplo `"ERR"`.
- Valores fuera de los rangos permitidos.
- Timestamps desfasados (mayores o iguales a 1.5 horas).
- Otros problemas detectados durante las validaciones.

Esta colección permite conservar evidencia de los problemas encontrados y analizar la calidad de los mensajes recibidos.

## 6. Integración con Power BI

Power BI se utiliza para analizar el comportamiento del cajero y visualizar la información almacenada en MongoDB.

El proyecto incorpora scripts Python dentro de la carpeta `power_bi/` para preparar los datos y facilitar su integración con la herramienta de visualización.

### Dashboards propuestos

**Página 1. Calidad de datos**
- Cantidad de registros con problemas.
- Problemas de calidad más frecuentes.
- Registros por fecha.
- Problemas identificados por cajero.
- Distribución por categoría.

**Página 2. Transacciones**
- Cantidad total de transacciones.
- Dinero total retirado.
- Transacciones exitosas.
- Promedio de dinero retirado.
- Billetes dispensados.
- Evolución de billetes restantes.
- Retiros por hora.

**Página 3. Monitoreo IoT y seguridad**
- Temperatura del cajero.
- Aceleración registrada.
- Alertas de temperatura.
- Alertas de movimiento.
- Registros de sensores en alerta.

Los registros inválidos deben excluirse de los indicadores normales de temperatura y aceleración, pero conservarse para los análisis de calidad.

## 7. Guía de ejecución del proyecto físico

Esta sección describe el procedimiento para iniciar el sistema utilizando el prototipo físico Arduino UNO R4 WiFi.

### 7.1. Requisitos previos

Antes de ejecutar el proyecto, verificar que se dispone de:

- Python instalado.
- Arduino IDE.
- Placa Arduino UNO R4 WiFi.
- MongoDB instalado y funcionando.
- Acceso a AWS IoT Core.
- Certificados de conexión MQTT/TLS.
- Power BI Desktop.
- Dependencias del proyecto instaladas.

### 7.2. Preparar el entorno de Python

Abrir PowerShell y ubicarse en la carpeta principal del proyecto:

```powershell
cd C:\UTN\2026\TercerCuatri\IoT\atm-iot
```

Activar el entorno virtual:

```powershell
.\.env-atm\Scripts\Activate.ps1
```

Instalar las dependencias:

```powershell
pip install -r requirements.txt
```

### 7.3. Verificar la configuración

Revisar el archivo:

```text
config/settings.py
```

Comprobar que los parámetros de configuración correspondan al entorno de ejecución:

- Endpoint de AWS IoT Core.
- Identificador del dispositivo.
- Rutas de certificados TLS.
- Dirección de MongoDB.
- Nombre de la base de datos.
- Umbrales de validación de sensores.

Verificar que los certificados requeridos estén disponibles en:

```text
certs/
```

No compartir ni subir las claves privadas o certificados sensibles al repositorio público.

### 7.4. Iniciar MongoDB

Asegurarse de que el servicio de MongoDB esté funcionando.

Para una instalación local, verificar la disponibilidad del servidor en:

```text
localhost:27017
```

La base de datos utilizada por el proyecto es:

```text
atm_iot
```

Las colecciones se crean o utilizan durante el procesamiento de los mensajes.

### 7.5. Ejecutar el consumidor MQTT

Abrir la primera terminal de PowerShell.

Activar el entorno virtual:

```powershell
.\.env-atm\Scripts\Activate.ps1
```

Ejecutar el consumidor:

```powershell
python -m consumers.mqtt_mongodb
```

Este proceso se encarga de:

1. Establecer la conexión con AWS IoT Core.
2. Suscribirse a los tópicos MQTT correspondientes.
3. Recibir los mensajes JSON.
4. Validar la estructura y calidad de los datos.
5. Clasificar los mensajes recibidos.
6. Insertar los documentos en las colecciones correspondientes de MongoDB.

**Importante:** mantener esta terminal abierta durante toda la ejecución del proyecto.

### 7.6. Ejecutar el puente serial

Abrir una segunda terminal de PowerShell.

Activar nuevamente el entorno virtual:

```powershell
.\.env-atm\Scripts\Activate.ps1
```

Ejecutar el puente serial:

```powershell
python -m consumers.bridge_serial
```

Este componente permite gestionar la comunicación serial entre el equipo y el prototipo físico.

**Importante:** mantener esta terminal abierta mientras el Arduino esté funcionando.

### 7.7. Ejecutar el prototipo físico desde Arduino IDE

Una vez que el consumidor MQTT y el puente serial estén activos:

1. Abrir Arduino IDE.
2. Cargar el archivo `ATM_01/ATM_01.ino`.
3. Verificar la configuración WiFi y los parámetros de AWS IoT Core.
4. Comprobar que las credenciales y certificados estén correctamente configurados.
5. Seleccionar la placa **Arduino UNO R4 WiFi**.
6. Seleccionar el puerto COM correspondiente a la placa.
7. Compilar y cargar el programa.
8. Abrir el Monitor Serie a 115200 baudios.

Una vez iniciado el programa, el cajero estará disponible para realizar las pruebas físicas.

### 7.8. Realizar una operación de retiro

Para probar el funcionamiento del cajero:

1. Presionar `*` para iniciar el proceso.
2. Introducir el PIN `2026`.
3. Presionar `#` para confirmar.
4. Introducir un monto múltiplo de 100.
5. Presionar `#` para confirmar el retiro.

El sistema realizará la operación correspondiente, actualizará el estado del efectivo y generará los eventos necesarios para su procesamiento.

### 7.9. Verificar la recepción y almacenamiento de datos

Una vez iniciada la ejecución del prototipo:

1. Revisar la terminal del consumidor MQTT.
2. Comprobar que los mensajes estén llegando correctamente.
3. Verificar la recepción de eventos mediante el puente serial.
4. Abrir MongoDB Compass o la herramienta de administración de MongoDB.
5. Seleccionar la base de datos `atm_iot`.
6. Comprobar los documentos almacenados en las colecciones:
   - `sensores`
   - `retiros`
   - `datos_sucios`

Esto permite verificar el funcionamiento del flujo de comunicación, procesamiento y almacenamiento.

### 7.10. Actualizar los dashboards de Power BI

Una vez que existan registros almacenados en MongoDB:

1. Abrir Power BI Desktop.
2. Abrir el informe correspondiente al proyecto.
3. Verificar las fuentes de datos configuradas.
4. Ejecutar los scripts de preparación de datos ubicados en `power_bi/`, según su implementación.
5. Seleccionar **Actualizar (Refresh)** en Power BI Desktop.
6. Comprobar que los nuevos registros aparezcan en las visualizaciones.

## 8. Orden recomendado de ejecución

Para iniciar correctamente el proyecto físico, seguir este orden:

| Orden | Componente | Acción |
|---|---|---|
| 1 | MongoDB | Verificar que el servicio esté activo |
| 2 | Consumidor MQTT | Ejecutar `mqtt_mongodb.py` |
| 3 | Puente serial | Ejecutar `bridge_serial.py` |
| 4 | Arduino IDE | Cargar y ejecutar `ATM_01.ino` |
| 5 | Prototipo físico | Realizar pruebas de retiros y sensores |
| 6 | MongoDB | Verificar los registros recibidos |
| 7 | Power BI | Preparar y actualizar los dashboards |

## 9. Consideraciones importantes

- MongoDB debe estar disponible antes de iniciar el consumidor.
- El consumidor MQTT debe permanecer activo durante la ejecución.
- El puente serial debe mantenerse activo mientras se utilice el prototipo.
- Los certificados TLS deben corresponder al dispositivo y al endpoint configurado en AWS IoT Core.
- El puerto COM seleccionado en Arduino IDE debe corresponder al dispositivo físico.
- Los datos inválidos no deben utilizarse para calcular indicadores normales de temperatura y aceleración.
- Los registros de calidad deben conservarse para su análisis.
- No publicar claves privadas, contraseñas ni credenciales de AWS.

