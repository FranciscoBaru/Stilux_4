// =========================== SECCIÓN DE INCLUSIONES
// =========================== Esta sección incluye todas las librerías
// necesarias para el funcionamiento del sistema. Librerías estándar de Arduino
// y ESP32
#include "Encrypt.h" // Libreria para encriptaciond de datos (posiblemente para contraseñas)
#include <Arduino.h> // API básica de Arduino (tipos, constantes, etc.)
#include <ArduinoJson.h> // Manejo de JSON para configuraciones y API (serialización/deserialización)
#include <ArduinoOTA.h> // Actualización OTA por red (integrada con Arduino)
#include <ESP32_MySQL.h> // Conexión a base de datos MySQL (librería específica para ESP32)
#include <ESPmDNS.h> // DNS local para nombres .local (resolución de nombres en red local)
#include <HTTPClient.h> // Cliente HTTP para realizar peticiones a servidores externos
#include <NTP.h> // Cliente de tiempo NTP (Network Time Protocol) para sincronizar hora
#include <Preferences.h> // <-- NUEVO: Para almacenar configuración IP estática
#include <Update.h> // Sistema de actualización OTA (Over The Air) para firmware
#include <WebServer.h> // Servidor web HTTP para crear endpoints y servir páginas
#include <WiFi.h>      // Manejo de WiFi para ESP32 (conexión, modo estación/AP)
#include <WiFiManager.h> // Portal de configuración WiFi automático (captive portal)
#include <WiFiUdp.h> // UDP para NTP y OTA (y para el protocolo del cartel VOX)
#include <math.h>    // Para fabs
#include "DebugLog.h" // Duplica Serial hacia el debug web

// Librerías personalizadas (archivos .h en el mismo directorio)
#include "ConfigManager.h" // Gestor de configuración local (Preferences) para almacenar parámetros
#include "PriceRouting.h" // Enrutamiento de productos VOX (mapeo de productos a líneas del cartel)
#include "Storage.h" // Almacenamiento en memoria no volátil (SPIFFS o Preferences) para guardar config
#include "ftp_update.h" // Actualización por FTP (funciones para descargar firmware por FTP)
#include <Credentials.h> // Credenciales WiFi, MySQL, etc. (configuración sensible, no subida a git)

// #define WM_STRINGS_FILE "wm_strings_es.h"   //Ulilizo el archivo local no el
// de la libreria, se utiliza para habiliar el DHCP y IP fija

void initializeDevice(); // Inicializa conexión MySQL y registro del dispositivo
void saveConfigAfterMySQL(); // Guarda configuración después de leer de MySQL
void StatusReset();          // Verifica si el servidor MySQL solicita reinicio
void LoadAllData();          // Carga datos de configuración desde MySQL
bool wifiLanOk(); // WiFi asociado y IP LAN válida (independiente de Internet)
bool waitForValidLanIp(unsigned long timeoutMs);
bool loadSavedStaticIp(IPAddress &localIP, IPAddress &gateway, IPAddress &netmask,
                       IPAddress &dns);
bool applySavedStaticIpConfig();
void prepareWifiStation();
void forceDhcpWifiConfig();
void registerWifiDiagnostics();
bool connectWifiStation(const String &ssid, const String &pass,
                        unsigned long timeoutMs);
bool hasInternet();       // Alias: resultado cacheado de conectividad
bool verificarInternet(); // Sonda TCP inmediata (actualiza cache)
bool internetOkCached();  // Sonda programada + devuelve cache
bool internetCacheValue(); // Solo lectura del cache (no dispara sondas)
bool lanOnlyModeActive();  // WiFi OK sin salida a Internet
bool isLanIsolated();      // DNS configurado como 0.0.0.0 → red aislada
void updateLanIsolatedFromDns(); // Lee WiFi.dnsIP() y actualiza flag aislado
void tickInternetProbe();  // Una sonda TCP cuando toca (llamar 1x por loop)
void pollNetworkRecoveryIfNeeded(); // Reservado; sin Internet no se toca WiFi
bool tryConnectWifiStored(unsigned long timeoutMs);
void saveWifiCredentials(const String &ssid, const String &pass);
void clearWifiCredentials();
void requestWifiConfigPortalOnNextBoot();
bool consumeWifiConfigPortalRequest();
void CheckAndInsertDispositivo(); // Registra dispositivo en base de datos
                                  // (inserta si no existe)
bool obtenerFechaHoraMySQL();     // Obtiene fecha/hora desde MySQL (base IOT)
void TestWiFi(); // Prueba conexión WiFi y envía test a MySQL (inserta en tabla
                 // Test)
void Led_WiFi(); // Control visual del estado WiFi (función de monitoreo,
                 // actualiza variable global)
void initializeDevice(); // Declaración duplicada - mantener por compatibilidad
                         // (ya declarada arriba)
void controlLEDs(); // Controla LEDs según estado del sistema (WiFi, RS-485)
void checkFactoryResetButtonAtStartup(); // Lee GPIO15 solo durante el arranque
String
getWifiSignalStrength(int rssi); // Convierte valor RSSI a texto descriptivo
                                 // (Ej: "Excelente", "Débil")

struct ScannedApTarget {
  bool found;
  int32_t rssi;
  uint8_t channel;
  uint8_t bssid[6];
};

// NUEVO: Declaración de funciones para manejo de tablas adicionales

String sanitizeSQL(String input) {
  // In SQL, single quotes are escaped by doubling them (ANSI standard) or using backslash
  input.replace("'", "\\'"); // Replace ' with \'
  input.replace("\"", "\\\""); // Replace " with \"
  return input;
}

void checkAndInsertCarteles(); // Verifica si la MAC existe en tabla CARTELES,
                               // si no la inserta
void logRS485StatusChange(
    bool newErrorState); // Registra cambio de estado RS-485 en tabla Estado485
void logVOXStatusChange(
    bool newErrorState); // Registra cambio de estado VOX en tabla EstadoVOX
void insertPoleoRecord(
    int rs485State,
    int voxState); // Inserta un registro cada 10 minutos en tabla poleo
void logPriceChangeToCartelesDB(int lineIndex, const String &priceStr);

class SystemController; // Declaración adelantada de la clase principal (se
                        // define más adelante)

// =========================== CONFIGURACIÓN DEL SISTEMA
// =========================== Espacio de nombres que agrupa constantes de
// configuración del sistema. Esto facilita el mantenimiento y evita magic
// numbers.

#include "AppConfig.h"
#include "WebUI_HTML.h"

const char *const OTA_PASSWORD =
    getOTAPassword().c_str(); // Contraseña para OTA

// =========================== VARIABLES GLOBALES PARA COMPATIBILIDAD
// =========================== Estas variables son necesarias para la
// compatibilidad con funciones MySQL heredadas de la versión 1.3 Muchas de
// ellas son utilizadas en funciones como CheckAndInsertDispositivo,
// LoadAllData, etc.

String Filebin;  // Nombre del archivo .bin para OTA por FTP (leído desde MySQL)
WiFiUDP wifiUdp; // Cliente UDP para NTP (Network Time Protocol)
NTP ntp(wifiUdp); // Objeto NTP para obtener hora de internet (sincronización)

WiFiUDP udpCommandServer; // Servidor UDP para comandos (protocolo VOX)
char
    udpPacketBuffer[Config::UDP_BUFFER_SIZE]; // Buffer para datos entrantes UDP

// Variables de estado del sistema (compatibilidad con v1_3)
unsigned long uptimeSeconds = 0;
unsigned long udpRxCount = 0;
unsigned long apiHitCount = 0; // Tiempo activo del sistema en segundos
                               // (actualizado por WebInterfaceManager)
unsigned long rs485Count =
    0; // Contador de comunicaciones RS-485 (incrementado en RS485Manager)

// Variables para control de LEDs (parpadeo WiFi)
bool ledBlinkState = false; // Estado actual del LED WiFi (para parpadeo)

// NUEVA: Variable global para registrar la última actividad (UDP o HTTP)
unsigned long lastActivityTime = 0; // Última vez que se recibió actividad

// Instancias globales de los gestores (necesarias para acceso desde funciones
// heredadas y loop/setup)
ConfigManager
    configManager; // Instancia global del gestor de configuración (Preferences)
ConfigManager::DeviceConfig
    deviceCfg; // Variable para la config actual del dispositivo (cargada desde
               // ConfigManager)
