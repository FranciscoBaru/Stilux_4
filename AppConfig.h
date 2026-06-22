#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <Arduino.h>

namespace Config {
// Configuración WiFi Access Point (modo configuración) - usado por WiFiManager
const char *const WIFI_AP_SSID = "WFT-02"; // Nombre del punto de acceso
const char *const WIFI_AP_PASSWORD =
    "adminwft"; // Contraseña del punto de acceso

// Configuración OTA (Actualización Over-The-Air)
const char *const OTA_HOSTNAME = "WFT-02"; // Nombre del dispositivo en red

// Configuración RS-485 (comunicación con cartel de precios)
constexpr uint8_t RS485_TX_PIN = 17; // Pin GPIO17 para transmisión RS-485
constexpr uint8_t RS485_RX_PIN = 16; // Pin GPIO16 para recepción RS-485
constexpr uint32_t BAUD_RATE = 9600; // Velocidad de comunicación en baudios

// Protocolo RS-485
const char *const FUNC_WRITE = "WRITE"; // Comando para escribir precios
const char *const FUNC_GETD = "GETD";   // Comando para leer precios

// Sistema de visualización (cartel)
constexpr size_t MAX_PRICE_DISPLAYS = 5; // Máximo de líneas de precios
constexpr size_t DIGITS_PER_LINE = 5;    // Dígitos por línea
constexpr size_t TOTAL_DIGITS =
    MAX_PRICE_DISPLAYS * DIGITS_PER_LINE; // 25 dígitos totales

// para los datos recibidos de la vox
constexpr size_t NUM_DIGITS_PER_LINE = 4; // solo para VoxData
constexpr size_t TOTAL_NUM_DIGITS =
    MAX_PRICE_DISPLAYS * NUM_DIGITS_PER_LINE; // 20 dígitos totales

// Comunicación y temporización
constexpr uint8_t MAX_COMM_ATTEMPTS = 3; // Intentos máximos
constexpr unsigned long AUTO_REFRESH_INTERVAL_MS =
    180000; // Auto-refresh cada 3 minutos
constexpr unsigned long SERIAL_READ_TIMEOUT_MS = 1000; // Timeout lectura RS-485

// Servidor web
constexpr uint16_t WEB_SERVER_PORT = 80; // Puerto HTTP estándar

// Sistema de archivos
constexpr size_t MAX_JSON_SIZE = 2048; // Tamaño máximo para JSON

// MySQL
constexpr bool USING_HOST_NAME = true;       // Usar nombre de host
constexpr uint16_t MYSQL_SERVER_PORT = 3306; // Puerto MySQL estándar

// Configuración de LEDs, botón de reset de fábrica y buzzer
constexpr uint8_t LED_WIFI_STATUS_PIN = 15;      // GPIO15: LED azul + botón de reset a GND
constexpr uint8_t LED_RS485_STATUS_PIN = 12;     // GPIO12
constexpr uint8_t BUZZER_PIN = 2;                // GPIO2
constexpr unsigned long FACTORY_RESET_HOLD_MS = 5000; // 5 s al inicio para reset de fábrica
constexpr unsigned long FACTORY_RESET_ALERT_MS = 1000; // Aviso con buzzer + LED antes de reiniciar
constexpr unsigned long BLINK_INTERVAL_MS = 500; // Parpadeo LED WiFi (conectado + internet)

// Configuración LCD I2C 20x4
constexpr uint8_t LCD_BACKLIGHT_PIN = 4;         // GPIO4: control backlight del LCD
constexpr uint8_t LCD_I2C_ADDR = 0x27;           // Dirección I2C del LCD (común 0x27 o 0x3F)
constexpr uint8_t LCD_COLS = 20;                 // Columnas del display
constexpr uint8_t LCD_ROWS = 4;                  // Filas del display
constexpr unsigned long LCD_INFO_DURATION_MS = 30000; // Duración pantalla info inicial

// Espera de IP tras asociación WiFi (DHCP lento en LAN aislada)
constexpr unsigned long WIFI_IP_WAIT_MS = 15000;

// Watchdog del repetidor Service en modo LAN sin Internet
constexpr unsigned long SERVICE_WATCHDOG_INTERVAL_MS = 30000;

// Comprobación de Internet (TCP a IP fija, sin DNS); cache para no bloquear HTTP
constexpr unsigned long INTERNET_BOOT_GRACE_MS =
    15000; // Tras arranque: no sondar (web disponible de inmediato)
constexpr unsigned long INTERNET_CHECK_INTERVAL_MS =
    30000; // Intervalo entre sondas con Internet o estado incierto
constexpr unsigned long INTERNET_LAN_ONLY_REPROBE_MS =
    300000; // En LAN sin Internet: re-sondear cada 5 min
constexpr uint16_t INTERNET_TCP_PROBE_TIMEOUT_MS =
    800; // Timeout TCP por sonda (1.1.1.1:443)
constexpr unsigned INTERNET_LAN_ONLY_FAIL_THRESHOLD =
    2; // Fallos seguidos antes de marcar LAN-only
constexpr unsigned INTERNET_PROBE_FAIL_LOG_STREAK =
    5; // Sondas fallidas seguidas antes de log diagnóstico (no afecta WiFi)

// UDP Para comunicacion VOX
constexpr uint16_t UDP_PORT = 1161;                         // Puerto UDP
constexpr size_t UDP_BUFFER_SIZE = 128;                     // Buffer
constexpr unsigned long UDP_TRANSACTION_TIMEOUT_MS = 10000; // Timeout UDP
/** Silencio máximo entre tramas STX del mismo lote (varios precios con ETB,
 *  cierre con EOT). Evita cortar el lote si el VOX tarda entre tramas. */
constexpr unsigned long UDP_INTER_FRAME_SILENCE_MS = 8000u;

// Protocolo RS-485 códigos de control
constexpr uint8_t STX = 0x02;
constexpr uint8_t ETX = 0x03;
constexpr uint8_t EOT = 0x04;
constexpr uint8_t ENQ = 0x05;
constexpr uint8_t ACK = 0x06;
constexpr uint8_t DLE = 0x10;
constexpr uint8_t NAK = 0x15;
constexpr uint8_t ETB = 0x17;
constexpr uint8_t CR = 0x0D;

constexpr unsigned long POLEO_INTERVAL_MS = 200000;       // 5 minutos
constexpr unsigned long SYNC_CARTEL_INTERVAL_MS = 120000; // 2 minutos
} // namespace Config

#endif
