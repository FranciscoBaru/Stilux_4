#ifndef SYSTEMCONTROLLER_H
#define SYSTEMCONTROLLER_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "DebugLog.h"
#include <easyRep.h>
#include "Storage.h"
#include "WebInterfaceManager.h"
#include "PriceManager.h"
#include "RS485Manager.h"
#include "OTA.h"
#include "LCDManager.h"

extern unsigned long udpRxCount;
extern bool hasInternetAvailable;
bool wifiLanOk();
bool waitForValidLanIp(unsigned long timeoutMs);
bool loadSavedStaticIp(IPAddress &localIP, IPAddress &gateway, IPAddress &netmask,
                       IPAddress &dns);
void prepareWifiStation();
void forceDhcpWifiConfig();
void registerWifiDiagnostics();
bool connectWifiStation(const String &ssid, const String &pass,
                        unsigned long timeoutMs);
bool internetCacheValue();
bool lanOnlyModeActive();
void tickInternetProbe();
bool internetOkCached();
bool hasInternet();

// Archivo generado para SystemController

class SystemController {
private:
  struct RepServiceConfig {
    String mac;
    String deviceId;
    String repSSID;
    String repPassword;
    String repIP;
    String repSubnet;

    bool equals(const RepServiceConfig &other) const {
      return mac == other.mac && deviceId == other.deviceId &&
             repSSID == other.repSSID && repPassword == other.repPassword &&
             repIP == other.repIP && repSubnet == other.repSubnet;
    }
  };

  // ==================== COMPONENTES PRINCIPALES ====================
  RS485Manager rs485;  // Gestor de comunicación RS-485 con el cartel físico
  PriceManager prices; // Gestor de precios (almacena y formatea)
  WebInterfaceManager webInterface; // Gestor de interfaz web (API REST)
  LCDManager lcd;      // Gestor de display LCD 20x4 I2C
  EasyRep serviceRepeater;           // Modo servicio WiFi con NAT
  EasyRepConfig serviceRepCfg;

  // ==================== ESTADO DEL SISTEMA ====================
  bool systemInitialized; // Indica si el sistema está inicializado
  unsigned long
      lastAutoQueryTime; // Última auto-consulta de precios (timestamp)

  // ==================== GESTIÓN WiFi ====================
  WiFiManager wifiManager; // Gestor de WiFi (portal cautivo)
  static const unsigned long SERVICE_INITIAL_IDLE_TIMEOUT_MS =
      15UL * 60UL * 1000UL;
  static const unsigned long SERVICE_POST_CLIENT_IDLE_TIMEOUT_MS =
      30UL * 60UL * 1000UL;
  bool serviceRepeaterInitialized;
  bool serviceModeEnabled;    // Repetidor actualmente solicitado/activo.
  bool servicePermanentMode;  // IP_Service == 1: no se apaga por inactividad.
  bool serviceConfigLoaded;
  bool serviceModePersisted;
  bool wifiDiffusionModeActive; // Portal WFT-02 activo: no levantar AP Service
  int currentRSSI;              // RSSI actualizado en cada loop
  bool serviceHadClients;
  unsigned long serviceRepeaterStartedAt;
  unsigned long serviceZeroClientsSince;
  unsigned long serviceLastInactivityLog;
  bool bootCloudSyncPending;
  bool bootPricesQueryPending;
  bool webServerReady;

  RepServiceConfig appliedServiceConfig;
  String serviceDeviceIdBuf;
  String serviceRepSSIDBuf;
  String serviceRepPassBuf;
  String serviceRepIPBuf;
  String serviceRepSubnetBuf;

  // ==================== SERVIDOR UDP ====================
  // Nota: udpCommandServer y udpPacketBuffer son variables globales declaradas
  // fuera de la clase para facilitar el acceso.

  // ==================== ESTADO DE TRANSACCIÓN UDP ====================
  struct PendingUpdate {
    int quality;
    char price[5]; // 4 dígitos + null
  };
  PendingUpdate pendingUpdates[9]; // Hasta 9 productos
  int pendingUpdateCount;
  bool transactionActive;
  uint8_t expectedId1, expectedId2;   // ID de la transacción (del primer STX 0x31)
  bool udpTxnIdsKnown;               // Tras ENQ: false hasta el primer STX 0x31
  unsigned long transactionStartTime; // Para timeout
  unsigned long lastPacketTime; // Última vez que se recibió un paquete UDP
  String oldDigitsForQuality[9]; // Almacena los dígitos previos de cada calidad
                                 // (1-9)

  // ==================== ESTADO ANTERIOR RS-485 PARA DETECTAR CAMBIO
  // ====================
  bool lastRS485Status; // true = OK (sin error), false = ERROR (con error)

  // ==================== NUEVO: MONITOREO VOX ====================
  unsigned long lastUDPActivityTime; // Última vez que se recibió un comando UDP
  bool currentVOXStatus;             // true = OK (conectado), false = ERROR

  // ==================== MODIFICACIÓN: Variables para manejar consultas de
  // estado ====================
  bool queryPending;       // Indica que hay una consulta pendiente de respuesta
  int pendingQueryQuality; // Quality consultado
  uint8_t pendingQueryId1, pendingQueryId2; // IDs de la consulta
  IPAddress pendingQueryIP;                 // Dirección IP del VOX que consultó
  uint16_t pendingQueryPort;                // Puerto del VOX

  // ==================== NUEVO: Máquina de estados para respuesta
  // ====================
  enum ResponseState {
    RESP_IDLE,
    RESP_SENT_ENQ,
    RESP_SENT_FRAME,
    RESP_SENT_EOT
  };
  ResponseState responseState;
  int responseQuality;
  uint8_t responseId1, responseId2;
  IPAddress responseIP;
  uint16_t responsePort;
  unsigned long responseStartTime;
  static const unsigned long RESPONSE_TIMEOUT_MS = 2000; // 2 segundos

  // ==================== NUEVO: Buffer para comandos RS-485 (IPSTATUS)
  // ====================
  String rs485RxBuffer;

  // ==================== MÉTODOS PRIVADOS ====================

  // Imprime un banner de inicio en el monitor serie
  void printWelcomeBanner() {
    Serial.println("\n" + String(60, '='));
    Serial.println("    WFT-02  - VERSIÓN STL4.3x8");
    Serial.println("    Sistema de Control de Carteles de Precios");
    Serial.println(String(60, '='));
    Serial.println();
  }

  // Persiste IP/MAC tras conexión WiFi exitosa
  void finalizeWifiConnection() {
    if (!waitForValidLanIp(Config::WIFI_IP_WAIT_MS)) {
      Serial.println("[WiFi WARN] Sin IP LAN válida tras espera; se continúa "
                     "con configuración local");
    }
    updateLanIsolatedFromDns();
    Serial.println("[WiFi OK] Conectado a red configurada");
    Serial.printf("[WiFi INFO] IP LAN: %s\n", WiFi.localIP().toString().c_str());
    Serial.printf("[WiFi INFO] Gateway: %s  Máscara: %s\n",
                  WiFi.gatewayIP().toString().c_str(),
                  WiFi.subnetMask().toString().c_str());
    Serial.println("[WiFi INFO] RSSI: " + String(WiFi.RSSI()) + " dBm");
    Serial.printf("[WiFi] WiFiManager NVS: %s\n",
                  wifiManager.getWiFiIsSaved() ? "SI" : "NO");
    MyIP = WiFi.localIP().toString();
    sMac = WiFi.macAddress();
    lcd.onWifiConnected(WiFi.SSID(), MyIP, WiFi.RSSI());
    lcd.update(wifiDiffusionModeActive, true, WiFi.SSID(), MyIP, WiFi.RSSI(),
               internetCacheValue(), apiHitCount, udpRxCount,
               rs485.getTxCount(), rs485.getRxCount(),
               rs485.hasError(), currentVOXStatus);
    Serial.printf("[WiFi] Interfaz web en LAN: http://%s/\n",
                  WiFi.localIP().toString().c_str());
  }

  void configureWiFiManagerOtaPortal() {
    StiluxOtaPortal::Config otaConfig;
    otaConfig.title = "Panel de Configuración Avanzada";
    otaConfig.subtitle = "WFT-02 - Acceso Administrativo";
    otaConfig.backLabel = "Volver al Portal WiFi";
    otaConfig.backUrl = "/";
    otaConfig.restartDelayMs = 1000;
    otaConfig.panelPasswordProvider = []() -> String {
      return myPass.isEmpty() ? String("admin") : myPass;
    };
    otaConfig.otaPasswordProvider = []() -> String { return getOTAPassword(); };
    otaConfig.hashProvider = [](const String &input) -> String {
      return getSHA256Hash(input);
    };
    otaConfig.requireOtaPasswordOnly = true;
    otaConfig.alwaysAskPasswordOnOtaPage = true;
    otaConfig.wifiManagerReset = [this]() { wifiManager.resetSettings(); };
    otaConfig.clearStaticIp = []() { clearStaticIpPreferences(); };
    otaConfig.clearWifi = []() { clearWifiCredentials(); };

    StiluxOtaPortal::activeConfig() = otaConfig;

    wifiManager.setOtaCookieConfig("STILUX_AUTH", "StiluxSalt2025");
    wifiManager.setOtaCredentialCallbacks(
        []() -> String { return String(); },
        []() -> String { return getOTAPassword(); },
        [](const String &input) -> String { return getSHA256Hash(input); });

    wifiManager.setOtaPortalHandlers(
        [](WiFiManager::WM_WebServer &server) -> bool {
          return StiluxOtaPortal::authenticated(server);
        },
        [](WiFiManager::WM_WebServer &server) {
          StiluxOtaPortal::sendOtaPanel(server);
        },
        [](WiFiManager::WM_WebServer &server) {
          server.send(200, "text/plain", "OK");
        },
        [](WiFiManager::WM_WebServer &server) {
          StiluxOtaPortal::handleUpdate(server);
        },
        [](WiFiManager::WM_WebServer &server) {
          StiluxOtaPortal::restartDevice(server);
        },
        [](WiFiManager::WM_WebServer &server) {
          StiluxOtaPortal::factoryReset(server);
        });
  }

