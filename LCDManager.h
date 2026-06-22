#ifndef LCD_MANAGER_H
#define LCD_MANAGER_H

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>
#include "AppConfig.h"

extern String sVersion;
extern String sMac;

class LCDManager {
private:
  LiquidCrystal_I2C lcd;
  unsigned long startTime;
  bool infoPhase;
  bool initialized;
  unsigned long lastUpdate;
  static constexpr unsigned long REFRESH_INTERVAL_MS = 500;

  char lineBuf[4][21];
  bool lineDirty[4];

  void writeLine(uint8_t row, const char *text) {
    if (row >= Config::LCD_ROWS) return;
    if (!lineDirty[row] && strncmp(lineBuf[row], text, Config::LCD_COLS) == 0)
      return;
    strncpy(lineBuf[row], text, Config::LCD_COLS);
    lineBuf[row][Config::LCD_COLS] = '\0';
    lcd.setCursor(0, row);
    lcd.print(lineBuf[row]);
    for (int i = strlen(lineBuf[row]); i < Config::LCD_COLS; i++) {
      lcd.print(' ');
    }
    lineDirty[row] = false;
  }

public:
  LCDManager()
    : lcd(Config::LCD_I2C_ADDR, Config::LCD_COLS, Config::LCD_ROWS),
      startTime(0), infoPhase(true), initialized(false), lastUpdate(0) {
    memset(lineBuf, 0, sizeof(lineBuf));
    memset(lineDirty, 0, sizeof(lineDirty));
  }

  void begin() {
    pinMode(Config::LCD_BACKLIGHT_PIN, OUTPUT);
    digitalWrite(Config::LCD_BACKLIGHT_PIN, HIGH);

    lcd.init();
    lcd.backlight();
    lcd.clear();
    lcd.noCursor();
    lcd.noBlink();

    for (int i = 0; i < Config::LCD_ROWS; i++) {
      memset(lineBuf[i], 0, Config::LCD_COLS + 1);
      lineDirty[i] = true;
    }

    startTime = millis();
    initialized = true;
    Serial.println("[LCD] Inicializado display 20x4 I2C");
  }

  void showInfoScreen(bool diffusionMode, bool wifiConnected,
                      const String &ssid, const String &ip, int rssi) {
    char line[21];
    lcd.clear();
    memset(lineDirty, true, sizeof(lineDirty));

    snprintf(line, sizeof(line), "WFT-02 v%s", sVersion.c_str());
    writeLine(0, line);

    if (diffusionMode) {
      writeLine(1, "MODO CONFIGURACION");
      writeLine(2, "AP: WFT-02");
      writeLine(3, "192.168.4.1");
    } else if (wifiConnected) {
      snprintf(line, sizeof(line), "WiFi: %-16.16s", ssid.c_str());
      writeLine(1, line);
      snprintf(line, sizeof(line), "IP: %-15.15s", ip.c_str());
      writeLine(2, line);
      snprintf(line, sizeof(line), "RSSI: %d dBm", rssi);
      writeLine(3, line);
    } else {
      writeLine(0, "WiFi: Esperando...");
      snprintf(line, sizeof(line), "M: %-17.17s", sMac.c_str());
      writeLine(1, line);
      writeLine(2, "Modo AP activado  ");
      writeLine(3, "IP: 192.168.4.1   ");
    }
  }

  void showStatusScreen(bool wifiConnected, int rssi, bool hasInternet,
                        unsigned long apiCount, unsigned long udpCount,
                        unsigned long rs485Tx, unsigned long rs485Rx,
                        bool rs485Error, bool voxOk) {
    char line[21];

    if (wifiConnected) {
      snprintf(line, sizeof(line), "RSSI:%4d dBm  %s",
               rssi, hasInternet ? "NET" : "LAN");
    } else {
      snprintf(line, sizeof(line), "RSSI:  N/A   NO WIFI");
    }
    writeLine(0, line);

    snprintf(line, sizeof(line), "API:%05lu UDP:%05lu", apiCount, udpCount);
    writeLine(1, line);

    snprintf(line, sizeof(line), "RS485 TX:%05lu RX:%05lu", rs485Tx, rs485Rx);
    writeLine(2, line);

    const char *rs485st = rs485Error ? "ERR" : "OK";
    const char *voxSt = voxOk ? "OK" : "ERR";
    snprintf(line, sizeof(line), "RS485:%s VOX:%s", rs485st, voxSt);
    writeLine(3, line);
  }

  void onWifiConnected(const String &ssid, const String &ip, int rssi) {
    if (!initialized) return;
    infoPhase = true;
    startTime = millis();
    lastUpdate = 0;
    lcd.clear();
    memset(lineDirty, true, sizeof(lineDirty));
    Serial.println("[LCD] WiFi conectado, reiniciando pantalla informativa");
  }

  void update(bool diffusionMode, bool wifiConnected,
              const String &ssid, const String &ip, int rssi, bool hasInternet,
              unsigned long apiCount, unsigned long udpCount,
              unsigned long rs485Tx, unsigned long rs485Rx,
              bool rs485Error, bool voxOk) {
    if (!initialized) return;

    unsigned long now = millis();
    if (now - lastUpdate < REFRESH_INTERVAL_MS) return;
    lastUpdate = now;

    if (infoPhase && (now - startTime >= Config::LCD_INFO_DURATION_MS)) {
      infoPhase = false;
      lcd.clear();
      memset(lineDirty, true, sizeof(lineDirty));
      Serial.println("[LCD] Cambio a pantalla de estado permanente");
    }

    if (infoPhase) {
      showInfoScreen(diffusionMode, wifiConnected, ssid, ip, rssi);
    } else {
      showStatusScreen(wifiConnected, rssi, hasInternet, apiCount, udpCount,
                       rs485Tx, rs485Rx, rs485Error, voxOk);
    }
  }
};

#endif
