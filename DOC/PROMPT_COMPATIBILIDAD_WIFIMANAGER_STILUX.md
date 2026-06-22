# Prompt De Compatibilidad WiFiManager Para Proyecto WFT-02

## Objetivo

Necesito adaptar otro proyecto ESP32/Arduino para que sea compatible con todas las funciones de `WiFiManager` que utiliza el firmware WFT-02.

El proyecto destino debe poder compilar y funcionar con el mismo patrón de uso de WiFiManager que este firmware, incluyendo:

- Portal cautivo WiFi.
- Reintento de conexión con credenciales guardadas.
- IP estática aplicada antes de conectar.
- Guardado de credenciales WiFi.
- Reset de credenciales WiFi desde reset de fábrica.
- Personalización del título del portal.
- Botón `Actualización (OTA)` dentro del portal cautivo.

## Contexto Del Firmware WFT-02

El firmware WFT-02 usa Arduino ESP32 y la librería:

```cpp
#include <WiFiManager.h>
```

La instancia principal vive en el controlador del sistema:

```cpp
WiFiManager wifiManager;
```

El flujo principal está en:

```text
SystemController::setupWiFi()
```

El portal OTA propio del firmware está en:

```text
/ota
```

## Variables Del Proyecto WFT-02 Que Deben Existir O Tener Equivalente

El proyecto destino debe tener variables equivalentes a estas:

```cpp
namespace Config {
  const char *const WIFI_AP_SSID = "WFT-02";
  const char *const WIFI_AP_PASSWORD = "adminwft";
  const char *const OTA_HOSTNAME = "WFT-02";
}
```

También debe tener equivalentes funcionales para:

```cpp
String myPass;
String getOTAPassword();
String getSHA256Hash(String input);
```

Si el proyecto destino no usa exactamente esos nombres, crear adaptadores o wrappers para mantener compatibilidad.

## API De WiFiManager Que Debe Ser Compatible

El proyecto destino debe soportar estas llamadas existentes del firmware WFT-02:

```cpp
wifiManager.getWiFiIsSaved();
wifiManager.setSTAStaticIPConfig(localIP, gateway, netmask, dns);
wifiManager.setDebugOutput(true);
wifiManager.setSaveConnect(true);
wifiManager.setConfigPortalTimeout(0);
wifiManager.setConnectTimeout(45);
wifiManager.setSaveConfigCallback(callback);
wifiManager.getWiFiSSID(false);
wifiManager.getWiFiPass(false);
wifiManager.autoConnect(Config::WIFI_AP_SSID, Config::WIFI_AP_PASSWORD);
wifiManager.startConfigPortal(Config::WIFI_AP_SSID, Config::WIFI_AP_PASSWORD);
```

También debe soportar el uso local para reset de fábrica:

```cpp
WiFiManager wm;
wm.resetSettings();
```

## Firma Esperada De Cada Función

Usar firmas compatibles con WiFiManager Arduino ESP32:

```cpp
bool getWiFiIsSaved();

void setSTAStaticIPConfig(IPAddress ip,
                          IPAddress gw,
                          IPAddress sn);

void setSTAStaticIPConfig(IPAddress ip,
                          IPAddress gw,
                          IPAddress sn,
                          IPAddress dns);

void setDebugOutput(bool debug);
void setSaveConnect(bool save);
void setConfigPortalTimeout(unsigned long seconds);
void setConnectTimeout(unsigned long seconds);
void setSaveConfigCallback(std::function<void()> callback);

String getWiFiSSID(bool persistent = false) const;
String getWiFiPass(bool persistent = false) const;

bool autoConnect(const char *apName,
                 const char *apPassword = nullptr);

bool startConfigPortal(const char *apName,
                       const char *apPassword = nullptr);

void resetSettings();
```

Si el proyecto destino usa otra implementación interna, debe respetar estas firmas públicas o proveer una clase adaptadora con estas mismas firmas.

## Comportamiento Esperado

### `getWiFiIsSaved()`

Debe devolver si WiFiManager considera que existen credenciales WiFi guardadas.

El firmware WFT-02 lo usa solo para diagnóstico serie:

```cpp
Serial.printf("[WiFi] WiFiManager NVS: %s\n",
              wifiManager.getWiFiIsSaved() ? "SI" : "NO");
```

### `setSTAStaticIPConfig(...)`

Debe configurar IP estática para la conexión STA antes de `autoConnect(...)` o `startConfigPortal(...)`.

