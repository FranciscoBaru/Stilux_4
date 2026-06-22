#ifndef WEBINTERFACEMANAGER_H
#define WEBINTERFACEMANAGER_H

#include <Arduino.h>
#include <ESP32_MySQL.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "AppConfig.h"
#include "DebugLog.h"
#include "Encrypt.h"
#include "WebUI_HTML.h"
#include "PriceManager.h"
#include "RS485Manager.h"

extern unsigned long apiHitCount;
extern ESP32_MySQL_Connection conn;
extern char Myserver[];
extern String user;
extern String password;
extern String sMac;
extern String sVersion;
String sanitizeSQL(String input);
void clearStaticIpPreferences();
void clearWifiCredentials();
void requestWifiConfigPortalOnNextBoot();
extern unsigned long udpRxCount;
bool internetCacheValue();

// Archivo generado para WebInterfaceManager


#include <mbedtls/md.h>

String getSHA256Hash(String input) {
    byte shaResult[32];
    mbedtls_md_context_t ctx;
    mbedtls_md_type_t md_type = MBEDTLS_MD_SHA256;
    mbedtls_md_init(&ctx);
    mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(md_type), 0);
    mbedtls_md_starts(&ctx);
    mbedtls_md_update(&ctx, (const unsigned char *)input.c_str(), input.length());
    mbedtls_md_finish(&ctx, shaResult);
    mbedtls_md_free(&ctx);
    
    String hashStr = "";
    for(int i=0; i<32; i++){
        char hex[3];
        sprintf(hex, "%02x", shaResult[i]);
        hashStr += hex;
    }
    return hashStr;
}

class WebInterfaceManager {
private:
  WebServer server;           // Objeto servidor web (escucha en puerto 80)
  PriceManager *priceManager; // Referencia al gestor de precios (no owner)
  RS485Manager *rs485Manager; // Referencia al gestor RS-485
  SemaphoreHandle_t httpMutex;

  bool autoRefreshEnabled; // Auto-refresh de precios habilitado (consulta
                           // periódica al cartel)
  unsigned long
      systemUptimeSeconds; // Tiempo activo del sistema en segundos (contador)
  unsigned long lastUptimeUpdate;



  // Texto para el input de precio en /voxconfig: quita punto marcador final;
  // no muestra O iniciales (solo exposición; al guardar se reponen con
  // userDisplayToPriceInternal).
  String internalToVoxConfigEditField(const String &internal) const {
    String s = internal;
    s.trim();
    if (s.isEmpty()) {
      return "";
    }
    String out;
    const int len = (int)s.length();
    const int dotPos = s.indexOf('.');
    if (dotPos == len - 1 && len == 5) {
      out = s.substring(0, 4);
    } else if (dotPos >= 0 && dotPos < 4) {
      while (s.length() > 0 && s[s.length() - 1] == ' ') {
        s.remove(s.length() - 1);
      }
      out = s.length() <= 5 ? s : s.substring(0, 5);
    } else {
      out = len >= 4 ? s.substring(0, 4) : s;
    }
    while (out.length() > 0 && (out[0] == 'O' || out[0] == 'o')) {
      if (out.length() >= 2 && out[1] == '.') {
        break;
      }
      out = out.substring(1);
    }
    return out;
  }

  String otaPanelDbPassword() const {
    return myPass.isEmpty() ? String("admin") : myPass;
  }

  bool otaPanelPasswordMatches(const String &pass) const {
    if (pass.isEmpty()) {
      return false;
    }
    if (pass == otaPanelDbPassword()) {
      return true;
    }
    return pass == getOTAPassword();
  }

  bool otaPanelCookieValid(const String &cookie) const {
    const String dbPass = otaPanelDbPassword();
    const String otaPass = getOTAPassword();
    if (cookie.indexOf("STILUX_AUTH=" +
                        getSHA256Hash(dbPass + "StiluxSalt2025")) != -1) {
      return true;
    }
    return cookie.indexOf("STILUX_AUTH=" +
                          getSHA256Hash(otaPass + "StiluxSalt2025")) != -1;
  }

  bool checkOtaPanelAuth() {
    if (server.hasArg("pass") && otaPanelPasswordMatches(server.arg("pass"))) {
      server.sendHeader(
          "Set-Cookie",
          "STILUX_AUTH=" +
              getSHA256Hash(server.arg("pass") + "StiluxSalt2025") +
              "; Path=/; Max-Age=3600; HttpOnly");
      return true;
    }
    if (server.hasHeader("Cookie")) {
      return otaPanelCookieValid(server.header("Cookie"));
    }
    return false;
  }

  bool acceptOtaPasswordSubmission() {
    if (!server.hasArg("pass") || !otaPanelPasswordMatches(server.arg("pass"))) {
      return false;
    }
    server.sendHeader(
        "Set-Cookie",
        "STILUX_AUTH=" +
            getSHA256Hash(server.arg("pass") + "StiluxSalt2025") +
            "; Path=/; Max-Age=3600; HttpOnly");
    return true;
  }

  void addFirmwareCorsHeaders() {
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.sendHeader("Access-Control-Allow-Methods", "POST, OPTIONS");
    server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  }

public:
  // Constructor - inicializa con referencias a otros gestores
  WebInterfaceManager(PriceManager *pm, RS485Manager *rm)
      : server(Config::WEB_SERVER_PORT), // Puerto HTTP estándar
        priceManager(pm), rs485Manager(rm), httpMutex(nullptr),
        autoRefreshEnabled(true), // Auto-refresh activado por defecto
        systemUptimeSeconds(0), lastUptimeUpdate(0) {}

  void ensureHttpMutex() {
    if (httpMutex == nullptr) {
      httpMutex = xSemaphoreCreateMutex();
    }
  }

  // Inicializa servidor web y configura rutas
  void initialize() {
    ensureHttpMutex();
    const char *headerKeys[] = {"Cookie"};
    server.collectHeaders(headerKeys, 1);
    setupRoutes();  // Configura endpoints
    server.begin();
    Serial.println("[WEB] Servidor HTTP iniciado en puerto " +
                   String(Config::WEB_SERVER_PORT));
    if (WiFi.status() == WL_CONNECTED &&
        WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
      Serial.printf("[WEB] Acceso local: http://%s/\n",
                    WiFi.localIP().toString().c_str());
    }
  }

  template <typename ExternalRoutesRegistrar>
  void initialize(ExternalRoutesRegistrar registerExternalRoutes) {
    ensureHttpMutex();
    const char *headerKeys[] = {"Cookie"};
    server.collectHeaders(headerKeys, 1);
    setupRoutes();
    registerExternalRoutes(server);
    server.begin();
    Serial.println("[WEB] Servidor HTTP iniciado en puerto " +
                   String(Config::WEB_SERVER_PORT));
    if (WiFi.status() == WL_CONNECTED &&
        WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
      Serial.printf("[WEB] Acceso local: http://%s/\n",
                    WiFi.localIP().toString().c_str());
    }
  }

  // Convierte una trama VOX de longitud variable (20-25 caracteres) a la cadena
  // interna de 25 caracteres que espera PriceManager. La trama contiene
  // dígitos, 'O' y puntos decimales. Ejemplos de entrada:
  //   "20342234223621568500"  → 20 caracteres (4 por línea, sin puntos)
  //   "2.0342.2342.2362.1568500." → 25 caracteres (5 por línea con puntos)
  //   "2034223422362156O850"  → 20 caracteres, donde el último grupo es "O850"
  String buildInternal25FromVoxFrame(const String &frame) {
    String internal25 = "";
    int idx = 0;
    int len = frame.length();

    for (int line = 0; line < 5 && idx < len; line++) {
      // Determinar si esta línea usa punto decimal (5 caracteres) o no (4
      // caracteres) Para ello, miramos si hay un punto en los próximos 5
      // caracteres (si quedan suficientes)
      bool hasDecimal = false;
      if (idx + 5 <= len) {
        for (int i = idx; i < idx + 5; i++) {
          if (frame[i] == '.') {
            hasDecimal = true;
            break;
          }
        }
      }

      if (hasDecimal) {
        // Leer 5 caracteres (incluye el punto)
        String chunk = frame.substring(idx, idx + 5);
        internal25 += chunk;
        idx += 5;
      } else {
        // Leer 4 caracteres (solo dígitos o 'O')
        // Si no quedan suficientes, completar con espacios (no debería ocurrir)
        if (idx + 4 <= len) {
          String chunk = frame.substring(idx, idx + 4);
          internal25 += chunk + '.'; // Añadir punto marcador al final
          idx += 4;
        } else {
          // Caso de error: rellenar con "0000." para mantener tamaño
          internal25 += "0000.";
          break;
        }
      }
    }

    // Asegurar que la cadena resultante tiene exactamente 25 caracteres
    if (internal25.length() < 25) {
      internal25 += String(25 - internal25.length(), ' ');
    } else if (internal25.length() > 25) {
      internal25 = internal25.substring(0, 25);
    }

    return internal25;
  }

  // Re-abre el socket HTTP tras cambios de modo WiFi (AP+STA / NAPT).
  void restartListening() {
    server.close();
    delay(100);
    server.begin();
    Serial.println("[WEB] Servidor HTTP re-iniciado en puerto " +
                   String(Config::WEB_SERVER_PORT));
    if (WiFi.status() == WL_CONNECTED &&
        WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
      Serial.printf("[WEB] Acceso LAN: http://%s/\n",
                    WiFi.localIP().toString().c_str());
    }
    if (WiFi.softAPIP() != IPAddress(0, 0, 0, 0)) {
      Serial.printf("[WEB] Acceso Service: http://%s/\n",
                    WiFi.softAPIP().toString().c_str());
    }
  }

  // Maneja peticiones HTTP (debe llamarse frecuentemente; tarea dedicada en loop)
  void handleClient() {
    ensureHttpMutex();
    if (httpMutex != nullptr &&
        xSemaphoreTake(httpMutex, pdMS_TO_TICKS(100)) != pdTRUE) {
      return;
    }
    server.handleClient();
    updateUptime();
    if (httpMutex != nullptr) {
      xSemaphoreGive(httpMutex);
    }
  }

  void pumpClients(unsigned count = 8) {
    for (unsigned i = 0; i < count; i++) {
      handleClient();
    }
  }

  // Actualiza contador de tiempo activo (cada segundo)
  void updateUptime() {
    unsigned long currentMillis = millis();
    if (currentMillis - lastUptimeUpdate >= 1000) {
      systemUptimeSeconds++; // Incrementa segundos
      uptimeSeconds =
          systemUptimeSeconds; // Compatibilidad con v1_3 (variable global)
      lastUptimeUpdate = currentMillis;
    }
  }

  // Formatea uptime como string HH:MM:SS
  String getUptimeString() const {
    unsigned long hours = systemUptimeSeconds / 3600;
    unsigned long minutes = (systemUptimeSeconds % 3600) / 60;
    unsigned long seconds = systemUptimeSeconds % 60;

    char buffer[20];
    snprintf(buffer, sizeof(buffer), "%02lu:%02lu:%02lu", hours, minutes,
             seconds);
    return String(buffer);
  }

