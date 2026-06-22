#ifndef PRICE_MANAGER_H
#define PRICE_MANAGER_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "AppConfig.h"
#include "PriceRouting.h"

class PriceManager {
private:
  // Estructura para almacenar información de cada línea de precio
  struct PriceLine {
    String digits;        // Dígitos brutos (ej: "1234") - siempre 4 dígitos
    String formatted;     // Precio formateado (ej: "12.34") - incluye punto si corresponde
    int decimalPosition;  // Posición del punto decimal dentro de los dígitos (-1 si no tiene)
    String label;         // Etiqueta/descripción del producto (ej: "Nafta Super")
    bool changed;         // Indica si este precio cambió y necesita actualización en el cartel
    bool thousandSep;     // true = separador de miles (punto tras primer dígito)
  };

  PriceLine lines[Config::MAX_PRICE_DISPLAYS];  // Array de líneas de precios (5)
  String lastRawFrame;                          // Última trama RS-485 recibida (20 dígitos, sin puntos)
  unsigned long lastUpdateTime;                 // Última actualización de precios (timestamp)
  unsigned long lastSyncTime;                   // Última sincronización con el cartel (timestamp)

  // Bandera para indicar que hay cambios pendientes (alguna línea cambió y no se ha enviado al cartel)
  bool pendingChanges;

  // --- Referencia al routing (no dueño, solo observador) ---
  PriceRouting* routing;  // Puntero a la instancia de PriceRouting (para consultar mapeos)

public:
  // Constructor - inicializa valores por defecto
  PriceManager()
    : lastUpdateTime(0), lastSyncTime(0), pendingChanges(false), routing(nullptr) {
    resetAll();  // Establece valores iniciales (precios por defecto "0000")
  }

  // --- Método para establecer el routing ---
  void setRouting(PriceRouting* routingPtr) {
    routing = routingPtr;
    Serial.println("[PRICE] Routing configurado");
  }

  // --- NUEVO: Método para establecer posición decimal directamente ---
  // Se usa cuando se carga la configuración desde PriceRouting.
  void setDecimalPosition(size_t lineIndex, int pos) {
    if (lineIndex >= Config::MAX_PRICE_DISPLAYS) return;
    lines[lineIndex].decimalPosition = pos;

    // Actualizar formatted inmediatamente según la nueva posición decimal
    if (pos != -1) {
      if (lines[lineIndex].digits.length() > pos) {
        String integerPart = lines[lineIndex].digits.substring(0, pos);
        String decimalPart = lines[lineIndex].digits.substring(pos);
        lines[lineIndex].formatted = integerPart + "." + decimalPart;
      } else {
        lines[lineIndex].formatted = lines[lineIndex].digits;
      }
    } else {
      lines[lineIndex].formatted = lines[lineIndex].digits;
    }
  }