ConfigManager::CartelLineConfig
    cartelLines[5]; // Array para las líneas de precios (configuración local)
PriceRouting priceRouting; // Instancia global de enrutamiento de productos VOX
                           // (mapeo a líneas)

ConfigStorage storage; // Copia local en SPIFFS (/config.dat); requiere storage.begin()

// =========================== CONEXIÓN MySQL (de v1_3)
// =========================== Configuración de conexión a base de datos MySQL
// Las siguientes líneas estaban comentadas o eliminadas en versiones
// posteriores, pero se mantienen como referencia.
// #define _ESP32_MYSQL_LOGLEVEL_ 1  // Set to 1, 2, 3, or 4 for more verbose
// logs
#define ESP32_MYSQL_DEBUG_PORT
// Debug Level from 0 to 4
// #define _ESP32_MYSQL_LOGLEVEL_ 1  ← ELIMINAR ESTA LÍNEA (se eliminó para
// reducir logs)

#define USING_HOST_NAME true
#if USING_HOST_NAME
// char Myserver[] = "epagos.sys-srl.com.ar";  // change to your server's
// hostname/URL
char Myserver[] =
    "https://epagos.sys-srl.com.ar"; // Servidor MySQL con protocolo HTTP
                                     // (probablemente error, debería ser solo
                                     // host)
// char cartelesHost[] = "vm-test.sys-srl.com.ar"; // Servidor para base de
// datos CARTELES
char cartelesHost[] =
    "vm-test.sys-srl.com.ar"; // Servidor para base de datos CARTELES
#endif

uint16_t server_port = 3306; // MySQL server port (default : 3306)
// WiFiClient client; (comentado, se usa la variable global 'client' que está en
// otro lado? En Credentials.h probablemente)
ESP32_MySQL_Connection conn((Client *)&client); // Objeto de conexión MySQL, usa
                                                // 'client' (de Credentials.h)
ESP32_MySQL_Query sql_query =
    ESP32_MySQL_Query(&conn); // Objeto para ejecutar consultas

// Conexión para base de datos CARTELES
WiFiClient cartelesClient;
ESP32_MySQL_Connection cartelesConn((Client *)&cartelesClient);
ESP32_MySQL_Query cartelesQuery = ESP32_MySQL_Query(&cartelesConn);

// Declaración anticipada de PriceRouting para PriceManager (para resolver
// dependencia circular)
class PriceRouting;

// =========================== CLASE PARA MANEJO DE RS-485
// ===========================
#include "RS485Manager.h"

// =========================== CLASE PARA GESTIÓN DE PRECIOS
// =========================== VERSIÓN MODIFICADA con soporte para enrutamiento
// de productos VOX. Almacena los precios de cada línea, maneja el formateo con
// punto decimal y la lógica de actualización.

#include "PriceManager.h"

// =========================== FUNCIÓN MEJORADA PARA REGISTRAR CAMBIOS EN BASE
// DE DATOS CARTELES =========================== Registra un cambio de precio en
// la tabla Registro de la base de datos CARTELES, incluyendo el número de
// producto VOX asociado a la línea. NOTA: fecha y hora se completan
// automáticamente en MariaDB.
void logPriceChangeToCartelesDB(int lineIndex, const String &priceStr) {
  if (site == 0 || sMac.length() == 0) {
    Serial.println("[DB] Error: identificadores locales inválidos");
    return;
  }
  if (!internetCacheValue()) {
    Serial.println("[DB] Sin conexión a internet");
    return;
  }
  static bool connecting = false;
  if (connecting) {
    unsigned long start = millis();
    while (connecting && (millis() - start < 2000))
      delay(10);
    if (connecting)
      return;
  }
  if (!cartelesConn.connected()) {
    connecting = true;
    bool connected = false;
    for (int attempt = 1; attempt <= 1; attempt++) {
      if (cartelesConn.connectNonBlocking(
              cartelesHost, Config::MYSQL_SERVER_PORT, (char *)userCart.c_str(),
              (char *)passCart.c_str()) != RESULT_FAIL) {
        unsigned long start = millis();
        while (millis() - start < 1000) {
          if (cartelesConn.connected()) {
            connected = true;
            break;
          }
          delay(50);
        }
        if (connected)
          break;
      }
      delay(1000);
    }
    connecting = false;
    if (!connected) {
    Serial.println(
          "[DB] No se pudo conectar al servicio remoto");
      return;
    }
    Serial.println("[DB] Conexión remota establecida");
  }
  int voxProduct = 0;
  PriceRouting::LineRoute routes[5];
  priceRouting.loadAllRoutes(routes);
  if (lineIndex >= 0 && lineIndex < 5) {
    voxProduct = routes[lineIndex].voxProduct;
    Serial.printf("[DB] L%d -> producto VOX: %d\n", lineIndex + 1,
                  voxProduct);
  } else {
    Serial.printf("[DB] Línea inválida: %d\n", lineIndex);
  }
  char lamaStr[3];
  snprintf(lamaStr, sizeof(lamaStr), "%02d", lineIndex + 1);
  String insertQuery = "INSERT INTO CARTELES.Registro (site, MAC, Lama, "
                       "idproducto, precio, IP_LAN) VALUES (" +
                       String(site) + ",\'" + sanitizeSQL(sMac) + "\'," +
                       String(lamaStr) + "," + String(voxProduct) + ",'" +
                       priceStr + "',\'" + sanitizeSQL(MyIP) + "\')";
  Serial.printf("[DB] Registrando cambio: L%d (VOX %d) = %s\n",
                lineIndex + 1, voxProduct, priceStr.c_str());
  Serial.println("[DB] Operación preparada: INSERT [detalle oculto]");
  ESP32_MySQL_Query queryInsert(&cartelesConn);
  if (!queryInsert.execute(insertQuery.c_str())) {
    Serial.println("[DB] Error al insertar registro de auditoría");
    cartelesConn.close();
  } else {
    Serial.println("[DB] Registro insertado correctamente");
  }
}
// =========================== NUEVAS FUNCIONES PARA ALTA AUTOMÁTICA, ESTADO485
// Y ESTADOVOX ===========================

// Verifica si la MAC ya existe en la tabla CARTELES. Si no, la inserta con
// valores por defecto. NOTA: fecha y hora se completan automáticamente en
// MariaDB.
void checkAndInsertCarteles() {
  if (!internetCacheValue()) {
    Serial.println("[DB] Sin internet, no se puede verificar registro remoto");
    return;
  }

  // Conectar a la base de datos CARTELES si no está ya conectada
  static bool connecting = false;
  if (!cartelesConn.connected()) {
    if (connecting)
      return;
    connecting = true;
    bool connected = false;
    for (int attempt = 1; attempt <= 1; attempt++) {
      Serial.printf(
          "[DB] Intento de conexión %d/3 para verificar equipo...\n",
          attempt);
      if (cartelesConn.connectNonBlocking(
              cartelesHost, Config::MYSQL_SERVER_PORT, (char *)userCart.c_str(),
              (char *)passCart.c_str()) != RESULT_FAIL) {
        unsigned long start = millis();
        while (millis() - start < 1000) {
          if (cartelesConn.connected()) {
            connected = true;
            break;
          }
          delay(50);
        }
        if (connected)
          break;
      }
      delay(1000);
    }
    connecting = false;
    if (!connected) {
      Serial.println("[DB] No se pudo conectar al servicio remoto");
      return;
    }
  }

  // Consultar si la MAC existe
  ESP32_MySQL_Query query(&cartelesConn);
  String checkQuery =
      "SELECT COUNT(*) FROM CARTELES.Cartel WHERE MAC = \'" + sanitizeSQL(sMac) +
      "\'";
  if (!query.execute(checkQuery.c_str())) {
    Serial.println(
        "[DB] Error al verificar existencia remota");
    return;
  }

  column_names *cols = query.get_columns();
  if (!cols) {
    Serial.println("[DB] Error al leer respuesta remota");
    return;
  }

  row_values *row = query.get_next_row();
  int count = 0;
  if (row && row->values[0]) {
    count = atoi(row->values[0]);
  }

  if (count == 0) {
    // Insertar nuevo registro sin fecha/hora (la base lo completa)
    String insertQuery =
        "INSERT INTO CARTELES.Cartel (site, nombre, MAC, IP_Service) VALUES (" +
        String(site) + ",'Dispositivo " + sMac + "',\'" + sanitizeSQL(sMac) +
        "\',0)";
    ESP32_MySQL_Query queryInsert(&cartelesConn);
    if (queryInsert.execute(insertQuery.c_str())) {
      Serial.println("[DB] Nuevo registro remoto insertado");
    } else {
      Serial.println("[DB] Error al insertar registro remoto");
    }
  } else {
    Serial.println("[DB] Registro remoto existente");
  }
}

