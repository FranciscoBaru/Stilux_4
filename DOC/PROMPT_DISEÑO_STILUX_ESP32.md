# Prompt de diseño — WFT-02 (ESP32)

Documento de referencia para replicar **arquitectura de firmware**, **interfaz web embebida** y **patrones UX** de este proyecto en otro firmware ESP32 con funcionalidades distintas.

**Origen:** `Stilux_4` — controlador de cartelería de precios (RS-485, UDP VOX, MySQL, OTA).

---

## Cómo usar este documento

1. Copiá la sección **「Prompt listo para pegar」** al inicio de una conversación con un asistente de código o al brief de diseño del nuevo proyecto.
2. Reemplazá los placeholders `{{...}}` con los datos de tu nuevo dispositivo.
3. Mantené las convenciones de **CSS**, **estructura de páginas** y **capas de software** aunque cambien sensores, protocolos o tablas de base de datos.

---

## Prompt listo para pegar

```text
Diseñá e implementá un firmware ESP32 con interfaz web embebida siguiendo el sistema de diseño y arquitectura del proyecto WFT-02 (Stilux_4). No copies la lógica de precios/VOX/RS-485 salvo que yo lo pida; sí replicá el look & feel, la estructura de archivos y los patrones de UX/backend web.

CONTEXTO DEL NUEVO PROYECTO
- Nombre del dispositivo: {{NOMBRE_DISPOSITIVO}}
- Hostname OTA / AP WiFi: {{HOSTNAME}}
- Funcionalidades principales: {{LISTA_FUNCIONALIDADES}}
- Pines GPIO relevantes: {{PINES}}
- APIs o protocolos externos: {{HTTP_UDP_MQTT_RS485_ETC}}
- Bases de datos / tablas: {{ESQUEMA_DB_OPCIONAL}}

IDENTIDAD VISUAL (obligatorio)
- Tema oscuro industrial, estilo panel de control de estación de servicio.
- Paleta CSS en :root:
  --bg-dark: #0b1120
  --bg-card: #0f172a
  --border-color: #1e293b
  --text-main: #f8fafc
  --text-muted: #94a3b8
  --accent-blue: #38bdf8
  --success: #10b981
  --warning: #f59e0b
  --danger: #ef4444
- Tipografía UI: Inter (Google Fonts) 400/600/700/800.
- Tipografía de valores “en vivo” / numéricos destacados: DSEG7 Classic (CDN dseg) con glow blanco suave.
- Contenedor máximo 900px centrado, padding body 15px.
- Cards: fondo --bg-card, borde 1px --border-color, border-radius 12px, padding 20px.
- Títulos de sección (.card-title): color --accent-blue, 16px bold, borde inferior separador.

COMPONENTES UI (reutilizar nombres de clase)
- .header: barra superior con título + badges de estado (WiFi, uptime).
- .badge + .dot (.green | .orange | .red): indicadores con halo luminoso.
- .stats-grid + .stat-box: métricas en rejilla; variantes:
  - .stats-grid-devices → repeat(3, minmax(0,1fr)) en una sola fila.
  - .stats-grid-telemetry → repeat(N, minmax(0,1fr)) en una sola fila.
  Valores con font-size clamp(10px, 1.35vw, 14px); labels 8px uppercase.
- .btn: outline ghost; hover invierte a fondo borde. Variantes .btn-success, .btn-warning, .btn-danger con fondo semitransparente del color semántico.
- .btn-toolbar-row: fila de acciones sin wrap; botones flex 1 1 0; font clamp 9–12px; una sola línea en móvil.
- .status + .success | .error | .info: banners de feedback (display:none por defecto; mostrar con JS tras fetch).
- Formularios: inputs/select sobre fondo #000, borde --border-color, focus --accent-blue.
- Tablas de configuración: th uppercase azul, td con borde inferior sutil.

ARQUITECTURA DE PÁGINAS
1. Página principal (GET / y /dashboard o /cartel):
   - Header: nombre producto + badges WiFi (calidad + dBm) + uptime.
   - Card “Vista en Tiempo Real”: filas label | valor grande (DSEG7).
   - Card “Información del Dispositivo”: MAC, serial, versión firmware (desde BD si aplica). Sin mostrar IP (el usuario ya está conectado).
   - Card “Telemetría del Sistema”: contadores de comunicación / errores / UDP / API en una fila. Sin métricas irrelevantes (ej. memoria libre).
   - Card “Opciones Avanzadas”: .btn-toolbar-row con acciones principales.
   - Footer institucional con enlaces WFT-02 / Sys-SRL (opcional según marca).
   - Auto-refresh: setInterval(() => location.reload(), 10000) solo en la página principal, no en formularios de configuración.

2. Panel OTA/admin (GET /ota):
   - Misma hoja de estilos.
   - Login por cookie HttpOnly: hash SHA-256(password + salt fijo), no password en claro.
   - Grid 2 columnas: firmware OTA (drag & drop .bin) | IP estática (DHCP / guardar).
   - Card “Acciones del Sistema”: Reiniciar + Restaurar fábrica.
   - Tras POST reinicio/reset: página HTML mínima con banda verde (.status), icono ✓, barra de progreso 10s y reintento de fetch a origin cada 1s hasta recuperar la web (no responder JSON crudo al usuario).

3. Página de configuración avanzada (ej. /config):
   - Tabla editable por filas.
   - Botones Guardar | Recargar | Volver al panel.
   - Sin auto-refresh (evitar perder datos del formulario).

ARQUITECTURA FIRMWARE (capas)
- Stilux_4.ino: setup()/loop() mínimos; globals MySQL/WiFi; funciones transversales (sanitizeSQL, logs BD).
- AppConfig.h: namespace Config con TODAS las constantes (pines, timeouts, puertos, intervalos). Sin magic numbers en el resto del código.
- SystemController: orquestador único del loop(); orden recomendado:
  1) webInterface.handleClient()
  2) ArduinoOTA.handle()
  3) controlLEDs() — no bloqueante, al inicio del ciclo
  4) pollNetworkRecoveryIfNeeded() — Internet cacheado, no verificarInternet() en hot path
  5) protocolos de campo (UDP, RS-485, etc.)
  6) telemetría / sync periódico con intervalos millis()
- WebInterfaceManager: WebServer, rutas REST, generación HTML, auth OTA/voxconfig.
- WebUI_HTML.h: CSS base + HTML_CHUNK_* en PROGMEM (fragmentos estáticos); contenido dinámico en C++ String con reserve().
- *Manager por dominio: PriceManager, RS485Manager, ConfigManager, PriceRouting — cada uno dueño de su estado; el controlador solo coordina.
- Credentials.h + Encrypt.h: secretos ofuscados; no commitear passwords reales.

PATRONES API WEB
- JSON con ArduinoJson; errores: { "error": "mensaje" }; éxito: { "status": "success", "message": "..." }.
- Endpoints típicos:
  GET  /getprices o /api/status → estado completo
  GET  /precios o /api/values → lectura simple
  POST /precios → escritura con validación
  POST /consultar → acción que golpea hardware y devuelve JSON
  GET  /test → prueba de enlace
  POST /update → flags de configuración (auto_refresh, etc.)
- Registrar lastActivityTime = millis() en cada handler HTTP para timeouts de inactividad de sistemas externos.
- Contadores expuestos en UI: udpRxCount, apiHitCount, tx/rx del bus de campo.

PATRONES UX / FEEDBACK
- Acciones async: mostrar .status.info durante la operación; .success o .error al terminar; ocultar a los 3s.
- Confirm() antes de reinicio o factory reset.
- Factory reset: WiFiManager.resetSettings() + clearStaticIpPreferences() + ESP.restart().
- Mensajes de reinicio: HTML coherente con panel OTA, no {"message":"..."} visible en el navegador.

PATRONES DE DATOS Y PERSISTENCIA
- Preferences (NVS) por namespace: static_ip, stilux_route, miles, etc.
- PriceRouting-style: struct LineRoute por índice; saveRoute/loadRoute con claves route_0..n.
- Sincronización BD: conexión non-blocking con timeout corto; no bloquear loop > 1s.
- sanitizeSQL() en todo valor interpolado en queries.

SEGURIDAD MÍNIMA
- Cookie de sesión admin = SHA256(password + "StiluxSalt2025") o salt propio del nuevo proyecto.
- HttpOnly en Set-Cookie.
- escapeHtmlAttr() al volcar strings de BD en HTML.

RESTRICCIONES DE IMPLEMENTACIÓN
- Código en español para UI y logs de usuario; identificadores en inglés.
- Sin dependencias web pesadas: CSS inline o PROGMEM, fetch nativo, sin React.
- Mobile-first: @media (max-width: 600px) para header en columna y botones full-width salvo .btn-toolbar-row.
- HTML servido por ESP32: preferir sendContent_P para chunks PROGMEM en páginas largas.

ENTREGABLES ESPERADOS
1. AppConfig.h con constantes del nuevo hardware.
2. WebUI_HTML.h con design system completo (copiar variables y componentes de arriba).
3. WebInterfaceManager con rutas y buildMainHTML() siguiendo la estructura de cards.
4. SystemController (o equivalente) con loop ordenado y no bloqueante.
5. Documentar en comentarios qué reemplaza a PriceManager/RS485 en el nuevo dominio.

Validá que la página principal se actualice sola cada 10 segundos y que reinicio/reset muestren la página de estado con barra de progreso, no JSON.
```