El firmware WFT-02 ya llama previamente:

```cpp
WiFi.config(localIP, gateway, netmask, dns);
```

Pero también llama:

```cpp
wifiManager.setSTAStaticIPConfig(localIP, gateway, netmask, dns);
```

La implementación debe aceptar DNS como cuarto parámetro.

### `setDebugOutput(true)`

Debe habilitar logs internos de WiFiManager por `Serial`.

### `setSaveConnect(true)`

Debe mantener el comportamiento de guardar conexión/credenciales cuando corresponda.

### `setConfigPortalTimeout(0)`

Debe permitir portal sin timeout. En WFT-02, `0` significa portal indefinido.

### `setConnectTimeout(45)`

Debe limitar intentos de conexión a 45 segundos cuando WiFiManager intenta conectar.

### `setSaveConfigCallback(...)`

Debe aceptar un callback sin argumentos. WFT-02 lo usa para respaldar SSID/password en su propio namespace NVS:

```cpp
wifiManager.setSaveConfigCallback([this]() {
  String ssid = wifiManager.getWiFiSSID(false);
  String pass = wifiManager.getWiFiPass(false);
  if (ssid.length() == 0) {
    ssid = WiFi.SSID();
  }
  if (pass.length() == 0) {
    pass = WiFi.psk();
  }
  if (ssid.length() > 0) {
    saveWifiCredentials(ssid, pass);
  }
});
```

### `getWiFiSSID(false)` Y `getWiFiPass(false)`

Deben devolver SSID y password actuales disponibles desde WiFiManager.

Si no hay datos, pueden devolver `String("")`, porque WFT-02 usa fallback:

```cpp
WiFi.SSID();
WiFi.psk();
```

### `autoConnect(...)`

Debe intentar conectar con credenciales guardadas. Si no puede, debe abrir el portal cautivo con:

```cpp
Config::WIFI_AP_SSID
Config::WIFI_AP_PASSWORD
```

Debe devolver `true` si logra conectar y `false` si no.

### `startConfigPortal(...)`

Debe abrir portal cautivo manualmente con el mismo SSID/password. WFT-02 lo llama si `autoConnect(...)` no conecta y necesita reabrir el portal indefinidamente.

### `resetSettings()`

Debe borrar credenciales WiFi guardadas por WiFiManager.

WFT-02 lo usa en:

- Reset de fábrica desde `/ota/resetfactory`.
- Reset de fábrica por botón GPIO15 al inicio.

## Extensiones Requeridas Para El Portal WFT-02

Además de la API estándar, el proyecto destino debe soportar estas extensiones para ser compatible con el comportamiento pedido para WFT-02.

### Título Dinámico Del Portal

Agregar:

```cpp
void setPortalTitle(const String &title);
```

Uso esperado:

```cpp
wifiManager.setPortalTitle(Config::OTA_HOSTNAME);
```

Debe reemplazar cualquier título fijo como:

```text
MILENIUM
```

Si no se llama a `setPortalTitle(...)`, debe usarse un título por defecto para no romper otros proyectos.

### Botón OTA En Portal Cautivo

Agregar:

```cpp
void setOtaButton(const String &label, const String &url);
```

Uso esperado:

```cpp
wifiManager.setOtaButton("Actualización (OTA)", "/ota");
```

El botón debe renderizarse:

- Al final del formulario principal del portal WiFiManager.
- Debajo de `Sin AP establecido`.
- Con estilo visual coherente con `Configurar WiFi`.

El enlace debe ser relativo:

```html
<a href="/ota">Actualización (OTA)</a>
```

Así funciona tanto en:

```text
http://192.168.4.1/ota
```

como en cualquier IP local asignada.

## Credenciales Y Seguridad

No duplicar contraseñas dentro de WiFiManager.

El endpoint `/ota` del firmware WFT-02 ya valida credenciales con este criterio:

```cpp
myPass.isEmpty() ? String("admin") : myPass
```

y también acepta:

```cpp
getOTAPassword()
```

La cookie de sesión del firmware se llama:

```text
STILUX_AUTH
```

y usa:

```cpp
getSHA256Hash(password + "StiluxSalt2025")
```

La opción recomendada es que WiFiManager solo muestre el botón y navegue a `/ota`. El endpoint `/ota` debe seguir gestionando la autenticación.

No mover `myPass`, `getOTAPassword()` ni `getSHA256Hash(...)` dentro de WiFiManager.

## Integración Esperada En El Proyecto Destino