  // Configura la conexión WiFi usando WiFiManager
  void setupWiFi() {
    Serial.println("[WiFi] Configurando conexión...");
    registerWifiDiagnostics();

    const bool forceConfigPortal = consumeWifiConfigPortalRequest();
    if (forceConfigPortal) {
      Serial.println("[WiFi] Reset de fábrica detectado; se forzará portal WFT-02");
    }

    IPAddress staticLocalIP, staticGateway, staticNetmask, staticDns;
    const bool hasStaticIp =
        loadSavedStaticIp(staticLocalIP, staticGateway, staticNetmask, staticDns);
    if (hasStaticIp) {
      Serial.printf("[WiFi] IP estática guardada: %s (se aplicará tras asociar)\n",
                    staticLocalIP.toString().c_str());
    } else {
      Serial.println("[WiFi] Sin IP estática guardada; se usará DHCP");
    }

    // 1) Reconexión directa con credenciales propias (no depende de WiFiManager)
    if (!forceConfigPortal && tryConnectWifiStored(45000)) {
      finalizeWifiConnection();
      return;
    }

    Serial.println(
        "[WiFi] Reconexión directa falló; abriendo WiFiManager si hace falta...");
    prepareWifiStation();
    forceDhcpWifiConfig();

    wifiManager.setDebugOutput(true);
    wifiManager.setSaveConnect(false);
    wifiManager.setBreakAfterConfig(true);
    wifiManager.setConfigPortalTimeout(0);
    wifiManager.setConnectTimeout(3);
    wifiManager.setPortalTitle(Config::OTA_HOSTNAME);
    wifiManager.setOtaButton("Actualización (OTA)", "/ota");
    configureWiFiManagerOtaPortal();

    wifiManager.setSaveConfigCallback([this]() {
      String ssid = wifiManager.getWiFiSSID(true);
      String pass = wifiManager.getWiFiPass(true);
      if (ssid.length() == 0) {
        ssid = wifiManager.getWiFiSSID(false);
      }
      if (pass.length() == 0) {
        pass = wifiManager.getWiFiPass(false);
      }
      if (ssid.length() > 0) {
        saveWifiCredentials(ssid, pass);
        Serial.printf(
            "[WiFi] Credenciales guardadas para SSID: %s (portal se cerrará)\n",
            ssid.c_str());
      }
      // Capturar IP estática que WiFiManager acaba de configurar
      // WiFiManager llama a WiFi.config() antes del callback, así que
      // WiFi.localIP(), gatewayIP(), subnetMask(), dnsIP() están vigentes.
      {
        IPAddress ip = WiFi.localIP();
        if (ip != IPAddress(0, 0, 0, 0) && ip != IPAddress(255, 255, 255, 255)) {
          Preferences prefs;
          prefs.begin("static_ip", false);
          prefs.putString("ip", ip.toString());
          prefs.putString("gateway", WiFi.gatewayIP().toString());
          prefs.putString("netmask", WiFi.subnetMask().toString());
          prefs.putString("dns", WiFi.dnsIP().toString());
          prefs.end();
          Serial.printf("[STATIC_IP] Capturado desde WiFiManager: %s\n",
                        ip.toString().c_str());
        } else {
          // No hay IP estática → borrar config previa
          clearStaticIpPreferences();
        }
      }
      // setSaveConnect(false) guarda sin conectar; hay que cerrar el portal
      // para que connectWifiStation() ejecute el escaneo+BSSID propio.
      wifiManager.stopConfigPortal();
    });

    bool wifiConnected = false;
    wifiDiffusionModeActive = true;
    Serial.println("[WiFi] Modo difusión: portal WFT-02 (AP Service suspendido)");
    Serial.println("[WiFi] Abriendo portal WFT-02 (sin autoConnect WM)...");
    wifiManager.startConfigPortal(Config::WIFI_AP_SSID,
                                  Config::WIFI_AP_PASSWORD);
    wifiDiffusionModeActive = false;

    String ssid;
    String pass;
    {
      Preferences prefs;
      prefs.begin("wft_wifi", true);
      ssid = prefs.getString("ssid", "");
      pass = prefs.getString("pass", "");
      prefs.end();
    }

    if (ssid.length() > 0) {
      Serial.println(
          "[WiFi] Portal cerrado; conectando con escaneo y stack propio...");
      wifiConnected = connectWifiStation(ssid, pass, 45000);
    }

    if (!wifiConnected) {
      Serial.println("[WiFi ERROR] No se pudo establecer conexión WiFi");
      return;
    }

    if (!waitForValidLanIp(Config::WIFI_IP_WAIT_MS)) {
      Serial.println("[WiFi WARN] Sin IP LAN inmediata tras conexión");
    }

    if (ssid.length() == 0) {
      ssid = WiFi.SSID();
    }
    if (pass.length() == 0) {
      pass = WiFi.psk();
    }
    saveWifiCredentials(ssid, pass);
    finalizeWifiConnection();
  }

