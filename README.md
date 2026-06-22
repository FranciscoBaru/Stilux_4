# WFT-02 — Sistema de Control de Carteles de Precios

Firmware para **ESP32** que actúa como puente de comunicación entre un sistema de precios **VOX** (protocolo UDP) y un **cartel electrónico** de precios conectado vía **RS-485**, con sincronización a **MySQL/MariaDB** para monitoreo remoto y auditoría.

**Versión:** STL4.3x8

## Funcionalidades

- **Recepción de precios** desde sistema VOX por UDP (puerto 1161) con validación BCC
- **Escritura en cartel** vía RS-485 (9600 baud, protocolo con checksum BCC)
- **Web server** (puerto 80) con dashboard en vivo, configuración de ruteo de productos VOX, actualización OTA y visor de logs
- **Sincronización MySQL** — registro de dispositivo, log de cambios de precio, estado del cartel y telemetría periódica
- **Actualización OTA** — vía web, ArduinoOTA o descarga FTP
- **Modo repetidor WiFi** — red de servicio técnico con apagado automático por inactividad
- **Configuración por portal cautivo** (WiFiManager) con escaneo y BSSID fijo
- **Reset de fábrica** — manteniendo GPIO15 a GND por 5 segundos al encender
- **Display LCD 20x4 I2C** — información de red (SSID, IP, RSSI, MAC) y estado del sistema
- **IP estática** — configuración vía portal WiFiManager o página OTA, con corrección automática +1 sobre el valor ingresado
- **Modo red aislada** — si el DNS se configura como `0.0.0.0`, se deshabilitan todas las sondas de internet y el sistema opera en modo LAN exclusivo

## Hardware

| Componente | Detalle |
|---|---|
| Microcontrolador | ESP32 (ESP-WROOM-32 o similar) |
| Flash mínima | 4 MB (con particiones OTA) |
| RS-485 | Conexión a GPIO16 (RX) y GPIO17 (TX) — ej. MAX485 |
| Cartel | Cartel electrónico RS-485 a 9600 baud |
| LEDs | GPIO15 — estado WiFi; GPIO12 — error RS-485 |
| Buzzer | GPIO2 — confirmación de reset de fábrica |
| Botón | GPIO15 (compartido con LED WiFi) — reset de fábrica |
| LCD | Display 20x4 I2C (dirección 0x27) con backlight controlado por GPIO4 |

## Estructura del proyecto

```
├── Stilux_4.ino              # Punto de entrada principal + funciones WiFi/MySQL
├── AppConfig.h                # Constantes centralizadas
├── SystemController.h         # Orquestador principal (WiFi, UDP, RS-485, MySQL, LCD)
├── WebInterfaceManager.h      # Servidor HTTP, rutas OTA y configuración IP estática
├── WebUI_HTML.h               # Fragmentos HTML/CSS/JS embebidos
├── LCDManager.h               # Control del display LCD 20x4 I2C
├── PriceManager.h             # Gestión de líneas de precio
├── RS485Manager.h             # Comunicación RS-485
├── PriceRouting.h             # Mapeo producto VOX → línea de cartel
├── ConfigManager.h            # Configuración persistente en NVS
├── Storage.h                  # Almacenamiento legacy en SPIFFS
├── Credentials.h              # Variables globales y versión
├── DebugLog.h                 # Log para web (ring buffer)
├── ftp_update.h               # Actualización OTA por FTP
└── src/
    ├── ESP32_MySQL.h          # Librería MySQL cliente para ESP32
    ├── ESP32_MySQL_Connection.h
    ├── ESP32_MySQL_Query.h
    ├── ESP32_MySQL_Packet.h
    ├── ESP32_MySQL_Encrypt_Sha1.h
    ├── ESP32_MySQL_Sha256.h
    ├── ESP32_MySQL_AES.h
    ├── ESP32_MySQL_Debug.h
    └── ESP32_MySQL.hpp
```

## Cambios en STL4.3x8

- **WiFi:** Reconexión con escaneo previo, BSSID fijo y reintentos sin ciclar modo OFF/ON. Las credenciales se respaldan en NVS (`wft_wifi`) para reconexión directa sin depender de WiFiManager.
- **IP estática:** Corrección del off-by-one al guardar (se suma 1 al último octeto automáticamente). Captura desde el portal WiFiManager y desde la página OTA. Uso de `WiFi.persistent(false)` para evitar que el stack interno del ESP32 pise la configuración.
- **LCD:** Nuevo driver para display 20x4 I2C con backlight por GPIO4. Muestra información de red (SSID, IP, RSSI, MAC) durante 30 segundos post-conexión, luego pantalla de estado permanente con contadores.
- **Red aislada:** Si el DNS configurado es `0.0.0.0`, se desactivan todas las sondas TCP de conectividad a internet. El sistema opera íntegramente en modo LAN sin latencia ni reintentos de conexión externa.
- **Fix OTA en AP+STA:** La actualización de firmware vía web fallaba en modo AP+STA porque el WebServer lee el body **byte a byte** en el path multipart, provocando timeout por la latencia de la pila WiFi compartida. Se reemplazó el handler de upload por un `OTARawHandler` que usa el path **`canRaw()`** del WebServer v3.3.10, el cual lee en **chunks de 1436 bytes** mediante `client.readBytes()`. Además, el JavaScript ahora envía el firmware como `application/octet-stream` (binario crudo) en lugar de `multipart/form-data`.

## Compilación y carga

1. Abrir `Stilux_4.ino` en **Arduino IDE 2.3.x**
2. Instalar librerías requeridas:
   - `WiFiManager` (versión con portal OTA)
   - `ArduinoJson`
   - `ArduinoOTA`
   - `ESP32_FTPClient`
   - `EasyRep`
   - `WebServer` (incluida en el core ESP32)
   - `LiquidCrystal_I2C` (para el display LCD)
3. Asegurar que `Encrypt.h` esté disponible en el path de librerías
4. Seleccionar placa **ESP32 Dev Module** y esquema de particiones con OTA
5. Compilar y subir vía USB o por OTA

## Configuración inicial

1. Al primer arranque el dispositivo crea una red WiFi `WFT-02` (clave: `adminwft`)
2. Conectarse a esa red y configurar credenciales WiFi vía portal cautivo
3. El dispositivo se conecta a WiFi, se registra en la base de datos y carga su configuración
4. Acceder a la interfaz web en la IP asignada
5. Configurar mapeo de productos VOX en `/voxconfig` o `/labelproductos`

## Licencia

Propietaria — Sistema Stilux / Sys
