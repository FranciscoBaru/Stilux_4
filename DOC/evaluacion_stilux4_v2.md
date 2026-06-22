# 🔍 Re-Evaluación Exhaustiva del Proyecto WFT-02
## Firmware ESP32 para Control de Carteles de Precios (WFT-02)
### Post-Refactorización Fases 1 y 2 — Mayo 2026

---

## 📊 Resumen de Puntuación Comparativa

| Categoría | Antes | Ahora | Δ | Nivel Actual |
|---|:---:|:---:|:---:|---|
| **Robustez** | 38 | 50 | +12 | 🟡 Aceptable |
| **Limpieza del Código** | 25 | 32 | +7 | 🔴 Crítico |
| **Buenas Prácticas** | 30 | 40 | +10 | 🟠 Deficiente |
| **Confiabilidad** | 42 | 52 | +10 | 🟡 Aceptable |
| **Funcionalidad** | 65 | 72 | +7 | 🟢 Buena |
| **Profesionalidad** | 28 | 38 | +10 | 🟠 Deficiente |
| **Seguridad** | 20 | 42 | +22 | 🟡 Aceptable |
| **Mantenibilidad** | 22 | 30 | +8 | 🔴 Crítico |
| **Escalabilidad** | 30 | 35 | +5 | 🔴 Crítico |
| **Eficiencia de Memoria** | 35 | 42 | +7 | 🟡 Aceptable |
| **NOTA GLOBAL** | **33** | **44** | **+11** | 🟠 **Deficiente** |

> [!NOTE]
> La mejora de +11 puntos refleja cambios reales en seguridad y estabilidad. Sin embargo, la deuda técnica estructural heredada del proyecto original sigue siendo el factor limitante más grande. El código **funciona**, pero no está en condiciones de mantenimiento profesional.

---

## ✅ Lo Que Mejoró (Fases 1-2)

### 1. Seguridad (+22 puntos) — El mayor avance
- **Autenticación SHA-256**: Las cookies de `/ota` y `/voxconfig` ahora usan hashing con `mbedtls` y un salt (`StiluxSalt2025`), eliminando la exposición de contraseñas en texto plano
- **Sanitización SQL**: Se implementó `sanitizeSQL()` y se aplicó a todas las consultas de inserción/selección, mitigando inyección SQL básica
- **Credenciales cifradas**: `Encrypt.h` usa XOR con clave de 32 bytes para proteger credenciales en el binario. No es AES, pero es mejor que texto plano hardcodeado
- **Credenciales dinámicas**: `ConfigManager.h` ya no tiene `"admin"/"adminsys-srl"` hardcodeados; usa `getMySQLUser()`/`getMySQLPass()`

### 2. Estabilidad (+12 puntos)
- **`ESP.restart()` eliminado de `getWifiQualityString()`**: Se eliminó el reinicio fantasma que ocurría cuando la señal WiFi caía por debajo de -80 dBm
- **Timeouts MySQL reducidos**: `connectNonBlocking` de 5s → 1s en múltiples funciones, evitando bloqueo prolongado del `loop()`
- **Corrección de rutas web**: `/ota` ahora acepta `HTTP_ANY` (antes solo GET, y el formulario de login usaba POST → 404). `/voxconfig` POST ahora detecta intentos de login y los redirige correctamente

### 3. Arquitectura Modular (parcial)
- **Separación en headers**: `RS485Manager.h`, `PriceManager.h`, `WebInterfaceManager.h`, `SystemController.h`, `AppConfig.h`, `PriceRouting.h`, `ConfigManager.h`, `Storage.h` — cada módulo tiene responsabilidad definida
- **Namespace `Config`**: Constantes centralizadas en `AppConfig.h` con valores semánticos
- **Interfaz web moderna**: Dark mode con glassmorphism, chunked response para OTA y VoxConfig

---

## 🔴 Problemas Críticos que Persisten

### 1. `ESP.restart()` TODAVÍA PRESENTE en `getWifiSignalStrength()` (Stilux_4.ino:811)