---

## Sistema de diseño — referencia detallada

### Paleta y tokens

| Token | Valor | Uso |
|-------|-------|-----|
| `--bg-dark` | `#0b1120` | Fondo de página |
| `--bg-card` | `#0f172a` | Cards, header |
| `--border-color` | `#1e293b` | Bordes, separadores |
| `--text-main` | `#f8fafc` | Texto principal |
| `--text-muted` | `#94a3b8` | Labels, subtítulos |
| `--accent-blue` | `#38bdf8` | Títulos, links, focus |
| `--success` | `#10b981` | OK, precios consultados, progreso |
| `--warning` | `#f59e0b` | Reiniciar, WiFi regular |
| `--danger` | `#ef4444` | Errores, factory reset |
| `--glow-white` | `rgba(255,255,255,0.4)` | text-shadow en displays DSEG7 |

### Tipografía

```css
@import url('https://fonts.googleapis.com/css2?family=Inter:wght@400;600;700;800&display=swap');
@import url('https://cdn.jsdelivr.net/npm/dseg@0.46.0/css/dseg.css');

* { font-family: 'Inter', sans-serif; }
.price-value { font-family: 'DSEG7 Classic', monospace; font-style: italic; }
```

### Layout de la página principal

```
┌─────────────────────────────────────────────────────────┐
│ HEADER: WFT-02           [WiFi badge] [UP: hh:mm:ss]     │
├─────────────────────────────────────────────────────────┤
│ CARD: Vista en Tiempo Real                              │
│   PRODUCTO A                              $1234         │
│   PRODUCTO B                              $2.222        │
├─────────────────────────────────────────────────────────┤
│ CARD: Información del Dispositivo (1 fila × 3 cols)    │
│   [MAC]  [NRO SERIE]  [VERSIÓN FIRMWARE]                │
├─────────────────────────────────────────────────────────┤
│ CARD: Telemetría del Sistema (1 fila × N cols)         │
│   [TX] [RX] [ERROR] [UDP] [API]                         │
│   Debug trama (monospace, color sutil)                  │
├─────────────────────────────────────────────────────────┤
│ CARD: Opciones Avanzadas                                │
│   [Btn][Btn][Btn][Btn][Btn]  ← .btn-toolbar-row         │
│   #statusMessage                                        │
├─────────────────────────────────────────────────────────┤
│ Footer: acerca de / enlaces                             │
└─────────────────────────────────────────────────────────┘
```