  // suppressDbLog: evita registrar en CARTELES al reimponer manual tras GETD
  // (la fuente de verdad es la config guardada, no el cartel).
  bool updateLine(int lineIndex, const String& internal5,
                  bool suppressDbLog = false) {
    if (lineIndex < 0 || lineIndex >= Config::MAX_PRICE_DISPLAYS) return false;
    if (lines[lineIndex].digits != internal5) {
      // Guardar el valor antiguo para comparar (formateado para DB)
      String oldFormatted = getFormattedPrice(lineIndex);

      lines[lineIndex].digits = internal5;
      lines[lineIndex].changed = true;
      pendingChanges = true;

      // Extraer posición del punto decimal real
      int dotPos = internal5.indexOf('.');
      if (dotPos != -1 && dotPos < 4) {
        lines[lineIndex].decimalPosition = dotPos;
      } else {
        lines[lineIndex].decimalPosition = -1;
      }

      // Formatear según la nueva posición decimal y el flag thousandSep
      if (lines[lineIndex].decimalPosition != -1) {
        lines[lineIndex].formatted = internal5;
        if (lines[lineIndex].formatted.length() == 5 && lines[lineIndex].formatted[4] == ' ')
          lines[lineIndex].formatted = lines[lineIndex].formatted.substring(0, 4);
      } else {
        // Sin punto real: conservar 'O' (segmento apagado en cartel), no solo
        // dígitos
        String digits = "";
        for (char c : internal5) {
          if (isdigit((unsigned char)c) || c == 'O') {
            digits += c;
          }
        }
        if (digits.length() != 4) {
          while (digits.length() < 4) {
            digits = String("O") + digits;
          }
          if (digits.length() > 4) {
            digits = digits.substring(0, 4);
          }
        }
        // Aplicar separador de miles si está activado
        if (lines[lineIndex].thousandSep && digits.length() == 4) {
          lines[lineIndex].formatted = digits.substring(0, 1) + "." + digits.substring(1);
        } else {
          lines[lineIndex].formatted = digits;
        }
      }
      rebuildFullFrame();

      // ===== REGISTRO INMEDIATO =====
      String newFormatted = getFormattedPrice(lineIndex);
      if (!suppressDbLog && oldFormatted != newFormatted) {
        logPriceChangeToCartelesDB(lineIndex, newFormatted);
        Serial.printf("[PRICE] Cambio registrado en DB: L%d de %s a %s\n",
                      lineIndex + 1, oldFormatted.c_str(), newFormatted.c_str());
      }

      return true;
    }
    return false;
  }


  void setThousandSep(size_t lineIndex, bool ts) {
    if (lineIndex >= Config::MAX_PRICE_DISPLAYS) return;
    if (lines[lineIndex].thousandSep != ts) {
      lines[lineIndex].thousandSep = ts;

      // Solo si la línea no tiene punto decimal real (decimalPosition == -1)
      if (lines[lineIndex].decimalPosition == -1) {
        String digits = "";
        for (char c : lines[lineIndex].digits) {
          if (isdigit((unsigned char)c) || c == 'O') {
            digits += c;
          }
        }
        if (digits.length() == 4) {
          // Reconstruir el formatted según thousandSep
          if (ts) {
            lines[lineIndex].formatted = digits.substring(0, 1) + "." + digits.substring(1);
          } else {
            lines[lineIndex].formatted = digits;
          }
          // Marcar como changed para forzar reenvío al cartel
          lines[lineIndex].changed = true;
          pendingChanges = true;
          rebuildFullFrame();  // Reconstruye la trama completa (20-25 caracteres)
          Serial.printf("[PRICE] ThousandSep cambiado en línea %d -> %s (formatted: %s)\n",
                        lineIndex + 1, ts ? "true" : "false", lines[lineIndex].formatted.c_str());
        }
      }
    }
  }


