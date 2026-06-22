# Guia De Implementacion: Portal Cautivo WiFiManager Con OTA En `/ota`

Esta guia explica como usar la version modificada de `WiFiManager` que agrega un acceso OTA desde el portal cautivo, pensado para ESP32/Arduino y compatible con el firmware WFT-02 o con proyectos nuevos.

El objetivo principal es que, cuando el equipo este en modo portal cautivo en `http://192.168.4.1/`, el boton `Actualizacion (OTA)` abra:

```text
http://192.168.4.1/ota
```

y no muestre:

```text
Archivo no encontrado
URI: /ota
```

## Funcionalidades Nuevas

- Titulo del portal configurable con `setPortalTitle(...)`.
- Boton configurable hacia OTA con `setOtaButton(...)`.
- Registro automatico de rutas OTA dentro del servidor interno de WiFiManager.
- Panel OTA propio para portal cautivo.
- Subida de firmware `.bin` por `/ota/update`.
- Barra de progreso durante la carga.
- Reinicio del dispositivo desde `/ota/restart`.
- Restauracion de fabrica desde `/ota/resetfactory`.
- API de callbacks para delegar autenticacion y acciones al firmware.
- Panel OTA sin tarjeta de `Configuracion de Red (IP Fija)`.

## Rutas Agregadas

Cuando el portal OTA esta habilitado, WiFiManager registra:

```text
GET/POST /ota
POST     /ota/update
GET      /ota/restart
GET      /ota/resetfactory
```

Estas rutas pertenecen al servidor interno de WiFiManager, por lo que funcionan aunque el servidor web principal del firmware no este activo.

## Requisitos

- ESP32 con Arduino core.
- Libreria `WiFiManager` modificada de este proyecto.
- `Update.h` disponible.
- El firmware debe llamar a `setOtaButton("Actualizacion (OTA)", "/ota")`.
- Para seguridad real, el firmware debe registrar `setOtaAuthCallback(...)`.

## Integracion Minima En Un Proyecto Existente

Antes de llamar a `autoConnect(...)` o `startConfigPortal(...)`, configurar el portal:

```cpp
#include <WiFiManager.h>

WiFiManager wifiManager;

void setup() {
  Serial.begin(115200);

  wifiManager.setPortalTitle("WFT-02");
  wifiManager.setOtaButton("Actualizacion (OTA)", "/ota");

  wifiManager.setOtaAuthCallback([](WiFiManager::WM_WebServer &server) {
    return checkOtaPanelAuthForWiFiManager(server);
  });

  bool connected = wifiManager.autoConnect("WFT-02", "12345678");
  if (!connected) {
    ESP.restart();
  }
}

void loop() {
}
```

La funcion `checkOtaPanelAuthForWiFiManager(...)` debe vivir en tu firmware y validar las mismas credenciales que tu panel OTA normal.

## Autenticacion Recomendada Para WFT-02

El prompt original pide conservar estas credenciales:

```cpp
myPass
myPass.isEmpty() ? String("admin") : myPass
getOTAPassword()
```

y esta cookie:

```text
STILUX_AUTH=<hash>
```

con hash:

```cpp
getSHA256Hash(password + "StiluxSalt2025")
```

Ejemplo de callback compatible:

```cpp
bool checkOtaPanelAuthForWiFiManager(WiFiManager::WM_WebServer &server) {
  String panelPass = myPass.isEmpty() ? String("admin") : myPass;
  String otaPass = getOTAPassword();

  auto cookieFor = [](const String &password) {
    return String("STILUX_AUTH=") + getSHA256Hash(password + "StiluxSalt2025");
  };

  if (server.hasHeader("Cookie")) {
    String cookie = server.header("Cookie");
    if (cookie.indexOf(cookieFor(panelPass)) >= 0 ||
        cookie.indexOf(cookieFor(otaPass)) >= 0) {
      return true;
    }
  }

  if (server.method() == HTTP_POST && server.hasArg("pass")) {
    String pass = server.arg("pass");
    if (pass == panelPass || pass == otaPass) {
      server.sendHeader("Set-Cookie",
                        cookieFor(pass) + "; Path=/; Max-Age=3600; HttpOnly");
      return true;
    }
  }

  String html =
      "<!DOCTYPE html><html lang='es'><head><meta charset='UTF-8'>"
      "<meta name='viewport' content='width=device-width, initial-scale=1.0'>"
      "<title>Acceso Restringido</title><style>"
      "body{background:#0b1120;color:#f8fafc;font-family:sans-serif;"
      "display:flex;justify-content:center;align-items:center;height:100vh;margin:0;}"
      ".card{background:#0f172a;padding:30px;border-radius:12px;"
      "border:1px solid #1e293b;text-align:center;width:90%;max-width:320px;}"
      "input{width:100%;padding:12px;margin:20px 0;background:#000;"
      "border:1px solid #38bdf8;color:white;border-radius:6px;box-sizing:border-box;}"
      "button{width:100%;padding:12px;background:rgba(56,189,248,0.1);"
      "color:#38bdf8;border:1px solid #38bdf8;border-radius:6px;font-weight:bold;}"
      ".err{color:#ef4444;font-size:14px;}"
      "</style></head><body><div class='card'><h2>Acceso Restringido</h2>"
      "<p>Por favor, ingrese la contrasena</p>";

  if (server.hasArg("pass")) {
    html += "<p class='err'>Contrasena incorrecta</p>";
  }

  html +=
      "<form method='POST' action='/ota'>"
      "<input type='password' name='pass' placeholder='Contrasena' autofocus required>"
      "<button type='submit'>Ingresar</button>"
      "</form><a href='/' style='color:#94a3b8;margin-top:20px;display:inline-block;'>"
      "Volver al Portal WiFi</a></div></body></html>";

  server.send(200, "text/html", html);
  return false;
}
```

Importante: WiFiManager no debe hardcodear `myPass`, `getOTAPassword()` ni `getSHA256Hash(...)`. Esa logica queda en el firmware mediante el callback.

## Integracion En Un Proyecto Nuevo

Si no tienes todavia un sistema de autenticacion OTA, puedes crear uno simple:

```cpp
String otaPassword = "admin";

bool simpleOtaAuth(WiFiManager::WM_WebServer &server) {
  if (server.hasHeader("Cookie") &&
      server.header("Cookie").indexOf("OTA_AUTH=1") >= 0) {
    return true;
  }

  if (server.method() == HTTP_POST && server.hasArg("pass") &&
      server.arg("pass") == otaPassword) {
    server.sendHeader("Set-Cookie", "OTA_AUTH=1; Path=/; Max-Age=3600; HttpOnly");
    return true;
  }

  server.send(200, "text/html",
              "<form method='POST' action='/ota'>"
              "<h2>Acceso OTA</h2>"
              "<input type='password' name='pass'>"
              "<button>Ingresar</button>"
              "</form>");
  return false;
}

void setup() {
  WiFiManager wm;
  wm.setPortalTitle("Mi Dispositivo");
  wm.setOtaButton("Actualizacion (OTA)", "/ota");
  wm.setOtaAuthCallback(simpleOtaAuth);
  wm.autoConnect("MiAP", "12345678");
}
```

Para produccion, se recomienda reemplazar `OTA_AUTH=1` por una cookie con hash, similar a `STILUX_AUTH`.

## API Publica Agregada

### `setPortalTitle(...)`

Define el titulo mostrado en el portal WiFiManager:

```cpp
wifiManager.setPortalTitle("WFT-02");
```

### `setOtaButton(...)`

Agrega un boton en el portal principal:

```cpp
wifiManager.setOtaButton("Actualizacion (OTA)", "/ota");
```