### Componente: fila de acciones (toolbar)

```css
.btn-toolbar-row {
  display: flex;
  flex-wrap: nowrap;
  justify-content: center;
  gap: 5px;
  width: 100%;
}
.btn-toolbar-row .btn {
  flex: 1 1 0;
  min-width: 0;
  font-size: clamp(9px, 1.65vw, 12px);
  padding: 8px 4px;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}
```

### Componente: banner de estado

```css
.status { padding: 12px; border-radius: 6px; font-weight: 600; text-align: center; display: none; }
.success { background: rgba(16,185,129,0.2); color: var(--success); border: 1px solid var(--success); }
.error   { background: rgba(239,68,68,0.2);  color: var(--danger);  border: 1px solid var(--danger); }
.info    { background: rgba(56,189,248,0.2);  color: var(--accent-blue); border: 1px solid var(--accent-blue); }
```

Uso en JavaScript:

```javascript
const el = document.getElementById('statusMessage');
el.textContent = '✅ Operación exitosa';
el.className = 'status success';
el.style.display = 'block';
setTimeout(() => { el.style.display = 'none'; }, 3000);
```

### Página de reinicio / reset (post-acción)

- Fondo `--bg-dark`, card centrada.
- Banda `.status` con cuadrado verde y ✓.
- Barra de progreso 10 s (`linear-gradient` verde).
- Tras 10 s: `fetch(origin + '/', { cache: 'no-store' })` cada 1 s; al `response.ok` → `location.replace(origin + '/')`.

---

## Arquitectura de software — referencia

### Mapa de archivos (Stilux_4)

