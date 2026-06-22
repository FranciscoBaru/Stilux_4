# Prompt Para Panel OTA En Portal Cautivo WiFiManager

## Contexto

Estoy trabajando con un firmware ESP32 Arduino para WFT-02. El proyecto tiene un panel OTA propio en el endpoint:

```text
/ota
```

En modo normal, cuando el servidor web principal está activo, `/ota` funciona desde `WebInterfaceManager`.

El problema aparece cuando el equipo está en portal cautivo WiFiManager, por ejemplo:

```text
http://192.168.4.1/
```

Desde el portal se agregó un botón `Actualización (OTA)` que navega a:

```text
http://192.168.4.1/ota
```

pero actualmente responde:

```text
Archivo no encontrado
URI: /ota
Método: GET
Argumentos: 0
```

Esto sucede porque el servidor interno de WiFiManager no tiene registrada la ruta `/ota`.

## Objetivo

Agregar al portal cautivo WiFiManager un panel OTA compatible con el panel OTA de este proyecto, pero sin el bloque:

```text
Configuración de Red (IP Fija)
```

El panel debe mantener:

- Misma estética visual del panel OTA actual.
- Misma seguridad y credenciales del proyecto.
- Subida de firmware `.bin`.
- Progreso de carga OTA.
- Acciones de sistema necesarias.
- Compatibilidad cuando el dispositivo está en `192.168.4.1`.

## Archivos De Referencia Del Proyecto Actual

Usar como referencia:

```text
WebInterfaceManager.h
```

Funciones relevantes:

```cpp
checkOtaPanelAuth()
handleOTAPage()
handleOTAUpdate()
handleRestart()
handleFactoryReset()
appendOtaStatusPage(...)
```

Rutas actuales del servidor principal:

```cpp
server.on("/ota", HTTP_ANY, [this]() { handleOTAPage(); });
server.on(
    "/ota/update", HTTP_POST,
    [this]() { server.send(200, "text/plain", "OK"); },
    [this]() { handleOTAUpdate(); });
server.on("/ota/restart", HTTP_GET, [this]() { handleRestart(); });
server.on("/ota/resetfactory", HTTP_GET, [this]() { handleFactoryReset(); });
```

## Requisito Principal

Cuando el ESP32 está en portal cautivo WiFiManager, estas rutas deben existir también en el servidor de WiFiManager:

```text
GET/POST /ota
POST     /ota/update
GET      /ota/restart
GET      /ota/resetfactory
```

El botón `Actualización (OTA)` del portal WiFiManager debe abrir `/ota` sin mostrar 404.

## Seguridad Y Credenciales

El panel OTA del portal cautivo debe usar exactamente las mismas credenciales que el proyecto actual.

Credenciales válidas:

```cpp
myPass
```

con fallback:

```cpp
myPass.isEmpty() ? String("admin") : myPass
```

y también:

```cpp
getOTAPassword()
```

La cookie debe mantener el mismo formato:

```text
STILUX_AUTH=<hash>
```

El hash debe generarse igual que en el proyecto:

```cpp
getSHA256Hash(password + "StiluxSalt2025")
```

La validación debe aceptar:

```cpp
STILUX_AUTH=getSHA256Hash(myPassOrAdmin + "StiluxSalt2025")
```

y también:

```cpp
STILUX_AUTH=getSHA256Hash(getOTAPassword() + "StiluxSalt2025")
```

No duplicar contraseñas hardcodeadas dentro de WiFiManager. Si WiFiManager no puede acceder directamente a `myPass`, `getOTAPassword()` y `getSHA256Hash(...)`, agregar callbacks o funciones adaptadoras desde el firmware.

## API Sugerida Para WiFiManager

Agregar una forma de registrar handlers OTA desde el firmware, por ejemplo:

```cpp
void setOtaAuthCallback(std::function<bool(WM_WebServer &server)> callback);
void setOtaPageCallback(std::function<void(WM_WebServer &server)> callback);
void setOtaUpdateCallback(std::function<void(WM_WebServer &server)> callback);
void setOtaRestartCallback(std::function<void(WM_WebServer &server)> callback);
void setOtaFactoryResetCallback(std::function<void(WM_WebServer &server)> callback);
```

O una API agrupada equivalente:

```cpp
void setOtaPortalHandlers(...);
```

La implementación debe evitar meter lógica específica de contraseñas dentro de WiFiManager si puede delegarla al firmware.

## Diseño Del Panel OTA

Basarse en el panel OTA actual de `WebInterfaceManager::handleOTAPage()`.

Mantener:

- Fondo oscuro `#0b1120`.
- Tarjetas `#0f172a`.
- Bordes `#1e293b`.
- Texto principal claro.
- Acento celeste `#38bdf8`.
- Botones con estilo `.btn`.
- Tarjeta de `Actualización de Firmware (OTA)`.
- Tarjeta de `Acciones del Sistema`.

Eliminar por completo la tarjeta:

```text
Configuración de Red (IP Fija)
```

No deben aparecer estos campos en el panel OTA del portal cautivo:

- Dirección IP.
- Máscara de Subred.
- Puerta de Enlace.
- Servidor DNS.
- Botón `Guardar Red`.
- Botón `Usar DHCP`.
- Mensaje `ipMessage`.
- Funciones JavaScript `saveStaticIP()`, `resetToDHCP()`, `postNetworkConfig()` y `showNetworkProgress()` si solo se usan para red.

## Estructura Visual Esperada

Después de autenticar, `/ota` en `192.168.4.1` debe mostrar:

```text
Panel de Configuración Avanzada
WFT-02 - Acceso Administrativo
[Volver al Portal WiFi]

[Actualización de Firmware (OTA)]
  Seleccionar archivo .bin
  Iniciar Actualización
  Barra de progreso

[Acciones del Sistema]
  Reiniciar Dispositivo
  Restaurar de Fábrica
```

No debe mostrar `Configuración de Red (IP Fija)`.

## Formulario De Login

Si no hay cookie válida, `/ota` debe mostrar el mismo login actual:

```text
Acceso Restringido
Por favor, ingrese la contraseña
[input password]
[Ingresar]
```

Si la contraseña es correcta:

- Setear cookie `STILUX_AUTH`.
- `Path=/`.
- `Max-Age=3600`.
- `HttpOnly`.
- Mostrar el panel OTA.

Si la contraseña es incorrecta:

- Mostrar mensaje de contraseña incorrecta.
- No permitir acceso al panel.

## Subida OTA

El formulario debe aceptar solo archivos `.bin`.

Endpoint:

```text
POST /ota/update
```

Comportamiento esperado:

```cpp
Update.begin(UPDATE_SIZE_UNKNOWN);
Update.write(upload.buf, upload.currentSize);
Update.end(true);
ESP.restart();
```

El navegador debe mostrar progreso durante la subida.

Al terminar correctamente:

```text
Actualización exitosa. Reiniciando...
```

y luego redirigir o reintentar cargar `/` después del reinicio.

## Acciones Del Sistema

### Reiniciar Dispositivo

Endpoint:

```text
GET /ota/restart
```

Debe mostrar una página de estado/progreso y luego:

```cpp
ESP.restart();
```

### Restaurar De Fábrica

Endpoint:

```text
GET /ota/resetfactory
```

Debe ejecutar el mismo reset de fábrica del proyecto:

```cpp
WiFiManager wm;
wm.resetSettings();
clearStaticIpPreferences();
clearWifiCredentials();
ESP.restart();
```

Si el proyecto destino no tiene `clearStaticIpPreferences()` o `clearWifiCredentials()`, debe implementar funciones equivalentes.

## Integración Con El Botón Del Portal WiFiManager

El botón del portal cautivo debe seguir apuntando a:

```html
<a href="/ota">Actualización (OTA)</a>
```

o equivalente:

```html
<form action="/ota" method="get">
  <button>Actualización (OTA)</button>
</form>
```

Pero ahora `/ota` debe estar registrado en el servidor de WiFiManager, para evitar el 404.

## Criterios De Aceptación

- Desde `http://192.168.4.1/`, tocar `Actualización (OTA)` abre `http://192.168.4.1/ota`.
- `/ota` no responde `Archivo no encontrado`.
- Si no hay sesión, se muestra el login seguro.
- El login acepta `myPass`, `admin` si `myPass` está vacío, y `getOTAPassword()`.
- La cookie se llama `STILUX_AUTH` y usa `getSHA256Hash(password + "StiluxSalt2025")`.
- El panel autenticado muestra `Actualización de Firmware (OTA)`.
- El panel autenticado muestra `Acciones del Sistema`.
- El panel autenticado no muestra `Configuración de Red (IP Fija)`.
- La subida `.bin` por `/ota/update` funciona desde el portal cautivo.
- `Reiniciar Dispositivo` funciona.
- `Restaurar de Fábrica` funciona.
- No se duplican passwords dentro de WiFiManager.
- No se rompe el portal de configuración WiFi.

## Pruebas Manuales

1. Borrar credenciales WiFi del ESP32 o forzar portal cautivo.
2. Conectarse al AP `WFT-02`.
3. Abrir `http://192.168.4.1/`.
4. Presionar `Actualización (OTA)`.
5. Confirmar que abre `/ota` y no aparece `Archivo no encontrado`.
6. Ingresar contraseña inválida y confirmar rechazo.
7. Ingresar `myPass` válida y confirmar acceso.
8. Repetir con `getOTAPassword()`.
9. Si `myPass` está vacía, confirmar que `admin` funciona.
10. Confirmar que no se ve la tarjeta `Configuración de Red (IP Fija)`.
11. Seleccionar un `.bin` y verificar barra de progreso.
12. Confirmar que el dispositivo reinicia tras OTA exitosa.
13. Probar `Reiniciar Dispositivo`.
14. Probar `Restaurar de Fábrica`.

## Restricciones

- No usar una ruta distinta a `/ota` para el botón del portal cautivo.
- No eliminar la autenticación.
- No mostrar la tarjeta de IP fija en esta versión del panel.
- No hardcodear contraseñas dentro de WiFiManager.
- No romper las rutas OTA existentes del servidor principal cuando el equipo ya está conectado a WiFi.
- Mantener compatibilidad con Arduino IDE y ESP32.
