# URLs internas del firmware WFT-02

Este documento lista las rutas HTTP registradas por el firmware ESP32. Las rutas se sirven desde el `WebServer` interno en el puerto `80`.

## Acceso base

- Red local normal: `http://<IP-del-ESP32>/`
- Modo servicio easyRep: `http://192.10.10.1/` si la configuración de `DataRep.repIP` mantiene el valor por defecto.
- Si `DataRep.repIP` fue cambiado, usar esa IP como base del modo servicio.

## Inventario completo de URLs

Estas son todas las URLs HTTP registradas directamente por el firmware o por la librería `easyRep` integrada:

| URL | Métodos | Origen | Activa | Autenticación |
|---|---|---|---|---|
| `/` | `GET` | Firmware WFT-02 | Sí | No |
| `/cartel` | `GET` | Firmware WFT-02 | Sí | No |
| `/debug` | `GET`, `POST` | Firmware WFT-02 | Sí | Sí, clave OTA |
| `/debug/log` | `GET` | Firmware WFT-02 | Sí | Sí, cookie OTA |
| `/getprices` | `GET` | Firmware WFT-02 | Sí | No |
| `/precios` | `GET`, `POST` | Firmware WFT-02 | Sí | No |
| `/consultar` | `POST` | Firmware WFT-02 | Sí | No |
| `/test` | `GET` | Firmware WFT-02 | Sí | No |
| `/labelproductos` | `GET`, `POST` | Firmware WFT-02 | Sí | No |
| `/update` | `POST` | Firmware WFT-02 | Sí | No |
| `/voxconfig` | `GET`, `POST` | Firmware WFT-02 | Sí | Sí, pide contraseña al ingresar |
| `/ota` | `GET`, `POST`, `HTTP_ANY` | Firmware WFT-02 | Sí | Sí, pide contraseña al ingresar |
| `/ota/update` | `POST` | Firmware WFT-02 | Sí | Sí, cookie generada por login OTA |
| `/ota/restart` | `GET` | Firmware WFT-02 | Sí | Sí, cookie generada por login OTA |
| `/ota/resetfactory` | `GET` | Firmware WFT-02 | Sí | Sí, cookie generada por login OTA |
| `/ota/setstaticip` | `POST` | Firmware WFT-02 | Sí | Sí, cookie generada por login OTA |
| `/wificonfig` | `GET` | easyRep / servicio técnico | Sí | No |
| `/easyrep` | `GET` | easyRep | Sí | No |
| `/easyrep/api` | `GET` | easyRep | Sí | No |
| `/easyrep/debug` | `GET` | Firmware WFT-02 / modo servicio | Sí | No |
| `/easyrep/debug/log` | `GET` | Firmware WFT-02 / modo servicio | Sí | No |
| `/easyrep/repeater` | `POST` | easyRep | Sí | No |
| `/easyrep/config` | `POST` | easyRep | Sí | No |
| `/easyrep/wificonfig` | `GET` | easyRep | Sí | No |
| `/easyrep/restart` | `GET` | easyRep | Sí | No |
| `/ota` | `GET` | easyRep | No en WFT-02 | Depende de easyRep |
| `/ota/update` | `POST` | easyRep | No en WFT-02 | Depende de easyRep |
| `/ota/restart` | `GET` | easyRep | No en WFT-02 | Depende de easyRep |
| `/ota/resetfactory` | `GET` | easyRep | No en WFT-02 | Depende de easyRep |

Notas del inventario:

- Las rutas `/ota*` de easyRep existen en el código de la librería, pero en WFT-02 están desactivadas porque `serviceRepCfg.otaEnabled = false`; se usa el OTA propio del firmware.
- Las rutas `/easyrep*` se registran con `serviceRepCfg.dashboardPath = "/easyrep"`.
- Los recursos internos de SPIFFS, como `/config.dat`, no son URLs HTTP expuestas; son archivos internos.
- Las rutas internas propias de WiFiManager durante portal cautivo no están declaradas en este sketch; dependen de la librería WiFiManager.

## Interfaz principal

| Método | URL | Autenticación | Descripción |
|---|---|---|---|
| `GET` | `/` | No | Muestra la pantalla principal del cartel. Internamente llama a la misma vista de `/cartel`. |
| `GET` | `/cartel` | No | Interfaz visual principal: precios, estado de comunicación, telemetría y botones de acciones. |
| `GET` o `POST` | cualquier otra ruta | No | Responde `404: Ruta no encontrada`. |

## Debug