// Registra un cambio de estado de RS-485 de OK a ERROR en la tabla Estado485.
// NOTA: fecha y hora se completan automáticamente en MariaDB.
void logRS485StatusChange(bool newErrorState) {
  // Validar que tengamos MAC disponible
  if (sMac.length() == 0) {
    Serial.println("[ESTADO485] MAC no disponible, no se registra cambio");
    return;
  }

  if (!internetCacheValue()) {
    Serial.println(
        "[ESTADO485] Sin internet, no se puede registrar cambio de estado");
    return;
  }

  // Asegurar conexión a la base de datos CARTELES
  bool connected = cartelesConn.connected();
  if (!connected) {
    for (int attempt = 1; attempt <= 1; attempt++) {
      Serial.printf("[ESTADO485] Intento de conexión %d/3...\n", attempt);
      if (cartelesConn.connectNonBlocking(
              cartelesHost, Config::MYSQL_SERVER_PORT, (char *)userCart.c_str(),
              (char *)passCart.c_str()) != RESULT_FAIL) {
        unsigned long start = millis();
        while (millis() - start < 1000) {
          if (cartelesConn.connected()) {
            connected = true;
            break;
          } else {
            cartelesConn.close();
          }
          delay(50);
        }
        if (connected)
          break;
      }
      delay(1000);
    }
  }

  if (!connected) {
    Serial.println(
        "[ESTADO485] No se pudo conectar a la base de datos, registro omitido");
    return;
  }

  // Insertar registro sin fecha/hora
  int estado = newErrorState ? 1 : 0;
  String insertQuery =
      "INSERT INTO CARTELES.Estado485 (MAC, Estado) VALUES (\'" +
      sanitizeSQL(sMac) + "\'," + String(estado) + ")";
  Serial.println("[ESTADO485] Operación preparada: INSERT [detalle oculto]");

  ESP32_MySQL_Query queryInsert(&cartelesConn);
  if (!queryInsert.execute(insertQuery.c_str())) {
    Serial.println(
        "[ESTADO485] Error al insertar registro de cambio de estado");
    // if (cartelesConn.getLastError()) Serial.printf("[ESTADO485] MySQL error:
    // %s\n", cartelesConn.getLastError());
    cartelesConn.close();
  } else {
    Serial.printf("[ESTADO485] Registrado cambio a %s\n",
                  estado == 1 ? "ERROR" : "OK");
  }

  // La conexión se mantiene abierta para futuras inserciones
}

// Registra un cambio de estado de VOX (0=OK, 1=ERROR) en la tabla EstadoVOX.
// NOTA: fecha y hora se completan automáticamente en MariaDB.
void logVOXStatusChange(bool newErrorState) {
  if (!internetCacheValue()) {
    Serial.println(
        "[ESTADOVOX] Sin internet, no se puede registrar cambio de estado");
    return;
  }

  static bool connecting = false;
  if (!cartelesConn.connected()) {
    if (connecting)
      return;
    connecting = true;
    bool connected = false;
    for (int attempt = 1; attempt <= 1; attempt++) {
      if (cartelesConn.connectNonBlocking(
              cartelesHost, Config::MYSQL_SERVER_PORT, (char *)userCart.c_str(),
              (char *)passCart.c_str()) != RESULT_FAIL) {
        unsigned long start = millis();
        while (millis() - start < 1000) {
          if (cartelesConn.connected()) {
            connected = true;
            break;
          }
          delay(50);
        }
        if (connected)
          break;
      }
      delay(1000);
    }
    connecting = false;
    if (!connected) {
      Serial.println("[ESTADOVOX] No se pudo conectar al servicio remoto, "
                     "registro omitido");
      return;
    }
  }

  int estado = newErrorState ? 1 : 0;
  String insertQuery =
      "INSERT INTO CARTELES.EstadoVOX (MAC, Estado) VALUES (\'" +
      sanitizeSQL(sMac) + "\'," + String(estado) + ")";
  Serial.println("[ESTADOVOX] Operación preparada: INSERT [detalle oculto]");
  ESP32_MySQL_Query queryInsert(&cartelesConn);
  if (!queryInsert.execute(insertQuery.c_str())) {
    Serial.println(
        "[ESTADOVOX] Error al insertar registro de cambio de estado");
    // if (cartelesConn.getLastError()) Serial.printf("[ESTADOVOX] MySQL error:
    // %s\n", cartelesConn.getLastError());
    cartelesConn.close();
  } else {
    Serial.printf("[ESTADOVOX] Registrado cambio a %s\n",
                  estado == 1 ? "ERROR" : "OK");
  }
}

// =========================== FUNCIÓN PARA INSERTAR EN TABLA poleo CADA 10
// MINUTOS =========================== NOTA: fecha y hora se completan
// automáticamente en MariaDB.
void insertPoleoRecord(int rs485State, int voxState) {
  if (!internetCacheValue()) {
    Serial.println("[POLEO] Sin internet, no se puede insertar registro");
    return;
  }

  if (site == 0 || sMac.length() == 0) {
    Serial.println("[POLEO] site o MAC no disponibles, no se inserta registro");
    return;
  }
  /*
    if (cartelesConn.connected()){
      cartelesConn.close();
    }
    */
  static bool connecting = false;
  if (!cartelesConn.connected()) {
    if (connecting)
      return;
    connecting = true;
    bool connected = false;
    for (int attempt = 1; attempt <= 1; attempt++) {
      Serial.printf("[POLEO] Intento de conexión remota %d/3...\n", attempt);
      if (cartelesConn.connectNonBlocking(
              cartelesHost, Config::MYSQL_SERVER_PORT, (char *)userCart.c_str(),
              (char *)passCart.c_str()) != RESULT_FAIL) {
        unsigned long start = millis();
        while (millis() - start < 1000) {
          if (cartelesConn.connected()) {
            connected = true;
            break;
          }
          delay(50);
        }
        if (connected)
          break;
      }
      delay(1000);
    }
    connecting = false;
    if (!connected) {
      Serial.println("[POLEO] No se pudo conectar al servicio remoto");
      return;
    }
  }

  // Insertar registro incluyendo los estados recibidos como parámetros
  String insertQuery = "INSERT INTO CARTELES.poleo (site, MAC, IP_LAN, "
                       "Estado485, EstadoVOX) VALUES (" +
                       String(site) + ",\'" + sanitizeSQL(sMac) + "\',\'" +
                       sanitizeSQL(MyIP) + "\'," + String(rs485State) + "," +
                       String(voxState) + ")";

  Serial.println("[POLEO] Insertando registro: [detalle oculto]");
  ESP32_MySQL_Query queryInsert(&cartelesConn);
  if (!queryInsert.execute(insertQuery.c_str())) {
    Serial.println("[POLEO] Error al insertar registro remoto");
    // if (cartelesConn.getLastError()) Serial.printf("[POLEO] MySQL error:
    // %s\n", cartelesConn.getLastError());
    cartelesConn.close();
  } else {
    Serial.println("[POLEO] Registro insertado correctamente");
  }
}

// =========================== CLASE PARA INTERFAZ WEB
// =========================== Gestiona servidor web y API REST para control del
// sistema. Proporciona endpoints para consultar y modificar precios,
// configuración, OTA, etc.

// =========================== CLASE PRINCIPAL DEL SISTEMA
// =========================== Coordina todos los componentes del sistema:
// RS485, precios, web, UDP, etc. Versión con soporte UDP para comunicación
// directa con el protocolo del cartel.

void clearStaticIpPreferences() {
  Preferences prefs;
  prefs.begin("static_ip", false);
  prefs.clear();
  prefs.end();
  Serial.println("[WiFi] Borrada configuración IP estática (namespace static_ip).");
}

