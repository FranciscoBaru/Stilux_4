# Cambios v4.2 — Operación LAN sin Internet

**Versión firmware:** `STL4.2x8`  
**Fecha:** 2026-06-16  
**Objetivo:** Permitir que el WFT-02 funcione en redes locales **sin salida a Internet**, manteniendo todas las funciones LAN y desactivando solo las funciones cloud.

---

## Resumen

El firmware separa ahora de forma explícita:

| Estado | Significado |
|--------|-------------|
| **LAN OK** (`wifiLanOk()`) | WiFi asociado + IP válida (≠ 0.0.0.0) |
| **Internet OK** (`internetOkCached()`) | Sonda HTTP exitosa hacia servidores externos |

La conexión WiFi y la red **Service** (`192.10.10.1`) **no dependen** de tener Internet.

---

## Funciones que siguen operativas sin Internet

| Función | Acceso |
|---------|--------|
| Dashboard web | `http://<IP-LAN>/` |
| API REST | `/precios`, `/getprices`, `/consultar`, etc. |
| Configuración VOX | `/voxconfig` |
| OTA firmware | `/ota`, `/ota/update`, ArduinoOTA |
| Protocolo UDP VOX | Puerto `1161` |
| RS-485 cartel | WRITE / GETD / IPSTATUS |
| Red Service (easyRep) | SSID `Service` → `http://192.10.10.1/` |

---

## Funciones que se omiten sin Internet (comportamiento esperado)

| Función | Motivo |
|---------|--------|
| Registro en MySQL (`IOT`, `CARTELES`) | Requiere servidor remoto |
| Poleo periódico | `insertPoleoRecord()` |
| Publicación de cambios de precio a DB | `logPriceChangeToCartelesDB()` |
| Sincronización remota de precios | `syncWithCartelDB()` |
| Inicialización remota al arranque | `initializeDevice()` |
| Lectura de `IP_Service` desde cloud | Solo aplica con Internet |

---

## Archivos modificados

### `Credentials.h`
- Versión actualizada: `STL4.1x8` → **`STL4.2x8`**
- `bSinWiFi` renombrado a **`hasInternetAvailable`** (semántica correcta)

### `AppConfig.h`
- Nueva constante `WIFI_IP_WAIT_MS` (15 s) — espera de IP tras asociación WiFi
- Nueva constante `SERVICE_WATCHDOG_INTERVAL_MS` (30 s) — watchdog del repetidor Service
- `INTERNET_RECOVERY_FAIL_STREAK` renombrado a `INTERNET_PROBE_FAIL_LOG_STREAK` (solo log, sin acción)

### `Stilux_4.ino`
- **`wifiLanOk()`** — comprueba WiFi + IP LAN válida
- **`waitForValidLanIp()`** — espera DHCP en redes lentas o aisladas
- **`tryConnectWifiStored()`** — espera IP tras `WL_CONNECTED`
- **`pollNetworkRecoveryIfNeeded()`** — ya no borra credenciales ni reinicia; solo log informativo
- **`Led_WiFi()`** / **`controlLEDs()`** — usan `wifiLanOk()` para estado LED
- Sondas HTTP usan `wifiLanOk()` en lugar de solo `WL_CONNECTED`

### `SystemController.h`
- Banner de arranque: **STL4.2x8**
- **`finalizeWifiConnection()`** — espera IP antes de persistir MAC/IP
- **`setupWiFi()`** — espera IP tras `autoConnect` / portal
- **`printSystemStatus()`** — eliminado `ESP.restart()` por IP `0.0.0.0`
- **`isLanOnlyMode()`** — detecta LAN sin Internet
- **`manageServiceRepeaterInactivity()`** — no apaga Service en modo LAN-only
- **`syncServiceMode()`** — no desactiva Service por inactividad remota sin Internet
- **`ensureServiceRepeaterActive()`** — usa `wifiLanOk()`
- **Watchdog Service** en `loop()` — reactiva repetidor cada 30 s si LAN OK
- **`bInicializo`** — ya no se resetea al perder Internet

---

## Comportamiento LED WiFi (GPIO15)

| Estado | LED |
|--------|-----|
| Sin WiFi / sin IP | Apagado |
| LAN OK, sin Internet | Encendido fijo |
| LAN OK + Internet | Parpadeo |

---

## Plan de prueba recomendado

1. Conectar el WFT-02 a un AP/router **sin salida a Internet**.
2. Verificar que **no** reaparece el portal `WFT-02` tras configurar credenciales.
3. Acceder al dashboard por IP LAN.
4. Configurar productos en `/voxconfig`.
5. Enviar trama UDP VOX y verificar escritura RS-485 al cartel.
6. Actualizar firmware por `/ota/update`.
7. Conectar a la red `Service` y acceder a `http://192.10.10.1/`.
8. Dejar el equipo **20+ minutos** sin clientes en Service → la red debe **permanecer activa**.
9. Confirmar en Serial mensajes `[NET] LAN operativa sin salida a Internet...` y ausencia de errores de reinicio.
10. Repetir con Internet disponible para validar que MySQL/sync siguen funcionando.

---

### `PriceRouting.h` / `ConfigManager.h`
- Preferences con instancias locales por namespace (evita cuelgue NVS en arranque)
- Sin `saveAllRoutes()` masivo en cada boot

### `ConfigManager.h`
- `saveCartelLine` / `loadCartelLine` con `Preferences` independiente por línea

---

## Commit pendiente