```cpp
// Stilux_4.ino línea 800-813
String getWifiSignalStrength(int rssi) {
  if (rssi >= -40) return "Excelente";
  if (rssi > -50) return "Muy buena";
  if (rssi > -60) return "Buena";
  if (rssi > -70) return "Regular";
  if (rssi > -80) return "Debil";
  ESP.restart();           // ⚠️ REINICIO FANTASMA — SIGUE AQUÍ
  return "Muy débil";      // ← Código muerto (nunca se ejecuta)
}
```

> [!CAUTION]
> Esta es una **bomba de tiempo activa**. Cualquier caída momentánea de señal WiFi por debajo de -80 dBm provoca un reinicio inmediato del dispositivo. Se corrigió en `WebInterfaceManager.h::getWifiQualityString()` pero **no** en esta función global del `.ino` que es llamada por `TestWiFi()` y `CheckAndInsertDispositivo()`.

### 2. `TestWiFi()` bloquea el loop por 8 segundos (Stilux_4.ino:739)

```cpp
while (millis() - startTime < 8000) {  // ⚠️ BLOQUEANTE 8 SEGUNDOS
  if (conn.connectNonBlocking(...) != RESULT_FAIL) {
    connected = true;
    break;
  }
  Serial.print(".");
  delay(100);
  yield();
}
```

> [!WARNING]
> Mientras esta función se ejecuta, **toda la comunicación RS-485, UDP y HTTP queda congelada**. El cartel no procesa precios, la interfaz web no responde, y los comandos VOX se pierden.

### 3. Código MySQL duplicado masivamente (~7 veces el mismo patrón)

El patrón "conectar → verificar → ejecutar → cerrar" se repite en **al menos 7 funciones** sin abstracción:

| Función | Archivo | Línea | Conexión | Base |
|---|---|:---:|---|---|
| `logPriceChangeToCartelesDB()` | Stilux_4.ino | 193 | cartelesConn | CARTELES |
| `checkAndInsertCarteles()` | Stilux_4.ino | 272 | cartelesConn | CARTELES |
| `logRS485StatusChange()` | Stilux_4.ino | 356 | cartelesConn | CARTELES |
| `logVOXStatusChange()` | Stilux_4.ino | 424 | cartelesConn | CARTELES |
| `insertPoleoRecord()` | Stilux_4.ino | 483 | cartelesConn | CARTELES |
| `CheckAndInsertDispositivo()` | Stilux_4.ino | 613 | conn | IOT |
| `TestWiFi()` | Stilux_4.ino | 717 | conn | IOT |
| `LoadAllData()` | Stilux_4.ino | 848 | conn | IOT |
| `StatusReset()` | Stilux_4.ino | 1121 | conn | IOT |
| `syncWithCartelDB()` | SystemController.h | ~900 | cartelesConn | CARTELES |

Cada función tiene su propia lógica de conexión, su propia variable `connecting`, sus propios timeouts. **Es el problema #1 de mantenibilidad**.

### 4. Variables globales excesivas (~40+ en Credentials.h)

A pesar de la limpieza parcial (se comentaron algunas), aún hay ~40 variables globales activas:

```cpp
// Credentials.h — ejemplos de las que SIGUEN activas
int site=0;
String pos_1="";
String pos_2="";
double dPreUni = 0.0;
String sProducto = "";
String Detalle = "";
String myPass = "";
int Autonomo=0;
int debug=0;
int contadorcito=0;    // ← nombre no descriptivo
int nContRST=0;        // ← nombre no descriptivo
```

Muchas de estas variables son legado del proyecto de monederos/dispensers y **no se usan** en la funcionalidad de carteles, pero siguen consumiendo RAM.

### 5. `struct Registro` duplica `DeviceConfig` (Stilux_4.ino:815-843)

```cpp
struct Registro {       // ← 24 campos String = ~500+ bytes en heap
  String site;
  String pos_1;
  // ... 22 campos más
};
Registro registros[5];  // ← Array de 5 pero SOLO SE USA [0]
```

Este struct es idéntico en propósito a `Storage.h::DeviceConfig` pero usa `String` en lugar de `char[]`, duplicando la huella de memoria.