void prepareWifiStation() {
  WiFi.scanDelete();
  WiFi.disconnect(true);
  delay(200);
  WiFi.mode(WIFI_OFF);
  delay(200);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(WIFI_PS_NONE);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
}

static bool ssidMatches(const String &a, const String &b) {
  return a.equalsIgnoreCase(b);
}

static int ssidEditDistance(const String &a, const String &b) {
  const size_t la = a.length();
  const size_t lb = b.length();
  if (la == 0) {
    return static_cast<int>(lb);
  }
  if (lb == 0) {
    return static_cast<int>(la);
  }
  uint16_t prev[33];
  uint16_t curr[33];
  if (la > 32 || lb > 32) {
    return 99;
  }
  for (size_t j = 0; j <= lb; j++) {
    prev[j] = static_cast<uint16_t>(j);
  }
  for (size_t i = 1; i <= la; i++) {
    curr[0] = static_cast<uint16_t>(i);
    for (size_t j = 1; j <= lb; j++) {
      const uint16_t cost =
          (tolower(a[i - 1]) == tolower(b[j - 1])) ? 0 : 1;
      uint16_t del = prev[j] + 1;
      uint16_t ins = curr[j - 1] + 1;
      uint16_t sub = prev[j - 1] + cost;
      curr[j] = min(del, min(ins, sub));
    }
    for (size_t j = 0; j <= lb; j++) {
      prev[j] = curr[j];
    }
  }
  return prev[lb];
}

static ScannedApTarget findBestApForSsid(const String &targetSsid) {
  ScannedApTarget best = {false, -1000, 0, {0}};
  String similarSsid;
  int32_t similarRssi = -1000;
  int similarDistance = 99;
  Serial.println("[WiFi] Escaneando redes 2.4 GHz...");
  const int16_t n = WiFi.scanNetworks(false, true, false, 300);
  if (n < 0) {
    Serial.println("[WiFi ERROR] Escaneo WiFi falló");
    return best;
  }
  Serial.printf("[WiFi] Escaneo: %d redes visibles\n", n);
  for (int i = 0; i < n; i++) {
    const String foundSsid = WiFi.SSID(i);
    const int32_t rssi = WiFi.RSSI(i);
    const uint8_t ch = WiFi.channel(i);
    Serial.printf("  - %s  ch:%u  RSSI:%d dBm\n", foundSsid.c_str(), ch, rssi);
    if (ssidMatches(foundSsid, targetSsid)) {
      if (!best.found || rssi > best.rssi) {
        best.found = true;
        best.rssi = rssi;
        best.channel = ch;
        const uint8_t *b = WiFi.BSSID(i);
        if (b) {
          memcpy(best.bssid, b, 6);
        }
      }
    } else if (foundSsid.length() >= 3) {
      const int dist = ssidEditDistance(foundSsid, targetSsid);
      if (dist > 0 && dist <= 2 &&
          (dist < similarDistance || (dist == similarDistance && rssi > similarRssi))) {
        similarDistance = dist;
        similarSsid = foundSsid;
        similarRssi = rssi;
      }
    }
  }
  WiFi.scanDelete();
  if (best.found) {
    Serial.printf("[WiFi] '%s' detectado en canal %u, RSSI %d dBm\n",
                  targetSsid.c_str(), best.channel, best.rssi);
  } else {
    Serial.printf(
        "[WiFi ERROR] '%s' NO visible en escaneo. El ESP32 solo usa 2.4 GHz; "
        "verifique el nombre exacto del SSID y acerque el equipo al AP.\n",
        targetSsid.c_str());
    if (similarSsid.length() > 0) {
      Serial.printf(
          "[WiFi HINT] Red similar visible: '%s' (RSSI %d dBm). "
          "Revise si el SSID guardado está mal escrito.\n",
          similarSsid.c_str(), similarRssi);
    }
  }
  return best;
}

static void beginWithScanTarget(const String &ssid, const String &pass,
                                const ScannedApTarget &ap) {
  if (ap.found && ap.channel > 0) {
    Serial.printf("[WiFi] Asociando con canal %u y BSSID fijo\n", ap.channel);
    WiFi.begin(ssid.c_str(), pass.c_str(), ap.channel, ap.bssid);
  } else {
    WiFi.begin(ssid.c_str(), pass.c_str());
  }
}

static bool waitForWifiAssociation(unsigned long timeoutMs) {
  const unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - start) < timeoutMs) {
    delay(250);
    yield();
  }
  return WiFi.status() == WL_CONNECTED;
}

void forceDhcpWifiConfig() {
  if (!WiFi.config(IPAddress(), IPAddress(), IPAddress(), IPAddress())) {
    Serial.println("[WiFi WARN] No se pudo forzar DHCP explícito");
  }
}

static bool s_wifiDiagnosticsRegistered = false;

static const char *wifiDisconnectReasonText(uint8_t reason) {
  switch (reason) {
  case 2:
    return "AUTH_EXPIRE";
  case 15:
    return "4WAY_HANDSHAKE_TIMEOUT";
  case 36:
    return "ASSOC_LEAVE";
  case 201:
    return "NO_AP_FOUND";
  case 202:
    return "AUTH_FAIL";
  case 203:
    return "ASSOC_FAIL";
  default:
    return "OTHER";
  }
}

void registerWifiDiagnostics() {
  if (s_wifiDiagnosticsRegistered) {
    return;
  }
  s_wifiDiagnosticsRegistered = true;
  WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
    if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
      Serial.printf("[WiFi] STA desconectado, razón %u (%s)\n",
                    info.wifi_sta_disconnected.reason,
                    wifiDisconnectReasonText(info.wifi_sta_disconnected.reason));
    } else if (event == ARDUINO_EVENT_WIFI_STA_CONNECTED) {
      Serial.println("[WiFi] STA asociado al AP");
    }
  });
}

bool connectWifiStation(const String &ssid, const String &pass,
                        unsigned long timeoutMs) {
  if (ssid.length() == 0) {
    return false;
  }

  registerWifiDiagnostics();

  IPAddress staticIp, staticGw, staticMask, staticDns;
  const bool wantsStatic = loadSavedStaticIp(staticIp, staticGw, staticMask, staticDns);
  if (wantsStatic) {
    Serial.printf("[STATIC_IP] IP estática desde NVS: %s gw:%s mask:%s dns:%s\n",
                  staticIp.toString().c_str(), staticGw.toString().c_str(),
                  staticMask.toString().c_str(), staticDns.toString().c_str());
  } else {
    Serial.println("[STATIC_IP] No se cargó IP estática, usando DHCP");
  }

  // Escanear ANTES de cambiar el modo para obtener canal/BSSID
  prepareWifiStation();

  // Aplicar configuración IP ANTES de WiFi.begin()
  // IMPORTANTE: NO llamar forceDhcpWifiConfig() cuando se usará IP estática,
  // porque WiFi.config(0,0,0,0) pone el stack en modo DHCP y luego
  // WiFi.config(staticIP,...) puede no sobreescribir correctamente todos
  // los parámetros, causando IPs corruptas (ej: último octeto -1).
  WiFi.persistent(false);
  if (wantsStatic) {
    // Pre-configurar antes de begin (no usar forceDhcpWifiConfig)
    Serial.printf("[STATIC_IP] Aplicando pre-config: %s\n",
                  staticIp.toString().c_str());
    WiFi.config(staticIp, staticGw, staticMask, staticDns);
  } else {
    forceDhcpWifiConfig();
  }

  ScannedApTarget ap = findBestApForSsid(ssid);
  if (!ap.found) {
    return false;
  }

  const unsigned long perAttemptMs = min(timeoutMs, 20000UL);
  unsigned long totalElapsed = 0;
  bool connected = false;

  while (!connected && totalElapsed < timeoutMs) {
    Serial.printf("[WiFi] Conectando a SSID: %s\n", ssid.c_str());
    beginWithScanTarget(ssid, pass, ap);

    // Aplicar IP estática INMEDIATAMENTE después de begin(), ANTES
    // de esperar la asociación, para que el cliente DHCP no haya
    // obtenido aún una concesión. WiFi.begin() re-activa DHCP; este
    // segundo WiFi.config() lo detiene antes de que reciba un lease.
    if (wantsStatic) {
      Serial.printf("[STATIC_IP] Post-begin config: %s\n",
                    staticIp.toString().c_str());
      WiFi.config(staticIp, staticGw, staticMask, staticDns);
    }

    connected = waitForWifiAssociation(perAttemptMs);
    totalElapsed += perAttemptMs;

    if (connected && wantsStatic) {
      // Forzar una vez más tras la asociación para asegurar
      Serial.printf("[STATIC_IP] Post-assoc config: %s\n",
                    staticIp.toString().c_str());
      WiFi.config(staticIp, staticGw, staticMask, staticDns);
    }

    if (!connected) {
      Serial.println("[WiFi] Reintento tras fallo de asociación...");
      WiFi.disconnect(true);
      delay(300);
      // Re-escanear sin ciclar modo OFF/ON para no perder config de IP
      ap = findBestApForSsid(ssid);
      if (!ap.found) {
        return false;
      }
      // Re-aplicar IP estática porque WiFi.disconnect(true) la borra
      if (wantsStatic) {
        WiFi.persistent(false);
        WiFi.config(staticIp, staticGw, staticMask, staticDns);
      }
    }
  }

  if (!connected) {
    Serial.printf("[WiFi] Timeout de asociación (%lus)\n", timeoutMs / 1000UL);
    return false;
  }

  if (!waitForValidLanIp(Config::WIFI_IP_WAIT_MS)) {
    Serial.println("[WiFi WARN] Asociado sin IP válida");
  }

  // Verificar que la IP asignada coincide con la solicitada
  if (wantsStatic) {
    IPAddress assignedIp = WiFi.localIP();
    if (assignedIp != staticIp) {
      Serial.printf("[WiFi WARN] IP asignada %s difiere de la configurada %s\n",
                    assignedIp.toString().c_str(), staticIp.toString().c_str());
    } else {
      Serial.printf("[WiFi OK] IP estática confirmada: %s\n",
                    assignedIp.toString().c_str());
    }
  }

  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }

  saveWifiCredentials(ssid, pass);
  Serial.printf("[WiFi OK] Conectado. IP LAN: %s RSSI: %d dBm\n",
                WiFi.localIP().toString().c_str(), WiFi.RSSI());
  return true;
}

