# Checklist de prueba — Modo LAN sin Internet (v4.2)

**Firmware:** `STL4.2x8`  
**Escenario:** AP/router local **sin salida a Internet** (puede no tenerla nunca).

---

## Verificación en código (realizada)

| Requisito del plan | Implementación | Archivo |
|--------------------|----------------|---------|
| `wifiLanOk()` separado de Internet | `WL_CONNECTED` + IP ≠ 0.0.0.0 | `Stilux_4.ino` |
| `hasInternet()` / `hasInternetAvailable` | Sonda HTTP cacheada | `Stilux_4.ino`, `Credentials.h` |
| Sin reinicio por falta de Internet | `pollNetworkRecoveryIfNeeded()` solo log | `Stilux_4.ino` |
| Sin `ESP.restart()` por IP 0.0.0.0 | Advertencia en `printSystemStatus()` | `SystemController.h` |
| Service permanente en LAN-only | `isLanOnlyMode()` + watchdog 30 s | `SystemController.h` |
| MySQL solo con Internet | `hasInternet()` en `initializeDevice` | `SystemController.h` |
| Cloud omitido sin Internet | `internetOkCached()` en sync/poleo/log DB | `Stilux_4.ino` |
| REST/UDP/RS485/OTA sin gate Internet | Sin cambios necesarios | `WebInterfaceManager.h`, loop |
| Arranque NVS estable | Preferences locales en routing/config | `PriceRouting.h`, `ConfigManager.h` |

---

## Prueba en campo (pendiente de hardware)

Marque cada ítem al validar en el equipo real:

- [ ] **1. WiFi:** Conectar a AP sin Internet; no reaparece portal `WFT-02` tras guardar credenciales
- [ ] **2. Serial:** Log `[BOOT] Iniciando configuración WiFi...` y arranque completo sin cuelgue en `[ROUTING]`
- [ ] **3. Serial:** Mensaje `[NET] LAN operativa sin salida a Internet...` tras ~2,5 min sin Internet
- [ ] **4. Dashboard:** `http://<IP-LAN>/` carga correctamente
- [ ] **5. VOX config:** `GET/POST /voxconfig` guarda productos
- [ ] **6. REST:** `POST /precios` o `/consultar` responde
- [ ] **7. UDP:** Trama VOX en puerto 1161 procesada
- [ ] **8. RS-485:** WRITE + GETD al cartel verificados
- [ ] **9. OTA:** Subida `.bin` por `/ota/update`
- [ ] **10. Service:** Red `Service` visible; `http://192.10.10.1/` accesible
- [ ] **11. Service 20+ min:** Red Service sigue activa sin clientes conectados
- [ ] **12. Cloud omitido:** Serial muestra `[DB] Sin internet` / `[SYNC] Sin internet`; sin poleo remoto
- [ ] **13. Con Internet:** Repetir en red con WAN; MySQL/sync/poleo funcionan

---

## LED WiFi esperado (GPIO15)

| Condición | LED |
|-----------|-----|
| Sin WiFi | Apagado |
| LAN OK, sin Internet | Fijo encendido |
| LAN OK + Internet | Parpadeo |

---

## Resultado

| Fecha | Operador | AP sin Internet | AP con Internet | Observaciones |
|-------|----------|-----------------|-----------------|---------------|
| | | ☐ OK ☐ Falla | ☐ OK ☐ Falla | |