Si el destino es `/ota`, WiFiManager habilita las rutas OTA del portal cautivo.

### `setOtaAuthCallback(...)`

Permite delegar la autenticacion al firmware:

```cpp
wifiManager.setOtaAuthCallback([](WiFiManager::WM_WebServer &server) {
  return checkOtaPanelAuthForWiFiManager(server);
});
```

El callback debe:

- Retornar `true` si el usuario esta autenticado.
- Enviar el login y retornar `false` si no esta autenticado.
- Setear la cookie correspondiente cuando la clave sea correcta.

### Callbacks Opcionales

Si quieres usar tus propias paginas o acciones:

```cpp
wifiManager.setOtaPageCallback(...);
wifiManager.setOtaUpdateCallback(...);
wifiManager.setOtaUpdatePostCallback(...);
wifiManager.setOtaRestartCallback(...);
wifiManager.setOtaFactoryResetCallback(...);
```

Tambien puedes agruparlos:

```cpp
wifiManager.setOtaPortalHandlers(
  authCallback,
  pageCallback,
  updatePostCallback,
  updateCallback,
  restartCallback,
  factoryResetCallback
);
```

Si un callback opcional no se registra, WiFiManager usa su implementacion por defecto.

## Comportamiento Por Defecto Del Panel OTA

Despues de autenticarse, `/ota` muestra:

```text
Panel de Configuracion Avanzada
[Volver al Portal WiFi]

[Actualizacion de Firmware (OTA)]
  Seleccionar archivo .bin
  Iniciar Actualizacion
  Barra de progreso

[Acciones del Sistema]
  Reiniciar Dispositivo
  Restaurar de Fabrica
```

No muestra:

- `Configuracion de Red (IP Fija)`.
- Direccion IP.
- Mascara de subred.
- Puerta de enlace.
- DNS.
- `Guardar Red`.
- `Usar DHCP`.
- `ipMessage`.
- `saveStaticIP()`.
- `resetToDHCP()`.
- `postNetworkConfig()`.
- `showNetworkProgress()`.

## OTA Update

El formulario sube el firmware a:

```text
POST /ota/update
```

Internamente usa:

```cpp
Update.begin(UPDATE_SIZE_UNKNOWN);
Update.write(upload.buf, upload.currentSize);
Update.end(true);
ESP.restart();
```

El navegador muestra progreso durante la carga y, al finalizar correctamente, muestra:

```text
Actualizacion exitosa. Reiniciando...
```

## Reinicio

Endpoint:

```text
GET /ota/restart
```

Comportamiento por defecto:

```cpp
ESP.restart();
```

Si tu firmware necesita una pagina especial o limpiar estados antes de reiniciar, usa:

```cpp
wifiManager.setOtaRestartCallback(...);
```

## Restauracion De Fabrica

Endpoint:

```text
GET /ota/resetfactory
```

Comportamiento por defecto:

```cpp
wifiManager.resetSettings();
clearStaIPPersistent(); // ESP32, dentro de WiFiManager
ESP.restart();
```

Si tu proyecto tambien necesita borrar credenciales o preferencias propias, registra un callback:

```cpp
wifiManager.setOtaFactoryResetCallback([](WiFiManager::WM_WebServer &server) {
  server.send(200, "text/html", "Restaurando de fabrica...");
  wifiManager.resetSettings();
  clearStaticIpPreferences();
  clearWifiCredentials();
  delay(1000);
  ESP.restart();
});
```

## Orden Correcto De Inicializacion

El orden recomendado es:

```cpp
WiFiManager wifiManager;

void setup() {
  Serial.begin(115200);

  wifiManager.setDebugOutput(true);
  wifiManager.setConfigPortalTimeout(0);
  wifiManager.setConnectTimeout(45);

  wifiManager.setPortalTitle(Config::OTA_HOSTNAME);
  wifiManager.setOtaButton("Actualizacion (OTA)", "/ota");
  wifiManager.setOtaAuthCallback(checkOtaPanelAuthForWiFiManager);

  bool wifiConnected = wifiManager.autoConnect(Config::WIFI_AP_SSID,
                                               Config::WIFI_AP_PASSWORD);
}
```

