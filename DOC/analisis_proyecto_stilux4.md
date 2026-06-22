# 🔍 Análisis Exhaustivo del Proyecto WFT-02
## Firmware ESP32 para Control de Carteles de Precios (WFT-02)

---

## 📊 Resumen de Puntuación

| Categoría | Puntuación | Nivel |
|---|:---:|---|
| **Robustez** | 38/100 | 🔴 Crítico |
| **Limpieza del Código** | 25/100 | 🔴 Crítico |
| **Buenas Prácticas** | 30/100 | 🔴 Crítico |
| **Confiabilidad** | 42/100 | 🟠 Deficiente |
| **Funcionalidad** | 65/100 | 🟡 Aceptable |
| **Profesionalidad** | 28/100 | 🔴 Crítico |
| **Seguridad** | 20/100 | 🔴 Crítico |
| **Mantenibilidad** | 22/100 | 🔴 Crítico |
| **Escalabilidad** | 30/100 | 🔴 Crítico |
| **Eficiencia de Memoria** | 35/100 | 🔴 Crítico |
| **NOTA GLOBAL** | **33/100** | 🔴 **Crítico** |

> [!CAUTION]
> Este proyecto, aunque funcional en su objetivo primario (comunicar precios VOX → cartel RS-485), presenta **deficiencias arquitectónicas severas** que comprometen su estabilidad a largo plazo, su seguridad y su capacidad de evolución. No está listo para producción industrial sin una refactorización profunda.

---

## 1. 🏗️ ARQUITECTURA Y ESTRUCTURA (25/100)

### 1.1 Problema Fundamental: Todo en archivos `.h`

El proyecto tiene **todo el código ejecutable dentro de archivos de cabecera (.h)**, incluyendo definiciones de clases completas, variables globales e instancias:

```
Stilux_4.ino          → 42.8 KB (1146 líneas) — lógica MySQL, funciones globales
SystemController.h    → 50.7 KB (1350 líneas) — controlador principal COMPLETO
WebInterfaceManager.h → 68.6 KB (1555 líneas) — servidor web COMPLETO
WebUI_HTML.h          → 47.5 KB (1050 líneas) — HTML/CSS/JS embebido
PriceManager.h        → 24.8 KB (653 líneas) — gestor de precios COMPLETO
Credentials.h         → 6.4 KB (102 líneas) — ¡VARIABLES GLOBALES!
ftp_update.h          → 10.6 KB (372 líneas) — OTA por FTP COMPLETA
```

> [!WARNING]
> **Impacto**: Un solo cambio en cualquier `.h` fuerza la recompilación de **todo** el proyecto. Archivos de 68 KB con HTML embebido son extremadamente difíciles de mantener y depurar.

### 1.2 Acoplamiento extremo entre módulos

```mermaid
graph TD
    A[Stilux_4.ino] -->|variables globales| B[Credentials.h]
    A -->|include| C[SystemController.h]
    C -->|include| D[WebInterfaceManager.h]
    D -->|include| E[WebUI_HTML.h]
    D -->|usa directamente| B
    C -->|usa directamente| B
    A -->|include| F[ftp_update.h]
    F -->|usa| B
    D -->|usa extern| G[sMac, MyIP, myPass...]
    C -->|usa extern| G
    
    style G fill:#ff4444,color:white
    style B fill:#ff6666,color:white
```

Hay **~50 variables globales** dispersas por `Credentials.h` y `Stilux_4.ino` que son accedidas por `extern` desde los módulos. Esto crea un acoplamiento que hace imposible testear cualquier módulo de forma aislada.

---

## 2. 🔐 SEGURIDAD (20/100)

### 2.1 Credenciales hardcodeadas y expuestas