bool loadSavedStaticIp(IPAddress &localIP, IPAddress &gateway, IPAddress &netmask,
                       IPAddress &dns) {
  Preferences staticPrefs;
  staticPrefs.begin("static_ip", true);
  const String savedIP = staticPrefs.getString("ip", "");
  const String savedNetmask = staticPrefs.getString("netmask", "");
  const String savedGateway = staticPrefs.getString("gateway", "");
  const String savedDNS = staticPrefs.getString("dns", "8.8.8.8");
  staticPrefs.end();

  if (savedIP.length() == 0 || savedNetmask.length() == 0 ||
      savedGateway.length() == 0) {
    Serial.println("[STATIC_IP] No hay IP estática guardada");
    return false;
  }
  if (!localIP.fromString(savedIP) || !netmask.fromString(savedNetmask) ||
      !gateway.fromString(savedGateway) || !dns.fromString(savedDNS)) {
    Serial.printf("[STATIC_IP] Parseo falló: ip='%s' mask='%s' gw='%s' dns='%s'\n",
                  savedIP.c_str(), savedNetmask.c_str(),
                  savedGateway.c_str(), savedDNS.c_str());
    return false;
  }
  Serial.printf("[STATIC_IP] Cargado: ip=%s gw=%s mask=%s dns=%s\n",
                localIP.toString().c_str(), gateway.toString().c_str(),
                netmask.toString().c_str(), dns.toString().c_str());
  return true;
}

bool applySavedStaticIpConfig() {
  IPAddress localIP, gateway, netmask, dns;
  if (!loadSavedStaticIp(localIP, gateway, netmask, dns)) {
    return false;
  }
  if (!WiFi.config(localIP, gateway, netmask, dns)) {
    Serial.println("[WiFi ERROR] WiFi.config rechazó la IP estática guardada");
    return false;
  }
  Serial.printf("[WiFi] IP estática aplicada: %s gw:%s mask:%s dns:%s\n",
                localIP.toString().c_str(), gateway.toString().c_str(),
                netmask.toString().c_str(), dns.toString().c_str());
  return true;
}

bool wifiLanOk() {
  return WiFi.status() == WL_CONNECTED &&
         WiFi.localIP() != IPAddress(0, 0, 0, 0);
}

bool waitForValidLanIp(unsigned long timeoutMs) {
  const unsigned long start = millis();
  while ((millis() - start) < timeoutMs) {
    if (wifiLanOk()) {
      return true;
    }
    delay(100);
  }
  return wifiLanOk();
}

bool tryConnectWifiStored(unsigned long timeoutMs) {
  Preferences prefs;
  prefs.begin("wft_wifi", true);
  const String ssid = prefs.getString("ssid", "");
  const String pass = prefs.getString("pass", "");
  prefs.end();

  if (ssid.length() == 0) {
    Serial.println("[WiFi] Sin credenciales propias guardadas.");
    return false;
  }

  Serial.printf("[WiFi] Credenciales NVS: SSID '%s'\n", ssid.c_str());
  return connectWifiStation(ssid, pass, timeoutMs);
}