| Método | URL | Autenticación | Descripción |
|---|---|---|---|
| `GET` / `POST` | `/debug` | Sí, clave OTA | Debug web sanitizado para acceso directo desde red local. Pide clave OTA y luego usa cookie. |
| `GET` | `/debug/log` | Sí, cookie OTA | Fuente de texto que consume `/debug` cada 1 segundo. |
| `GET` | `/easyrep/debug` | No | Debug web sanitizado para modo servicio/easyRep. No pide clave. |
| `GET` | `/easyrep/debug/log` | No | Fuente de texto que consume `/easyrep/debug` cada 1 segundo. |

Notas:

- El panel de debug tiene scroll lateral propio y actualiza los datos cada 1 segundo sin recargar toda la página.
- El contenido del debug es un espejo del flujo impreso por `Serial.print`, `Serial.println` y `Serial.printf`.
- `/debug` pide clave OTA. `/easyrep/debug` no pide clave para permitir diagnóstico en modo servicio.
- El debug no muestra contraseñas, URLs remotas, queries SQL completas, MAC, IP local, SSID ni payloads sensibles.
- Sirve para diagnosticar modo servicio: lectura de bandera remota, carga de configuración, estado persistido y si el repetidor quedó activo.

## APIs de precios y cartel

| Método | URL | Autenticación | Descripción |
|---|---|---|---|
| `GET` | `/getprices` | No | Devuelve JSON completo con precios, sistema, comunicación y estado WiFi. |
| `GET` | `/precios` | No | Devuelve JSON simplificado para UI/API con precios display, última trama, estado de error, auto refresh y datos WiFi. |
| `POST` | `/precios` | No | Recibe JSON con el campo `precios` para actualizar precios internos y dejarlos pendientes de sincronización RS-485. |
| `POST` | `/consultar` | No | Fuerza una consulta `GETD` al cartel por RS-485 y devuelve la última trama leída. |
| `GET` | `/test` | No | Ejecuta un test de comunicación RS-485 y devuelve diagnóstico JSON. |

### `POST /precios`

Content-Type recomendado: `application/json`

Ejemplo:

```json
{
  "precios": "20342234223621568500"
}
```

Reglas:

- `precios` acepta dígitos, `O` y punto decimal.
- Longitud esperada: entre 20 y 25 caracteres.
- El endpoint actualiza `PriceManager`; el envío físico al cartel ocurre luego por el ciclo de sincronización.

## Configuración de productos VOX

| Método | URL | Autenticación | Descripción |
|---|---|---|---|
| `GET` | `/labelproductos` | No | Devuelve etiquetas actuales en JSON. |
| `POST` | `/labelproductos` | No | Actualiza etiquetas, producto VOX y flags de actualización automática desde JSON. |
| `GET` | `/voxconfig` | Sí | Página HTML de configuración avanzada VOX. Siempre pide contraseña al ingresar. |
| `POST` | `/voxconfig` | Sí | Login o guardado del formulario de configuración VOX. El guardado requiere cookie creada por el login. |

### `GET /labelproductos`

Respuesta:

```json
{
  "labels": "...",
  "count": 5
}
```

### `POST /labelproductos`

Content-Type recomendado: `application/json`

El campo principal es `labelproductos`. El formato soporta la configuración por línea que ya usa la UI del proyecto, incluyendo producto VOX y auto update.

## Configuración general

| Método | URL | Autenticación | Descripción |
|---|---|---|---|
| `POST` | `/update` | No | Actualiza opciones generales desde JSON, actualmente `autoRefresh`. |

Ejemplo:

```json
{
  "autoRefresh": true
}
```

## OTA y administración

| Método | URL | Autenticación | Descripción |
|---|---|---|---|
| `GET` / `POST` | `/ota` | Sí | Panel OTA administrativo. Siempre pide contraseña al ingresar; luego emite cookie `STILUX_AUTH` para acciones internas. |
| `POST` | `/ota/update` | Sí | Recibe el archivo `.bin` de firmware durante la actualización OTA. Requiere cookie del login OTA. |
| `GET` | `/ota/restart` | Sí | Reinicia el ESP32. Requiere cookie del login OTA. |
| `GET` | `/ota/resetfactory` | Sí | Ejecuta reset de fábrica: borra configuración según la lógica del firmware y reinicia. Requiere cookie del login OTA. |
| `POST` | `/ota/setstaticip` | Sí | Guarda o borra configuración de IP estática. Requiere cookie del login OTA. |

### `POST /ota/setstaticip`

Content-Type recomendado: `application/json`

Para IP fija:

```json
{
  "ip": "192.168.1.100",
  "netmask": "255.255.255.0",
  "gateway": "192.168.1.1",
  "dns": "8.8.8.8"
}
```

Para volver a DHCP:

```json
{
  "ip": "dhcp"
}
```