### 6. `LoadAllData()` tiene un `delay(2000)` bloqueante (línea 861)

```cpp
ESP32_MySQL_Query query_mem = ESP32_MySQL_Query(&conn);
delay(2000);  // ⚠️ 2 SEGUNDOS DE BLOQUEO DURO
if (!query_mem.execute(query.c_str())) {
```

### 7. Servidor MySQL con prefijo `https://` erróneo (línea 150-151)

```cpp
char Myserver[] = "https://epagos.sys-srl.com.ar";
// ← La librería ESP32_MySQL espera un hostname puro, no una URL
// ← Debería ser: "epagos.sys-srl.com.ar"
```

> [!WARNING]
> Esto probablemente funciona por accidente (la resolución DNS ignora el prefijo) pero es técnicamente incorrecto y puede causar fallos con ciertos resolvers.

### 8. `StatusReset()` llama `ESP.restart()` sin protección (línea 1143)

```cpp
if (nResetValue == 1) {
  ESP.restart();  // ⚠️ Sin guardar estado, sin cerrar conexiones
}
```

---

## 🟡 Problemas Moderados

### 9. `WebInterfaceManager.h` tiene 1575 líneas y 69KB
Es el archivo más grande del proyecto. Mezcla lógica de autenticación, HTML generado por concatenación de strings, manejo de formularios, y API REST. Debería dividirse en al menos 3 archivos.

### 10. `SystemController.h` tiene 1350 líneas y 50KB
Similar al punto anterior. La clase `SystemController` hace demasiado: WiFi, OTA, UDP, RS-485, MySQL, LEDs, botón, precios.

### 11. HTML embebido en C++ (~47KB en `WebUI_HTML.h`)
Las páginas HTML están almacenadas como strings C++ concatenados o como `PROGMEM`. Esto complica enormemente la edición del frontend y consume flash innecesariamente.

### 12. Cifrado XOR con clave estática en `Encrypt.h`
La "encriptación" es un XOR simple con una clave hardcodeada de 32 bytes. Cualquiera que extraiga el binario puede revertir las credenciales. No es un problema bloqueante pero da falsa sensación de seguridad.

### 13. Credenciales MySQL por defecto en `ConfigManager.h` (línea 109-110)
```cpp
cfg.dbUser = preferences.getString("dbUser", "admin");
cfg.dbPassword = preferences.getString("dbPassword", "adminsys-srl");
```
Los **valores por defecto** del fallback siguen siendo las credenciales hardcodeadas originales.

### 14. `verificarInternet()` hace 3 peticiones HTTP secuenciales (15s potencial)
```cpp
for (int i = 0; i < 3; i++) {
  http.setTimeout(5000);        // 5s por servidor
  int codigo = http.GET();      // Puede bloquear 5s
}
// Total peor caso: 15 segundos de bloqueo
```

### 15. Pin GPIO15 compartido entre LED y Botón
```cpp
pinMode(Config::LED_WIFI_STATUS_PIN, INPUT_PULLUP);  // Leer botón
delayMicroseconds(10);
int buttonState = digitalRead(Config::LED_WIFI_STATUS_PIN);
// ... luego ...
pinMode(Config::LED_WIFI_STATUS_PIN, OUTPUT);          // Controlar LED
```

Esto funciona pero es frágil. Un cambio accidental de timing puede causar lecturas falsas.

---

## 📐 Métricas del Código

| Métrica | Valor | Evaluación |
|---|:---:|---|
| **Líneas totales (sin build/)** | ~4,500+ | Excesivo para la funcionalidad |
| **Archivo más grande** | WebInterfaceManager.h (69KB) | 🔴 Muy grande |
| **Variables globales** | ~40+ | 🔴 Excesivas |
| **Funciones MySQL duplicadas** | 10+ | 🔴 Duplicación masiva |
| **`ESP.restart()` sin protección** | 3 instancias | 🔴 Riesgo de estabilidad |
| **`delay()` bloqueantes en loop** | 5+ instancias | 🟠 Problema de responsividad |
| **Archivos `.h` con lógica** | 8 | 🟡 Aceptable para Arduino |
| **Clases con responsabilidad clara** | 6 de 8 | 🟡 Mejora notable |
| **Sanitización SQL** | ✅ Implementada | 🟢 Correcto |
| **Auth cookies con hash** | ✅ SHA-256 | 🟢 Correcto |
| **Credenciales no hardcodeadas** | ✅ Parcial | 🟡 Falta fallback en ConfigManager |