No registres los callbacks despues de `autoConnect(...)`, porque el servidor del portal se crea durante esa llamada.

## Flujo De Usuario

1. El ESP32 no logra conectarse a WiFi o se fuerza el portal cautivo.
2. El usuario se conecta al AP del dispositivo.
3. Abre `http://192.168.4.1/`.
4. Presiona `Actualizacion (OTA)`.
5. El navegador abre `http://192.168.4.1/ota`.
6. Si no hay cookie valida, se muestra login.
7. Si la clave es correcta, se crea la cookie.
8. Se muestra el panel OTA.
9. El usuario sube un `.bin`.
10. El dispositivo actualiza y reinicia.

## Pruebas Manuales

Antes de dar por terminada la integracion:

1. Borrar credenciales WiFi o forzar portal cautivo.
2. Conectarse al AP del dispositivo.
3. Abrir `http://192.168.4.1/`.
4. Confirmar que aparece `Actualizacion (OTA)`.
5. Tocar el boton y confirmar que abre `/ota`.
6. Confirmar que no aparece `Archivo no encontrado`.
7. Probar clave incorrecta.
8. Probar `myPass`.
9. Probar `getOTAPassword()`.
10. Si `myPass` esta vacia, probar `admin`.
11. Confirmar que no aparece `Configuracion de Red (IP Fija)`.
12. Subir un firmware `.bin`.
13. Confirmar que la barra de progreso avanza.
14. Confirmar que reinicia tras OTA exitosa.
15. Probar `Reiniciar Dispositivo`.
16. Probar `Restaurar de Fabrica`.
17. Confirmar que el portal WiFi normal sigue funcionando.

## Solucion De Problemas

### `/ota` sigue mostrando 404

Revisar:

```cpp
wifiManager.setOtaButton("Actualizacion (OTA)", "/ota");
```

Tambien verifica que se llame antes de `autoConnect(...)` o `startConfigPortal(...)`.

### `/ota` dice que falta `setOtaAuthCallback(...)`

El portal OTA esta habilitado, pero no hay autenticacion configurada. Agrega:

```cpp
wifiManager.setOtaAuthCallback(checkOtaPanelAuthForWiFiManager);
```

### La clave correcta no entra

Revisar:

- Que el callback reciba `WiFiManager::WM_WebServer &server`.
- Que el formulario envie `pass`.
- Que la cookie se llame igual que el firmware espera.
- Que el hash use exactamente `"StiluxSalt2025"`.

### La OTA falla al subir

Revisar:

- Que el archivo sea `.bin`.
- Que haya suficiente memoria flash para OTA.
- Que el navegador no haya perdido conexion al AP.
- Que no haya otro servidor usando `/ota/update`.

### Restaurar de fabrica no borra todo

Usa `setOtaFactoryResetCallback(...)` y llama desde ahi a todas las funciones propias del firmware:

```cpp
clearStaticIpPreferences();
clearWifiCredentials();
preferences.clear();
```

## Criterios De Aceptacion

- El boton `Actualizacion (OTA)` aparece en el portal WiFiManager.
- El boton navega a `/ota`.
- `/ota` no responde `Archivo no encontrado`.
- Si no hay sesion, se muestra login.
- El login reutiliza las credenciales del firmware.
- La cookie es compatible con el firmware.
- El panel muestra OTA y acciones del sistema.
- El panel no muestra configuracion de IP fija.
- La subida `.bin` funciona desde `192.168.4.1`.
- Reinicio y restauracion de fabrica funcionan.
- No se rompen las rutas OTA del servidor principal cuando el equipo esta conectado a WiFi.
- No se hardcodean contrasenas dentro de WiFiManager.