  // Configura el servicio OTA (Over The Air)
  void setupOTA() {
    ArduinoOTA.setHostname(Config::OTA_HOSTNAME);
    ArduinoOTA.setPassword(OTA_PASSWORD);

    ArduinoOTA.onStart([]() {
      String type =
          (ArduinoOTA.getCommand() == U_FLASH) ? "sketch" : "filesystem";
      Serial.println("[OTA START] Actualizando " + type);
    });

    ArduinoOTA.onEnd(
        []() { Serial.println("\n[OTA END] Actualización completada"); });

    ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
      Serial.printf("[OTA PROGRESS] %u%%\r", (progress * 100) / total);
    });

    ArduinoOTA.onError([](ota_error_t error) {
      Serial.print("[OTA ERROR] Código: ");
      Serial.println(error);
    });

    ArduinoOTA.begin();
    Serial.println("[OTA OK] Configurado");
  }

  // Inicia el servidor UDP para recibir comandos del protocolo VOX
  void setupUDPCommandServer() {
    if (udpCommandServer.begin(Config::UDP_PORT)) {
      Serial.printf("[UDP Server] Iniciado en puerto %d\n", Config::UDP_PORT);
    } else {
      Serial.println("[UDP Server ERROR] Falló al iniciar");
    }
  }

  // Inicializa la conexión MySQL (placeholder, la lógica real está en funciones
  // externas)
  void initializeMySQL() {
    Serial.println("[DB] Inicializando conexión remota...");
  }

  // Establece valores por defecto para las etiquetas si están vacías
  void setupDefaultValues() {
    // NO sobrescribir labels existentes
    // Solo verificar que los labels no estén vacíos
    for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
      String currentLabel = prices.getLabel(i);
      if (currentLabel.length() == 0) {
        // Si está vacío, establecer valor por defecto
        String defaultLabel = "Producto " + String(i + 1);
        prices.setLabel(i, defaultLabel);
        Serial.printf("[DEFAULT] L%d label vacío, establecido a: %s\n", i + 1,
                      defaultLabel.c_str());
      } else {
        Serial.printf("[DEFAULT] L%d mantiene label: %s\n", i + 1,
                      currentLabel.c_str());
      }
    }
  }

  // Consulta los precios iniciales del cartel al arrancar (hasta 3 intentos)
  void queryInitialPrices() {
    Serial.println("\n[INIT] Consultando precios iniciales del cartel...");

    for (int attempt = 1; attempt <= Config::MAX_COMM_ATTEMPTS; attempt++) {
      Serial.printf("[INIT] Intento %d/%d\n", attempt,
                    Config::MAX_COMM_ATTEMPTS);

      if (queryPricesFromDisplay()) {
        Serial.println("[INIT OK] Precios iniciales obtenidos correctamente");
        return;
      }

      delay(1000);
    }

    Serial.println("[INIT WARNING] No se pudieron obtener precios iniciales");
  }

  // Realiza una consulta de precios al cartel y actualiza PriceManager
  // MODIFICADO: reintentos internos
  bool queryPricesFromDisplay() {
    for (int attempt = 1; attempt <= Config::MAX_COMM_ATTEMPTS; attempt++) {
      Serial.printf("[QUERY] Intento %d/%d\n", attempt,
                    Config::MAX_COMM_ATTEMPTS);
      if (!rs485.sendCommand(Config::FUNC_GETD, "")) {
        Serial.println("[QUERY ERROR] Falló envío de GETD");
        delay(200);
        webInterface.pumpClients(4);
        continue;
      }
      delay(200);
      String response = rs485.readResponse(Config::SERIAL_READ_TIMEOUT_MS);
      webInterface.pumpClients(4);
      if (response.length() > 0) {
        String receivedDigits = extractDigits(response);
        String currentDigits = prices.getAllDigits();
        if (receivedDigits == currentDigits) {
          Serial.println(
              "[QUERY INFO] Precios idénticos, no se requiere actualización");
        } else {
          Serial.printf(
              "[QUERY OK] Precios actualizados. Antes: %s, Ahora: %s\n",
              currentDigits.c_str(), receivedDigits.c_str());
        }
        prices.parseFrame(response);
        return true;
      } else {
        Serial.println("[QUERY ERROR] Sin respuesta válida");
        delay(500);
      }
    }
    Serial.println(
        "[QUERY] No se pudo obtener precios después de varios intentos");
    return false;
  }

  // Extrae solo dígitos de una trama (utilidad)
  String extractDigits(const String &frame) {
    String digits = "";
    for (size_t i = 0; i < frame.length(); i++) {
      if (frame[i] >= '0' && frame[i] <= '9') {
        digits += frame[i];
      }
    }
    return digits;
  }

  // Imprime el estado del sistema después de la inicialización
  void printSystemStatus() {
    Serial.println("\n" + String(50, '='));
    Serial.println("    SISTEMA INICIALIZADO CORRECTAMENTE");
    Serial.println(String(50, '='));
    Serial.println();

    Serial.println("🔧 COMPONENTES:");
    Serial.println("  • WiFi: " + String(WiFi.status() == WL_CONNECTED
                                             ? "CONECTADO"
                                             : "DESCONECTADO"));
    Serial.println("  • RS-485: " + String(rs485.hasError() ? "ERROR" : "OK"));
    Serial.println("  • Web Server: ACTIVO (puerto " +
                   String(Config::WEB_SERVER_PORT) + ")");
    Serial.println("  • UDP Server: ACTIVO (puerto " +
                   String(Config::UDP_PORT) + ")");
    Serial.println("  • OTA: CONFIGURADO");
    Serial.println("  • Servicio remoto: PREPARADO");
    Serial.println();

    Serial.println("📡 CONEXIONES:");
    Serial.println("  • IP: [oculta]");
    Serial.println("  • MAC: [oculta]");
    Serial.println("  • RSSI: " + String(WiFi.RSSI()) + " dBm");
    Serial.println();

    Serial.println("💻 ACCESOS:");
    Serial.println("  • Interfaz Principal: habilitada");
    Serial.println("  • Panel OTA: habilitado");
    Serial.println("  • Configuración de Productos: habilitada");
    Serial.println("  • Password OTA: [oculto]");
    Serial.println();

    Serial.println("💾 RECURSOS:");
    Serial.println("  • Memoria Libre: " + String(ESP.getFreeHeap() / 1024) +
                   " KB");
    Serial.println("  • Uptime: " + webInterface.getUptimeString());
    Serial.println();

    Serial.println(String(50, '='));

    if (!wifiLanOk()) {
      Serial.println("[SYSTEM] Advertencia: LAN sin IP válida al finalizar "
                     "arranque");
    }
  }

  // ==================== MÉTODOS PARA MANEJO DE COMANDOS UDP
  // ====================

  // Valida BCC de una trama UDP (XOR de bytes 1 a 9, inclusive)
  bool validateUDPBCC(uint8_t *buffer, int len) {
    if (len < 11)
      return false; // Mínimo: STX + 8 datos + term + BCC
    uint8_t bcc = 0;
    for (int i = 1; i <= 9; i++) { // Bytes 1 a 9 (ID1, ID2, function, quality,
                                   // 4 price digits, term)
      bcc ^= buffer[i];
    }
    return (bcc == buffer[10]);
  }

  // Procesa un comando UDP recibido según el protocolo del cartel
  void processUDPCommand(uint8_t *buffer, int len) {
    if (len < 1)
      return;

    IPAddress remoteIP = udpCommandServer.remoteIP();
    uint16_t remotePort = udpCommandServer.remotePort();

    // NUEVO: Actualizar tiempo de última actividad UDP
    lastUDPActivityTime = millis();
    lastActivityTime = millis(); // Registrar actividad general (UDP)

    // Actualizar tiempo de último paquete
    lastPacketTime = millis();

    switch (buffer[0]) {
    case Config::ENQ: {
      Serial.println("[UDP CMD] Recibido ENQ");
      // Si estamos en medio de una respuesta, ignoramos este ENQ (podría ser
      // del VOX)
      if (responseState != RESP_IDLE) {
        Serial.println("[UDP CMD] ENQ recibido mientras se esperaba respuesta, "
                       "se cancela transacción actual");
        responseState = RESP_IDLE;
        queryPending = false;
      }
      // Iniciar nueva transacción (normal). Los ID de trama vienen en el
      // primer STX 0x31, no en ENQ — no comparar hasta recibirlo.
      transactionActive = true;
      pendingUpdateCount = 0;
      udpTxnIdsKnown = false;
      transactionStartTime = millis();
      uint8_t response[] = {Config::DLE, 0x30};
      udpCommandServer.beginPacket(remoteIP, remotePort);
      udpCommandServer.write(response, 2);
      udpCommandServer.endPacket();
      break;
    }

    case Config::DLE: {
      if (len >= 2) {
        if (buffer[1] == 0x30) {
          Serial.println("[UDP CMD] Recibido DLE 30h (ACK)");
          // Si estamos esperando este ACK en nuestra respuesta
          if (responseState == RESP_SENT_ENQ) {
            // Enviar trama de precio
            String priceDigits = prices.getSinglePrice(responseQuality);
            if (priceDigits.length() != 4) {
              while (priceDigits.length() < 4)
                priceDigits = String("O") + priceDigits;
              if (priceDigits.length() > 4)
                priceDigits = priceDigits.substring(0, 4);
            }

            uint8_t frame[11];
            int idx = 0;
            frame[idx++] = Config::STX;
            frame[idx++] = responseId1;
            frame[idx++] = responseId2;
            frame[idx++] = 0x37; // Función "precio válido"
            frame[idx++] = '0' + responseQuality;
            for (int i = 0; i < 4; i++) {
              frame[idx++] = priceDigits[i];
            }
            frame[idx++] = Config::ETX;

            uint8_t bcc = 0;
            for (int i = 1; i <= 9; i++) {
              bcc ^= frame[i];
            }
            frame[idx++] = bcc;

            udpCommandServer.beginPacket(responseIP, responsePort);
            udpCommandServer.write(frame, idx);
            udpCommandServer.endPacket();

            responseState = RESP_SENT_FRAME;
            responseStartTime = millis();

            Serial.printf("[UDP CMD] Respuesta enviada para Quality %d\n",
                          responseQuality);
          } else if (responseState == RESP_SENT_FRAME) {
            // Recibido ACK después de enviar la trama de precio
            // Enviar EOT para finalizar
            uint8_t eot = Config::EOT;
            udpCommandServer.beginPacket(responseIP, responsePort);
            udpCommandServer.write(&eot, 1);
            udpCommandServer.endPacket();

            responseState = RESP_SENT_EOT;
            responseStartTime = millis();

            Serial.println("[UDP CMD] EOT enviado, esperando confirmación");
          } else if (responseState == RESP_SENT_EOT) {
            // Recibido DLE 30h después de EOT? El VOX podría responder con DLE
            // 30h después de recibir EOT Según protocolo, después de EOT la
            // transacción termina, limpiamos
            responseState = RESP_IDLE;
            queryPending = false;
            Serial.println("[UDP CMD] Respuesta completada");
          }
        } else if (buffer[1] == 0x31) {
          Serial.println("[UDP CMD] Recibido DLE 31h (ACK datos OK)");
        }
      }
      break;
    }

    case Config::STX: {
      if (len < 11) {
        Serial.println("[UDP CMD] Trama STX demasiado corta");
        return;
      }
      // Validar BCC
      if (!validateUDPBCC(buffer, len)) {
        Serial.println("[UDP CMD] BCC inválido, enviando NAK");
        uint8_t nak = Config::NAK;
        udpCommandServer.beginPacket(remoteIP, remotePort);
        udpCommandServer.write(&nak, 1);
        udpCommandServer.endPacket();
        return;
      }

      uint8_t id1 = buffer[1];
      uint8_t id2 = buffer[2];
      uint8_t function = buffer[3];
      uint8_t quality =
          buffer[4] -
          '0'; // El byte 4 contiene el número de producto como carácter ASCII
      uint8_t val1 = buffer[5];
      uint8_t val2 = buffer[6];
      uint8_t val3 = buffer[7];
      uint8_t val4 = buffer[8];
      uint8_t terminator = buffer[9]; // ETB o ETX

      char priceDigits[5];
      priceDigits[0] = val1;
      priceDigits[1] = val2;
      priceDigits[2] = val3;
      priceDigits[3] = val4;
      priceDigits[4] = '\0';

      Serial.printf(
          "[UDP CMD] Func: 0x%02X, Quality: %d, Price: %s, Term: 0x%02X\n",
          function, quality, priceDigits, terminator);

      if (function == 0x31) { // Función 0x31 = escribir precio
        // Un lote puede traer 1..9 precios (varias tramas STX con ETB y EOT
        // final). Los ID1/ID2 identifican el lote; tras ENQ aún no son válidos.
        if (!transactionActive) {
          transactionActive = true;
          pendingUpdateCount = 0;
          expectedId1 = id1;
          expectedId2 = id2;
          udpTxnIdsKnown = true;
          transactionStartTime = millis();
        } else if (!udpTxnIdsKnown) {
          expectedId1 = id1;
          expectedId2 = id2;
          udpTxnIdsKnown = true;
          transactionStartTime = millis();
        } else if (id1 != expectedId1 || id2 != expectedId2) {
          Serial.println(
              "[UDP CMD] Nuevo lote (IDs de trama distintos), reiniciando "
              "acumulado");
          pendingUpdateCount = 0;
          expectedId1 = id1;
          expectedId2 = id2;
          transactionStartTime = millis();
        } else {
          transactionStartTime = millis();
        }

        // Guardar el valor antiguo antes de sobrescribir
        bool found = false;
        for (int i = 0; i < pendingUpdateCount; i++) {
          if (pendingUpdates[i].quality == quality) {
            // Ya existe, actualizar precio
            oldDigitsForQuality[quality - 1] = prices.getSinglePrice(quality);
            strcpy(pendingUpdates[i].price, priceDigits);
            found = true;
            break;
          }
        }
        if (!found && pendingUpdateCount < 9) {
          // Nuevo producto, guardar valor actual
          oldDigitsForQuality[quality - 1] = prices.getSinglePrice(quality);
          pendingUpdates[pendingUpdateCount].quality = quality;
          strcpy(pendingUpdates[pendingUpdateCount].price, priceDigits);
          pendingUpdateCount++;
        }

        // Responder según el terminador
        if (terminator == Config::ETB) {
          // Espera más datos
          uint8_t response[] = {Config::DLE,
                                0x31}; // DLE 31h indica OK y listo para más
          udpCommandServer.beginPacket(remoteIP, remotePort);
          udpCommandServer.write(response, 2);
          udpCommandServer.endPacket();
        } else if (terminator == Config::ETX) {
          // Último bloque de datos, pero aún falta EOT
          uint8_t response[] = {Config::DLE, 0x30}; // DLE 30h
          udpCommandServer.beginPacket(remoteIP, remotePort);
          udpCommandServer.write(response, 2);
          udpCommandServer.endPacket();
        }
      } else if (function == 0x30) { // Función 0x30 = leer precio
        // Guardar consulta pendiente
        queryPending = true;
        pendingQueryQuality = quality;
        pendingQueryId1 = id1;
        pendingQueryId2 = id2;
        pendingQueryIP = remoteIP;
        pendingQueryPort = remotePort;
        // Responder con DLE 31h (ACK)
        uint8_t responseAck[] = {Config::DLE, 0x31};
        udpCommandServer.beginPacket(remoteIP, remotePort);
        udpCommandServer.write(responseAck, 2);
        udpCommandServer.endPacket();
        Serial.printf(
            "[UDP CMD] Consulta de Quality %d guardada. Esperando EOT.\n",
            quality);
      } else {
        Serial.printf("[UDP CMD] Función no implementada: 0x%02X\n", function);
        uint8_t nak = Config::NAK;
        udpCommandServer.beginPacket(remoteIP, remotePort);
        udpCommandServer.write(&nak, 1);
        udpCommandServer.endPacket();
      }
      break;
    }

    case Config::EOT: {
      Serial.println("[UDP CMD] Recibido EOT. Aplicando cambios pendientes...");
      if (transactionActive && pendingUpdateCount > 0) {
        // Aplicar todas las actualizaciones acumuladas y registrar cambios
        for (int i = 0; i < pendingUpdateCount; i++) {
          int quality = pendingUpdates[i].quality;
          String newPrice = String(pendingUpdates[i].price);
          String oldPrice = oldDigitsForQuality[quality - 1];

          // Solo registrar si realmente cambió el dígito
          if (oldPrice != newPrice) {
            if (prices.updateSinglePrice(quality, newPrice)) {
              Serial.printf(
                  "[UDP] Quality %d aplicado tras EOT (precio actualizado)\n",
                  quality);
            }
          } else {
            Serial.printf(
                "[UDP] Quality %d: precio sin cambios (%s), no se registra\n",
                quality, newPrice.c_str());
          }
        }
      }

      // Si hay una consulta pendiente, activar la respuesta
      if (queryPending && !transactionActive) {
        // Preparar la respuesta (iniciar nueva transacción)
        responseQuality = pendingQueryQuality;
        responseId1 = pendingQueryId1;
        responseId2 = pendingQueryId2;
        responseIP = pendingQueryIP;
        responsePort = pendingQueryPort;

        // Limpiar la consulta pendiente
        queryPending = false;

        // Iniciar la máquina de estados: enviar ENQ
        uint8_t enq = Config::ENQ;
        udpCommandServer.beginPacket(responseIP, responsePort);
        udpCommandServer.write(&enq, 1);
        udpCommandServer.endPacket();

        responseState = RESP_SENT_ENQ;
        responseStartTime = millis();
        Serial.printf(
            "[UDP CMD] Iniciando respuesta para Quality %d (ENQ enviado)\n",
            responseQuality);
      }

      // Reiniciar transacción de escritura
      transactionActive = false;
      pendingUpdateCount = 0;
      udpTxnIdsKnown = false;
      for (int i = 0; i < 9; i++)
        oldDigitsForQuality[i] = "0000";
      break;
    }

    default:
      Serial.printf("[UDP CMD] Comando desconocido: 0x%02X\n", buffer[0]);
      break;
    }
  }

  // Verifica si hay paquetes UDP y los procesa
  void handleUDPCommands() {
    int packetSize = udpCommandServer.parsePacket();
    if (packetSize) {
      udpRxCount++;
      Serial.printf("[UDP RX] Paquete de %d bytes desde %s:%d\n", packetSize,
                    udpCommandServer.remoteIP().toString().c_str(),
                    udpCommandServer.remotePort());

      int len =
          udpCommandServer.read(udpPacketBuffer, Config::UDP_BUFFER_SIZE - 1);
      if (len > 0) {
        udpPacketBuffer[len] =
            0; // Terminador nulo (por si se imprime como string)

        Serial.print("[UDP RX] Datos (hex): ");
        for (int i = 0; i < len; i++) {
          Serial.printf("%02X ", (uint8_t)udpPacketBuffer[i]);
        }
        Serial.println();

        processUDPCommand((uint8_t *)udpPacketBuffer, len);
      }
    }

    // Manejar timeouts de la respuesta
    if (responseState != RESP_IDLE) {
      if (millis() - responseStartTime > RESPONSE_TIMEOUT_MS) {
        Serial.println("[UDP CMD] Timeout en respuesta, cancelando");
        responseState = RESP_IDLE;
        queryPending = false;
      }
    }

    // Verificar timeout de inactividad: si hay transacción activa y no se
    // reciben paquetes
    if (transactionActive &&
        (millis() - lastPacketTime) > Config::UDP_INTER_FRAME_SILENCE_MS) {
      Serial.println(
          "[UDP] Timeout de inactividad - aplicando cambios pendientes");
      if (pendingUpdateCount > 0) {
        // Aplicar actualizaciones y registrar cambios
        for (int i = 0; i < pendingUpdateCount; i++) {
          int quality = pendingUpdates[i].quality;
          String newPrice = String(pendingUpdates[i].price);
          String oldPrice = oldDigitsForQuality[quality - 1];

          if (oldPrice != newPrice) {
            if (prices.updateSinglePrice(quality, newPrice)) {
              Serial.printf(
                  "[UDP] Quality %d aplicado por timeout de inactividad\n",
                  quality);
            }
          } else {
            Serial.printf(
                "[UDP] Quality %d: precio sin cambios (%s), no se registra\n",
                quality, newPrice.c_str());
          }
        }
      }
      // Reiniciar transacción
      transactionActive = false;
      pendingUpdateCount = 0;
      udpTxnIdsKnown = false;
      for (int i = 0; i < 9; i++)
        oldDigitsForQuality[i] = "0000";
    }

    // También mantener el timeout de transacción global por si acaso (10
    // segundos)
    if (transactionActive && (millis() - transactionStartTime >
                              Config::UDP_TRANSACTION_TIMEOUT_MS)) {
      Serial.println("[UDP] Timeout global de transacción - cancelando");
      transactionActive = false;
      pendingUpdateCount = 0;
      udpTxnIdsKnown = false;
      for (int i = 0; i < 9; i++)
        oldDigitsForQuality[i] = "0000";
    }
  }

  // ==================== NUEVO: Manejo de comandos RS-485 (IPSTATUS)
  // ====================
  void processIncomingRS485() {
    while (rs485.available()) {
      char c = rs485.read();
      if (c == Config::STX) {
        rs485RxBuffer = "";
      }
      rs485RxBuffer += c;
      if (c == Config::CR) {
        if (rs485RxBuffer.length() >= 3) {
          String cmd = "";
          String payload = "";
          bool inCmd = true;
          for (int i = 1; i < rs485RxBuffer.length() - 2; i++) {
            char ch = rs485RxBuffer[i];
            if (inCmd && (ch >= 'A' && ch <= 'Z')) {
              cmd += ch;
            } else {
              inCmd = false;
              payload += ch;
            }
          }
          if (cmd == "IPSTATUS") {
            Serial.println("[RS485 CMD] IPSTATUS recibido desde el cartel");
            String response = String((char)Config::STX) + "IP=" + MyIP +
                              String((char)Config::CR);
            rs485.print(response);
            rs485.flush();
            Serial.println("[RS485 CMD] Respuesta IP enviada: [oculta]");
          } else {
            Serial.printf("[RS485 CMD] Comando no implementado: %s\n",
                          cmd.c_str());
          }
        }
        rs485RxBuffer = "";
      }
      if (rs485RxBuffer.length() > 128)
        rs485RxBuffer = "";
    }
  }
  RepServiceConfig defaultServiceConfig() const {
    RepServiceConfig cfg;
    cfg.mac = sMac;
    cfg.deviceId = "ER-001";
    cfg.repSSID = "Service";
    cfg.repPassword = "Sopservice26";
    cfg.repIP = "192.10.10.1";
    cfg.repSubnet = "255.255.255.0";
    return cfg;
  }

  bool ensureCartelesConnection(const char *tag) {
    if (cartelesConn.connected()) {
      return true;
    }
    Serial.printf("[%s] Conectando a servicio remoto...\n", tag);
    if (cartelesConn.connectNonBlocking(
            cartelesHost, Config::MYSQL_SERVER_PORT, (char *)userCart.c_str(),
            (char *)passCart.c_str()) != RESULT_FAIL) {
      unsigned long start = millis();
      while (!cartelesConn.connected() && (millis() - start < 1000)) {
        delay(10);
      }
    }
    if (!cartelesConn.connected()) {
      Serial.printf("[%s] No se pudo conectar al servicio remoto\n", tag);
      return false;
    }
    Serial.printf("[%s] Conexión remota establecida\n", tag);
    return true;
  }

  bool parseServiceFlag(String value) {
    value.trim();
    value.toLowerCase();
    if (value.length() == 0 || value == "0" || value == "false" ||
        value == "off" || value == "no") {
      return false;
    }
    return true;
  }

  bool loadPersistedServiceMode() {
    Preferences prefs;
    prefs.begin("stilux_svc", true);
    const bool enabled = prefs.getBool("enabled", false);
    prefs.end();
    return enabled;
  }

  void savePersistedServiceMode(bool enabled) {
    if (serviceModePersisted == enabled) {
      return;
    }
    Preferences prefs;
    prefs.begin("stilux_svc", false);
    prefs.putBool("enabled", enabled);
    prefs.end();
    serviceModePersisted = enabled;
    Serial.printf("[SERVICE] Modo permanente persistido: %s\n",
                  enabled ? "ACTIVADO" : "DESACTIVADO");
  }

  String serviceConfigInsertValues(const RepServiceConfig &cfg) const {
    return "('" + sanitizeSQL(cfg.mac) + "','" + sanitizeSQL(cfg.deviceId) +
           "','" + sanitizeSQL(cfg.repSSID) + "','" +
           sanitizeSQL(cfg.repPassword) + "','" + sanitizeSQL(cfg.repIP) +
           "','" + sanitizeSQL(cfg.repSubnet) + "')";
  }

  void logRepServiceConfig(const RepServiceConfig &cfg) {
    if (!ensureCartelesConnection("SERVICE_AUDIT")) {
      Serial.println("[SERVICE_AUDIT] Sin conexión remota para auditoría");
      return;
    }
    String query =
        "INSERT INTO CARTELES.LogRep (MAC, deviceId, repSSID, repPassword, "
        "repIP, repSubnet) VALUES " +
        serviceConfigInsertValues(cfg);
    ESP32_MySQL_Query logQuery(&cartelesConn);
    if (logQuery.execute(query.c_str())) {
      Serial.println("[SERVICE_AUDIT] Configuración de repetidor registrada");
      Serial.println("[SERVICE_AUDIT] Configuración registrada");
    } else {
      Serial.println("[SERVICE_AUDIT] Error al registrar configuración");
      Serial.println("[SERVICE_AUDIT] Error al registrar configuración");
      cartelesConn.close();
    }
  }

  bool insertDefaultDataRep(const RepServiceConfig &cfg) {
    String query =
        "INSERT INTO CARTELES.DataRep (MAC, deviceId, repSSID, repPassword, "
        "repIP, repSubnet) VALUES " +
        serviceConfigInsertValues(cfg);
    ESP32_MySQL_Query insertQuery(&cartelesConn);
    if (insertQuery.execute(query.c_str())) {
      Serial.println("[SERVICE_CFG] Registro por defecto insertado");
      Serial.println("[SERVICE_CFG] Registro por defecto insertado");
      logRepServiceConfig(cfg);
      return true;
    }
    Serial.println("[SERVICE_CFG] Error al insertar registro por defecto");
    Serial.println("[SERVICE_CFG] Error al insertar registro por defecto");
    cartelesConn.close();
    return false;
  }

  bool loadDataRepConfig(RepServiceConfig &cfg, bool &created) {
    created = false;
    cfg = defaultServiceConfig();
    if (sMac.length() == 0) {
      Serial.println("[SERVICE_CFG] Identificador local no disponible");
      Serial.println("[SERVICE_CFG] Identificador local no disponible");
      return false;
    }
    if (!ensureCartelesConnection("SERVICE_CFG")) {
      Serial.println("[SERVICE_CFG] Sin conexión remota");
      return false;
    }

    String query =
        "SELECT deviceId, repSSID, repPassword, repIP, repSubnet FROM "
        "CARTELES.DataRep WHERE MAC = '" +
        sanitizeSQL(sMac) + "' LIMIT 1";
    ESP32_MySQL_Query dataQuery(&cartelesConn);
    if (!dataQuery.execute(query.c_str())) {
      Serial.println("[SERVICE_CFG] Error al consultar configuración");
      Serial.println("[SERVICE_CFG] Error al consultar configuración");
      return false;
    }
    column_names *cols = dataQuery.get_columns();
    if (!cols) {
      Serial.println("[SERVICE_CFG] Error al leer configuración");
      Serial.println("[SERVICE_CFG] Error al leer configuración");
      return false;
    }
    row_values *row = dataQuery.get_next_row();
    if (!row) {
      dataQuery.close();
      created = insertDefaultDataRep(cfg);
      Serial.println("[SERVICE_CFG] No existía configuración; se creó default");
      return created;
    }

    cfg.mac = sMac;
    cfg.deviceId = row->values[0] ? String(row->values[0]) : cfg.deviceId;
    cfg.repSSID = row->values[1] ? String(row->values[1]) : cfg.repSSID;
    cfg.repPassword =
        row->values[2] ? String(row->values[2]) : cfg.repPassword;
    cfg.repIP = row->values[3] ? String(row->values[3]) : cfg.repIP;
    cfg.repSubnet = row->values[4] ? String(row->values[4]) : cfg.repSubnet;
    cfg.deviceId.trim();
    cfg.repSSID.trim();
    cfg.repPassword.trim();
    cfg.repIP.trim();
    cfg.repSubnet.trim();
    dataQuery.close();
    Serial.println("[SERVICE_CFG] Configuración cargada");
    return true;
  }

  void resetServiceInactivityTracking() {
    serviceRepeaterStartedAt = millis();
    serviceZeroClientsSince = 0;
    serviceHadClients = serviceRepeater.repeaterClients() > 0;
    serviceLastInactivityLog = 0;
  }

  void ensureServiceRepeaterActive(const char *reason, bool relinkWeb = true) {
    if (wifiDiffusionModeActive) {
      Serial.printf("[SERVICE] Repetidor omitido (modo difusión WFT-02): %s\n",
                    reason);
      return;
    }
    if (!wifiLanOk()) {
      serviceModeEnabled = false;
      serviceRepCfg.repeaterEnabled = false;
      Serial.printf("[SERVICE] Repetidor no iniciado sin red WiFi configurada: %s\n",
                    reason);
      return;
    }
    serviceModeEnabled = true;
    serviceRepCfg.repeaterEnabled = true;
    if (!serviceRepeater.isRepeaterActive()) {
      serviceRepeater.enableRepeater(true);
      resetServiceInactivityTracking();
      WiFi.setSleep(WIFI_PS_NONE);
      if (relinkWeb && webServerReady) {
        delay(100);
        webInterface.restartListening();
      }
      Serial.printf("[SERVICE] Repetidor encendido: %s\n", reason);
    }
  }

  void startServiceRepeaterAtBoot() {
    if (wifiDiffusionModeActive) {
      Serial.println("[SERVICE] AP Service omitido: modo difusión (portal WFT-02)");
      return;
    }
    if (!wifiLanOk()) {
      Serial.println("[SERVICE] AP Service omitido: sin WiFi STA");
      return;
    }
    ensureServiceRepeaterActive("arranque", false);
    delay(300);
    Serial.printf("[SERVICE] AP '%s' en http://%s/ | LAN: http://%s/\n",
                  serviceRepCfg.repSSID,
                  WiFi.softAPIP().toString().c_str(),
                  WiFi.localIP().toString().c_str());
  }

  void stopServiceRepeaterByInactivity(const char *reason) {
    serviceModeEnabled = false;
    serviceRepCfg.repeaterEnabled = false;
    serviceRepeater.enableRepeater(false);
    serviceZeroClientsSince = 0;
    serviceHadClients = false;
    Serial.printf("[SERVICE] Repetidor apagado por inactividad: %s\n", reason);
  }

  bool isLanOnlyMode() const { return lanOnlyModeActive(); }

  void manageServiceRepeaterInactivity() {
    if (!serviceRepeaterInitialized || !serviceRepeater.isRepeaterActive()) {
      return;
    }

    if (servicePermanentMode || isLanOnlyMode()) {
      resetServiceInactivityTracking();
      return;
    }

    const unsigned long now = millis();
    const int clients = serviceRepeater.repeaterClients();
    const unsigned long baseTimer =
        serviceHadClients ? serviceZeroClientsSince : serviceRepeaterStartedAt;
    const unsigned long timeout =
        serviceHadClients ? SERVICE_POST_CLIENT_IDLE_TIMEOUT_MS
                          : SERVICE_INITIAL_IDLE_TIMEOUT_MS;

    if (serviceLastInactivityLog == 0 ||
        now - serviceLastInactivityLog >= 60000UL) {
      const unsigned long elapsed =
          (baseTimer > 0 && now >= baseTimer) ? (now - baseTimer) : 0;
      Serial.printf("[SERVICE] Inactividad clientes:%d usoPrevio:%s "
                    "transcurrido:%lus limite:%lus\n",
                    clients, serviceHadClients ? "SI" : "NO",
                    elapsed / 1000UL, timeout / 1000UL);
      serviceLastInactivityLog = now;
    }

    if (clients > 0) {
      if (!serviceHadClients) {
        Serial.println("[SERVICE] Cliente detectado; regla de apagado pasa a 30 minutos tras desconexión");
      }
      serviceHadClients = true;
      serviceZeroClientsSince = 0;
      return;
    }

    if (!serviceHadClients) {
      if (serviceRepeaterStartedAt == 0) {
        serviceRepeaterStartedAt = now;
      }
      if (now - serviceRepeaterStartedAt >= SERVICE_INITIAL_IDLE_TIMEOUT_MS) {
        stopServiceRepeaterByInactivity("sin clientes iniciales");
      }
      return;
    }

    if (serviceZeroClientsSince == 0) {
      serviceZeroClientsSince = now;
      Serial.println("[SERVICE] Sin clientes; iniciando temporizador de apagado");
      return;
    }

    if (now - serviceZeroClientsSince >= SERVICE_POST_CLIENT_IDLE_TIMEOUT_MS) {
      stopServiceRepeaterByInactivity("clientes desconectados");
    }
  }

  void applyServiceConfig(const RepServiceConfig &cfg) {
    IPAddress repIp;
    IPAddress repSubnet;
    if (!repIp.fromString(cfg.repIP)) {
      repIp = IPAddress(192, 10, 10, 1);
      Serial.println("[SERVICE_CFG] IP inválida; usando default");
    }
    if (!repSubnet.fromString(cfg.repSubnet)) {
      repSubnet = IPAddress(255, 255, 255, 0);
      Serial.println("[SERVICE_CFG] Subred inválida; usando default");
    }

    const bool wasActive = serviceRepeater.isRepeaterActive();
    if (wasActive) {
      serviceRepeater.enableRepeater(false);
    }

    serviceDeviceIdBuf = cfg.deviceId;
    serviceRepSSIDBuf = cfg.repSSID;
    serviceRepPassBuf = cfg.repPassword;
    serviceRepIPBuf = cfg.repIP;
    serviceRepSubnetBuf = cfg.repSubnet;

    serviceRepCfg.deviceId = serviceDeviceIdBuf.c_str();
    serviceRepCfg.hostname = Config::OTA_HOSTNAME;
    serviceRepCfg.apSSID = Config::WIFI_AP_SSID;
    serviceRepCfg.apPassword = Config::WIFI_AP_PASSWORD;
    serviceRepCfg.repSSID = serviceRepSSIDBuf.c_str();
    serviceRepCfg.repPassword = serviceRepPassBuf.c_str();
    serviceRepCfg.repIP = repIp;
    serviceRepCfg.repSubnet = repSubnet;
    serviceRepCfg.repChannel = 0;
    serviceRepCfg.repMaxClients = 8;
    serviceRepCfg.dashboardPath = "/easyrep";
    serviceRepCfg.otaEnabled = false;
    const bool wantRepeater =
        serviceModeEnabled && !wifiDiffusionModeActive && wifiLanOk();
    serviceRepCfg.repeaterEnabled = wantRepeater;

    appliedServiceConfig = cfg;
    serviceConfigLoaded = true;

    if (serviceRepeaterInitialized && wifiLanOk()) {
      serviceRepeater.enableRepeater(wantRepeater);
      if (wantRepeater && serviceRepeater.isRepeaterActive()) {
        resetServiceInactivityTracking();
      }
    } else if (!wifiLanOk()) {
      serviceModeEnabled = false;
      serviceRepCfg.repeaterEnabled = false;
    }
    Serial.printf("[SERVICE_CFG] Aplicada. AP:[oculto] Estado:%s\n",
                  serviceModeEnabled ? "ON" : "OFF");
  }

  void persistDashboardServiceConfig() {
    if (!serviceConfigLoaded || sMac.length() == 0) {
      return;
    }
    RepServiceConfig cfg;
    cfg.mac = sMac;
    cfg.deviceId = String(serviceRepCfg.deviceId);
    cfg.repSSID = String(serviceRepCfg.repSSID);
    cfg.repPassword = String(serviceRepCfg.repPassword);
    cfg.repIP = serviceRepCfg.repIP.toString();
    cfg.repSubnet = serviceRepCfg.repSubnet.toString();

    if (cfg.equals(appliedServiceConfig)) {
      return;
    }
    if (!ensureCartelesConnection("SERVICE_CFG")) {
      return;
    }
    String updateQuery =
        "UPDATE CARTELES.DataRep SET deviceId='" + sanitizeSQL(cfg.deviceId) +
        "', repSSID='" + sanitizeSQL(cfg.repSSID) + "', repPassword='" +
        sanitizeSQL(cfg.repPassword) + "', repIP='" + sanitizeSQL(cfg.repIP) +
        "', repSubnet='" + sanitizeSQL(cfg.repSubnet) + "' WHERE MAC='" +
        sanitizeSQL(sMac) + "'";
    ESP32_MySQL_Query updateDataRep(&cartelesConn);
    if (updateDataRep.execute(updateQuery.c_str())) {
      appliedServiceConfig = cfg;
      logRepServiceConfig(cfg);
      Serial.println("[SERVICE_CFG] Configuración actualizada desde dashboard");
      Serial.println("[SERVICE_CFG] Actualizada desde dashboard");
    } else {
      Serial.println("[SERVICE_CFG] Error al actualizar desde dashboard");
      Serial.println("[SERVICE_CFG] Error al actualizar desde dashboard");
      cartelesConn.close();
    }
  }

  void syncServiceMode(bool requestedEnabled) {
    if (!serviceRepeaterInitialized) {
      Serial.println("[SERVICE] Sincronización omitida: no inicializado");
      return;
    }
    Serial.printf("[SERVICE] Bandera permanente remota: %s\n",
                  requestedEnabled ? "ACTIVADA" : "DESACTIVADA");
    RepServiceConfig cfg;
    bool created = false;
    if (!loadDataRepConfig(cfg, created)) {
      return;
    }

    const bool firstLoad = !serviceConfigLoaded;
    const bool configChanged = !serviceConfigLoaded || !cfg.equals(appliedServiceConfig);
    if (configChanged) {
      applyServiceConfig(cfg);
      if (!created && !firstLoad) {
        logRepServiceConfig(cfg);
      }
    }

    if (requestedEnabled != servicePermanentMode) {
      servicePermanentMode = requestedEnabled;
      savePersistedServiceMode(requestedEnabled);
      resetServiceInactivityTracking();
      Serial.printf("[SERVICE] Modo permanente %s por bandera remota\n",
                    requestedEnabled ? "ACTIVADO" : "DESACTIVADO");
    }

    if (servicePermanentMode) {
      ensureServiceRepeaterActive("IP_Service permanente");
      resetServiceInactivityTracking();
    } else if (internetCacheValue() && !serviceRepeater.isRepeaterActive() &&
               serviceModeEnabled) {
      serviceModeEnabled = false;
    }

    Serial.printf("[SERVICE] Repetidor activo:%s permanente:%s clientes:%d\n",
                  serviceRepeater.isRepeaterActive() ? "SI" : "NO",
                  servicePermanentMode ? "SI" : "NO",
                  serviceRepeater.repeaterClients());
  }

  // ==================== NUEVO: Sincronización con CARTELES.Cartel cada 2
  // minutos ====================
  void syncWithCartelDB() {
    if (!internetCacheValue()) {
      Serial.println(
          "[SYNC] Sin internet, no se sincroniza con servicio remoto");
      return;
    }

    PriceRouting::LineRoute routes[5];
    priceRouting.loadAllRoutes(routes);

    if (!cartelesConn.connected()) {
      Serial.println("[SYNC] Conectando a servicio remoto...");
      if (cartelesConn.connectNonBlocking(
              cartelesHost, Config::MYSQL_SERVER_PORT, (char *)userCart.c_str(),
              (char *)passCart.c_str()) != RESULT_FAIL) {
        unsigned long start = millis();
        while (!cartelesConn.connected() && (millis() - start < 1000))
          delay(10);
      }
      if (!cartelesConn.connected()) {
        Serial.println("[SYNC] No se pudo conectar al servicio remoto");
        return;
      }
      Serial.println("[SYNC] Conexión remota establecida");
    }

    String query = "SELECT precio1, precio2, precio3, precio4, precio5, "
                   "IP_Service FROM CARTELES.Cartel WHERE MAC = '" +
                   sanitizeSQL(sMac) + "'";
    ESP32_MySQL_Query q(&cartelesConn);
    if (!q.execute(query.c_str())) {
      Serial.println("[SYNC] Error al ejecutar consulta");
      return;
    }

    column_names *cols = q.get_columns();
    if (!cols) {
      Serial.println("[SYNC] Error al obtener columnas");
      return;
    }

    row_values *row = q.get_next_row();
    if (!row) {
      Serial.println(
          "[SYNC] No se encontró configuración remota para este equipo");
      return;
    }

    String ipServiceValue = row->values[5] ? String(row->values[5]) : "0";
    const bool serviceRequested = parseServiceFlag(ipServiceValue);
    Serial.printf("[SYNC] Bandera servicio recibida: %s\n",
                  serviceRequested ? "ACTIVADA" : "DESACTIVADA");

    String newLines[5];
    bool cambios = false;

    for (int i = 0; i < 5; i++) {
      newLines[i] =
          prices.lineToCartel(i); // por defecto, la actual representación
      if (!routes[i].autoUpdate)
        continue;
      if (!row->values[i])
        continue;

      float dbPrice = atof(row->values[i]);
      String internal5;
      if (routes[i].thousandSep) {
        char buf[16];
        snprintf(buf, sizeof(buf), "%.3f", dbPrice);
        internal5 = String(buf);
        while (internal5.length() < 5)
          internal5 += ' ';
      } else {
        char buf[16];
        snprintf(buf, sizeof(buf), "%.0f", dbPrice);
        String digits = String(buf);
        while (digits.length() < 4)
          digits = String("O") + digits;
        internal5 = digits + ".";
      }

      String current5;
      String currentCartel = prices.lineToCartel(i);
      if (routes[i].thousandSep) {
        current5 = currentCartel;
        while (current5.length() < 5)
          current5 += ' ';
      } else {
        if (currentCartel.indexOf('.') == -1 && currentCartel.length() == 4) {
          current5 = currentCartel + ".";
        } else {
          current5 = currentCartel;
          while (current5.length() < 5)
            current5 += ' ';
        }
      }

      if (internal5 != current5) {
        newLines[i] = internal5;
        cambios = true;
      }
    }
    q.close();
    syncServiceMode(serviceRequested);

    if (!cambios) {
      Serial.println(
          "[SYNC] Precios coinciden con BD o no hay cambios pendientes");
      return;
    }

    String payload;
    for (int i = 0; i < 5; i++) {
      String internal = newLines[i];
      String cartelLine;
      if (routes[i].autoUpdate) {
        if (routes[i].thousandSep) {
          cartelLine = internal;
          cartelLine.trim();
        } else {
          if (internal.length() == 5 && internal[4] == '.') {
            cartelLine = internal.substring(0, 4);
          } else {
            cartelLine = internal;
          }
        }
      } else {
        cartelLine = prices.lineToCartel(i);
      }
      payload += cartelLine;
    }

    String allDigits25;
    for (int i = 0; i < 5; i++) {
      allDigits25 += newLines[i];
    }

    if (prices.updateAllFromString(allDigits25)) {
      if (rs485.sendCommand(Config::FUNC_WRITE, payload)) {
        delay(200);
        if (rs485.sendCommand(Config::FUNC_GETD, "")) {
          delay(200);
          String response = rs485.readResponse(500);
          if (response.length() > 0) {
            prices.parseFrame(response);
            Serial.println(
                "[SYNC] Precios actualizados en el cartel (desde BD)");
          } else {
            Serial.println("[SYNC] No se recibió confirmación del cartel");
          }
        }
      } else {
        Serial.println("[SYNC] Error al enviar comando WRITE");
      }
      for (int i = 0; i < 5; i++) {
        if (!routes[i].autoUpdate)
          continue;
        logPriceChangeToCartelesDB(i, prices.getFormattedPrice(i));
      }
    } else {
      Serial.println("[SYNC] Error al actualizar PriceManager");
    }
  }