## easyRep / modo servicio

Estas rutas se registran desde la librería `easyRep` usando el mismo servidor web del firmware. En este proyecto el repetidor easyRep arranca junto con el ESP32 solamente cuando la red WiFi local está configurada y conectada. `CARTELES.Cartel.IP_Service` no define el arranque inicial: si vale `1` lo mantiene permanente; si vale `0`, el firmware puede apagarlo por inactividad.

Reglas de apagado automático cuando `IP_Service = 0`:

- Si no se conecta ningún cliente desde el arranque, el repetidor se apaga luego de 15 minutos.
- Si hubo clientes conectados y luego quedan 0 clientes, el repetidor se apaga luego de 30 minutos sin clientes.
- Si `IP_Service = 1`, no se apaga por inactividad.

| Método | URL | Autenticación | Descripción |
|---|---|---|---|
| `GET` | `/easyrep` | No | Dashboard easyRep: estado del repetidor, clientes, configuración y acciones. |
| `GET` | `/easyrep/api` | No | Estado JSON del repetidor. |
| `GET` | `/easyrep/debug` | No | Debug web sanitizado para modo servicio. |
| `GET` | `/easyrep/debug/log` | No | Datos de debug en texto plano para refresco automático. |
| `POST` | `/easyrep/repeater` | No | Activa/desactiva repetidor con parámetro `enabled=1` o `enabled=0`. |
| `POST` | `/easyrep/config` | No | Guarda configuración del repetidor. El firmware replica cambios en `DataRep` y registra auditoría en `LogRep`. |
| `GET` | `/wificonfig` | No | URL técnica oculta para abrir el dashboard de configuración del repetidor `Service`/easyRep. No se muestra en dashboards principales. |
| `GET` | `/easyrep/wificonfig` | No | Muestra confirmación, borra configuración WiFi gestionada por easyRep/WiFiManager y reinicia. Usar con cuidado porque la red de servicio puede desconectarse temporalmente. |
| `GET` | `/easyrep/restart` | No | Reinicia el dispositivo. |

### `GET /easyrep/api`

Respuesta típica:

```json
{
  "deviceId": "ER-001",
  "ip": "192.168.1.50",
  "rssi": -60,
  "uptime": 1234,
  "heap": 180000,
  "repeaterEnabled": true,
  "repeaterActive": true,
  "repSSID": "Service",
  "repIP": "192.10.10.1",
  "repChannel": 6,
  "repMaxClients": 8,
  "clients": 0
}
```

### `POST /easyrep/repeater`

Content-Type: `application/x-www-form-urlencoded`

Ejemplos:

```text
enabled=1
```

```text
enabled=0
```

### `POST /easyrep/config`

Content-Type: `application/x-www-form-urlencoded`

Campos soportados por la librería:

- `repSSID`
- `repPass`
- `repIP`
- `repChan`
- `repMax`
- `deviceId`

Nota: la tabla `DataRep` solo persiste `MAC`, `deviceId`, `repSSID`, `repPassword`, `repIP` y `repSubnet`. Canal y máximo de clientes quedan como defaults internos si no se agregan columnas.

## Portal cautivo WiFiManager

El portal cautivo WiFiManager de configuración local se levanta cuando no hay credenciales WiFi configuradas o cuando el equipo no puede acceder a la red configurada. En ese caso debe aparecer la red `WFT-02`, no la red de servicio `Service`. La red `Service` se habilita después de que la placa queda conectada a la red local. La configuración de servicio se gestiona desde `/wificonfig` o `/easyrep` y los datos del repetidor se cargan desde `CARTELES.DataRep`.

- SSID de configuración definido por `Config::WIFI_AP_SSID`.
- Password definido por `Config::WIFI_AP_PASSWORD`.
- Panel OTA del portal en `/ota` dentro del portal cautivo.
- Después de un reset de fábrica, el siguiente arranque fuerza el portal WiFi `WFT-02` para poder cargar nuevas credenciales.

## Seguridad operativa

- El debug web directo `/debug` requiere clave OTA.
- El debug de servicio `/easyrep/debug` queda intencionalmente sin contraseña para diagnóstico en campo.
- Los logs de debug están sanitizados, pero igual conviene usarlos solo en redes controladas o en modo servicio temporal.
- Varias rutas administrativas de servicio no tienen autenticación (`/easyrep/restart`, `/wificonfig`, `/easyrep/wificonfig`). Esto facilita servicio en campo, pero debe considerarse al exponer el equipo en redes no confiables.
- Los logs por puerto serie y debug web no deben imprimir contraseñas, queries completas, host remotos, URL remotas, MAC, IP local o SSID.