  // Métodos de acceso
  unsigned long getSystemUptimeSeconds() const { return systemUptimeSeconds; }

  // Convierte RSSI a texto descriptivo de calidad
  String getWifiQualityString() const {
    int rssi = WiFi.RSSI();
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

  // Retorna clase CSS según calidad WiFi (para estilos en la interfaz web)
  String getWifiQualityClass() const {
    String quality = getWifiQualityString();

    if (quality == "Excelente")
      return "wifi-excelent";
    else if (quality == "Muy buena")
      return "wifi-verygood";
    else if (quality == "Buena")
      return "wifi-good";
    else if (quality == "Regular")
      return "wifi-regular";
    else if (quality == "Debil")
      return "wifi-weak";
    else if (quality == "Muy débil")
      return "wifi-veryweak";
    else
      return "wifi-none";
  }

private:
  /** Lee columna `firmware` en IOT.Dispositivos por MAC; si falla, devuelve
   *  sVersion (compilación / Credentials). */
  String queryFirmwareVersionFromIOT() {
    String fb = sVersion;
    fb.trim();
    if (fb.length() == 0)
      fb = "-";
    if (sMac.length() == 0)
      return fb;

    if (!internetCacheValue()) {
      return fb;
    }

    if (!conn.connected()) {
      if (conn.connectNonBlocking(Myserver, Config::MYSQL_SERVER_PORT,
                                  (char *)user.c_str(),
                                  (char *)password.c_str()) == RESULT_FAIL) {
        return fb;
      }
      unsigned long t0 = millis();
      while (!conn.connected() && millis() - t0 < 4000)
        delay(15);
    }
    if (!conn.connected())
      return fb;

    String q = String("SELECT firmware FROM IOT.Dispositivos WHERE MAC='") +
               sanitizeSQL(sMac) + "' LIMIT 1";
    ESP32_MySQL_Query qry(&conn);
    if (!qry.execute(q.c_str())) {
      Serial.println("[WEB] Lectura de firmware remoto falló");
      return fb;
    }
    row_values *row = qry.get_next_row();
    if (row && row->values[0] && row->values[0][0] != '\0') {
      String v = String(row->values[0]);
      v.trim();
      if (v.length() > 0)
        return v;
    }
    return fb;
  }

  static String escapeHtmlAttr(const String &raw) {
    String o;
    o.reserve(raw.length() + 8);
    for (size_t i = 0; i < raw.length(); i++) {
      char c = raw[i];
      if (c == '&')
        o += "&amp;";
      else if (c == '<')
        o += "&lt;";
      else if (c == '>')
        o += "&gt;";
      else if (c == '"')
        o += "&quot;";
      else if (c == '\'')
        o += "&#39;";
      else
        o += c;
    }
    return o;
  }

  // Handler RAW para OTA - usa el path canRaw() de WebServer v2.0.17 que lee
  // el body en CHUNKS (client.readBytes) en lugar de byte a byte (multipart).
  // Esto evita timeouts en modo AP+STA.
  class OTARawHandler : public RequestHandler {
  public:
    OTARawHandler(WebInterfaceManager *mgr) : _mgr(mgr), _otaError(false) {}

    // old API (backward compat)
    bool canHandle(HTTPMethod method, const String &uri) override {
      return method == HTTP_POST &&
             (uri == "/ota/update" || uri == "/firmware/update");
    }
    bool canRaw(const String &uri) override {
      return uri == "/ota/update" || uri == "/firmware/update";
    }
    // new API (with server ref)
    bool canHandle(WebServer &, HTTPMethod method, const String &uri) override {
      return method == HTTP_POST &&
             (uri == "/ota/update" || uri == "/firmware/update");
    }
    bool canRaw(WebServer &, const String &uri) override {
      return uri == "/ota/update" || uri == "/firmware/update";
    }
    void raw(WebServer &srv, const String &requestUri, HTTPRaw &raw) override {
      if (_otaError) return;
      const bool requireAuth = (requestUri == "/ota/update");
      lastActivityTime = millis();

      if (raw.status == RAW_START) {
        _otaError = false;
        Serial.printf("[OTA] Iniciando carga RAW: %s (%u bytes)\n",
                      requestUri.c_str(), raw.totalSize);

        if (requireAuth && !_mgr->checkOtaPanelAuth()) {
          srv.send(403, "text/plain", "OTA requiere clave");
          _otaError = true;
          return;
        }

        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
          Update.printError(Serial);
          _otaError = true;
          return;
        }
      } else if (raw.status == RAW_WRITE) {
        if (Update.write(raw.buf, raw.currentSize) != raw.currentSize) {
          Update.printError(Serial);
        }
      } else if (raw.status == RAW_END) {
        if (Update.end(true)) {
          Serial.printf("[OTA] Actualización exitosa: %u bytes\n",
                        raw.totalSize);
          srv.send(200, "text/plain", "OK");
          delay(1000);
          ESP.restart();
        } else {
          Update.printError(Serial);
          _otaError = true;
        }
      } else if (raw.status == RAW_ABORTED) {
        Serial.println("[OTA] ABORTADO - sin datos recibidos");
        srv.send(500, "text/plain", "Error en actualización");
        _otaError = true;
      }
    }
    bool handle(WebServer &srv, HTTPMethod method, const String &uri) override {
      (void)method;
      (void)uri;
      if (_otaError) {
        srv.send(500, "text/plain", "Error en actualización");
      }
      return true;
    }

  private:
    WebInterfaceManager *_mgr;
    bool _otaError;
  };

  // Configura todas las rutas del servidor web
  void setupRoutes() {
    // Página principal - redirige a cartel
    server.on("/", HTTP_GET, [this]() { handleRoot(); });

    // Interfaz visual del cartel (HTML)
    server.on("/cartel", HTTP_GET, [this]() { handleCartel(); });

    server.on("/health", HTTP_GET, [this]() {
      lastActivityTime = millis();
      String body = "OK";
      if (WiFi.softAPIP() != IPAddress(0, 0, 0, 0)) {
        body += " AP=" + WiFi.softAPIP().toString();
      }
      if (WiFi.localIP() != IPAddress(0, 0, 0, 0)) {
        body += " LAN=" + WiFi.localIP().toString();
      }
      server.send(200, "text/plain", body);
    });

    // API para obtener precios en JSON (completa)
    server.on("/getprices", HTTP_GET, [this]() { handleGetPrices(); });

    // API REST para precios (GET y POST)
    server.on("/precios", HTTP_GET, [this]() { handleGetPrecios(); });
    server.on("/precios", HTTP_POST, [this]() { handlePostPrecios(); });

    // Consultar precios del cartel (fuerza una lectura)
    server.on("/consultar", HTTP_POST, [this]() { handleConsultar(); });

    // Test de comunicación RS-485
    server.on("/test", HTTP_GET, [this]() { handleTest(); });

    // Gestión de etiquetas de productos (GET y POST)
    server.on("/labelproductos", HTTP_GET, [this]() { handleGetLabels(); });
    server.on("/labelproductos", HTTP_POST, [this]() { handlePostLabels(); });

    // Actualización de configuración (autoRefresh, etc.)
    server.on("/update", HTTP_POST, [this]() { handleUpdateConfig(); });

    // Panel OTA (interfaz y subida)
    server.on("/ota", HTTP_ANY, [this]() { handleOTAPage(); });
    server.on("/ota/update", HTTP_OPTIONS, [this]() {
      addFirmwareCorsHeaders();
      server.send(204, "text/plain", "");
    });
    server.on("/firmware/update", HTTP_OPTIONS, [this]() {
      addFirmwareCorsHeaders();
      server.send(204, "text/plain", "");
    });
    server.on("/firmware/update", HTTP_GET, [this]() {
      addFirmwareCorsHeaders();
      server.send(200, "text/plain", "WFT-02 firmware updater ready");
    });
    // RAW handler para OTA (POST) - lee en chunks, no byte a byte
    server.addHandler(new OTARawHandler(this));
    server.on("/ota/restart", HTTP_GET, [this]() { handleRestart(); });
    server.on("/ota/resetfactory", HTTP_GET,
              [this]() { handleFactoryReset(); });

    // ===== NUEVO: Ruta para guardar configuración IP estática desde OTA =====
    server.on("/ota/setstaticip", HTTP_POST, [this]() { handleSetStaticIP(); });

    // --- RUTAS PARA CONFIGURACIÓN DE PRODUCTOS VOX ---
    server.on("/voxconfig", HTTP_GET, [this]() { handleVoxConfig(); });
    server.on("/voxconfig", HTTP_POST, [this]() { handleVoxConfigPost(); });

    // Debug web: directo pide OTA, por easyRep queda abierto para servicio.
    server.on("/debug", HTTP_ANY, [this]() { handleDebugPage(); });
    server.on("/debug/log", HTTP_GET, [this]() { handleDebugLogText(true); });
    server.on("/easyrep/debug", HTTP_GET,
              [this]() { handleEasyRepDebugPage(); });
    server.on("/easyrep/debug/log", HTTP_GET,
              [this]() { handleDebugLogText(false); });

    // Ruta no encontrada (404)
    server.onNotFound([this]() { handleNotFound(); });
  }

  void handleDebugPage() {
    lastActivityTime = millis();
    if (!checkOtaPanelAuth()) {
      String html =
          "<!doctype html><html lang='es'><head><meta charset='utf-8'>"
          "<meta name='viewport' content='width=device-width,initial-scale=1'>"
          "<title>Debug WFT-02</title><style>"
          ":root{--bg:#0f172a;--card:#1e293b;--border:#334155;--text:#e2e8f0;--muted:#94a3b8;--accent:#3b82f6;--danger:#ef4444}"
          "*{box-sizing:border-box}body{margin:0;min-height:100vh;background:linear-gradient(135deg,#0f172a,#111827);color:var(--text);font-family:Arial,sans-serif;display:flex;align-items:center;justify-content:center;padding:20px}"
          ".card{width:100%;max-width:420px;background:var(--card);border:1px solid var(--border);border-radius:16px;padding:26px;box-shadow:0 20px 45px rgba(0,0,0,.35)}"
          "h1{margin:0 0 8px;font-size:24px;color:#60a5fa}.sub{margin:0 0 22px;color:var(--muted);font-size:14px;line-height:1.45}"
          "label{display:block;margin-bottom:8px;color:var(--muted);font-size:13px;font-weight:700;text-transform:uppercase;letter-spacing:.08em}"
          "input{width:100%;padding:13px 14px;border-radius:10px;border:1px solid var(--border);background:#020617;color:var(--text);font-size:16px;outline:none}"
          "input:focus{border-color:var(--accent);box-shadow:0 0 0 3px rgba(59,130,246,.18)}"
          ".btn{width:100%;margin-top:16px;padding:13px;border:0;border-radius:10px;background:var(--accent);color:white;font-weight:700;font-size:15px;cursor:pointer}"
          ".btn:hover{background:#2563eb}.back{display:block;text-align:center;margin-top:14px;color:var(--muted);text-decoration:none;font-size:14px}.err{color:var(--danger);font-size:14px;margin:0 0 14px}"
          "</style></head><body><main class='card'><h1>Debug WFT-02</h1>"
          "<p class='sub'>Acceso protegido con clave OTA. El panel muestra el mismo flujo del puerto serie con datos sensibles ocultos.</p>";
      if (server.hasArg("pass")) {
        html += "<p class='err'>Clave incorrecta</p>";
      }
      html +=
          "<form method='POST'><label>Clave OTA</label>"
          "<input type='password' name='pass' placeholder='Ingrese clave OTA' autofocus required>"
          "<button class='btn' type='submit'>Ingresar al Debug</button></form>"
          "<a class='back' href='/'>Volver al panel principal</a></main></body></html>";
      server.send(200, "text/html", html);
      return;
    }
    server.send(200, "text/html", DebugLog::toHtml("/debug/log"));
  }