public:

  // Constructor: inicializa la interfaz web con referencias a prices y rs485
  SystemController()
      : webInterface(&prices, &rs485), systemInitialized(false),
        lastAutoQueryTime(0), transactionActive(false), pendingUpdateCount(0),
        expectedId1(0), expectedId2(0), udpTxnIdsKnown(false), lastPacketTime(0),
        lastRS485Status(true), lastUDPActivityTime(0),
        serviceRepeaterInitialized(false), serviceModeEnabled(false),
        servicePermanentMode(false), serviceConfigLoaded(false),
        serviceModePersisted(false), wifiDiffusionModeActive(false),
        serviceHadClients(false),
        serviceRepeaterStartedAt(0), serviceZeroClientsSince(0),
        serviceLastInactivityLog(0), bootCloudSyncPending(false),
        bootPricesQueryPending(false),
        webServerReady(false),
        currentVOXStatus(true), // Inicialmente asumimos que no hay error
        queryPending(false),    // --- INICIALIZAR VARIABLES DE CONSULTA ---
        pendingQueryQuality(0), pendingQueryId1(0), pendingQueryId2(0),
        responseState(RESP_IDLE), responseQuality(0), responseId1(0),
        responseId2(0), responseStartTime(0), currentRSSI(0) {
    for (int i = 0; i < 9; i++)
      oldDigitsForQuality[i] = "0000";
    rs485RxBuffer.reserve(128);
  }

  // Indica si la comunicación RS-485 está activa (sin error)
  bool isRS485Connected() const { return !rs485.hasError(); }

  // Indica si la comunicación VOX está activa (sin error)
  bool isVOXConnected() const { return currentVOXStatus; }



  // Método de configuración principal (llamado desde setup())
  void setup() {
    Serial.begin(115200);
    delay(1000);

    // Configurar pines de LEDs y buzzer
    pinMode(Config::LED_WIFI_STATUS_PIN, OUTPUT);
    pinMode(Config::LED_RS485_STATUS_PIN, OUTPUT);
    pinMode(Config::BUZZER_PIN, OUTPUT);
    digitalWrite(Config::LED_WIFI_STATUS_PIN, LOW);
    digitalWrite(Config::LED_RS485_STATUS_PIN, HIGH);
    digitalWrite(Config::BUZZER_PIN, LOW);
    // GPIO15 se lee como botón solo al inicio. Luego queda dedicado al LED WiFi.
    checkFactoryResetButtonAtStartup();

    if (!storage.begin()) {
      Serial.println(
          "[STORAGE] No se pudo montar SPIFFS; fallará guardar /config.dat");
    }

    printWelcomeBanner();

    // ===== INICIALIZAR CONFIGMANAGER =====
    if (configManager.begin()) {
      Serial.println("[CONFIG] Sistema de configuración iniciado.");
      deviceCfg = configManager.loadDeviceConfig();
      configManager.loadAllCartelLines(cartelLines);

      sMac = deviceCfg.mac;
      MyIP = deviceCfg.ipDevice;
    } else {
      Serial.println("[CONFIG ERROR] No se pudo iniciar Preferences.");
    }

    // ===== INICIALIZAR PRICEROUTING =====
    // ===== INICIALIZAR PRICEROUTING =====
    if (priceRouting.begin()) {
      Serial.println("[ROUTING] Sistema de enrutamiento iniciado.");

      PriceRouting::LineRoute routes[5];
      priceRouting.loadAllRoutes(routes);

      // --- Cargar thousandSep desde Preferences (porque PriceRouting no lo
      // persiste) ---
      Preferences prefs;
      prefs.begin("miles", true); // solo lectura
      for (int i = 0; i < 5; i++) {
        char key[8];
        snprintf(key, sizeof(key), "miles%d", i);
        if (prefs.isKey(key)) {
          const bool milesValue = prefs.getBool(key, false);
          Serial.printf("[ROUTING] Cargado %s = %d\n", key, milesValue);
          if (routes[i].thousandSep != milesValue) {
            routes[i].thousandSep = milesValue;
            Serial.printf("[ROUTING] Persistiendo %s en route_%d\n", key, i);
            priceRouting.saveRoute(i, routes[i]);
            yield();
          }
        }
      }
      prefs.end();

      Serial.println("[ROUTING] Labels desde PriceRouting:");
      for (int i = 0; i < 5; i++) {
        Serial.printf("  L%d: '%s' (decimalPos: %d, miles: %d)\n", i + 1,
                      routes[i].displayName.c_str(), routes[i].decimalPos,
                      routes[i].thousandSep);
      }

      // SINCRONIZACIÓN ABSOLUTA: PriceRouting SIEMPRE gana
      for (int i = 0; i < 5; i++) {
        String oldLabel = prices.getLabel(i);
        prices.setLabel(i, routes[i].displayName);
        Serial.printf("[SYNC] PriceManager L%d: '%s' -> '%s'\n", i + 1,
                      oldLabel.c_str(), routes[i].displayName.c_str());

        prices.setDecimalPosition(i, routes[i].decimalPos);
        Serial.printf("[SYNC] PriceManager L%d decimalPos: %d\n", i + 1,
                      routes[i].decimalPos);

        // También aplicamos thousandSep a PriceManager
        prices.setThousandSep(i, routes[i].thousandSep);
        Serial.printf("[SYNC] PriceManager L%d thousandSep: %d\n", i + 1,
                      routes[i].thousandSep);

        ConfigManager::CartelLineConfig line = configManager.loadCartelLine(i);
        if (line.producto != routes[i].displayName) {
          line.producto = routes[i].displayName;
          configManager.saveCartelLine(i, line);
          Serial.printf("[SYNC] ConfigManager L%d -> '%s'\n", i + 1,
                        routes[i].displayName.c_str());
        }
      }

      prices.setRouting(&priceRouting);

    } else {
      Serial.println("[ROUTING ERROR] Usando ConfigManager como fallback");
      for (int i = 0; i < 5; i++) {
        String oldLabel = prices.getLabel(i);
        prices.setLabel(i, cartelLines[i].producto);
        Serial.printf("[FALLBACK] PriceManager L%d: '%s' -> '%s'\n", i + 1,
                      oldLabel.c_str(), cartelLines[i].producto.c_str());
      }
    }

    // VERIFICACIÓN FINAL ABSOLUTA
    Serial.println("\n========== VERIFICACIÓN FINAL ABSOLUTA ==========");
    Serial.println("PriceRouting (fuente de verdad):");
    PriceRouting::LineRoute verifyRoutes[5];
    priceRouting.loadAllRoutes(verifyRoutes);
    for (int i = 0; i < 5; i++) {
      Serial.printf("  L%d: '%s' (dec:%d)\n", i + 1,
                    verifyRoutes[i].displayName.c_str(),
                    verifyRoutes[i].decimalPos);
    }

    Serial.println("PriceManager (usado por página principal):");
    for (int i = 0; i < 5; i++) {
      Serial.printf("  L%d: '%s' (dec:%d) - %s\n", i + 1,
                    prices.getLabel(i).c_str(), prices.getDecimalPosition(i),
                    prices.getDisplayPrice(i).c_str());
    }

    // SI HAY DISCREPANCIAS, CORREGIR INMEDIATAMENTE
    bool hayError = false;
    for (int i = 0; i < 5; i++) {
      if (prices.getLabel(i) != verifyRoutes[i].displayName) {
        Serial.printf("*** ERROR DETECTADO: L%d en PriceManager='%s' pero "
                      "debería ser '%s'\n",
                      i + 1, prices.getLabel(i).c_str(),
                      verifyRoutes[i].displayName.c_str());
        Serial.printf("*** CORRIGIENDO AUTOMÁTICAMENTE...\n");
        prices.setLabel(i, verifyRoutes[i].displayName);
        hayError = true;
      }
      if (prices.getDecimalPosition(i) != verifyRoutes[i].decimalPos) {
        Serial.printf(
            "*** ERROR DETECTADO: L%d decimalPos=%d pero debería ser %d\n",
            i + 1, prices.getDecimalPosition(i), verifyRoutes[i].decimalPos);
        Serial.printf("*** CORRIGIENDO AUTOMÁTICAMENTE...\n");
        prices.setDecimalPosition(i, verifyRoutes[i].decimalPos);
        hayError = true;
      }
    }

    if (hayError) {
      Serial.println("=== ESTADO DESPUÉS DE CORRECCIÓN ===");
      for (int i = 0; i < 5; i++) {
        Serial.printf("  L%d: '%s' (dec:%d) - %s\n", i + 1,
                      prices.getLabel(i).c_str(), prices.getDecimalPosition(i),
                      prices.getDisplayPrice(i).c_str());
      }
    }
    Serial.println("===============================================\n");

    serviceModePersisted = loadPersistedServiceMode();
    servicePermanentMode = serviceModePersisted;
    serviceModeEnabled = true;
    Serial.printf("[SERVICE] Modo permanente persistido al arranque: %s\n",
                  servicePermanentMode ? "ACTIVADO" : "DESACTIVADO");

    if (sMac.length() == 0) {
      WiFi.mode(WIFI_STA);
      delay(100);
      sMac = WiFi.macAddress();
    }

    lcd.begin();
    currentRSSI = WiFi.RSSI();
    lcd.update(wifiDiffusionModeActive, WiFi.status() == WL_CONNECTED,
               WiFi.SSID(), MyIP, currentRSSI, internetCacheValue(),
               apiHitCount, udpRxCount,
               rs485.getTxCount(), rs485.getRxCount(),
               rs485.hasError(), currentVOXStatus);

    Serial.println("[BOOT] Iniciando configuración WiFi...");
    setupWiFi();
    Serial.println("[BOOT] WiFi configurado; preparando periféricos...");

    if (!rs485.initialize()) {
      Serial.println("[SYSTEM ERROR] Falló inicialización RS-485");
    }

    setupOTA();
    ntp.begin();
    initializeMySQL();
    setupUDPCommandServer();

    Serial.println("[BOOT] Preparando modo Service (sin AP aún)...");
    RepServiceConfig initialServiceConfig = defaultServiceConfig();
    applyServiceConfig(initialServiceConfig);
    serviceConfigLoaded = false;
    serviceRepeater.onConfigChange(
        [this]() { persistDashboardServiceConfig(); });
    serviceRepeater.beginIntegrated(serviceRepCfg, getOTAPassword());
    serviceRepeaterInitialized = true;
    serviceRepeater.onRepeaterChange([this](bool active) {
      WiFi.setSleep(WIFI_PS_NONE);
      if (!active) {
        WiFi.mode(WIFI_STA);
      }
      if (webServerReady) {
        webInterface.restartListening();
      }
      Serial.printf("[SERVICE] Repetidor %s; HTTP re-enlazado\n",
                    active ? "ACTIVO" : "APAGADO");
    });

    startServiceRepeaterAtBoot();

    Serial.println("[BOOT] Iniciando servidor web...");
    webInterface.initialize(
        [this](WebServer &server) { serviceRepeater.registerRoutes(server); });
    webServerReady = true;
    webInterface.restartListening();

    Serial.printf("[SERVICE] Inicializado. Activo real: %s\n",
                  serviceRepeater.isRepeaterActive() ? "SI" : "NO");
    if (wifiLanOk()) {
      Serial.printf("[BOOT] Web LAN: http://%s/\n",
                    WiFi.localIP().toString().c_str());
    }

    setupDefaultValues();

    systemInitialized = true;
    bootCloudSyncPending = true;
    bootPricesQueryPending = true;
    printSystemStatus();

    // Inicializar lastActivityTime con el momento actual para evitar timeout
    // inmediato
    lastActivityTime = millis();
  }

  // Bucle principal del sistema (llamado desde loop())
  void watchServiceApClients() {
    if (!serviceRepeaterInitialized || !serviceRepeater.isRepeaterActive()) {
      return;
    }
    static int prevApClients = -1;
    const int apClients = serviceRepeater.repeaterClients();
    if (apClients > 0 && prevApClients == 0 && webServerReady) {
      Serial.println("[WEB] Cliente en AP Service; re-enlazando HTTP");
      webInterface.restartListening();
    }
    prevApClients = apClients;
  }

  void loop() {
    currentRSSI = WiFi.RSSI();
    webInterface.handleClient(); // Como easypay: handleClient en el loop principal
    tickInternetProbe();
    // NAPT en el AP rompe HTTP a 192.10.10.1; el AP Service es solo acceso local.
    easyRepRepeater::setNaptAllowed(false);
    serviceRepeater.loop();      // Mantiene estado/logs del modo servicio
    watchServiceApClients();
    manageServiceRepeaterInactivity();

    if (bootCloudSyncPending && systemInitialized) {
      bootCloudSyncPending = false;
      Serial.println("[BOOT] Sincronización cloud diferida al loop principal");
      checkAndInsertCarteles();
      syncWithCartelDB();
    }

    if (bootPricesQueryPending && systemInitialized &&
        millis() > 8000UL) {
      bootPricesQueryPending = false;
      queryInitialPrices();
    }

    static unsigned long lastServiceWatchdogMs = 0;
    if (!wifiDiffusionModeActive && wifiLanOk() &&
        (millis() - lastServiceWatchdogMs >=
         Config::SERVICE_WATCHDOG_INTERVAL_MS)) {
      lastServiceWatchdogMs = millis();
      if (!serviceRepeater.isRepeaterActive()) {
        ensureServiceRepeaterActive("watchdog");
      }
    }

    ArduinoOTA.handle();         // Maneja OTA
    Led_WiFi();                  // Actualiza hasInternetAvailable (sonda cacheada)
    controlLEDs();               // LED WiFi + botón GPIO15 (no bloquear)
    pollNetworkRecoveryIfNeeded();

    handleUDPCommands();         // Procesa comandos UDP
    processIncomingRS485();      // Atiende comandos desde el cartel (IPSTATUS)

    // ===== MONITOREO DE CAMBIO DE ESTADO RS-485 =====
    bool currentRS485Status = !rs485.hasError(); // true = OK, false = ERROR
    if (currentRS485Status != lastRS485Status) {
      logRS485StatusChange(!currentRS485Status); // true = error, false = OK
      lastRS485Status = currentRS485Status;
    }

    // ===== NUEVO: MONITOREO DE INACTIVIDAD VOX (10 minutos) usando
    // lastActivityTime =====
    const unsigned long VOX_INACTIVITY_TIMEOUT_MS = 600000; // 10 minutos
    if (millis() - lastActivityTime > VOX_INACTIVITY_TIMEOUT_MS) {
      if (currentVOXStatus) {
        // Pasa de OK a ERROR por inactividad
        logVOXStatusChange(true); // true = error
        currentVOXStatus = false;
      }
    } else {
      if (!currentVOXStatus) {
        // Se recibió actividad después de un error → recuperación
        logVOXStatusChange(false); // false = ok
        currentVOXStatus = true;
      }
    }

    // <-- MODIFICADO: Insertar registro en tabla poleo cada 5 minutos
    static unsigned long lastPoleoInsertTime = 0;
    if (millis() - lastPoleoInsertTime >= Config::POLEO_INTERVAL_MS) {
      int rs485State = isRS485Connected() ? 0 : 1; // 0=OK, 1=ERROR
      int voxState = isVOXConnected() ? 0 : 1;
      insertPoleoRecord(rs485State, voxState);
      lastPoleoInsertTime = millis();
    }

    // Control de reintentos para sincronización RS-485 (máximo 1 intento por
    // segundo)
    static unsigned long lastSyncAttempt = 0;
    const unsigned long SYNC_RETRY_INTERVAL = 1000; // 1 segundo

    if (prices.hasPendingChanges() &&
        (millis() - lastSyncAttempt >= SYNC_RETRY_INTERVAL)) {
      lastSyncAttempt = millis();
      String oldDigits = prices.getAllDigits();

      String payload = "";
      for (int i = 0; i < 5; i++) {
        payload += prices.lineToCartel(i);
      }

      if (rs485.sendCommand(Config::FUNC_WRITE, payload)) {
        Serial.println("[SYNC] Precios enviados al cartel: [detalle oculto]");
        delay(200);
        if (rs485.sendCommand(Config::FUNC_GETD, "")) {
          delay(200);
          String response = rs485.readResponse(500);
          if (response.length() > 0) {
            String receivedDigits = extractDigits(response);
            String sentDigits = extractDigits(payload);
            if (receivedDigits == sentDigits) {
              Serial.println("[SYNC] Verificación exitosa");
              prices.markSynced();

              String newDigits = prices.getAllDigits();
              for (int i = 0; i < 5; i++) {
                String oldLine = oldDigits.substring(i * 5, i * 5 + 5);
                String newLine = newDigits.substring(i * 5, i * 5 + 5);
                if (oldLine != newLine) {
                  logPriceChangeToCartelesDB(i, prices.getFormattedPrice(i));
                }
              }
            } else {
              Serial.printf(
                  "[SYNC] Verificación falló: Enviado=%s, Recibido=%s\n",
                  sentDigits.c_str(), receivedDigits.c_str());
            }
          } else {
            Serial.println("[SYNC] No se recibió respuesta del cartel");
          }
        } else {
          Serial.println("[SYNC] Error al enviar GETD");
        }
      } else {
        Serial.println("[SYNC] Error al enviar WRITE");
      }
    }

    // Auto-refresh: consultar precios del cartel periódicamente
    if (webInterface.isAutoRefreshEnabled() &&
        (millis() - lastAutoQueryTime > Config::AUTO_REFRESH_INTERVAL_MS)) {
      queryPricesFromDisplay();
      lastAutoQueryTime = millis();
    }

    // ===== NUEVO: Sincronización con CARTELES.Cartel cada 2 minutos =====
    static unsigned long lastSyncWithCartel =
        millis() - Config::SYNC_CARTEL_INTERVAL_MS;
    if (millis() - lastSyncWithCartel >= Config::SYNC_CARTEL_INTERVAL_MS) {
      syncWithCartelDB();
      lastSyncWithCartel = millis();
    }

    // Inicialización remota MySQL solo cuando hay Internet
    if (!bInicializo && hasInternet()) {
      initializeDevice();
      bInicializo = true;
    }

    // Contador para reinicio por MySQL (StatusReset)
    if (nContRST < 200) {
      nContRST++;
    } else {
      StatusReset();
    }

    lcd.update(wifiDiffusionModeActive, WiFi.status() == WL_CONNECTED,
               WiFi.SSID(), MyIP, currentRSSI, internetCacheValue(),
               apiHitCount, udpRxCount,
               rs485.getTxCount(), rs485.getRxCount(),
               rs485.hasError(), currentVOXStatus);

    delay(10); // Pequeña pausa para no saturar el CPU
  }
};

#endif // SYSTEMCONTROLLER_H