En [Credentials.h](file:///m:/Arduino/Carteleria_Stilux/Stilux_4/Credentials.h):
```cpp
// Línea 29: Número de serie HARDCODEADO
String Serials="202507260001";

// Línea 37: Clave maestra en binario (Encrypt.h líneas 99-104)
const byte Encrypt::MASTER_KEY[32] = {
    0x3A, 0x7F, 0xC2, 0x9B, ...
};
```

### 2.2 Cifrado XOR trivial

El sistema de "encriptación" en [Encrypt.h](file:///m:/Arduino/Carteleria_Stilux/Stilux_4/Encrypt.h) es un **XOR simple** con una clave fija de 32 bytes:

```cpp
byte encrypted = input[i] ^ MASTER_KEY[i % sizeof(MASTER_KEY)];
```

> [!CAUTION]
> **XOR con clave fija es reversible trivialmente.** Cualquier persona con acceso al binario del firmware puede extraer la clave maestra y descifrar TODAS las credenciales (MySQL, FTP, OTA, API YPF). No ofrece seguridad real alguna.

### 2.3 Credenciales MySQL default en ConfigManager

En [ConfigManager.h](file:///m:/Arduino/Carteleria_Stilux/Stilux_4/ConfigManager.h#L34-L38):
```cpp
DeviceConfig() {
    dbUser = "admin";
    dbPassword = "adminsys-srl";  // ⚠️ Contraseña por defecto
}
```

### 2.4 Autenticación web frágil

La autenticación para `/ota` y `/voxconfig` usa cookies con la contraseña en texto plano:
```
Set-Cookie: STILUX_AUTH=<contraseña_en_claro>
```

### 2.5 SQL Injection

**TODAS** las consultas MySQL se construyen por concatenación de strings sin sanitización:
```cpp
String query = "SELECT ... WHERE MAC='" + sMac + "' LIMIT 1";
String insertQuery = "INSERT INTO ... VALUES ('" + sMac + "'," + ...
```

---

## 3. 🧹 LIMPIEZA DEL CÓDIGO (25/100)

### 3.1 Variables duplicadas y nombres inconsistentes

| Variable | Uso | Problema |
|---|---|---|
| `Serials` vs `serial` | Nro de serie | Dos variables para lo mismo |
| `myPass` vs `Password` | Contraseña | Se cargan de la DB pero la relación es confusa |
| `sMac` vs `deviceCfg.mac` | MAC Address | Duplicación |
| `MyIP` vs `deviceCfg.ipDevice` | IP local | Duplicación |
| `nContRST` | Contador reset | Nombre críptico sin contexto |
| `bSinWiFi` | Estado WiFi | Nombre confuso (double negative) |
| `bInicializo` | Inicialización | Typo: "inicializó" |
| `contadorcito` | Contador envío | Nombre no profesional |

### 3.2 Código heredado sin limpiar

En [Credentials.h](file:///m:/Arduino/Carteleria_Stilux/Stilux_4/Credentials.h) hay **~40 variables globales** que pertenecen a un proyecto **anterior** (monederos, NFC, dispensers de agua caliente, QR MercadoPago):

```cpp
bool bCospel=false;           // ¿Fichas? No aplica a carteles
bool nfcInitialized = false;  // ¿NFC? No hay NFC en WFT-02
int Pulsador=false;           // ¿Dispenser agua caliente? Irrelevante
int sponsorid=413464665;      // ¿MercadoPago? No se usa
String NombreJPV ="";         // ¿JPV? Módulo inexistente
```

> [!IMPORTANT]
> Hay al menos **25-30 variables globales que NO se usan en este proyecto** pero consumen RAM del ESP32 y generan confusión.

### 3.3 Declaraciones duplicadas

En [Stilux_4.ino](file:///m:/Arduino/Carteleria_Stilux/Stilux_4/Stilux_4.ino#L31-L44):
```cpp
void initializeDevice(); // Línea 31
void initializeDevice(); // Línea 44 — ¡DUPLICADA! con comentario "mantener por compatibilidad"
```

### 3.4 Struct `DeviceConfig` duplicada

Existe una `DeviceConfig` en [Storage.h](file:///m:/Arduino/Carteleria_Stilux/Stilux_4/Storage.h#L11-L39) (con char arrays) y otra `DeviceConfig` completamente distinta en [ConfigManager.h](file:///m:/Arduino/Carteleria_Stilux/Stilux_4/ConfigManager.h#L14-L40) (con Strings). Ambas se incluyen en el mismo proyecto, lo cual es extremadamente confuso.

### 3.5 Scripts Python residuales

Hay **12 scripts Python** de refactorización temporal en el directorio del proyecto:
```
fix_auth.py, fix_ota.py, refactor.py, refactor_ota.py, 
update_html.py, update_design.py, insert_inc.py, etc.
```
Estos deberían eliminarse o moverse a un directorio de herramientas.

---

## 4. 💪 ROBUSTEZ (38/100)

### 4.1 Reinicio abrupto por señal WiFi

En [WebInterfaceManager.h](file:///m:/Arduino/Carteleria_Stilux/Stilux_4/WebInterfaceManager.h#L142-L145):
```cpp
String getWifiQualityString() const {
    // ...
    if (rssi > -80) return "Debil";
    ESP.restart();  // ⚠️ ¡REINICIA SI LA SEÑAL ES < -80 dBm!
    return "Muy débil";
}
```

> [!WARNING]
> Esta función se llama desde `buildCartelHTML()` que se ejecuta cada vez que un usuario carga la página web. Si hay una fluctuación temporal de WiFi, **el ESP32 se reinicia en medio de una respuesta HTTP**, causando corrupción de datos y reconexión innecesaria.

### 4.2 Conexiones MySQL sin timeout adecuado

Cada función MySQL en `Stilux_4.ino` (hay al menos **7 funciones** que abren conexiones MySQL) usa este patrón:

```cpp
if (conn.connectNonBlocking(...) != RESULT_FAIL) {
    while (millis() - start < 5000) {
        if (conn.connected()) break;
        delay(50);  // ⚠️ BLOQUEANTE: hasta 5 segundos
    }
}
```

Combinado con el loop de 200 iteraciones para `StatusReset()` en el loop principal:
```cpp
if (nContRST < 200) { nContRST++; }
else { StatusReset(); }  // Cada ~2 segundos abre conexión MySQL
```

Esto significa que el sistema puede **bloquearse hasta 5 segundos** si el servidor MySQL no responde, afectando la comunicación UDP/RS-485 en tiempo real.

### 4.3 Sin manejo de excepciones en strings

Todas las operaciones con `String` de Arduino (concatenación intensiva) pueden causar **fragmentación de heap**. Con ~68 KB de HTML generado dinámicamente más las operaciones JSON, el ESP32 puede quedarse sin memoria:

```cpp
// En buildCartelHTML() — concatenación masiva
html += "<div class='stat-box'>..." + String(rs485Manager->getTxCount()) + "...";
// Se repite docenas de veces
```

### 4.4 FTP con arrays fijos en stack

En [ftp_update.h](file:///m:/Arduino/Carteleria_Stilux/Stilux_4/ftp_update.h#L139):
```cpp
String list[100];  // ⚠️ 100 Strings en stack = posible stack overflow
```

---

## 5. ⚡ FUNCIONALIDAD (65/100)

### Aspectos positivos:
- ✅ Protocolo UDP VOX bien implementado (máquina de estados, BCC, transacciones)
- ✅ Protocolo RS-485 con BCC de verificación
- ✅ Sistema de routing de precios flexible (5 líneas × 9 productos VOX)
- ✅ Soporte para punto decimal y separador de miles configurable
- ✅ Sincronización bidireccional con base de datos MySQL
- ✅ OTA por web y FTP
- ✅ Interfaz web funcional con auto-refresh
- ✅ Monitoreo de inactividad VOX y RS-485

### Aspectos negativos:
- ❌ La interfaz web se genera **enteramente en C++** con concatenación de strings (imposible de mantener)
- ❌ Las rutas API no tienen rate limiting ni validación exhaustiva
- ❌ El sistema de "poleo" (heartbeat a MySQL) puede fallar silenciosamente
- ❌ No hay watchdog timer explícito (depende del built-in)

---

## 6. 📐 PROFESIONALIDAD (28/100)

### 6.1 Mezcla de idiomas
Español e inglés mezclados inconsistentemente: `bSinWiFi`, `contadorcito`, `Petrolera`, `Pulsador`, `getWifiSignalStrength`, `handleResetButton`.

### 6.2 Comentarios que dicen "mantener por compatibilidad"
Hay múltiples secciones marcadas como "mantener por compatibilidad con v1_3" pero nunca se limpiaron.

### 6.3 Versión inconsistente
En `SystemController.h` line 88: `"WFT-02 - VERSIÓN STL2.1x8"`
En `Credentials.h` line 61: `sVersion="STL3.3bx8"`

### 6.4 Sin sistema de control de versiones evidente
No hay `.gitignore`, no hay versionado semántico, los scripts de refactorización están mezclados con el código fuente.

---

## 7. 💾 EFICIENCIA DE MEMORIA (35/100)

### Estimación de consumo RAM:

| Componente | Estimación |
|---|---|
| ~50 variables globales String | ~4-8 KB |
| WebUI_HTML.h (PROGMEM parcial) | ~20 KB Flash, ~5 KB RAM |
| HTML generado dinámicamente | ~15-30 KB (temporal) |
| PriceManager (5 líneas × struct) | ~2 KB |
| UDP buffer | 128 bytes |
| RS-485 buffer | 128 bytes |
| MySQL connections (2) | ~4 KB |
| Variables no usadas (Credentials.h) | ~2-3 KB desperdiciados |

> [!WARNING]
> El ESP32 tiene ~320 KB de RAM disponible. Con este consumo, quedan márgenes peligrosamente estrechos, especialmente durante operaciones que generan HTML dinámico o realizan conexiones MySQL simultáneas.

---

## 8. 🔄 MANTENIBILIDAD (22/100)

### Tiempo estimado para modificaciones comunes:

| Tarea | Estimación | Razón |
|---|---|---|
| Agregar un campo al dashboard | 2-4 horas | Hay que navegar 68 KB de strings C++ concatenados |
| Cambiar un estilo CSS | 1-2 horas | CSS embebido en strings C++, sin herramientas de desarrollo |
| Agregar una nueva ruta API | 1-2 horas | Razonable gracias a la estructura de lambdas |
| Cambiar protocolo MySQL → MQTT | 40-80 horas | MySQL está profundamente acoplado en 7+ funciones |
| Agregar una 6ta línea de precios | 8-16 horas | Hardcodeado en múltiples archivos como "5" |
| Debug de un problema de precios | 4-8 horas | La lógica de decimal/miles está dispersa en 3 clases |

---

## 9. 🎯 HALLAZGOS CRÍTICOS PRIORIZADOS

### 🔴 Prioridad 1: Riesgo de seguridad inmediato
1. **Credenciales MySQL en texto plano** (reconstituibles trivialmente)
2. **SQL Injection** en todas las consultas
3. **Cookies de autenticación en texto plano**
4. **Clave maestra XOR embebida en el binario**

### 🔴 Prioridad 2: Riesgo de estabilidad
5. **Reinicio abrupto por señal WiFi** en función cosmética
6. **Bloqueo del loop por conexiones MySQL** (hasta 5 segundos)
7. **Fragmentación de heap** por concatenación masiva de strings

### 🟠 Prioridad 3: Deuda técnica
8. **Variables globales no usadas** consumiendo RAM
9. **Struct DeviceConfig duplicada** (Storage.h vs ConfigManager.h)
10. **HTML embebido en C++** imposible de mantener

---

## 10. 📋 PLAN DE ACCIÓN DETALLADO

### Fase 1: Estabilización Inmediata (1-2 días)

| # | Acción | Archivo | Impacto |
|---|---|---|---|
| 1.1 | Eliminar `ESP.restart()` de `getWifiQualityString()` | WebInterfaceManager.h | 🔴 Evita reinicio aleatorio |
| 1.2 | Agregar timeout global al loop MySQL | Stilux_4.ino | 🔴 Evita bloqueo del sistema |
| 1.3 | Eliminar variables globales no usadas | Credentials.h | 🟠 Libera ~2-3 KB RAM |
| 1.4 | Eliminar scripts Python del directorio | Raíz proyecto | 🟢 Limpieza |

### Fase 2: Seguridad Básica (2-3 días)

| # | Acción | Detalle |
|---|---|---|
| 2.1 | Sanitizar todas las consultas SQL | Escapar comillas simples en inputs |
| 2.2 | Usar hash SHA-256 para cookies de sesión | Reemplazar `STILUX_AUTH=<password>` |
| 2.3 | Mover credenciales default a NVS (Preferences) | Eliminar hardcoding |

### Fase 3: Refactorización Arquitectónica (1-2 semanas)

| # | Acción | Detalle |
|---|---|---|
| 3.1 | Separar HTML/CSS/JS en archivos PROGMEM | Reducir tamaño de WebInterfaceManager.h |
| 3.2 | Crear `MYSQLManager.h` | Extraer las 7 funciones MySQL del .ino |
| 3.3 | Unificar `DeviceConfig` | Eliminar versión duplicada en Storage.h |
| 3.4 | Crear sistema de logging centralizado | Reemplazar Serial.println dispersos |
| 3.5 | Implementar watchdog timer explícito | Protección contra deadlocks |

### Fase 4: Migración a MQTT (2-4 semanas)

| # | Acción | Detalle |
|---|---|---|
| 4.1 | Implementar cliente MQTT (PubSubClient) | Reemplazar polling MySQL |
| 4.2 | Diseñar topics: `stilux/{mac}/precios`, `stilux/{mac}/estado` | Publicar cambios en real-time |
| 4.3 | Mantener MySQL como fallback configurable | Transición gradual |
| 4.4 | Implementar buffer offline | Cola de mensajes si MQTT se desconecta |

---

## 11. 🎯 PROMPT DETALLADO PARA REFACTORIZACIÓN

```
CONTEXTO:
Tengo un firmware ESP32 (Arduino IDE 2.3.8) para carteles de precios WFT-02.
El proyecto funciona pero tiene problemas severos de arquitectura, seguridad y mantenibilidad.

ARCHIVOS PRINCIPALES:
- Stilux_4.ino (1146 líneas): Incluye, variables globales, 7+ funciones MySQL legacy
- SystemController.h (1350 líneas): Controlador principal con WiFi, UDP, RS-485
- WebInterfaceManager.h (1555 líneas): Servidor web con TODO el HTML embebido en C++
- WebUI_HTML.h (1050 líneas): Fragments HTML/CSS/JS en PROGMEM
- PriceManager.h (653 líneas): Gestión de precios con lógica de decimales
- Credentials.h (102 líneas): ~50 variables globales, muchas no usadas
- Encrypt.h (168 líneas): Cifrado XOR trivial
- ConfigManager.h, PriceRouting.h, RS485Manager.h, Storage.h, ftp_update.h

PROBLEMAS CRÍTICOS A RESOLVER:
1. ESP.restart() dentro de getWifiQualityString() causa reinicio aleatorio
2. ~30 variables globales en Credentials.h no se usan y desperdician RAM
3. Struct DeviceConfig duplicada entre Storage.h y ConfigManager.h
4. Todas las consultas SQL son vulnerables a injection
5. Conexiones MySQL bloqueantes (hasta 5s) en el loop principal
6. HTML de 68KB generado por concatenación de strings en C++
7. Cifrado XOR no provee seguridad real

RESTRICCIONES:
- DEBE compilar con Arduino IDE 2.3.8
- DEBE mantener compatibilidad con protocolo UDP VOX existente
- DEBE mantener MySQL HASTA que se implemente MQTT como alternativa
- NO se puede cambiar el hardware (ESP32 WROOM)
- Solo puede haber UN archivo .ino en el proyecto

OBJETIVO:
Refactorizar progresivamente el código para:
1. Eliminar riesgos de estabilidad inmediatos
2. Reducir consumo de RAM eliminando código muerto
3. Centralizar las funciones MySQL en un módulo separado
4. Preparar la arquitectura para migración a MQTT
5. Separar el HTML embebido del código C++
```

---

## 12. CONCLUSIÓN

El proyecto WFT-02 es el resultado de una evolución orgánica desde un proyecto anterior (monederos/dispensers) hacia un sistema de carteles de precios. Funciona en su caso de uso principal, pero arrastra una cantidad significativa de **deuda técnica, riesgos de seguridad y problemas de estabilidad** que deben abordarse antes de considerar este firmware como apto para producción industrial.

La nota global de **33/100** refleja que, si bien la funcionalidad core (protocolo VOX, RS-485, precios) está implementada razonablemente bien, todo lo demás (arquitectura, seguridad, limpieza, mantenibilidad) necesita una intervención profunda.

> [!TIP]
> **Recomendación principal**: No intentar reescribir todo de una vez. Seguir el plan por fases, empezando por los riesgos de estabilidad (Fase 1) que se pueden resolver en 1-2 días con cambios mínimos y máximo impacto positivo.