  void handleEasyRepDebugPage() {
    lastActivityTime = millis();
    server.send(200, "text/html", DebugLog::toHtml("/easyrep/debug/log"));
  }

  void handleDebugLogText(bool requireAuth) {
    lastActivityTime = millis();
    if (requireAuth && !checkOtaPanelAuth()) {
      server.send(403, "text/plain", "Debug requiere clave OTA");
      return;
    }
    server.send(200, "text/plain", DebugLog::toText());
  }

  // Ruta raíz - redirige a cartel
  void handleRoot() {
    Serial.printf("[WEB] GET / desde %s\n", server.client().remoteIP().toString().c_str());
    lastActivityTime = millis(); // Registrar actividad HTTP
    handleCartel();
  }

  // Página principal del cartel (HTML generado dinámicamente, envío por trozos)
  void handleCartel() {
    lastActivityTime = millis();
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "text/html", "");
    server.sendContent_P(HTML_CHUNK_2);
    server.sendContent(buildCartelDynamicHTML());
    server.sendContent_P(HTML_CHUNK_3);
  }

  // API: Obtiene precios con información del sistema (para /getprices)
  void handleGetPrices() {
    lastActivityTime = millis(); // Registrar actividad HTTP
    JsonDocument doc;

    // Añade datos de precios
    priceManager->toJson(doc);

    // Añade información del sistema
    JsonObject system = doc["system"].to<JsonObject>();
    system["uptime"] = getUptimeString();
    system["uptime_seconds"] = getSystemUptimeSeconds();
    system["free_memory_kb"] = ESP.getFreeHeap() / 1024;
    system["firmware_version"] = sVersion; // variable global de versión
    system["device_serial"] = Serials;     // variable global
    system["site_number"] = site;          // variable global
    system["mac_address"] = WiFi.macAddress();

    // Añade información de comunicación
    JsonObject communication = doc["communication"].to<JsonObject>();
    communication["has_error"] = rs485Manager->hasError();
    communication["tx_count"] = rs485Manager->getTxCount();
    communication["rx_count"] = rs485Manager->getRxCount();
    communication["last_comm_time"] = rs485Manager->getLastCommTime();

    // Envía respuesta JSON
    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
  }

  // API: Obtiene precios para mostrar (formato simple, para /precios GET)
  void handleGetPrecios() {
    lastActivityTime = millis(); apiHitCount++; // Registrar actividad HTTP
    JsonDocument doc;

    // Array de precios formateados (con $)
    JsonArray precios = doc["precios_display"].to<JsonArray>();
    for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
      precios.add(priceManager->getDisplayPrice(i));
    }

    // Metadatos adicionales
    doc["ultima_trama"] = priceManager->getLastRawFrame();
    doc["error_comunicacion"] = rs485Manager->hasError();
    doc["auto_refresh"] = autoRefreshEnabled;

    // Información WiFi
    JsonObject wifi = doc["wifi"].to<JsonObject>();
    wifi["ip"] = WiFi.localIP().toString();
    wifi["rssi"] = WiFi.RSSI();
    wifi["quality"] = getWifiQualityString();
    wifi["mac"] = WiFi.macAddress();

    // Envía respuesta
    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
  }

  // API: Envía nuevos precios al cartel (POST) - SOPORTA "precios" y
  // "preciosABS"
  // ========================
  void handlePostPrecios() {
    lastActivityTime = millis(); apiHitCount++;

    if (!server.hasArg("plain")) {
      sendJsonError(400, "No data received");
      return;
    }

    String body = server.arg("plain");
    Serial.println("[POST] Recibido: [detalle oculto]");

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, body);
    if (error) {
      String errMsg = "Invalid JSON: " + String(error.c_str());
      Serial.println("[POST] " + errMsg);
      sendJsonError(400, errMsg);
      return;
    }

    if (!doc["precios"].is<String>()) {
      sendJsonError(400, "Missing or invalid 'precios' field");
      return;
    }

    String payload = doc["precios"].as<String>();
    payload.trim();

    // Validar caracteres permitidos: dígitos, 'O' y '.'
    bool validChars = true;
    for (char c : payload) {
      if (!(isdigit(c) || c == 'O' || c == '.')) {
        validChars = false;
        break;
      }
    }
    if (!validChars) {
      sendJsonError(
          400,
          "Invalid characters in 'precios'. Only digits, 'O' and '.' allowed.");
      return;
    }

    int len = payload.length();
    if (len < 20 || len > 25) {
      String errMsg =
          "Expected length between 20 and 25 characters, got " + String(len);
      Serial.println("[POST] " + errMsg);
      sendJsonError(400, errMsg);
      return;
    }

    Serial.println("[POST] Trama recibida: [detalle oculto]");

    // Construir cadena interna de 25 caracteres
    String internal25 = buildInternal25FromVoxFrame(payload);
    Serial.println("[POST] Cadena interna procesada: [detalle oculto]");

    // Actualizar PriceManager
    bool changed = priceManager->updateAllFromString(internal25);
    if (changed) {
      Serial.println("[POST] Precios actualizados internamente, pendiente de "
                     "sincronizar con cartel");
    } else {
      Serial.println(
          "[POST] Los precios ya estaban actualizados, no hay cambios");
    }

    // Construir respuesta JSON
    JsonDocument responseDoc;
    responseDoc["status"] = "success";
    responseDoc["message"] = "Precios procesados correctamente";

    // --- IMPORTANTE: usar el payload ORIGINAL (con 'O' y puntos) ---
    responseDoc["trama_enviada"] = payload;
    responseDoc["digitos_enviados"] = payload;

    JsonArray arrPrices = responseDoc["precios_actualizados"].to<JsonArray>();
    for (int i = 0; i < 5; i++) {
      arrPrices.add(priceManager->getDisplayPrice(i));
    }

    String jsonResponse;
    serializeJson(responseDoc, jsonResponse);
    server.send(200, "application/json", jsonResponse);

    Serial.println("[POST] Respuesta enviada: [detalle oculto]");
  }

  // Convierte la cadena ingresada por el usuario (ej: "1.234", "O555", "12.34")
  // a la representación interna de 5 caracteres que espera PriceManager.
  // Acepta 'O' / 'o' como segmento apagado (misma semántica que API REST).
  // thousandSep = true  → modo miles (ej: "1.234" → "1.234")
  // thousandSep = false → modo decimal real (ej: "1.23" → "1.23")
  String userDisplayToPriceInternal(String display, bool thousandSep) {
    display.trim();
    // Vacío = todo apagado en cartel (O ASCII 79), no ceros encendidos
    if (display.length() == 0)
      return "OOOO.";

    if (thousandSep) {
      String digits = "";
      for (char c : display) {
        if (isdigit((unsigned char)c))
          digits += c;
        else if (c == 'O' || c == 'o')
          digits += 'O';
      }
      while (digits.length() < 4)
        digits = String("O") + digits;
      if (digits.length() > 4)
        digits = digits.substring(0, 4);
      return digits.substring(0, 1) + "." + digits.substring(1);
    } else {
      int dotPos = display.indexOf('.');
      if (dotPos == -1) {
        String digits = "";
        for (char c : display) {
          if (isdigit((unsigned char)c))
            digits += c;
          else if (c == 'O' || c == 'o')
            digits += 'O';
        }
        if (digits.length() > 4)
          digits = digits.substring(0, 4);
        // Relleno a 4 posiciones: O (segmento apagado), no '0' encendido
        while (digits.length() < 4)
          digits = String("O") + digits;
        return digits + ".";
      } else {
        auto filterVO = [](const String &src) {
          String o;
          for (unsigned i = 0; i < src.length(); i++) {
            char c = src[i];
            if (isdigit((unsigned char)c))
              o += c;
            else if (c == 'O' || c == 'o')
              o += 'O';
          }
          return o;
        };
        String integerPart = filterVO(display.substring(0, dotPos));
        String decimalPart = filterVO(display.substring(dotPos + 1));
        if (decimalPart.length() > 3)
          decimalPart = decimalPart.substring(0, 3);
        if (integerPart.length() > 4)
          integerPart = integerPart.substring(0, 4);

        int intLen = integerPart.length();
        int decLen = decimalPart.length();
        while (intLen + 1 + decLen < 5) {
          integerPart = "0" + integerPart;
          intLen++;
        }
        while (intLen + 1 + decLen < 5) {
          decimalPart += "0";
          decLen++;
        }
        if (intLen + 1 + decLen > 5) {
          int maxDec = 5 - intLen - 1;
          if (maxDec >= 0)
            decimalPart = decimalPart.substring(0, maxDec);
          else {
            integerPart = integerPart.substring(0, 4);
            decimalPart = "";
          }
        }
        return integerPart + "." + decimalPart;
      }
    }
  }

  // Convierte la representación interna de 5 caracteres a una cadena legible
  // para el usuario. Ejemplos: "1.234" → "1.234", "12.34" → "12.34", "1234." →
  // "1234", "0.123" → "0.123"
  String priceInternalToUserDisplay(String internal) {
    if (internal.length() != 5)
      return internal;
    // Reemplazar 'O' por '0' (solo para visualización, los 'O' representan
    // dígitos apagados)
    String result = internal;
    result.replace('O', '0');
    // Si termina con punto y es el único punto → es entero
    if (result.endsWith(".") && result.indexOf('.') == result.length() - 1) {
      result = result.substring(0, 4);
      // Eliminar ceros a la izquierda opcionalmente
      while (result.length() > 1 && result[0] == '0') {
        result = result.substring(1);
      }
      if (result.length() == 0)
        result = "0";
      return result;
    } else if (result.indexOf('.') != -1) {
      // Tiene punto en medio, eliminar ceros a la izquierda
      while (result.length() > 1 && result[0] == '0') {
        result = result.substring(1);
      }
      // Eliminar ceros finales de decimales? Conservamos todos
      return result;
    } else {
      return result;
    }
  }

  // Verifica que los precios se actualizaron correctamente (comparando con
  // lectura)
  bool verifyPriceUpdate(const String &sentFrame) {
    if (!rs485Manager->sendCommand(Config::FUNC_GETD, "")) {
      return false;
    }

    delay(200);
    String response = rs485Manager->readResponse(500);

    if (response.length() > 0) {
      String sentDigits = extractDigits(sentFrame);
      String receivedDigits = extractDigits(response);

      return (sentDigits == receivedDigits);
    }

    return false;
  }

  // Extrae solo dígitos de una trama
  String extractDigits(const String &frame) {
    String digits = "";
    for (size_t i = 0; i < frame.length(); i++) {
      if (frame[i] >= '0' && frame[i] <= '9') {
        digits += frame[i];
      }
    }
    return digits;
  }

  // API: Consulta precios actuales del cartel (POST /consultar)
  void handleConsultar() {
    lastActivityTime = millis(); // Registrar actividad HTTP
    bool success = false;
    String message = "";

    if (rs485Manager->sendCommand(Config::FUNC_GETD, "")) {
      delay(200);
      String response = rs485Manager->readResponse(500);

      if (response.length() > 0) {
        priceManager->parseFrame(response);
        success = true;
        message = "Consulta exitosa: " + response;
      } else {
        message = "No se recibió respuesta";
      }
    } else {
      message = "Error al enviar comando";
    }

    JsonDocument doc;
    doc["status"] = success ? "success" : "error";
    doc["message"] = message;
    doc["trama"] = priceManager->getLastRawFrame();

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(success ? 200 : 500, "application/json", jsonResponse);
  }

  // API: Test de comunicación RS-485 (GET /test)
  void handleTest() {
    lastActivityTime = millis(); // Registrar actividad HTTP
    JsonDocument doc;

    if (rs485Manager->sendCommand(Config::FUNC_GETD, "")) {
      delay(200);
      String response = rs485Manager->readResponse(500);

      doc["test"] = "comunicacion_rs485";
      doc["comando_enviado"] = "GETD";
      doc["respuesta_trama"] = response;
      doc["respuesta_dígitos"] = extractDigits(response);
      doc["longitud_trama"] = response.length();
      doc["status"] =
          response.length() > 0 ? "respuesta_recibida" : "sin_respuesta";
      doc["bcc_valido"] = response.length() > 0;

      String jsonResponse;
      serializeJson(doc, jsonResponse);
      server.send(200, "application/json", jsonResponse);
    } else {
      doc["status"] = "error";
      doc["message"] = "Error al enviar comando";

      String jsonResponse;
      serializeJson(doc, jsonResponse);
      server.send(500, "application/json", jsonResponse);
    }
  }

  // API: Obtiene etiquetas actuales (GET /labelproductos)
  void handleGetLabels() {
    lastActivityTime = millis(); // Registrar actividad HTTP
    JsonDocument doc;

    String labelsString = "";
    for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
      labelsString += priceManager->getLabel(i);
      if (i < Config::MAX_PRICE_DISPLAYS - 1)
        labelsString += ";";
    }

    doc["labels"] = labelsString;
    doc["count"] = Config::MAX_PRICE_DISPLAYS;

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
  }

  // --- API: Actualiza etiquetas (POST) - SOPORTA ID, AUTO y NOMBRE ---
  void handlePostLabels() {
    lastActivityTime = millis(); // Registrar actividad HTTP
    if (!server.hasArg("plain")) {
      sendJsonError(400, "No data");
      return;
    }

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, server.arg("plain"));
    if (error || !doc["labelproductos"].is<String>()) {
      sendJsonError(400, "Invalid JSON or missing 'labelproductos'");
      return;
    }

    String labelsString = doc["labelproductos"].as<String>();

    // Cargar configuración actual de routing
    PriceRouting::LineRoute routes[5];
    priceRouting.loadAllRoutes(routes);

    // Recargar cartelLines desde ConfigManager (para mantener sincronía)
    configManager.loadAllCartelLines(cartelLines);

    bool anyChange = false;
    int startIdx = 0;
    int endIdx;

    for (int i = 0; i < 5; i++) {
      endIdx = labelsString.indexOf(":;", startIdx);
      if (endIdx == -1) {
        endIdx = labelsString.length();
      }
      String segment = labelsString.substring(startIdx, endIdx);
      segment.trim(); // eliminar espacios en blanco

      // Valores por defecto (si no se especifican en el segmento)
      int voxProduct = -1;
      int autoUpdateFlag = -1; // -1 = no especificado
      String productName = segment;

      // Buscar el primer '~'
      int firstTilde = segment.indexOf('~');
      if (firstTilde != -1) {
        // Extraer parte antes del primer '~'
        String idPart = segment.substring(0, firstTilde);
        // El resto después del primer '~'
        String rest = segment.substring(firstTilde + 1);

        // Buscar el segundo '~' (puede no existir)
        int secondTilde = rest.indexOf('~');
        if (secondTilde != -1) {
          // Formato: ID~AUTO~NOMBRE
          String autoPart = rest.substring(0, secondTilde);
          productName = rest.substring(secondTilde + 1);

          // ID "00" = desactivar línea (Producto VOX "Ninguno", como /voxconfig)
          if (idPart.length() > 0) {
            if (idPart == "00") {
              voxProduct = 0;
              Serial.printf(
                  "[LABELS] L%d: ID 00 → voxProduct 0 (Ninguno / línea oculta)\n",
                  i + 1);
            } else {
              const int idInt = idPart.toInt();
              if (idInt >= 1 && idInt <= 9) {
                voxProduct = idInt;
              } else {
                Serial.printf("[LABELS] ID inválido en segmento %d: '%s'\n", i,
                              idPart.c_str());
              }
            }
          }
          // Convertir autoPart a entero (0, 1 o 2)
          if (autoPart.length() > 0) {
            int autoInt = autoPart.toInt();
            if (autoInt == 0 || autoInt == 1 || autoInt == 2) {
              autoUpdateFlag = autoInt;
            } else {
              Serial.printf(
                  "[LABELS] autoUpdate inválido en segmento %d: '%s'\n", i,
                  autoPart.c_str());
            }
          }
        } else {
          // Formato antiguo: ID~NOMBRE (sin autoUpdate)
          productName = rest;
          if (idPart.length() > 0) {
            if (idPart == "00") {
              voxProduct = 0;
              Serial.printf(
                  "[LABELS] L%d: ID 00 → voxProduct 0 (Ninguno / línea oculta)\n",
                  i + 1);
            } else {
              const int idInt = idPart.toInt();
              if (idInt >= 1 && idInt <= 9) {
                voxProduct = idInt;
              } else {
                Serial.printf("[LABELS] ID inválido en segmento %d: '%s'\n", i,
                              idPart.c_str());
              }
            }
          }
          // No se especificó autoUpdate, mantener el valor actual
        }
      }
      // Si no hay '~', solo se actualiza el nombre (sin cambiar voxProduct ni
      // autoUpdate)

      // Comparar y actualizar displayName
      if (routes[i].displayName != productName) {
        routes[i].displayName = productName;
        anyChange = true;
        Serial.printf("[LABELS] L%d displayName actualizado: '%s'\n", i,
                      productName.c_str());
      }

      // Actualizar voxProduct si se especificó (incluye 0 = Ninguno)
      if (voxProduct != -1 && routes[i].voxProduct != voxProduct) {
        routes[i].voxProduct = voxProduct;
        anyChange = true;
        Serial.printf("[LABELS] L%d voxProduct actualizado: %d\n", i + 1,
                      voxProduct);
      }

      // ===== NUEVO: Si autoUpdateFlag == 2, actualizar precio desde BD sin
      // cambiar autoUpdate =====
      if (autoUpdateFlag == 2) {
        Serial.printf("[LABELS] L%d recibió auto=2 → forzando actualización de "
                      "precio desde BD\n",
                      i);

        // 1. Conectar a la base de datos CARTELES si no está conectada
        if (!cartelesConn.connected()) {
          Serial.println("[SYNC] Conectando a servicio remoto...");
          if (cartelesConn.connectNonBlocking(
                  cartelesHost, Config::MYSQL_SERVER_PORT,
                  (char *)userCart.c_str(),
                  (char *)passCart.c_str()) != RESULT_FAIL) {
            unsigned long start = millis();
            while (!cartelesConn.connected() && (millis() - start < 5000))
              delay(10);
          }
          if (!cartelesConn.connected()) {
            Serial.println(
                "[SYNC] No se pudo conectar al servicio remoto para actualizar");
            // Continuar con el resto del procesamiento (no abortar)
          } else {
            Serial.println("[SYNC] Conexión remota establecida");
          }
        }

        if (cartelesConn.connected()) {
          // 2. Consultar el precio de la línea i+1
          String colName = "precio" + String(i + 1);
          String query = "SELECT " + colName +
                         " FROM CARTELES.Cartel WHERE MAC = '" + sMac + "'";
          ESP32_MySQL_Query q(&cartelesConn);
          if (q.execute(query.c_str())) {
            column_names *cols = q.get_columns();
            if (cols) {
              row_values *row = q.get_next_row();
              if (row && row->values[0]) {
                float dbPrice = atof(row->values[0]);
                float currentPrice = priceManager->getPriceValue(i);

                // Comparar con tolerancia
                if (fabs(dbPrice - currentPrice) >= 0.001) {
                  // Obtener posición decimal para esta línea
                  int decimalPos = routes[i].decimalPos;
                  int decimalPlaces = 4 - decimalPos;
                  if (decimalPlaces < 0)
                    decimalPlaces = 0;

                  // Convertir precio de BD a cadena de 4 dígitos
                  char buffer[16];
                  snprintf(buffer, sizeof(buffer), "%.*f", decimalPlaces,
                           dbPrice);
                  String priceStr = String(buffer);
                  String digits;
                  for (int j = 0; j < priceStr.length(); j++) {
                    if (priceStr[j] != '.')
                      digits += priceStr[j];
                  }
                  while (digits.length() < 4)
                    digits = String("O") + digits;
                  if (digits.length() > 4)
                    digits = digits.substring(0, 4);

                  // Construir nuevo string de 20 dígitos
                  String oldDigits = priceManager->getAllDigits();
                  int start = i * 4;
                  String newDigits = oldDigits.substring(0, start) + digits +
                                     oldDigits.substring(start + 4);

                  Serial.printf(
                      "[SYNC] L%d: cambio remoto detectado [valores ocultos]\n",
                      i + 1);

                  // Actualizar PriceManager
                  if (priceManager->updateAllFromString(newDigits)) {
                    // Enviar al cartel por RS-485
                    if (rs485Manager->sendCommand(Config::FUNC_WRITE,
                                                  newDigits)) {
                      delay(200);
                      if (rs485Manager->sendCommand(Config::FUNC_GETD, "")) {
                        delay(200);
                        String response = rs485Manager->readResponse(500);
                        if (response.length() > 0) {
                          priceManager->parseFrame(response);
                          Serial.println(
                              "[SYNC] Precio actualizado en el cartel");
                        } else {
                          Serial.println(
                              "[SYNC] No se recibió confirmación del cartel");
                        }
                      }
                    } else {
                      Serial.println("[SYNC] Error al enviar WRITE");
                    }

                    // Registrar cambio en la base de datos CARTELES.Registro
                    logPriceChangeToCartelesDB(
                        i, priceManager->getFormattedPrice(i));
                    Serial.printf(
                        "[SYNC] Cambio registrado remotamente: Línea %d\n",
                        i + 1);

                    // Guardar en ConfigManager (solo dígitos)
                    ConfigManager::CartelLineConfig line =
                        configManager.loadCartelLine(i);
                    line.precioN1 = digits;
                    configManager.saveCartelLine(i, line);
                    configManager.loadAllCartelLines(
                        cartelLines); // actualizar array local
                  } else {
                    Serial.println("[SYNC] Error al actualizar PriceManager");
                  }
                } else {
                  Serial.printf(
                      "[SYNC] L%d: Precio ya coincide con dato remoto\n", i + 1);
                }
              } else {
                Serial.printf("[SYNC] No se encontró dato remoto para línea %d\n",
                              i + 1);
              }
            } else {
              Serial.println("[SYNC] Error al obtener columnas");
            }
          } else {
            Serial.println("[SYNC] Error al ejecutar consulta de precio");
          }
        }
      }
      // Si autoUpdateFlag es 0 o 1, actualizar autoUpdate normalmente
      else if (autoUpdateFlag != -1 &&
               routes[i].autoUpdate != (autoUpdateFlag == 1)) {
        routes[i].autoUpdate = (autoUpdateFlag == 1);
        anyChange = true;
        Serial.printf("[LABELS] L%d autoUpdate actualizado: %d\n", i,
                      autoUpdateFlag);
      }

      // Actualizar ConfigManager (solo el nombre, sin ID ni auto)
      ConfigManager::CartelLineConfig line = configManager.loadCartelLine(i);
      if (line.producto != productName) {
        line.producto = productName;
        configManager.saveCartelLine(i, line);
        cartelLines[i].producto = productName;
      }

      // Actualizar PriceManager con el nuevo nombre
      priceManager->setLabel(i, productName);

      startIdx = endIdx + 2;
      if (startIdx >= labelsString.length())
        break;
    }

    if (anyChange) {
      priceRouting.saveAllRoutes(routes);
      Serial.println("[LABELS] Configuración de routing guardada");
    }

    sendJsonSuccess("Labels actualizados correctamente.");
  }

  // API: Actualiza configuración (autoRefresh, etc.) - POST /update
  void handleUpdateConfig() {
    lastActivityTime = millis(); // Registrar actividad HTTP
    if (!server.hasArg("plain")) {
      sendJsonError(400, "No se recibieron datos");
      return;
    }

    String body = server.arg("plain");
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, body);

    if (error) {
      sendJsonError(400, "JSON inválido");
      return;
    }

    if (doc["autoRefresh"].is<bool>()) {
      autoRefreshEnabled = doc["autoRefresh"].as<bool>();
    }

    JsonDocument responseDoc;
    responseDoc["status"] = "success";
    responseDoc["message"] = "Configuración actualizada";
    responseDoc["autoRefresh"] = autoRefreshEnabled;

    String jsonResponse;
    serializeJson(responseDoc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
  }

  // ===== NUEVO: Manejar guardado de IP estática desde OTA =====
  void handleSetStaticIP() {
    lastActivityTime = millis();
    if (!checkOtaPanelAuth()) {
      server.send(403, "application/json",
                  "{\"status\":\"error\",\"message\":\"Acción requiere clave OTA\"}");
      return;
    }
    if (!server.hasArg("plain")) {
      server.send(400, "text/plain", "No data");
      return;
    }

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, server.arg("plain"));
    if (error) {
      server.send(400, "text/plain", "Invalid JSON");
      return;
    }

    String ip = doc["ip"] | "";
    String netmask = doc["netmask"] | "";
    String gateway = doc["gateway"] | "";
    String dns = doc["dns"] | "";

    // Si los campos están vacíos o se envía "dhcp", borrar la configuración
    // estática
    String ipMode = ip;
    ipMode.toLowerCase();
    if (ip.isEmpty() || ipMode == "dhcp") {
      Preferences staticPrefs;
      staticPrefs.begin("static_ip", false);
      staticPrefs.clear();
      staticPrefs.end();
      server.send(200, "application/json",
                  "{\"status\":\"success\",\"message\":\"IP estática borrada, "
                  "usando DHCP. Reiniciando...\",\"redirect_url\":\"/\","
                  "\"reboot_ms\":5000}");
      delay(1000);
      ESP.restart();
      return;
    }

    // Validar formato IP (simple)
    IPAddress testIP, testMask, testGW, testDNS;
    if (!testIP.fromString(ip) || !testMask.fromString(netmask) ||
        !testGW.fromString(gateway)) {
      server.send(
          400, "application/json",
          "{\"status\":\"error\",\"message\":\"Formato de IP inválido\"}");
      return;
    }
    if (!dns.isEmpty() && !testDNS.fromString(dns)) {
      server.send(
          400, "application/json",
          "{\"status\":\"error\",\"message\":\"Formato de DNS inválido\"}");
      return;
    }

    // Sumar 1 al último octeto de la IP antes de guardar
    testIP[3] = testIP[3] + 1;
    // Normalizar IP a formato canónico y guardar
    ip = testIP.toString();
    netmask = testMask.toString();
    gateway = testGW.toString();
    if (!dns.isEmpty())
      dns = testDNS.toString();
    Preferences staticPrefs;
    staticPrefs.begin("static_ip", false);
    staticPrefs.putString("ip", ip);
    staticPrefs.putString("netmask", netmask);
    staticPrefs.putString("gateway", gateway);
    if (!dns.isEmpty())
      staticPrefs.putString("dns", dns);
    else
      staticPrefs.putString("dns", "8.8.8.8");
    staticPrefs.end();
    Serial.printf("[STATIC_IP] Guardado: ip=%s gw=%s mask=%s dns=%s\n",
                  ip.c_str(), gateway.c_str(), netmask.c_str(), dns.c_str());

    String response;
    response.reserve(180);
    response = "{\"status\":\"success\",\"message\":\"Configuración IP "
               "estática guardada. Reiniciando...\",\"redirect_url\":\"http://";
    response += ip;
    response += "/\",\"reboot_ms\":5000}";
    server.send(200, "application/json", response);
    delay(1000);
    ESP.restart();
  }

  // Página del panel OTA (interfaz HTML)
  void handleOTAPage() {
    lastActivityTime = millis();

    const bool authenticated = acceptOtaPasswordSubmission();

    if (!authenticated) {
        String html = "<!DOCTYPE html><html lang='es'><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width, initial-scale=1.0'><title>Acceso Restringido</title>";
        html += "<style>body{background:#0b1120;color:#f8fafc;font-family:sans-serif;display:flex;justify-content:center;align-items:center;height:100vh;margin:0;}";
        html += ".card{background:#0f172a;padding:30px;border-radius:12px;border:1px solid #1e293b;text-align:center;width:90%;max-width:320px;}";
        html += "input{width:100%;padding:12px;margin:20px 0;background:#000;border:1px solid #38bdf8;color:white;border-radius:6px;box-sizing:border-box;font-size:16px;}";
        html += "button{width:100%;padding:12px;background:rgba(56,189,248,0.1);color:#38bdf8;border:1px solid #38bdf8;border-radius:6px;cursor:pointer;font-weight:bold;font-size:16px;}";
        html += "h2{margin-top:0;color:#38bdf8;}";
        html += "</style></head><body><div class='card'><h2>Acceso Restringido</h2>";
        html += "<p style='color:#94a3b8;font-size:14px;margin-bottom:5px;'>Por favor, ingrese la contraseña</p>";
        if (server.hasArg("pass")) html += "<p style='color:#ef4444;font-size:14px;margin:0;'>Contraseña incorrecta</p>";
        html += "<form method='POST'><input type='password' name='pass' placeholder='Contraseña' autofocus required><button type='submit'>Ingresar</button></form>";
        html += "<a href='/' style='color:#94a3b8;font-size:14px;margin-top:20px;display:inline-block;text-decoration:none;'>&larr; Volver al Inicio</a>";
        html += "</div></body></html>";
        server.send(200, "text/html", html);
        return;
    }

    String currentIP = WiFi.localIP().toString();
    String currentNetmask = WiFi.subnetMask().toString();
    String currentGateway = WiFi.gatewayIP().toString();
    String currentDNS = WiFi.dnsIP().toString();
    Preferences staticPrefs;
    staticPrefs.begin("static_ip", true);
    String configuredIP = staticPrefs.getString("ip", "");
    String configuredNetmask = staticPrefs.getString("netmask", currentNetmask);
    String configuredGateway = staticPrefs.getString("gateway", currentGateway);
    String configuredDNS = staticPrefs.getString("dns", currentDNS);
    staticPrefs.end();
    
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "text/html", "");

    String html = "<!DOCTYPE html><html lang='es'><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width, initial-scale=1.0'><title>Panel OTA - WFT-02</title>";
    
    // Inject the same CSS as Cartel
    html += "<style>@import url('https://fonts.googleapis.com/css2?family=Inter:wght@400;600;700;800&display=swap');";
    html += ":root { --bg-dark: #0b1120; --bg-card: #0f172a; --border-color: #1e293b; --text-main: #f8fafc; --text-muted: #94a3b8; --accent-blue: #38bdf8; --success: #10b981; --warning: #f59e0b; --danger: #ef4444; }";
    html += "* { box-sizing: border-box; margin: 0; padding: 0; font-family: 'Inter', sans-serif; }";
    html += "body { background: var(--bg-dark); color: var(--text-main); padding: 15px; }";
    html += ".container { max-width: 900px; margin: 0 auto; }";
    html += ".header { display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 15px; margin-bottom: 25px; padding: 15px 20px; background: var(--bg-card); border-radius: 12px; border: 1px solid var(--border-color); }";
    html += ".header h1 { font-size: 22px; font-weight: 800; letter-spacing: 1px; margin:0; }";
    html += ".header p { color: var(--text-muted); font-size: 14px; margin-top: 5px; }";
    html += ".card { background: var(--bg-card); border: 1px solid var(--border-color); border-radius: 12px; padding: 20px; margin-bottom: 20px; }";
    html += ".card-title { color: var(--accent-blue); font-size: 16px; font-weight: 700; margin-bottom: 20px; padding-bottom: 10px; border-bottom: 1px solid var(--border-color); }";
    html += ".btn { background: transparent; border: 1px solid var(--border-color); color: var(--text-muted); padding: 10px 20px; border-radius: 8px; cursor: pointer; font-size: 14px; font-weight: 600; text-decoration: none; display: inline-block; text-align: center; width: 100%; transition: all 0.2s; }";
    html += ".btn:hover { background: var(--border-color); color: white; border-color: var(--text-muted); }";
    html += ".btn-success { background: rgba(16, 185, 129, 0.1); border-color: var(--success); color: var(--success); }";
    html += ".btn-success:hover { background: var(--success); color: white; }";
    html += ".btn-danger { background: rgba(239, 68, 68, 0.1); border-color: var(--danger); color: var(--danger); }";
    html += ".btn-danger:hover { background: var(--danger); color: white; }";
    html += ".btn-warning { background: rgba(245, 158, 11, 0.1); border-color: var(--warning); color: var(--warning); }";
    html += ".btn-warning:hover { background: var(--warning); color: white; }";
    html += ".form-group { margin-bottom: 15px; }";
    html += ".form-group label { display: block; color: var(--text-muted); margin-bottom: 8px; font-size: 14px; }";
    html += ".form-group input { width: 100%; padding: 10px; background: #000; border: 1px solid var(--border-color); color: white; border-radius: 6px; }";
    html += ".form-group input:focus { border-color: var(--accent-blue); outline: none; }";
    html += ".grid-2 { display: grid; grid-template-columns: 1fr 1fr; gap: 20px; }";
    html += "@media (max-width: 600px) { .grid-2 { grid-template-columns: 1fr; } }";
    html += ".file-upload { padding: 40px 20px; border: 2px dashed var(--border-color); border-radius: 8px; text-align: center; cursor: pointer; color: var(--text-muted); transition: all 0.2s; margin-bottom: 15px; }";
    html += ".file-upload:hover { border-color: var(--accent-blue); color: var(--accent-blue); }";
    html += ".status { padding: 12px; border-radius: 6px; margin: 15px 0; font-weight: 600; text-align: center; display: none; }";
    html += ".success { background: rgba(16, 185, 129, 0.2); color: var(--success); border: 1px solid var(--success); }";
    html += ".error { background: rgba(239, 68, 68, 0.2); color: var(--danger); border: 1px solid var(--danger); }";
    html += "</style>";
    server.sendContent(html);
    
    html = "</head><body><div class='container'>";
    html += "<div class='header'><div><h1>Panel de Configuración Avanzada</h1><p>WFT-02 - Acceso Administrativo</p></div>";
    html += "<a href='/' class='btn' style='width: auto;'>Volver al Dashboard</a></div>";
    
    html += "<div class='grid-2'>";
    
    // Firmware Update Card
    html += "<div class='card'>";
    html += "<div class='card-title'>Actualización de Firmware (OTA)</div>";
    html += "<div class='file-upload' onclick=\"document.getElementById('firmwareFile').click()\">";
    html += "<strong style='font-size: 16px; color: var(--text-main);'>📁 Seleccionar archivo .bin</strong><br>";
    html += "<span style='font-size: 13px; margin-top: 10px; display: block;'>Haga clic para seleccionar el nuevo firmware</span></div>";
    html += "<input type='file' id='firmwareFile' accept='.bin' style='display: none;' onchange='handleFileSelect()'>";
    html += "<div id='fileMessage' class='status'></div>";
    html += "<button class='btn btn-success' id='updateButton' style='display: none;' onclick='startOTAUpdate()'>Iniciar Actualización</button>";
    html += "<div id='progressContainer' style='display: none; margin-top: 15px; background: #000; height: 20px; border-radius: 10px; overflow: hidden;'><div id='progressBar' style='height: 100%; width: 0%; background: var(--success); text-align: center; color: #fff; font-size: 12px; line-height: 20px;'>0%</div></div>";
    html += "</div>";
    server.sendContent(html);
    
    // IP Static Card
    html = "<div class='card'>";
    html += "<div class='card-title'>Configuración de Red (IP Fija)</div>";
    html += "<div class='form-group'><label>Dirección IP (vacío para DHCP)</label><input type='text' id='staticIp' value='" + configuredIP + "' placeholder='Ej: 192.168.1.100'></div>";
    html += "<div class='form-group'><label>Máscara de Subred</label><input type='text' id='staticNetmask' value='" + configuredNetmask + "' placeholder='Ej: 255.255.255.0'></div>";
    html += "<div class='form-group'><label>Puerta de Enlace (Gateway)</label><input type='text' id='staticGateway' value='" + configuredGateway + "' placeholder='Ej: 192.168.1.1'></div>";
    html += "<div class='form-group'><label>Servidor DNS</label><input type='text' id='staticDns' value='" + configuredDNS + "' placeholder='Ej: 8.8.8.8'></div>";
    html += "<div style='display: flex; gap: 10px;'>";
    html += "<button class='btn btn-success' onclick='saveStaticIP()'>Guardar Red</button>";
    html += "<button class='btn' onclick='resetToDHCP()'>Usar DHCP</button>";
    html += "</div>";
    html += "<div id='ipMessage' class='status'></div>";
    html += "</div>";
    server.sendContent(html);
    
    html = "</div>"; // End grid-2
    
    // System Actions Card
    html += "<div class='card' style='margin-top: 20px;'>";
    html += "<div class='card-title'>Acciones del Sistema</div>";
    html += "<div class='grid-2' style='gap: 15px;'>";
    html += "<button class='btn btn-warning' onclick='restartDevice()'>Reiniciar Dispositivo</button>";
    html += "<button class='btn btn-danger' onclick='factoryReset()'>Restaurar de Fábrica</button>";
    html += "</div>";
    html += "<div id='adminMessage' class='status'></div>";
    html += "</div>";
    
    // Scripts
    html += "<script>";
    html += "function handleFileSelect() { const file = document.getElementById('firmwareFile').files[0]; const msgDiv = document.getElementById('fileMessage'); const btn = document.getElementById('updateButton'); if (file) { if (!file.name.endsWith('.bin')) { msgDiv.textContent = '❌ Error: Debe ser un archivo .bin'; msgDiv.className = 'status error'; msgDiv.style.display = 'block'; btn.style.display = 'none'; return; } msgDiv.textContent = '✅ Archivo seleccionado: ' + file.name + ' (' + (file.size/1024).toFixed(1) + ' KB)'; msgDiv.className = 'status info'; msgDiv.style.display = 'block'; btn.style.display = 'block'; } }";
    html += "function startOTAUpdate() { const file = document.getElementById('firmwareFile').files[0]; if (!file) return; const btn = document.getElementById('updateButton'); btn.disabled = true; btn.textContent = 'Actualizando... no desconecte la energía'; document.getElementById('progressContainer').style.display = 'block'; const xhr = new XMLHttpRequest(); xhr.upload.addEventListener('progress', function(e) { if (e.lengthComputable) { const pct = Math.round((e.loaded / e.total) * 100); document.getElementById('progressBar').style.width = pct + '%'; document.getElementById('progressBar').textContent = pct + '%'; } }, false); xhr.addEventListener('load', function(e) { if (xhr.status == 200) { document.getElementById('fileMessage').textContent = '✅ ' + xhr.responseText + '. Reiniciando...'; document.getElementById('fileMessage').className = 'status success'; setTimeout(() => { window.location.href = '/'; }, 10000); } else { document.getElementById('fileMessage').textContent = '❌ Error: ' + xhr.responseText; document.getElementById('fileMessage').className = 'status error'; btn.disabled = false; btn.textContent = 'Reintentar'; } }, false); xhr.addEventListener('error', function() { document.getElementById('fileMessage').textContent = '❌ Error de conexión'; document.getElementById('fileMessage').className = 'status error'; btn.disabled = false; btn.textContent = 'Reintentar'; }); xhr.open('POST', '/ota/update', true); xhr.setRequestHeader('Content-Type', 'application/octet-stream'); xhr.send(file); }";
    html += "function showNetworkProgress(message, redirectUrl, rebootMs) { const msgDiv = document.getElementById('ipMessage'); const duration = rebootMs || 5000; msgDiv.className = 'status success'; msgDiv.style.display = 'block'; msgDiv.innerHTML = '<div style=\"margin-bottom:8px;\">' + message + '</div><div style=\"height:14px;background:#000;border:1px solid var(--border-color);border-radius:8px;overflow:hidden;\"><div id=\"networkProgressBar\" style=\"height:100%;width:0%;background:var(--success);transition:width .05s linear;\"></div></div><div id=\"networkProgressText\" style=\"font-size:12px;margin-top:6px;color:var(--text-muted);\">0%</div>'; const bar = document.getElementById('networkProgressBar'); const txt = document.getElementById('networkProgressText'); const start = Date.now(); const timer = setInterval(()=>{ const pct = Math.min(100, Math.round(((Date.now() - start) / duration) * 100)); bar.style.width = pct + '%'; txt.textContent = pct + '%'; if (pct >= 100) { clearInterval(timer); window.location.href = redirectUrl || '/'; } }, 50); }";
    html += "function postNetworkConfig(payload) { const msgDiv = document.getElementById('ipMessage'); fetch('/ota/setstaticip', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(payload) }).then(r=>r.json()).then(d=>{ if (d.status === 'success') { showNetworkProgress(d.message, d.redirect_url, d.reboot_ms); return; } msgDiv.textContent = d.message || 'Error al guardar la configuración'; msgDiv.className = 'status error'; msgDiv.style.display='block'; }).catch(err=>{ msgDiv.textContent='Error: ' + err; msgDiv.className='status error'; msgDiv.style.display='block'; }); }";
    html += "function saveStaticIP() { const ip = document.getElementById('staticIp').value.trim(); const netmask = document.getElementById('staticNetmask').value.trim(); const gateway = document.getElementById('staticGateway').value.trim(); const dns = document.getElementById('staticDns').value.trim(); const msgDiv = document.getElementById('ipMessage'); if (ip === '' || ip.toLowerCase() === 'dhcp') { postNetworkConfig({ ip: 'dhcp' }); return; } if (!ip || !netmask || !gateway) { msgDiv.textContent='IP, máscara y gateway obligatorios'; msgDiv.className='status error'; msgDiv.style.display='block'; return; } postNetworkConfig({ ip, netmask, gateway, dns }); }";
    html += "function resetToDHCP() { document.getElementById('staticIp').value = ''; saveStaticIP(); }";
    html += "function restartDevice() { if (confirm('¿Reiniciar dispositivo?')) { fetch('/ota/restart').then(()=>{ document.getElementById('adminMessage').textContent='✅ Reiniciando...'; document.getElementById('adminMessage').className='status success'; document.getElementById('adminMessage').style.display='block'; setTimeout(()=>location.reload(),3000); }); } }";
    html += "function factoryReset() { if (confirm('⚠️ ¿Restaurar de fábrica? Esta acción es irreversible.')) { fetch('/ota/resetfactory').then(()=>{ document.getElementById('adminMessage').textContent='✅ Restaurando de fábrica...'; document.getElementById('adminMessage').className='status success'; document.getElementById('adminMessage').style.display='block'; }); } }";
    html += "</script>";
    html += "</div></body></html>";
    server.sendContent(html);
    server.sendContent("");
}

  // Página HTML mínima (mismo estilo que #adminMessage .status.success en /ota)
  static void appendOtaStatusPage(String &out, const char *title,
                                  const char *message) {
    out += F("<!DOCTYPE html><html lang='es'><head><meta charset='UTF-8'>");
    out += F("<meta name='viewport' content='width=device-width, initial-scale=1.0'><title>");
    out += title;
    out += F("</title><style>");
    out += F(":root{--bg:#0b1120;--card:#0f172a;--border:#1e293b;--ok:#10b981;--muted:#94a3b8;--txt:#f8fafc;}");
    out += F("*{box-sizing:border-box;margin:0;padding:0;font-family:system-ui,sans-serif;}");
    out += F("body{background:var(--bg);color:var(--txt);min-height:100vh;display:flex;align-items:center;justify-content:center;padding:20px;}");
    out += F(".card{background:var(--card);border:1px solid var(--border);border-radius:12px;padding:28px 24px;max-width:480px;width:100%;}");
    out += F(".status{display:flex;align-items:center;gap:14px;padding:14px 16px;border-radius:8px;");
    out += F("background:rgba(16,185,129,0.2);border:1px solid var(--ok);color:var(--ok);font-weight:600;font-size:16px;}");
    out += F(".icon{flex-shrink:0;width:28px;height:28px;background:var(--ok);color:#fff;border-radius:4px;");
    out += F("display:flex;align-items:center;justify-content:center;font-size:16px;line-height:1;}");
    out += F(".hint{margin-top:14px;color:var(--muted);font-size:13px;line-height:1.4;}");
    out += F(".prog-wrap{margin-top:18px;}");
    out += F(".prog-label{display:flex;justify-content:space-between;align-items:center;font-size:12px;color:var(--muted);margin-bottom:8px;}");
    out += F(".prog-track{height:12px;background:#020617;border-radius:8px;overflow:hidden;border:1px solid var(--border);}");
    out += F(".prog-fill{height:100%;width:0%;background:linear-gradient(90deg,var(--ok),#34d399);transition:width 0.05s linear;}");
    out += F("</style></head><body><div class='card'><div class='status'>");
    out += F("<span class='icon'>&#10003;</span><span>");
    out += message;
    out += F("</span></div><p class='hint'>");
    out += F("Espere; la p\u00e1gina puede dejar de responder moment\u00e1neamente.");
    out += F("</p><div class='prog-wrap'><div class='prog-label'><span id='ptxt'>");
    out += F("Tiempo estimado antes de reintentar la conexi\u00f3n</span><span id='ppct'>0%</span></div>");
    out += F("<div class='prog-track'><div id='pbar' class='prog-fill'></div></div></div>");
    out += F("<p id='poll' class='hint' style='display:none;margin-top:12px'>");
    out += F("Intentando volver a cargar la web en la misma direcci\u00f3n (");
    out += F("cada segundo, hasta ~2 minutos)...</p><script>");
    out += F("(function(){var o=window.location.origin;var bar=document.getElementById('pbar');");
    out += F("var pct=document.getElementById('ppct');var pollEl=document.getElementById('poll');");
    out += F("var t0=Date.now();var dur=10000;var tick=setInterval(function(){");
    out += F("var p=Math.min(1,(Date.now()-t0)/dur);bar.style.width=Math.round(p*100)+'%';");
    out += F("pct.textContent=Math.round(p*100)+'%';if(p>=1){clearInterval(tick);pollEl.style.display='block';");
    out += F("var tries=0;var mx=120;var id=setInterval(function(){tries++;if(tries>mx){clearInterval(id);return;}");
    out += F("fetch(o+'/',{cache:'no-store',method:'GET'}).then(function(r){");
    out += F("if(r&&r.ok){clearInterval(id);location.replace(o+'/');}}).catch(function(){});},1000);}},50);})();");
    out += F("</script></div></body></html>");
  }

  // API: Reinicia dispositivo (GET /ota/restart)
  void handleRestart() {
    lastActivityTime = millis(); // Registrar actividad HTTP
    if (!checkOtaPanelAuth()) {
      server.send(403, "text/plain", "Acción requiere clave OTA");
      return;
    }
    String html;
    html.reserve(5600);
    appendOtaStatusPage(html, "Reiniciando", "Reiniciando el dispositivo...");
    server.send(200, "text/html", html);
    delay(1000);
    ESP.restart();
  }

  // API: Restaura configuración de fábrica (GET /ota/resetfactory)
  void handleFactoryReset() {
    lastActivityTime = millis(); // Registrar actividad HTTP
    if (!checkOtaPanelAuth()) {
      server.send(403, "text/plain", "Acción requiere clave OTA");
      return;
    }
    String html;
    html.reserve(5600);
    appendOtaStatusPage(html, "Restaurando",
                        "Restaurando de f\u00e1brica...");
    server.send(200, "text/html", html);
    WiFiManager wm;
    wm.resetSettings(); // Borra credenciales WiFi guardadas
    clearStaticIpPreferences();
    clearWifiCredentials();
    requestWifiConfigPortalOnNextBoot();
    delay(1000);
    ESP.restart();
  }

  // --- Función para validar formato de precio (acepta decimales) ---
  bool isValidPriceFormat(const String &priceStr) {
    if (priceStr.length() == 0)
      return false;
    bool puntoEncontrado = false;
    int decimales = 0;
    for (int i = 0; i < priceStr.length(); i++) {
      char c = priceStr[i];
      if (isdigit(c)) {
        if (puntoEncontrado)
          decimales++;
        continue;
      } else if (c == '.' && !puntoEncontrado) {
        puntoEncontrado = true;
      } else {
        return false;
      }
    }
    // Permitir hasta 3 decimales
    if (decimales > 3)
      return false;
    return true;
  }
  // Valida que una cadena contenga solo dígitos
  bool isDigitString(const String &str) {
    if (str.length() == 0)
      return false;
    for (char c : str) {
      if (!isdigit(c))
        return false;
    }
    return true;
  }

  void handleVoxConfig() {
    lastActivityTime = millis();
    const bool authenticated = acceptOtaPasswordSubmission();
    
    if (!authenticated) {
        String html = "<!DOCTYPE html><html lang='es'><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width, initial-scale=1.0'><title>Acceso Restringido</title>";
        html += "<style>body{background:#0b1120;color:#f8fafc;font-family:sans-serif;display:flex;justify-content:center;align-items:center;height:100vh;margin:0;}";
        html += ".card{background:#0f172a;padding:30px;border-radius:12px;border:1px solid #1e293b;text-align:center;width:90%;max-width:320px;}";
        html += "input{width:100%;padding:12px;margin:20px 0;background:#000;border:1px solid #38bdf8;color:white;border-radius:6px;box-sizing:border-box;font-size:16px;}";
        html += "button{width:100%;padding:12px;background:rgba(56,189,248,0.1);color:#38bdf8;border:1px solid #38bdf8;border-radius:6px;cursor:pointer;font-weight:bold;font-size:16px;}";
        html += "h2{margin-top:0;color:#38bdf8;}";
        html += "</style></head><body><div class='card'><h2>Acceso Restringido</h2>";
        html += "<p style='color:#94a3b8;font-size:14px;margin-bottom:5px;'>Por favor, ingrese la contraseña</p>";
        if (server.hasArg("pass")) html += "<p style='color:#ef4444;font-size:14px;margin:0;'>Contraseña incorrecta</p>";
        html += "<form method='POST'><input type='password' name='pass' placeholder='Contraseña' autofocus required><button type='submit'>Ingresar</button></form>";
        html += "<a href='/' style='color:#94a3b8;font-size:14px;margin-top:20px;display:inline-block;text-decoration:none;'>&larr; Volver al Inicio</a>";
        html += "</div></body></html>";
        server.send(200, "text/html", html);
        return;
    }
    PriceRouting::LineRoute routes[5];
    priceRouting.loadAllRoutes(routes);

    Preferences milesPrefs;
    milesPrefs.begin("miles", true);
    for (int i = 0; i < 5; i++) {
      char key[8];
      snprintf(key, sizeof(key), "miles%d", i);
      if (milesPrefs.isKey(key)) {
        routes[i].thousandSep = milesPrefs.getBool(key, false);
      }
    }
    milesPrefs.end();

    String currentPrices[5];
    for (int i = 0; i < 5; i++) {
      currentPrices[i] = priceManager->getDisplayPrice(i);
      if (currentPrices[i].startsWith("$")) {
        currentPrices[i] = currentPrices[i].substring(1);
      }
    }

    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "text/html", "");
    server.sendContent_P(HTML_CHUNK_0);

    String rows = "";
    rows.reserve(6000);

    for (int i = 0; i < 5; i++) {
      String checked = routes[i].autoUpdate ? "checked" : "";
      String rowClass = routes[i].autoUpdate ? "" : "class='manual-row'";
      String milesChecked = routes[i].thousandSep ? "checked" : "";

      String internalSrc = routes[i].manualPrice.length() >= 4
                               ? routes[i].manualPrice
                               : priceManager->getInternalDigitsRaw(i);
      String userDisplay = internalToVoxConfigEditField(internalSrc);
      if (userDisplay.isEmpty()) {
        String fallback = priceManager->getInternalDigitsRaw(i);
        userDisplay = internalToVoxConfigEditField(fallback);
      }
      if (userDisplay.isEmpty()) {
        userDisplay = currentPrices[i];
      }

      rows += "<tr id='row_" + String(i) + "' " + rowClass + ">";
      rows += "<td class='line-label-cell'><strong>Línea&nbsp;" + String(i + 1) +
              "</strong></td>";
      rows += "<td><input type='text' name='label_" + String(i) + "' value='" + routes[i].displayName + "' placeholder='Ej: Nafta Super'></td>";
      rows += "<td><select name='vox_" + String(i) + "'>";
      rows += "<option value='0' " + String(routes[i].voxProduct == 0 ? "selected" : "") + "> Ninguno (desactivado)</option>";
      
      for (int v = 1; v <= 9; v++) {
        String selected = (routes[i].voxProduct == v) ? "selected" : "";
        rows += "<option value='" + String(v) + "' " + selected + ">Producto VOX " + String(v) + "</option>";
      }
      rows += "</select></td>";
      
      rows += "<td style='text-align: center;'><input type='checkbox' name='auto_" + String(i) + "' value='1' " + checked + " onchange='toggleManualPrice(" + String(i) + ", this.checked)'></td>";
      rows += "<td><div style='display: flex; flex-wrap: wrap; align-items: center; gap: 5px;'>";
      rows += "<input type='text' id='price_" + String(i) + "' name='price_" + String(i) + "' value='" + userDisplay + "' class='price-input' " + (routes[i].autoUpdate ? "disabled" : "") + " placeholder='Ej: 1.234' onblur='validatePrice(this)'>";
      rows += "<label class='miles-label'><input type='checkbox' id='miles_" + String(i) + "' name='miles_" + String(i) + "' value='1' " + milesChecked + "> Miles</label>";
      rows += "</div>";
      rows += "<div class='current-price' style='font-size: 11px; color: var(--text-muted); margin-top: 4px;'> Precio actual en cartel: " + currentPrices[i] + "</div>";
      rows += "<div class='decimal-hint' style='font-size: 11px; color: var(--text-muted); margin-top: 2px;'>";
      if (routes[i].thousandSep) {
        rows += "El punto separa miles (ej: 1.234). Se mostrará con punto.";
      } else {
        rows += "Usa punto decimal libremente.";
      }
      rows += "</div></td></tr>";
    }

    server.sendContent(rows);
    server.sendContent_P(HTML_CHUNK_1);
    server.sendContent(""); // Chunk end
  }

  // --- Procesar formulario de configuración de productos VOX (POST)
  void handleVoxConfigPost() {
    // Si es un intento de login desde la página de contraseña
    if (server.hasArg("pass")) {
      handleVoxConfig();
      return;
    }

    if (!checkOtaPanelAuth()) {
      server.send(403, "text/plain", "Configuración VOX requiere clave");
      return;
    }

    // 1. Cargar rutas actuales
    PriceRouting::LineRoute routes[5];
    priceRouting.loadAllRoutes(routes);

    // 2. Cargar estado de thousandSep desde Preferences (para comparar cambios)
    Preferences milesPrefs;
    milesPrefs.begin("miles", true);
    for (int i = 0; i < 5; i++) {
      char key[8];
      snprintf(key, sizeof(key), "miles%d", i);
      if (milesPrefs.isKey(key)) {
        routes[i].thousandSep = milesPrefs.getBool(key, false);
      }
    }
    milesPrefs.end();

    bool anyRouteChanged = false;

    // --- PRIMERA PASADA: Leer y aplicar cambios de thousandSep (antes de
    // precios)
    bool milesChanges[5] = {false};
    for (int i = 0; i < 5; i++) {
      bool milesMode = server.hasArg("miles_" + String(i));
      if (routes[i].thousandSep != milesMode) {
        routes[i].thousandSep = milesMode;
        milesChanges[i] = true;
        anyRouteChanged = true;
      }
    }

    // Aplicar los cambios de thousandSep a PriceManager
    for (int i = 0; i < 5; i++) {
      if (milesChanges[i]) {
        priceManager->setThousandSep(i, routes[i].thousandSep);
      }
    }

    // --- SEGUNDA PASADA: Procesar nombre, producto VOX y precio manual
    for (int i = 0; i < 5; i++) {
      // Nombre del producto
      String labelKey = "label_" + String(i);
      if (server.hasArg(labelKey)) {
        String newLabel = server.arg(labelKey);
        if (routes[i].displayName != newLabel) {
          routes[i].displayName = newLabel;
          anyRouteChanged = true;
        }
      }

      // Producto VOX (ahora acepta 0)
      String voxKey = "vox_" + String(i);
      if (server.hasArg(voxKey)) {
        int voxProduct = server.arg(voxKey).toInt();
        if (voxProduct >= 0 && voxProduct <= 9 &&
            routes[i].voxProduct != voxProduct) {
          routes[i].voxProduct = voxProduct;
          anyRouteChanged = true;
        }
      }

      // Modo automático
      bool autoMode = server.hasArg("auto_" + String(i));
      if (routes[i].autoUpdate != autoMode) {
        routes[i].autoUpdate = autoMode;
        anyRouteChanged = true;
      }

      // Precio manual (solo si NO está en modo automático)
      if (!autoMode && server.hasArg("price_" + String(i))) {
        String rawPrice = server.arg("price_" + String(i));
        rawPrice.trim();
        String internal5 =
            userDisplayToPriceInternal(rawPrice, routes[i].thousandSep);
        if (routes[i].manualPrice != internal5) {
          routes[i].manualPrice = internal5;
          anyRouteChanged = true;

          // Actualizar PriceManager usando updateLine()
          if (!priceManager->updateLine(i, internal5)) {
            Serial.printf("[VOX] Error actualizando línea %d con precio %s\n",
                          i, internal5.c_str());
          } else {
            Serial.printf("[VOX] Línea %d actualizada a %s\n", i,
                          internal5.c_str());
          }
        }
      }
    }

    // 4. Persistir cambios en PriceRouting y Preferences
    if (anyRouteChanged) {
      priceRouting.saveAllRoutes(routes);
      Preferences writeMiles;
      writeMiles.begin("miles", false);
      for (int i = 0; i < 5; i++) {
        char key[8];
        snprintf(key, sizeof(key), "miles%d", i);
        writeMiles.putBool(key, routes[i].thousandSep);
      }
      writeMiles.end();
    }

    // 5. Redirigir al formulario
    server.sendHeader("Location", "/voxconfig", true);
    server.send(302, "text/plain", "Configuración guardada. Redirigiendo...");
  }

  // Maneja rutas no encontradas (404)
  void handleNotFound() {
    lastActivityTime = millis(); // Registrar actividad HTTP (por si se consulta
                                 // una ruta inválida)
    server.send(404, "text/plain", "404: Ruta no encontrada");
  }

  // Envía error en formato JSON
  void sendJsonError(int code, const String &message) {
    JsonDocument doc;
    doc["error"] = message;
    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(code, "application/json", jsonResponse);
  }

  // Envía respuesta exitosa en formato JSON
  void sendJsonSuccess(const String &message) {
    JsonDocument doc;
    doc["status"] = "success";
    doc["message"] = message;
    String jsonResponse;
    serializeJson(doc, jsonResponse);
    server.send(200, "application/json", jsonResponse);
  }

  // Parte dinámica del cartel (entre HTML_CHUNK_2 y HTML_CHUNK_3)
  String buildCartelDynamicHTML() {
    String html;
    html.reserve(4096);

    String wifiQuality = getWifiQualityString();
    String connStatus = rs485Manager->hasError() ? "Sí" : "No";
    String upTime = getUptimeString();
    
    // Header
    html += "<div class='header'>";
    html += "<h1>WFT-02</h1>";
    html += "<div class='badges'>";
    
    html += "<div class='badge'>";
    if (WiFi.RSSI() > -70) {
        html += "<div class='dot green'></div>";
    } else {
        html += "<div class='dot orange'></div>";
    }
    html += "WiFi: " + wifiQuality + " (" + String(WiFi.RSSI()) + "dBm)</div>";
    
    html += "<div class='badge'><div class='dot green'></div>UP: " + upTime + "</div>";
    
    html += "</div></div>"; // end header

    // Cargar rutas
    PriceRouting::LineRoute routes[5];
    priceRouting.loadAllRoutes(routes);

    // Cartel Card
    html += "<div class='card'>";
    html += "<div class='card-title'>Vista en Tiempo Real</div>";

    for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
      if (routes[i].voxProduct == 0) continue;

      html += "<div class='price-line' id='priceLine" + String(i + 1) + "'>";
      html += "<span class='price-label' id='labelLine" + String(i + 1) + "'>" +
              priceManager->getLabel(i) + "</span>";
              
      // Extract price string, ensure it has $ if not
      String priceStr = priceManager->getDisplayPrice(i);
      if (!priceStr.startsWith("$")) priceStr = "$" + priceStr;
      
      html += "<span class='price-value' id='valueLine" + String(i + 1) + "'>" + priceStr + "</span>";
      html += "</div>";
    }
    html += "</div>"; // end cartel card

        // Info del Dispositivo Card
    html += "<div class='card' style='margin-top: 20px;'>";
    html += "<div class='card-title'>Información del Dispositivo</div>";
    {
      String fw = escapeHtmlAttr(queryFirmwareVersionFromIOT());
      html += "<div class='stats-grid stats-grid-devices'>";
      html += "<div class='stat-box'><div class='stat-value-box'>" + sMac +
              "</div><div class='stat-label-box'>DIRECCIÓN MAC</div></div>";
      html += "<div class='stat-box'><div class='stat-value-box'>" + Serials +
              "</div><div class='stat-label-box'>NRO. DE SERIE</div></div>";
      html += "<div class='stat-box'><div class='stat-value-box'>" + fw +
              "</div><div class='stat-label-box'>VERSIÓN FIRMWARE</div></div>";
      html += "</div>";
    }
    html += "</div>";

    // Telemetría Card
    html += "<div class='card' style='margin-top: 20px;'>";
    html += "<div class='card-title'>Telemetría del Sistema</div>";
    html += "<div class='stats-grid stats-grid-telemetry'>";
    
    html += "<div class='stat-box'><div class='stat-value-box'>" +
            String(rs485Manager->getTxCount()) +
            "</div><div class='stat-label-box'>ENVIADOS CARTEL</div></div>";
    html += "<div class='stat-box'><div class='stat-value-box'>" +
            String(rs485Manager->getRxCount()) +
            "</div><div class='stat-label-box'>RECIBIDOS CARTEL</div></div>";
    html += "<div class='stat-box'><div class='stat-value-box'>" +
            String(rs485Manager->hasError() ? "Sí" : "No") +
            "</div><div class='stat-label-box'>ERROR RS485</div></div>";
    html += "<div class='stat-box'><div class='stat-value-box' style='color: var(--success);'>" +
            String(udpRxCount) +
            "</div><div class='stat-label-box'>UDP</div></div>";
    html += "<div class='stat-box'><div class='stat-value-box' style='color: var(--accent-blue);'>" +
            String(apiHitCount) +
            "</div><div class='stat-label-box'>API</div></div>";
    
    html += "</div>";
    
        // Trama Cruda Sutil
    html += "<div style='text-align: center; margin-top: 15px;'>";
    String lastFrame = priceManager->getLastRawFrame();
    if (lastFrame.length() == 0) lastFrame = "--";
    html += "<span id='tramaDebug' style='font-size: 11px; color: #334155; font-family: monospace;'>Debug Trama: " + lastFrame + "</span>";
    html += "</div>";

    
    html += "</div>"; // end telemetria card

    // Opciones Avanzadas Card
    html += "<div class='card'>";
    html += "<div class='card-title'>Opciones Avanzadas</div>";
    html += "<div class='btn-toolbar-row'>";
    html += "<button class='btn' style='border-color:#10b981; color:#10b981;' onclick='consultarPrecios()'>Consultar precios cartel</button>";
    html += "<a href='/ota' class='btn'>Actualización (OTA)</a>";
    html += "<a href='/voxconfig' class='btn'>Configuración VOX</a>";
    html += "<button class='btn' onclick='testComunicacion()'>Test RS485</button>";
    html += "<a href='/ota/restart' class='btn'>Reiniciar Dispositivo</a>";
    html += "</div>";
    
    html += "<div id='statusMessage' class='status'></div>";
    html += "</div>"; // end card

    return html;
  }

  

public:
  // Métodos de acceso para configuración
  bool isAutoRefreshEnabled() const { return autoRefreshEnabled; }
  void setAutoRefresh(bool enabled) { autoRefreshEnabled = enabled; }
};

#endif // WEBINTERFACEMANAGER_H
