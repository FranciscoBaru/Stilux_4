#ifndef RS485_MANAGER_H
#define RS485_MANAGER_H

#include "AppConfig.h"
#include <Arduino.h>

class RS485Manager {
private:
  HardwareSerial &serialPort;
  uint32_t txCount;
  uint32_t rxCount;
  bool commError;
  unsigned long lastCommTime;

public:
  RS485Manager()
      : serialPort(Serial2), txCount(0), rxCount(0), commError(false),
        lastCommTime(0) {}

  bool initialize() {
    serialPort.begin(Config::BAUD_RATE, SERIAL_8N1, Config::RS485_RX_PIN,
                     Config::RS485_TX_PIN);
    delay(100);
    flushBuffer();
    Serial.println("[RS485] Inicializado en puerto Serial2");
    return true;
  }

  void flushBuffer() {
    while (serialPort.available())
      serialPort.read();
  }

  uint8_t calculateBCC(const String &data) {
    uint16_t checksum = 0;
    for (size_t i = 0; i < data.length(); i++) {
      checksum += static_cast<uint8_t>(data[i]);
    }
    return static_cast<uint8_t>(checksum & 0xFF);
  }

  bool validateResponseBCC(const String &response) {
    if (response.length() < 2)
      return false;
    size_t dataLength = response.length() - 1;
    String data = response.substring(0, dataLength);
    uint8_t receivedBCC = static_cast<uint8_t>(response[dataLength]);
    uint8_t calculatedBCC = calculateBCC(data);
    return (receivedBCC == calculatedBCC);
  }

  bool sendCommand(const String &function, const String &payload = "") {
    String frame = function + payload;
    Serial.printf("[RS485 DEBUG] Función: %s, Payload: %s, Frame: %s\n",
                  function.c_str(), payload.c_str(), frame.c_str());
    Serial.print("[RS485 HEX] Frame bytes: ");
    for (size_t i = 0; i < frame.length(); i++) {
      Serial.printf("%02X ", (uint8_t)frame[i]);
    }
    Serial.println();
    uint8_t bcc = calculateBCC(frame);
    Serial.printf("[RS485 DEBUG] BCC calculado: 0x%02X (%d)\n", bcc, bcc);
    uint8_t txBuffer[frame.length() + 3];
    size_t index = 0;
    txBuffer[index++] = Config::STX;
    for (size_t i = 0; i < frame.length(); i++) {
      txBuffer[index++] = static_cast<uint8_t>(frame[i]);
    }
    txBuffer[index++] = bcc;
    txBuffer[index++] = Config::CR;
    Serial.print("[RS485 TX] Trama completa: ");
    for (size_t i = 0; i < index; i++)
      Serial.printf("%02X ", txBuffer[i]);
    Serial.println();
    size_t bytesSent = serialPort.write(txBuffer, index);
    serialPort.flush();
    if (bytesSent == index) {
      txCount++;
      lastCommTime = millis();
      commError = false;
      Serial.printf("[RS485 TX] %s%s (BCC: 0x%02X) - %d bytes enviados\n",
                    function.c_str(), payload.c_str(), bcc, bytesSent);
      return true;
    }
    Serial.printf("[RS485 TX ERROR] Enviados: %d/%d bytes\n", bytesSent, index);
    commError = true;
    return false;
  }

  String
  readResponse(unsigned long timeoutMs = Config::SERIAL_READ_TIMEOUT_MS) {
    String response = "";
    bool stxReceived = false;
    bool crReceived = false;
    unsigned long startTime = millis();
    while ((millis() - startTime) < timeoutMs && !crReceived) {
      if (serialPort.available()) {
        uint8_t byteRead = serialPort.read();
        if (!stxReceived) {
          if (byteRead == Config::STX)
            stxReceived = true;
          continue;
        }
        if (byteRead == Config::CR) {
          crReceived = true;
          break;
        }
        response += static_cast<char>(byteRead);
        startTime = millis();
      } else {
        delay(1);
        yield();
      }
    }
    if (crReceived && response.length() > 0) {
      rxCount++;
      if (validateResponseBCC(response)) {
        return response.substring(0, response.length() - 1);
      } else {
        Serial.println("[RS485 RX ERROR] BCC inválido");
        commError = true;
      }
    } else if (!crReceived) {
      Serial.println("[RS485 RX ERROR] Timeout - CR no recibido");
      commError = true;
    }
    return "";
  }

  bool hasError() const { return commError; }
  void clearError() { commError = false; }
  uint32_t getTxCount() const { return txCount; }
  uint32_t getRxCount() const { return rxCount; }
  unsigned long getLastCommTime() const { return lastCommTime; }

  String getStatus() const {
    String status = "RS485: ";
    status += commError ? "ERROR" : "OK";
    status += " | TX: " + String(txCount);
    status += " | RX: " + String(rxCount);
    return status;
  }

  int available() { return serialPort.available(); }
  int read() { return serialPort.read(); }
  size_t print(const String &s) { return serialPort.print(s); }
  void flush() { serialPort.flush(); }
};

#endif