Antes de abrir el portal, configurar:

```cpp
wifiManager.setPortalTitle(Config::OTA_HOSTNAME);
wifiManager.setOtaButton("Actualización (OTA)", "/ota");
```

Ejemplo completo:

```cpp
wifiManager.setDebugOutput(true);
wifiManager.setSaveConnect(true);
wifiManager.setConfigPortalTimeout(0);
wifiManager.setConnectTimeout(45);
wifiManager.setPortalTitle(Config::OTA_HOSTNAME);
wifiManager.setOtaButton("Actualización (OTA)", "/ota");

wifiManager.setSaveConfigCallback([this]() {
  String ssid = wifiManager.getWiFiSSID(false);
  String pass = wifiManager.getWiFiPass(false);
  if (ssid.length() == 0) {
    ssid = WiFi.SSID();
  }
  if (pass.length() == 0) {
    pass = WiFi.psk();
  }
  if (ssid.length() > 0) {
    saveWifiCredentials(ssid, pass);
  }
});

bool wifiConnected = wifiManager.autoConnect(Config::WIFI_AP_SSID,
                                             Config::WIFI_AP_PASSWORD);

if (!wifiConnected) {
  wifiConnected = wifiManager.startConfigPortal(Config::WIFI_AP_SSID,
                                                Config::WIFI_AP_PASSWORD);
}
```

## Compatibilidad Con IP Estática

El proyecto destino debe aplicar IP estática antes de `autoConnect(...)`:

```cpp
IPAddress localIP, netmask, gateway, dns;

if (localIP.fromString(savedIP) &&
    netmask.fromString(savedNetmask) &&
    gateway.fromString(savedGateway) &&
    dns.fromString(savedDNS)) {
  WiFi.config(localIP, gateway, netmask, dns);
  wifiManager.setSTAStaticIPConfig(localIP, gateway, netmask, dns);
}
```

No sobrescribir la configuración persistida de IP fija con la IP obtenida por DHCP. Si el proyecto guarda IP fija, debe hacerlo solo desde una acción explícita del usuario.

## Criterios De Aceptación

- El proyecto compila con `#include <WiFiManager.h>`.
- Existe una clase `WiFiManager` compatible con todas las llamadas listadas.
- `autoConnect(...)` y `startConfigPortal(...)` funcionan con SSID/password configurables.
- `setSTAStaticIPConfig(...)` acepta DNS como cuarto parámetro.
- `setSaveConfigCallback(...)` ejecuta el callback cuando se guardan o actualizan credenciales.
- `getWiFiSSID(false)` y `getWiFiPass(false)` devuelven datos o `String("")` sin fallar.
- `resetSettings()` borra las credenciales WiFi gestionadas por WiFiManager.
- `setPortalTitle(...)` permite reemplazar el título fijo del portal.
- `setOtaButton(...)` agrega el botón `Actualización (OTA)` debajo de `Sin AP establecido`.
- El botón OTA navega a `/ota` sin duplicar lógica de autenticación.
- No hay contraseñas hardcodeadas del proyecto dentro de WiFiManager.
- El portal cautivo sigue funcionando en `192.168.4.1`.

## Pruebas Manuales

1. Borrar credenciales WiFi del ESP32.
2. Reiniciar el equipo.
3. Confirmar que abre el AP `WFT-02`.
4. Entrar a `http://192.168.4.1/`.
5. Confirmar que el portal muestra el título recibido desde `Config::OTA_HOSTNAME`.
6. Confirmar que aparece el botón `Actualización (OTA)` debajo de `Sin AP establecido`.
7. Presionar `Actualización (OTA)` y verificar que abre `/ota`.
8. Confirmar que `/ota` pide o reutiliza las credenciales del firmware, no de WiFiManager.
9. Volver al portal y configurar una red WiFi.
10. Confirmar que `autoConnect(...)` devuelve `true` y el equipo obtiene IP.
11. Configurar IP estática y reiniciar.
12. Confirmar que se aplica la IP fija guardada.
13. Ejecutar reset de fábrica y confirmar que `resetSettings()` borra credenciales WiFi.

## Restricciones

- No modificar el firmware WFT-02 para adaptarse a una API distinta: el proyecto destino debe ser compatible con estas llamadas.
- No eliminar compatibilidad con WiFiManager estándar.
- No introducir dependencias externas innecesarias.
- No guardar contraseñas adicionales dentro de la librería.
- Mantener compatibilidad con Arduino IDE y ESP32.