void saveWifiCredentials(const String &ssid, const String &pass) {
  if (ssid.length() == 0) {
    return;
  }
  Preferences prefs;
  prefs.begin("wft_wifi", false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
  Serial.printf("[WiFi] Credenciales respaldadas en NVS (wft_wifi): %s\n",
                ssid.c_str());
}

void clearWifiCredentials() {
  Preferences prefs;
  prefs.begin("wft_wifi", false);
  prefs.clear();
  prefs.end();
  Serial.println("[WiFi] Borradas credenciales WiFi (namespace wft_wifi).");
}

void requestWifiConfigPortalOnNextBoot() {
  Preferences prefs;
  prefs.begin("wft_boot", false);
  prefs.putBool("forcePortal", true);
  prefs.end();
  Serial.println("[WiFi] Portal de configuración solicitado para el próximo arranque.");
}

bool consumeWifiConfigPortalRequest() {
  Preferences prefs;
  prefs.begin("wft_boot", false);
  const bool requested = prefs.getBool("forcePortal", false);
  if (requested) {
    prefs.remove("forcePortal");
  }
  prefs.end();
  return requested;
}

#include "SystemController.h"
#include "WebInterfaceManager.h"

// =========================== FUNCIONES MySQL (de v1_3)
// =========================== Funciones heredadas para compatibilidad con
// versión anterior Estas funciones utilizan variables globales y realizan
// operaciones con MySQL.

void Led_WiFi() {
  if (wifiLanOk()) {
    hasInternetAvailable = internetCacheValue();
  } else {
    hasInternetAvailable = false;
  }
}

static bool s_inetCached = false;
static bool s_lanOnlyConfirmed = false;
static bool s_lanIsolated = false;  // true si DNS configurado como 0.0.0.0
static unsigned long s_inetLastProbeMs = 0;
static unsigned s_inetProbeFailStreak = 0;

void updateLanIsolatedFromDns() {
  // Si el DNS configurado es 0.0.0.0, se asume red aislada sin internet
  IPAddress dns = WiFi.dnsIP();
  s_lanIsolated = (dns == IPAddress(0, 0, 0, 0));
  if (s_lanIsolated) {
    Serial.println("[NET] DNS=0.0.0.0 → modo red aislada: no hay internet");
  }
}

bool isLanIsolated() {
  return s_lanIsolated;
}

static bool tcpInternetProbe(uint16_t timeoutMs) {
  if (!wifiLanOk()) {
    return false;
  }
  WiFiClient client;
  client.setTimeout(timeoutMs);
  const bool ok =
      client.connect(IPAddress(1, 1, 1, 1), 443, (int32_t)timeoutMs);
  client.stop();
  return ok;
}

static unsigned long inetProbeIntervalMs() {
  if (s_lanOnlyConfirmed) {
    return Config::INTERNET_LAN_ONLY_REPROBE_MS;
  }
  return Config::INTERNET_CHECK_INTERVAL_MS;
}

static void applyInternetProbeResult(bool ok) {
  s_inetCached = ok;
  if (ok) {
    s_inetProbeFailStreak = 0;
    s_lanOnlyConfirmed = false;
    return;
  }
  s_inetProbeFailStreak++;
  if (s_inetProbeFailStreak >= Config::INTERNET_LAN_ONLY_FAIL_THRESHOLD) {
    s_lanOnlyConfirmed = true;
  }
}

bool internetCacheValue() {
  if (s_lanIsolated) return false;
  return s_inetCached;
}

bool lanOnlyModeActive() {
  if (s_lanIsolated) return true;
  if (!wifiLanOk()) {
    return false;
  }
  if (s_lanOnlyConfirmed) {
    return true;
  }
  if (millis() < Config::INTERNET_BOOT_GRACE_MS) {
    return false;
  }
  return !s_inetCached;
}

void tickInternetProbe() {
  if (s_lanIsolated) {
    s_inetCached = false;
    return;
  }
  if (!wifiLanOk()) {
    s_inetCached = false;
    s_inetLastProbeMs = millis();
    s_inetProbeFailStreak = 0;
    s_lanOnlyConfirmed = false;
    return;
  }

  if (millis() < Config::INTERNET_BOOT_GRACE_MS) {
    return;
  }

  const unsigned long now = millis();
  if (s_inetLastProbeMs != 0 &&
      (now - s_inetLastProbeMs) < inetProbeIntervalMs()) {
    return;
  }

  s_inetLastProbeMs = now;
  applyInternetProbeResult(
      tcpInternetProbe(Config::INTERNET_TCP_PROBE_TIMEOUT_MS));
}

bool verificarInternet() {
  if (s_lanIsolated) return false;
  if (!wifiLanOk()) {
    s_inetCached = false;
    return false;
  }
  s_inetLastProbeMs = millis();
  const bool ok = tcpInternetProbe(Config::INTERNET_TCP_PROBE_TIMEOUT_MS);
  applyInternetProbeResult(ok);
  return ok;
}

bool internetOkCached() {
  tickInternetProbe();
  return s_inetCached;
}

bool hasInternet() {
  return internetOkCached();
}

void pollNetworkRecoveryIfNeeded() {
  static bool failStreakLogged = false;
  if (!wifiLanOk()) {
    failStreakLogged = false;
    return;
  }
  if (s_inetProbeFailStreak < Config::INTERNET_PROBE_FAIL_LOG_STREAK) {
    failStreakLogged = false;
    return;
  }
  if (!failStreakLogged) {
    failStreakLogged = true;
    Serial.println(
        "[NET] LAN operativa sin salida a Internet; funciones cloud "
        "omitidas, WiFi y Service sin cambios");
  }
}

inline void initializeDevice() {
  if (conn.connectNonBlocking(Myserver, Config::MYSQL_SERVER_PORT,
                              (char *)user.c_str(),
                              (char *)password.c_str()) != RESULT_FAIL) {
    delay(500);
    CheckAndInsertDispositivo();
    TestWiFi();
    LoadAllData();
  }
}

void CheckAndInsertDispositivo() {
  if (!conn.connected()) {
    Serial.println("[DB] Error: no se puede conectar al servicio remoto.");
    return;
  }

  ESP32_MySQL_Query query_mem(&conn);
  sMac = WiFi.macAddress();

  String checkQuery =
      "SELECT COUNT(*) AS count FROM IOT.Dispositivos WHERE MAC=\'" +
      sanitizeSQL(sMac) + "\' LIMIT 1";

  if (!query_mem.execute(checkQuery.c_str())) {
    Serial.println("Error al ejecutar la consulta de verificación.");
    conn.close();
    return;
  }

  column_names *columns = query_mem.get_columns();
  if (!columns) {
    Serial.println("Error al leer columnas de la consulta.");
    conn.close();
    return;
  }

  row_values *row = query_mem.get_next_row();
  int recordCount = 0;

  if (row && row->values[0]) {
    recordCount = atoi(row->values[0]);
    Serial.print("Registros encontrados: ");
    Serial.println(recordCount);
  } else {
    Serial.println("Error: No se pudo obtener el resultado de la consulta.");
    conn.close();
    return;
  }

  if (recordCount == 0) {
    String insertQuery = "INSERT INTO IOT.Dispositivos (MAC) VALUES (\'" +
                         sanitizeSQL(sMac) + "\')";
    if (!query_mem.execute(insertQuery.c_str())) {
      Serial.println("Error al insertar el registro.");
      conn.close();
      return;
    }
    Serial.println("Registro insertado correctamente.");
  }

  // Obtener fecha/hora desde MySQL
  if (!obtenerFechaHoraMySQL()) {
    Serial.println("[DB] Error: no se pudo obtener fecha/hora remota. No se "
                   "insertará IP.");
    conn.close();
    return;
  }

  SignalWifi = getWifiSignalStrength(WiFi.RSSI());
  String ipInsertQuery = "INSERT INTO IOT.IP_IOT (MAC, IP_LAN, Fecha, Hora, "
                         "nivel_wifi, firmware, Filebin) VALUES (\'" +
                         sanitizeSQL(sMac) + "\',\'" + sanitizeSQL(MyIP) +
                         "\','" + sfecha + "','" + shora + "','" + SignalWifi +
                         "',\'" + sanitizeSQL(sVersion) + "\','" + Filebin +
                         "')";

  if (!query_mem.execute(ipInsertQuery.c_str())) {
    Serial.println("Error al insertar registro de IP.");
  } else {
    Serial.println("Registro de IP insertado correctamente.");
  }

  Serial.println("[DB] Registro de IP enviado: [detalle oculto]");
  conn.close();

  // NUEVO: Verificar existencia en tabla CARTELES después de insertar en IOT
  checkAndInsertCarteles();
}

// MODIFICADO: ahora retorna bool indicando éxito (usa conn, base IOT)
bool obtenerFechaHoraMySQL() {
  sfecha = "";
  shora = "";

  String query = "SELECT DATE(NOW()) as fecha, TIME(NOW()) as hora";
  ESP32_MySQL_Query query_mem = ESP32_MySQL_Query(&conn);

  if (query_mem.execute(query.c_str())) {
    column_names *cols = query_mem.get_columns();
    if (cols != nullptr) {
      row_values *row = query_mem.get_next_row();
      if (row != NULL && row->values[0] != NULL && row->values[1] != NULL) {
        sfecha = String(row->values[0]);
        shora = String(row->values[1]);
        Serial.println("Fecha: " + sfecha + " Hora: " + shora);
        return true;
      }
    }
  }

  Serial.println("[DB] Error obteniendo fecha/hora remota");
  return false;
}

void TestWiFi() {
  if (contadorcito < 27) {
    contadorcito++;
    return;
  }
  MyIP = WiFi.localIP().toString();
  contadorcito = 0;

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Error: WiFi no conectado");
    return;
  }

  client.setTimeout(5000);
  Serial.println("[DB] Conectando al servicio remoto...");

  if (!conn.connected()) {
    Serial.println("[DB] Intentando conexión remota...");

    unsigned long startTime = millis();
    bool connected = false;

    while (millis() - startTime < 8000) {
      if (conn.connectNonBlocking(Myserver, Config::MYSQL_SERVER_PORT,
                                  (char *)user.c_str(),
                                  (char *)password.c_str()) != RESULT_FAIL) {
        connected = true;
        break;
      }

      Serial.print(".");
      delay(100);
      yield();
    }

    if (!connected) {
      Serial.println("\n[DB] Error: conexión remota fallida");
      return;
    }
  }

  // Obtener fecha/hora desde MySQL
  String currentDate, currentTime;
  ESP32_MySQL_Query queryDateTime(&conn);
  if (queryDateTime.execute("SELECT DATE(NOW()), TIME(NOW())")) {
    row_values *row = queryDateTime.get_next_row();
    if (row && row->values[0] && row->values[1]) {
      currentDate = String(row->values[0]);
      currentTime = String(row->values[1]);
    } else {
      Serial.println(
          "Error al obtener fecha/hora desde MySQL, inserción omitida");
      conn.close();
      return;
    }
  } else {
    Serial.println("Error en consulta de fecha/hora, inserción omitida");
    conn.close();
    return;
  }

  String SignalWifi = getWifiSignalStrength(WiFi.RSSI());
  Serial.println("[SYS] Versión firmware disponible");

  String ipInsertQuery = "INSERT INTO IOT.Test (MAC, IP_LAN, Fecha, Hora, "
                         "nivel_wifi, firmware) VALUES (\'" +
                         sanitizeSQL(sMac) + "\',\'" + sanitizeSQL(MyIP) +
                         "\','" + currentDate + "','" + currentTime + "','" +
                         SignalWifi + " (" + String(WiFi.RSSI()) + ")',\'" +
                         sanitizeSQL(sVersion) + "\')";

  ESP32_MySQL_Query query_mem = ESP32_MySQL_Query(&conn);

  if (!query_mem.execute(ipInsertQuery.c_str())) {
    Serial.println("Error al insertar registro de IP.");
  } else {
    Serial.println("Registro de IP insertado correctamente.");
  }

  Serial.println("[DB] Registro de test enviado: [detalle oculto]");
  conn.close();
}