  // Restablece todos los precios a valores por defecto ("0000") pero conserva las etiquetas si ya existían.
  void resetAll() {
    for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
      lines[i].digits = "0000";
      lines[i].formatted = "0000";
      lines[i].decimalPosition = -1;
      // IMPORTANTE: Guardar el label actual antes de resetear
      String currentLabel = lines[i].label;
      lines[i].changed = false;
      lines[i].thousandSep = false;
      // Si el label estaba vacío o era el default, poner default, si no, mantenerlo
      if (currentLabel.length() == 0 || currentLabel == "Producto " + String(i + 1)) {
        lines[i].label = "Producto " + String(i + 1);
      } else {
        lines[i].label = currentLabel;  // Mantener el label existente
      }
    }
    lastRawFrame = "";
    pendingChanges = false;
  }

  // Procesa trama RS-485 recibida del cartel (VERSIÓN MODIFICADA)
  // Extrae los dígitos de la trama y actualiza las líneas. No modifica las posiciones decimales.
  void parseFrame(const String& frame) {
    if (frame.length() == 0) {
      Serial.println("[PRICE ERROR] Frame vacío");
      return;
    }
    lastRawFrame = frame;  // trama original, para el JSON
    lastUpdateTime = millis();

    String work = frame;
    int pos = 0;
    int totalLen = work.length();

    for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
      if (pos >= totalLen) break;

      // Determinar la longitud del fragmento (4 o 5 caracteres)
      int chunkLen = 4;  // por defecto, sin punto
      if (pos < totalLen) {
        String ahead = work.substring(pos, min(pos + 5, (int)totalLen));
        int dotIdx = ahead.indexOf('.');
        if (dotIdx != -1) {
          // Hay un punto real -> la línea ocupa 5 caracteres
          chunkLen = min(5, (int)totalLen - pos);
        } else {
          // Sin punto -> la línea ocupa 4 caracteres
          chunkLen = min(4, (int)totalLen - pos);
        }
      }
      String chunk = work.substring(pos, pos + chunkLen);
      pos += chunkLen;

      // Convertir al formato interno de 5 caracteres
      String internal;
      if (chunk.indexOf('.') != -1) {
        // Contiene punto decimal real
        internal = chunk;
        while (internal.length() < 5) internal += ' ';
      } else {
        // Sin punto -> añadir punto marcador final
        internal = chunk + '.';
      }

      lines[i].digits = internal;
      lines[i].changed = false;

      // Determinar posición del punto decimal real
      int realDot = internal.indexOf('.');
      if (realDot != -1 && realDot < 4) {
        lines[i].decimalPosition = realDot;
      } else {
        lines[i].decimalPosition = -1;
      }

      // Construir formatted
      if (lines[i].decimalPosition != -1) {
        lines[i].formatted = internal;
        if (lines[i].formatted.length() == 5 && lines[i].formatted[4] == ' ')
          lines[i].formatted = lines[i].formatted.substring(0, 4);
      } else {
        lines[i].formatted = internal.substring(0, 4);
      }
    }

    // Líneas con Auto desactivado: el precio guardado en PriceRouting.manualPrice
    // manda sobre la lectura del cartel (GETD). Así /voxconfig y "Vista en
    // Tiempo Real" coinciden y se marca pendiente de WRITE como una línea GNC
    // manual hasta que el cartel quede alineado.
    if (routing != nullptr) {
      PriceRouting::LineRoute routes[5];
      routing->loadAllRoutes(routes);
      for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
        if (routes[i].autoUpdate)
          continue;
        String mp = routes[i].manualPrice;
        mp.trim();
        if (mp.length() < 4)
          continue;
        updateLine((int)i, mp, true);
      }
    }

    logCurrentState();
  }

  // Esta función ya no se usa para analizar tramas del cartel
  // Se mantiene por compatibilidad pero no hace nada.
  void analyzeDecimalPoints(const String& frame) {
    // Vacío intencionalmente
  }

  // Imprime el estado actual de los precios en el monitor serie.
  void logCurrentState() {
    Serial.println("[PRICE STATE] Frame: " + lastRawFrame);
    for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
      String logMsg = "  L" + String(i + 1) + ": ";
      logMsg += lines[i].digits;

      if (lines[i].decimalPosition != -1) {
        logMsg += " -> " + lines[i].formatted;
        logMsg += " (punto en pos " + String(lines[i].decimalPosition) + ")";
      } else {
        logMsg += " (sin punto)";
      }

      Serial.println(logMsg);
    }
  }

  // Retorna el precio para mostrar en la interfaz web (con símbolo $)
  String getDisplayPrice(size_t lineIndex) const {
    if (lineIndex >= Config::MAX_PRICE_DISPLAYS) return "$0000";
    String internal = lines[lineIndex].digits;  // siempre 5 caracteres
    // 1. Sustituir todas las 'O' por espacios
    String display;
    for (char c : internal) {
      if (c == 'O') display += ' ';
      else display += c;
    }
    // 2. Quitar el punto marcador final, si existe
    if (display.length() == 5 && display[4] == '.' && lines[lineIndex].decimalPosition == -1) {
      display = display.substring(0, 4);
    }
    // 3. Quitar posibles espacios de relleno a la derecha
    display.trim();
    return "$" + display;
  }

  // Retorna los dígitos brutos de una línea (4 caracteres)
  String getRawDigits(size_t lineIndex) const {
    if (lineIndex >= Config::MAX_PRICE_DISPLAYS) {
      return "0000";
    }
    String digits;
    for (char c : lines[lineIndex].digits) {
      if (isdigit((unsigned char)c) || c == 'O') {
        digits += c;
      }
    }
    while (digits.length() < 4) {
      digits = String("O") + digits;
    }
    if (digits.length() > 4) {
      digits = digits.substring(0, 4);
    }
    return digits;
  }

  // Retorna el precio formateado (sin $) de una línea
  String getFormattedPrice(size_t lineIndex) const {
    if (lineIndex >= Config::MAX_PRICE_DISPLAYS) return "0000";

    String internal = lines[lineIndex].digits;
    String formatted;
    for (char c : internal) {
      if (c == 'O') formatted += ' ';
      else formatted += c;
    }
    if (formatted.length() == 5 && formatted[4] == '.' && lines[lineIndex].decimalPosition == -1) {
      formatted = formatted.substring(0, 4);
    }
    formatted.trim();
    return formatted;
  }

  // Retorna la posición decimal de una línea
  int getDecimalPosition(size_t lineIndex) const {
    return (lineIndex < Config::MAX_PRICE_DISPLAYS) ? lines[lineIndex].decimalPosition : -1;
  }

  // Retorna la etiqueta de una línea
  String getLabel(size_t lineIndex) const {
    return (lineIndex < Config::MAX_PRICE_DISPLAYS) ? lines[lineIndex].label : "";
  }

  // Retorna todos los dígitos concatenados (20 caracteres)
  String getAllDigits() const {
    String allDigits = "";
    for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
      allDigits += lines[i].digits;
    }
    return allDigits;
  }

  // Retorna la última trama cruda recibida
  String getLastRawFrame() const {
    return lastRawFrame;
  }
  /** Cadena interna de 5 caracteres de la línea (dígitos, 'O', punto marcador
   * o decimal), p.ej. "O555." — para /voxconfig sin perder segmentos apagados.
   */
  String getInternalDigitsRaw(size_t lineIndex) const {
    if (lineIndex >= Config::MAX_PRICE_DISPLAYS) {
      return String("0000.");
    }
    return lines[lineIndex].digits;
  }
  unsigned long getLastUpdateTime() const {
    return lastUpdateTime;
  }

  // Establece la etiqueta de una línea
  bool setLabel(size_t lineIndex, const String& newLabel) {
    if (lineIndex >= Config::MAX_PRICE_DISPLAYS) return false;
    lines[lineIndex].label = newLabel;
    return true;
  }

  // Parsea un string de etiquetas separadas por punto y coma y las asigna a las líneas.
  void parseLabels(const String& labelsString) {
    int startIdx = 0;
    int labelCount = 0;

    for (size_t i = 0; i < labelsString.length() && labelCount < Config::MAX_PRICE_DISPLAYS; i++) {
      if (labelsString.charAt(i) == ';' || i == labelsString.length() - 1) {
        int endIdx = (i == labelsString.length() - 1) ? i + 1 : i;
        String label = labelsString.substring(startIdx, endIdx);

        if (labelCount < Config::MAX_PRICE_DISPLAYS) {
          lines[labelCount].label = label;
          labelCount++;
        }

        startIdx = i + 1;
      }
    }

    // Si hay menos etiquetas que líneas, rellenar con valores por defecto
    for (size_t i = labelCount; i < Config::MAX_PRICE_DISPLAYS; i++) {
      lines[i].label = "Producto " + String(i + 1);
    }

    Serial.printf("[LABELS] %d etiquetas actualizadas\n", labelCount);
  }

  // Serializa el estado actual de precios a un objeto JSON (para API)
  void toJson(JsonDocument& doc) const {
    JsonArray prices = doc["prices"].to<JsonArray>();
    JsonArray labels = doc["labels"].to<JsonArray>();
    JsonArray rawDigits = doc["raw_digits"].to<JsonArray>();
    JsonArray decimalPos = doc["decimal_positions"].to<JsonArray>();

    for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
      prices.add(getDisplayPrice(i));
      labels.add(getLabel(i));
      rawDigits.add(getRawDigits(i));
      decimalPos.add(getDecimalPosition(i));
    }

    doc["last_frame"] = lastRawFrame;
    doc["last_update"] = lastUpdateTime;
    doc["total_lines"] = Config::MAX_PRICE_DISPLAYS;
  }

  // Actualiza todos los precios desde un string de 20 dígitos (VERSIÓN MODIFICADA)
  // Retorna true si hubo algún cambio.
  bool updateAllFromString(const String& allDigits) {
    String workDigits = allDigits;
    if (workDigits.length() != Config::TOTAL_DIGITS) {
      Serial.printf("[PRICE ERROR] Se esperaban %d caracteres, recibidos %d\n", Config::TOTAL_DIGITS, workDigits.length());
      return false;
    }
    bool anyChange = false;

    // Guardar una copia de los formatted antiguos para comparar después
    String oldFormatted[Config::MAX_PRICE_DISPLAYS];
    for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
      oldFormatted[i] = getFormattedPrice(i);
    }

    for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
      size_t start = i * Config::DIGITS_PER_LINE;
      String newDigits = workDigits.substring(start, start + Config::DIGITS_PER_LINE);
      if (lines[i].digits != newDigits) {
        lines[i].digits = newDigits;
        lines[i].changed = true;
        anyChange = true;
      }
    }
    if (anyChange) {
      pendingChanges = true;
      lastUpdateTime = millis();
      rebuildFullFrame();
      for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
        String internal = lines[i].digits;
        int realDot = internal.indexOf('.');
        if (realDot != -1 && realDot < 4) {
          lines[i].decimalPosition = realDot;
        } else {
          lines[i].decimalPosition = -1;
        }
        if (lines[i].decimalPosition != -1) {
          lines[i].formatted = internal;
          if (lines[i].formatted.length() == 5 && lines[i].formatted[4] == ' ')
            lines[i].formatted = lines[i].formatted.substring(0, 4);
        } else {
          // Sin punto real: dígitos y 'O' para el cartel
          String digits = "";
          for (char c : internal) {
            if (isdigit((unsigned char)c) || c == 'O') {
              digits += c;
            }
          }
          if (digits.length() != 4) {
            while (digits.length() < 4) {
              digits = String("O") + digits;
            }
            if (digits.length() > 4) {
              digits = digits.substring(0, 4);
            }
          }
          if (lines[i].thousandSep && digits.length() == 4) {
            lines[i].formatted = digits.substring(0, 1) + "." + digits.substring(1);
          } else {
            lines[i].formatted = digits;
          }
        }

        // ===== REGISTRO INMEDIATO POR CADA LÍNEA QUE CAMBIÓ =====
        String newFormatted = getFormattedPrice(i);
        if (oldFormatted[i] != newFormatted) {
          logPriceChangeToCartelesDB(i, newFormatted);
          Serial.printf("[PRICE] Cambio registrado en DB: L%d de %s a %s\n",
                        i + 1, oldFormatted[i].c_str(), newFormatted.c_str());
        }
      }
    }
    return anyChange;
  }

  // --- MÉTODO MODIFICADO: Consulta el routing para productos VOX ---
  // Actualiza el precio de un producto VOX (quality 1-9) si está mapeado a una línea y tiene autoUpdate activado.
  bool updateSinglePrice(int quality, const String& priceDigits) {
    if (quality < 1 || quality > 9) {
      Serial.printf("[PRICE] Error: Producto VOX %d fuera de rango (1-9)\n", quality);
      return false;
    }

    if (priceDigits.length() != 4) {
      Serial.printf("[PRICE] Error: Se esperaban 4 dígitos, se recibieron %d\n", priceDigits.length());
      return false;
    }

    if (routing != nullptr) {
      PriceRouting::LineRoute routes[5];
      routing->loadAllRoutes(routes);

      int targetLine = -1;
      bool shouldUpdate = false;

      for (int i = 0; i < 5; i++) {
        // VOX/UDP identifica por producto (1–9), igual que en /voxconfig; no
        // exigir source=="UDP" (las rutas suelen guardarse como WEBSERVICE).
        if (routes[i].voxProduct == quality && routes[i].voxProduct != 0) {
          targetLine = i;
          shouldUpdate = routes[i].autoUpdate;
          break;
        }
      }

      if (targetLine != -1 && shouldUpdate) {
        int index = targetLine;
        String oldFormatted = getFormattedPrice(index);

        String internal5;
        if (priceDigits.length() == 4 && routes[index].thousandSep) {
          internal5 =
              priceDigits.substring(0, 1) + "." + priceDigits.substring(1);
        } else if (priceDigits.length() == 4) {
          internal5 = priceDigits + ".";
        } else {
          internal5 = priceDigits;
        }

        if (lines[index].digits != internal5) {
          lines[index].digits = internal5;
          lines[index].changed = true;
          pendingChanges = true;
          lastUpdateTime = millis();

          int realDot = internal5.indexOf('.');
          if (realDot != -1 && realDot < 4) {
            lines[index].decimalPosition = realDot;
          } else {
            lines[index].decimalPosition = -1;
          }

          // Usar la posición decimal guardada para formatear
          if (lines[index].decimalPosition != -1) {
            String integerPart =
                lines[index].digits.substring(0, lines[index].decimalPosition);
            String decimalPart =
                lines[index].digits.substring(lines[index].decimalPosition);
            lines[index].formatted = integerPart + "." + decimalPart;
          } else {
            // Aplicar thousandSep si está activado
            if (lines[index].thousandSep) {
              lines[index].formatted =
                  priceDigits.substring(0, 1) + "." + priceDigits.substring(1);
            } else {
              lines[index].formatted = priceDigits;
            }
          }

          rebuildFullFrame();

          // ===== REGISTRO INMEDIATO =====
          String newFormatted = getFormattedPrice(index);
          if (oldFormatted != newFormatted) {
            logPriceChangeToCartelesDB(index, newFormatted);
            Serial.printf("[PRICE] Cambio registrado en DB (UDP quality %d): L%d de %s a %s\n",
                          quality, index + 1, oldFormatted.c_str(), newFormatted.c_str());
          }

          return true;
        }
        return false;
      } else if (targetLine != -1 && !shouldUpdate) {
        Serial.printf("[PRICE] Producto VOX %d (Línea %d) IGNORADO (modo manual).\n", quality, targetLine + 1);
        return false;
      } else {
        Serial.printf("[PRICE] Producto VOX %d no está mapeado a ninguna línea. Ignorado.\n", quality);
        return false;
      }
    } else {
      // Comportamiento legacy
      Serial.println("[PRICE WARNING] Routing no configurado, usando comportamiento legacy");
      if (quality < 1 || quality > Config::MAX_PRICE_DISPLAYS) {
        return false;
      }
      int index = quality - 1;
      String oldFormatted = getFormattedPrice(index);
      if (lines[index].digits != priceDigits) {
        lines[index].digits = priceDigits;
        lines[index].formatted = priceDigits;
        lines[index].changed = true;
        pendingChanges = true;
        lastUpdateTime = millis();
        rebuildFullFrame();

        // Registro legacy
        String newFormatted = getFormattedPrice(index);
        logPriceChangeToCartelesDB(index, newFormatted);
        return true;
      }
      return false;
    }
  }

  // Obtiene el precio de un producto VOX (quality) en formato dígitos (con routing)
  String getSinglePrice(int quality) const {
    if (routing != nullptr) {
      PriceRouting::LineRoute routes[5];
      routing->loadAllRoutes(routes);  // Carga todas las rutas
      for (int i = 0; i < 5; i++) {
        if (routes[i].voxProduct == quality && routes[i].voxProduct != 0) {
          return lines[i].digits;
        }
      }
      // No encontrado
      return "0000";
    } else {
      // Comportamiento legacy: quality 1-5 corresponde a línea
      if (quality < 1 || quality > Config::MAX_PRICE_DISPLAYS) {
        return "0000";
      }
      return lines[quality - 1].digits;
    }
  }

  // Indica si hay cambios pendientes por sincronizar con el cartel
  bool hasPendingChanges() const {
    return pendingChanges;
  }

  // Marca que los cambios han sido sincronizados (después de enviar al cartel)
  void markSynced() {
    pendingChanges = false;
    for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
      lines[i].changed = false;
    }
    lastSyncTime = millis();
  }

  // Reconstruye la trama completa (20 dígitos) a partir de los dígitos actuales
  void rebuildFullFrame() {
    lastRawFrame = "";
    for (size_t i = 0; i < Config::MAX_PRICE_DISPLAYS; i++) {
      lastRawFrame += lines[i].digits;
    }
  }

  // Indica si el precio de una línea específica ha cambiado (para uso interno)
  bool isPriceChanged(int quality) const {
    if (quality < 1 || quality > Config::MAX_PRICE_DISPLAYS) return false;
    return lines[quality - 1].changed;
  }

  // Retorna el timestamp de la última sincronización
  unsigned long getLastSyncTime() const {
    return lastSyncTime;
  }

  // Método para obtener el precio numérico de una línea (para logging)
  float getPriceValue(int lineIndex) const {
    if (lineIndex >= Config::MAX_PRICE_DISPLAYS) return 0.0;
    return lines[lineIndex].formatted.toFloat();
  }

  // Convierte una trama VOX de longitud variable (20-25 caracteres) a la cadena interna de 25 caracteres
  // que espera PriceManager. La trama contiene dígitos, 'O' y puntos decimales.
  String lineToCartel(size_t lineIndex) const {
    if (lineIndex >= Config::MAX_PRICE_DISPLAYS) return "0000";

    String internal = lines[lineIndex].digits;  // ej: "2034." o "2.034"
    // Si ya tiene un punto decimal real (no es el marcador final), devolverlo tal cual
    if (lines[lineIndex].decimalPosition != -1) {
      // Eliminar espacios de relleno a la derecha (por si los hay)
      String out = internal;
      out.trim();
      return out;
    }
    // No tiene punto real: extraer solo los dígitos (ignorar el punto marcador final)
    String digits = "";
    for (char c : internal) {
      if (isdigit(c) || c == 'O') digits += c;  // 'O' también se conserva
    }
    // Asegurar 4 símbolos: faltantes = segmento apagado 'O', no cero encendido
    while (digits.length() < 4) {
      digits = String("O") + digits;
    }
    if (digits.length() > 4) {
      digits = digits.substring(0, 4);
    }

    // Aplicar separador de miles si está activado y tenemos 4 dígitos
    if (lines[lineIndex].thousandSep && digits.length() == 4) {
      // Formato: primer dígito + punto + los tres restantes
      return digits.substring(0, 1) + "." + digits.substring(1);
    } else {
      // Sin separador de miles (o menos de 4 dígitos)
      return digits;
    }
  }
};

#endif