| Archivo | Responsabilidad |
|---------|-----------------|
| `Stilux_4.ino` | Entry point, MySQL global, helpers BD, `loop()` delega en `SystemController` |
| `AppConfig.h` | Constantes centralizadas (`namespace Config`) |
| `SystemController.h` | Setup, loop, UDP, sync RS-485, LEDs, recuperación red |
| `WebInterfaceManager.h` | HTTP server, HTML dinámico, APIs REST, OTA UI |
| `WebUI_HTML.h` | CSS + fragmentos HTML en `PROGMEM` (`HTML_CHUNK_0..N`) |
| `PriceManager.h` | Estado de dominio (precios), pending sync |
| `RS485Manager.h` | Bus serial al cartel físico |
| `PriceRouting.h` | Mapeo producto ↔ línea (Preferences) |
| `ConfigManager.h` | Líneas de cartel en NVS |
| `Credentials.h` / `Encrypt.h` | Variables globales y secretos |
| `Storage.h` | SPIFFS `/config.dat` legacy |

### Orden del `loop()` (patrón no bloqueante)

```
handleClient → OTA → controlLEDs → networkRecovery
→ UDP / buses de campo → telemetría / sync con intervalos
→ delay(10) mínimo al final
```

Reglas:

- No llamar a comprobaciones HTTP largas en cada iteración; usar **cache** + intervalo (`INTERNET_CHECK_INTERVAL_MS`).
- `controlLEDs()` y botón GPIO compartido: máquina de estados con debounce; lectura al **inicio** del loop.
- Sincronización con hardware: flag `pendingChanges` + reintento cada 1 s, no spin wait.

### Patrón HTML en ESP32

1. **Estático grande** → `const char HTML_CHUNK_X[] PROGMEM`.
2. **Dinámico** → `String html; html.reserve(N);` + concatenación en `buildXxxHTML()`.
3. **Páginas muy largas** → `server.setContentLength(CONTENT_LENGTH_UNKNOWN)` + `sendContent_P` por trozos.
4. **Un solo CSS base** duplicado en cada chunk que define página completa (limitación PROGMEM); mantener bloques idénticos al copiar.

### Autenticación admin (cookie)

```cpp
// Hash: SHA256(password + "StiluxSalt2025")
server.sendHeader("Set-Cookie",
  "STILUX_AUTH=" + getSHA256Hash(currentPassword + "StiluxSalt2025") +
  "; Path=/; Max-Age=3600; HttpOnly");
```

### API JSON — formas estándar

**Error:**

```json
{ "error": "Descripción del problema" }
```

**Éxito:**

```json
{ "status": "success", "message": "Texto para el usuario" }
```

**Consulta hardware:**

```json
{ "status": "success", "trama": "...", "precios": ["$1234", "..."] }
```

---

## Mapeo al nuevo proyecto (guía rápida)

| Concepto WFT-02 | Reemplazo genérico en tu proyecto |
|-----------------|-----------------------------------|
| `PriceManager` | `{{Domain}}StateManager` — estado en RAM + pending sync |
| `RS485Manager` | `{{Bus}}Manager` — UART/SPI/I2C/MQTT client |
| `PriceRouting` | `{{Mapping}}Routing` — NVS por canal/sensor |
| Vista en Tiempo Real | Lecturas live de tu dominio |
| Telemetría | Contadores TX/RX, errores, eventos de red |
| `/voxconfig` | `/config` — formulario tabular admin |
| `logPriceChangeToCartelesDB` | `logEventToDB` — auditoría en MySQL opcional |
| UDP VOX | Tu protocolo UDP/TCP/MQTT equivalente |

---

## Checklist de aceptación visual

- [ ] Fondo `#0b1120` y cards `#0f172a` en todas las páginas.
- [ ] Títulos de sección en azul `#38bdf8`.
- [ ] Valores críticos en DSEG7 con glow.
- [ ] Badges WiFi con punto de color y sombra.
- [ ] Toolbar de acciones en **una sola línea** en desktop y móvil.
- [ ] Banners `.status` para feedback de `fetch`.
- [ ] Principal con **reload cada 10 s**; formularios **sin** reload automático.
- [ ] Reinicio con página HTML + barra de progreso, no JSON.
- [ ] Login admin con cookie hash, no password en texto plano en cookie.

---

## Licencia / marca

Footer de referencia (opcional en forks):

> Interface desarrollada para **WFT-02** por **Sistemas y Servicios SRL**.  
> Panel cloud: [carteldigital.sys-srl.com.ar](https://carteldigital.sys-srl.com.ar)

Adaptá nombres y enlaces a la marca del nuevo producto manteniendo la misma jerarquía visual.

---

*Generado a partir del estado del repositorio Stilux_4 — Mayo 2026.*