---

## 🎯 Plan de Acciones Inmediatas (Prioridad)

### ⚡ Prioridad 1 — Correcciones de 5 minutos (Alto Impacto)

#### A. Eliminar `ESP.restart()` de `getWifiSignalStrength()` (Stilux_4.ino:811)
```diff
-  ESP.restart();
-  return "Muy débil";
+  return "Muy débil";
```

#### B. Corregir hostname MySQL (Stilux_4.ino:150-151)
```diff
-char Myserver[] = "https://epagos.sys-srl.com.ar";
+char Myserver[] = "epagos.sys-srl.com.ar";
```

#### C. Eliminar credenciales por defecto en ConfigManager.h (líneas 109-110)
```diff
-cfg.dbUser = preferences.getString("dbUser", "admin");
-cfg.dbPassword = preferences.getString("dbPassword", "adminsys-srl");
+cfg.dbUser = preferences.getString("dbUser", getMySQLUser());
+cfg.dbPassword = preferences.getString("dbPassword", getMySQLPass());
```

### 🔧 Prioridad 2 — Refactorización Estructural (1-2 horas)

#### D. Crear `MYSQLManager.h`
Extraer TODA la lógica de conexión MySQL a un solo módulo con:
- Un método `connectToIOT()` y `connectToCarteles()` con timeout configurable
- Un método `executeQuery(conn, query)` con manejo de errores unificado
- Eliminación de las 7+ funciones de conexión duplicadas

#### E. Reducir `TestWiFi()` timeout de 8s → 1s
```diff
-while (millis() - startTime < 8000) {
+while (millis() - startTime < 1000) {
```

#### F. Eliminar `Registro registros[5]` y usar `DeviceConfig`
La struct `Registro` en línea 815 es redundante con `Storage.h::DeviceConfig`.

### 🏗️ Prioridad 3 — Arquitectura (Sesión completa)

#### G. Dividir `WebInterfaceManager.h` en:
- `WebRoutes.h` — Definición de rutas y handlers
- `WebAuth.h` — Lógica de autenticación
- `WebOTA.h` — Panel OTA y actualización

#### H. Proteger `StatusReset()` y `ESP.restart()` globales
Agregar guardado de estado antes de cualquier reinicio.

#### I. Migrar HTML a PROGMEM puro
Mover todo el HTML generado por concatenación a arrays `PROGMEM` con `sendContent_P()`.

---

## 🏆 Conclusión

El proyecto ha mejorado de **33/100 a 44/100**. Las mejoras más significativas están en **seguridad** (+22) y **estabilidad** (+12), ambas áreas donde el riesgo operativo era más alto.

Sin embargo, el factor limitante principal sigue siendo la **deuda técnica estructural**:
- El archivo `Stilux_4.ino` (1158 líneas) contiene **toda la lógica MySQL** sin abstracción
- El código de conexión a base de datos está copiado y pegado ~10 veces
- Persisten **3 instancias** de `ESP.restart()` sin protección
- La función `getWifiSignalStrength()` **todavía reinicia** el dispositivo ante señal débil

> [!IMPORTANT]
> **La acción más urgente** (5 minutos, máximo impacto): eliminar el `ESP.restart()` de `getWifiSignalStrength()` en la línea 811 de `Stilux_4.ino`. Esta corrección sola elimina el riesgo de reinicio aleatorio más probable en producción.

La próxima fase de refactorización (crear `MYSQLManager.h`) es la que más puntos aportará a la nota global, ya que atacará simultáneamente los problemas de **limpieza**, **mantenibilidad**, **duplicación** y **robustez**.