String getWifiSignalStrength(int rssi) {
  if (rssi >= -40)
    return "Excelente";
  if (rssi > -50)
    return "Muy buena";
  if (rssi > -60)
    return "Buena";
  if (rssi > -70)
    return "Regular";
  if (rssi > -80)
    return "Debil";
  return "Muy débil";
}

struct Registro {
  String site;
  String pos_1;
  String pos_2;
  String out_1;
  String out_2;
  String Producto;
  String IdProducto;
  String PreUni;
  String Tiempo;
  String Dispositivo;
  String AppYPF;
  String deviceSerial;
  String Origen;
  String Detalle;
  String Petrolera;
  String mypass;
  String Desarrollo;
  String Tipo;
  String MasterKey;
  String Esclavo;
  String IP_Master;
  String Autonomo;
  String R1_HIGH;
  String R2_HIGH;
  String debug;
  String Filebin;
  int nReset;
};

Registro registros[5];
int recordIndex = 0;

void LoadAllData() {
  if (conn.connectNonBlocking(Myserver, Config::MYSQL_SERVER_PORT,
                              (char *)user.c_str(),
                              (char *)password.c_str()) != RESULT_FAIL) {
    String query =
        String("SELECT site, pos_1, pos_2, out_1, out_2, Producto, IdProducto, "
               "PreUni, Tiempo, Dispositivo, AppYPF, Serial, Origen, Detalle, "
               "Petrolera, Password, Desarrollo, Tipo, Autonomo, R1_HIGH, "
               "R2_HIGH, debug, MasterKey, Esclavo, Filebin "
               "FROM IOT.Dispositivos WHERE MAC=\'" +
               sanitizeSQL(sMac) + "\' LIMIT 1");

    ESP32_MySQL_Query query_mem = ESP32_MySQL_Query(&conn);
    delay(2000);

    if (!query_mem.execute(query.c_str())) {
      Serial.println("[DB] Error al ejecutar operación remota");
      return;
    }

    column_names *cols = query_mem.get_columns();
    row_values *row = NULL;
    recordIndex = 0;

    while ((row = query_mem.get_next_row()) != NULL && recordIndex < 1) {
      registros[recordIndex].site =
          row->values[0] ? String(row->values[0]) : "NULL";
      registros[recordIndex].pos_1 =
          row->values[1] ? String(row->values[1]) : "NULL";
      registros[recordIndex].pos_2 =
          row->values[2] ? String(row->values[2]) : "NULL";
      registros[recordIndex].out_1 =
          row->values[3] ? String(row->values[3]) : "NULL";
      registros[recordIndex].out_2 =
          row->values[4] ? String(row->values[4]) : "NULL";
      registros[recordIndex].Producto =
          row->values[5] ? String(row->values[5]) : "NULL";
      registros[recordIndex].IdProducto =
          row->values[6] ? String(row->values[6]) : "NULL";
      registros[recordIndex].PreUni =
          row->values[7] ? String(row->values[7]) : "NULL";
      registros[recordIndex].Tiempo =
          row->values[8] ? String(row->values[8]) : "NULL";
      registros[recordIndex].Dispositivo =
          row->values[9] ? String(row->values[9]) : "NULL";
      registros[recordIndex].AppYPF =
          row->values[10] ? String(row->values[10]) : "NULL";
      registros[recordIndex].deviceSerial =
          row->values[11] ? String(row->values[11]) : "NULL";
      registros[recordIndex].Origen =
          row->values[12] ? String(row->values[12]) : "NULL";
      registros[recordIndex].Detalle =
          row->values[13] ? String(row->values[13]) : "NULL";
      registros[recordIndex].Petrolera =
          row->values[14] ? String(row->values[14]) : "NULL";
      registros[recordIndex].mypass =
          row->values[15] ? String(row->values[15]) : "NULL";
      registros[recordIndex].Desarrollo =
          row->values[16] ? String(row->values[16]) : "NULL";
      registros[recordIndex].Tipo =
          row->values[17] ? String(row->values[17]) : "NULL";
      registros[recordIndex].Autonomo =
          row->values[18] ? String(row->values[18]) : "0";
      registros[recordIndex].R1_HIGH =
          row->values[19] ? String(row->values[19]) : "0";
      registros[recordIndex].R2_HIGH =
          row->values[20] ? String(row->values[20]) : "0";
      registros[recordIndex].debug =
          row->values[21] ? String(row->values[21]) : "1";
      registros[recordIndex].MasterKey =
          row->values[22] ? String(row->values[22]) : "NULL";
      registros[recordIndex].Esclavo =
          row->values[23] ? String(row->values[23]) : "NULL";
      registros[recordIndex].Filebin =
          row->values[24] ? String(row->values[24]) : "";

      recordIndex++;
    }
  }

  for (int i = 0; i < recordIndex; i++) {
    String inString = String(registros[i].site);
    site = inString.toInt();
    pos_1 = registros[i].pos_1;
    pos_2 = registros[i].pos_2;
    out_1 = registros[i].out_1;
    out_2 = registros[i].out_2;
    sProducto = registros[i].Producto;
    sIdProd = registros[i].IdProducto;
    inString = String(registros[i].PreUni);
    dPreUni = inString.toDouble();
    inString = String(registros[i].Tiempo);
    sTiempo = inString.toInt();
    sDispositivo = registros[i].Dispositivo;
    inString = String(registros[i].AppYPF);
    nTipoQR = inString.toInt();
    Serials = registros[i].deviceSerial;
    TipoCaja = registros[i].Origen;
    Detalle = registros[i].Detalle;
    sPetrolera = registros[i].Petrolera;
    inString = registros[i].Desarrollo;
    if (inString.toInt() == 1) {
      DataBase = "IOT";
    } else {
      DataBase = "MercadoPago";
    }
    inString = String(registros[i].Tipo);
    myPass = registros[i].mypass;
    inString = String(registros[i].Autonomo);
    Autonomo = inString.toInt();
    inString = String(registros[i].R1_HIGH);
    R1_HIGH = inString.toInt();
    inString = String(registros[i].R2_HIGH);
    R2_HIGH = inString.toInt();
    inString = String(registros[i].debug);
    debug = inString.toInt();
    sMasterKey = registros[i].MasterKey;
    inString = String(registros[i].Esclavo);
    Slave = inString.toInt();
    Filebin = registros[i].Filebin;
    Serial.println("Filebin: " + Filebin);
  }

  conn.close();
  saveConfigAfterMySQL();

  // NUEVO: Verificar existencia en tabla CARTELES después de cargar
  // configuración
  checkAndInsertCarteles();
}

void saveConfigAfterMySQL() {
  DeviceConfig newConfig;

  strncpy(newConfig.site, String(site).c_str(), sizeof(newConfig.site));
  strncpy(newConfig.pos_1, pos_1.c_str(), sizeof(newConfig.pos_1));
  strncpy(newConfig.pos_2, pos_2.c_str(), sizeof(newConfig.pos_2));
  strncpy(newConfig.out_1, out_1.c_str(), sizeof(newConfig.out_1));
  strncpy(newConfig.out_2, out_2.c_str(), sizeof(newConfig.out_2));
  strncpy(newConfig.Producto, sProducto.c_str(), sizeof(newConfig.Producto));
  strncpy(newConfig.IdProducto, sIdProd.c_str(), sizeof(newConfig.IdProducto));
  strncpy(newConfig.PreUni, String(dPreUni).c_str(), sizeof(newConfig.PreUni));
  strncpy(newConfig.Tiempo, String(sTiempo).c_str(), sizeof(newConfig.Tiempo));
  strncpy(newConfig.Dispositivo, sDispositivo.c_str(),
          sizeof(newConfig.Dispositivo));
  strncpy(newConfig.AppYPF, String(nTipoQR).c_str(), sizeof(newConfig.AppYPF));
  strncpy(newConfig.DeviceSerial, Serials.c_str(),
          sizeof(newConfig.DeviceSerial));
  strncpy(newConfig.Origen, TipoCaja.c_str(), sizeof(newConfig.Origen));
  strncpy(newConfig.Detalle, TipoCaja.c_str(), sizeof(newConfig.Detalle));
  strncpy(newConfig.Petrolera, sPetrolera.c_str(), sizeof(newConfig.Petrolera));
  strncpy(newConfig.Password, myPass.c_str(), sizeof(newConfig.Password));
  strncpy(newConfig.Desarrollo, (DataBase == "IOT" ? "1" : "0"),
          sizeof(newConfig.Desarrollo));
  snprintf(newConfig.Autonomo, sizeof(newConfig.Autonomo), "%d", Autonomo);
  snprintf(newConfig.R1_HIGH, sizeof(newConfig.R1_HIGH), "%d", R1_HIGH);
  snprintf(newConfig.R2_HIGH, sizeof(newConfig.R2_HIGH), "%d", R2_HIGH);
  snprintf(newConfig.debug, sizeof(newConfig.debug), "%d", debug);
  strncpy(newConfig.MasterKey, sMasterKey.c_str(), sizeof(newConfig.MasterKey));
  strncpy(newConfig.Esclavo, String(Slave).c_str(), sizeof(newConfig.Esclavo));
  strncpy(newConfig.Filebin, Filebin.c_str(), sizeof(newConfig.Filebin));

  Serial.println("Filebin: " + Filebin);

  if (Filebin.endsWith(".bin")) {
    if (TriggerFTP(Filebin)) {
      Serial.println("OTA exitosa, dispositivo se reiniciará...");
      if (conn.connectNonBlocking(Myserver, Config::MYSQL_SERVER_PORT,
                                  (char *)user.c_str(),
                                  (char *)password.c_str()) != RESULT_FAIL) {
        CheckAndInsertDispositivo();
        ESP.restart();
      }
    } else {
      delay(2000);
      Serial.println("OTA fallida, continuando con operación normal...");
    }
  } else {
    Serial.println("No existe un nuevo firmware");
  }

  if (storage.saveConfig(&newConfig)) {
    Serial.println("Configuración guardada localmente");
  } else {
    Serial.println("Error al guardar configuración");
  }
}

// Instancia global del controlador principal
SystemController systemController;

// ---------- GPIO15 compartido: LED WiFi (activo HIGH) + botón a GND ----------
// El botón de reset de fábrica se lee solo durante el arranque. Después de esa
// ventana, GPIO15 queda dedicado al LED WiFi para evitar conflictos de multiplexado.
#define STARTUP_BUTTON_SETTLE_MS 50
#define STARTUP_BUTTON_POLL_MS 10

static void performWifiFactoryReset() {
  Serial.println(
      "[GPIO15] Ejecutando reset de fábrica (WiFiManager + IP estática)");
  WiFiManager wm;
  wm.resetSettings();
  clearStaticIpPreferences();
  clearWifiCredentials();
  requestWifiConfigPortalOnNextBoot();
  Serial.println("[GPIO15] Credenciales borradas; reinicio en 1 s");
  delay(1000);
  ESP.restart();
}

static void signalFactoryResetAccepted() {
  pinMode(Config::LED_WIFI_STATUS_PIN, OUTPUT);
  pinMode(Config::BUZZER_PIN, OUTPUT);
  digitalWrite(Config::LED_WIFI_STATUS_PIN, HIGH);
  digitalWrite(Config::BUZZER_PIN, HIGH);
  delay(Config::FACTORY_RESET_ALERT_MS);
  digitalWrite(Config::BUZZER_PIN, LOW);
  digitalWrite(Config::LED_WIFI_STATUS_PIN, LOW);
}

void checkFactoryResetButtonAtStartup() {
  const uint8_t buttonPin = Config::LED_WIFI_STATUS_PIN;

  pinMode(Config::BUZZER_PIN, OUTPUT);
  digitalWrite(Config::BUZZER_PIN, LOW);
  pinMode(buttonPin, INPUT_PULLUP);
  delay(static_cast<unsigned long>(STARTUP_BUTTON_SETTLE_MS));

  if (digitalRead(buttonPin) != LOW) {
    pinMode(buttonPin, OUTPUT);
    digitalWrite(buttonPin, LOW);
    return;
  }

  Serial.printf("[GPIO15] Botón presionado al arranque; mantener %lu s para "
                "reset de fábrica\n",
                Config::FACTORY_RESET_HOLD_MS / 1000UL);

  const unsigned long pressStart = millis();
  unsigned long lastProgressSecond = 0;
  while ((millis() - pressStart) < Config::FACTORY_RESET_HOLD_MS) {
    if (digitalRead(buttonPin) != LOW) {
      Serial.println("[GPIO15] Botón liberado antes del umbral; arranque normal");
      pinMode(buttonPin, OUTPUT);
      digitalWrite(buttonPin, LOW);
      return;
    }

    const unsigned long elapsed = millis() - pressStart;
    const unsigned long sec = elapsed / 1000UL;
    if (sec >= 1UL && sec > lastProgressSecond) {
      lastProgressSecond = sec;
      Serial.printf("[GPIO15] Reset de fábrica en curso: %lu s / %lu s\n",
                    sec, Config::FACTORY_RESET_HOLD_MS / 1000UL);
    }
    delay(static_cast<unsigned long>(STARTUP_BUTTON_POLL_MS));
  }

  Serial.println("[GPIO15] Umbral cumplido; avisando con LED y buzzer");
  signalFactoryResetAccepted();
  performWifiFactoryReset();
}

// Función que controla los LEDs según el estado del sistema
void controlLEDs() {
  static unsigned long lastBlinkUpdate = 0;

  const unsigned long currentMillis = millis();
  const uint8_t wifiPin = Config::LED_WIFI_STATUS_PIN;

  bool wifiLedHigh = false;
  if (!wifiLanOk()) {
    wifiLedHigh = false;
    ledBlinkState = false;
  } else if (!hasInternetAvailable) {
    wifiLedHigh = true;
    ledBlinkState = false;
  } else {
    if (currentMillis - lastBlinkUpdate >= Config::BLINK_INTERVAL_MS) {
      lastBlinkUpdate = currentMillis;
      ledBlinkState = !ledBlinkState;
    }
    wifiLedHigh = ledBlinkState;
  }

  pinMode(wifiPin, OUTPUT);
  digitalWrite(wifiPin, wifiLedHigh ? HIGH : LOW);

  if (systemController.isRS485Connected()) {
    digitalWrite(Config::LED_RS485_STATUS_PIN, LOW);
  } else {
    digitalWrite(Config::LED_RS485_STATUS_PIN, HIGH);
  }
}

// Verifica si el servidor MySQL solicita un reinicio (campo reset en la tabla
// Dispositivos)
void StatusReset() {
  if (conn.connectNonBlocking(Myserver, Config::MYSQL_SERVER_PORT,
                              (char *)user.c_str(),
                              (char *)password.c_str()) != RESULT_FAIL) {
    String query = String("SELECT reset FROM IOT.Dispositivos WHERE MAC=\'" +
                          sanitizeSQL(sMac) + "\' LIMIT 1");
    ESP32_MySQL_Query query_mem = ESP32_MySQL_Query(&conn);

    if (!query_mem.execute(query.c_str())) {
      Serial.println("[DB] Error al ejecutar operación remota");
      conn.close();
      return;
    }

    column_names *cols = query_mem.get_columns();
    row_values *row = NULL;
    int localRecordIndex = 0;

    while ((row = query_mem.get_next_row()) != NULL && localRecordIndex < 1) {
      if (row->values[0] != NULL) {
        int nResetValue = atoi(row->values[0]);
        if (nResetValue == 1) {
          ESP.restart(); // Reiniciar si el campo reset es 1
        } else {
          nContRST = 0; // Reiniciar contador
        }
      }
      localRecordIndex++;
    }
    conn.close();
  }
};

// Función setup de Arduino: llama al setup del controlador principal
void setup() { systemController.setup(); }

// Función loop de Arduino: llama al loop del controlador principal
void loop() { systemController.loop(); }