#ifndef STORAGE_H
#define STORAGE_H
#include <SPIFFS.h>

#include <Preferences.h>

Preferences preferences;
unsigned int nrofichas = 0;

// Estructura compacta de datos
struct DeviceConfig {
  char site[8];
  char pos_1[16];
  char pos_2[16];
  char out_1[16];
  char out_2[16];
  char Producto[20];
  char IdProducto[16];
  char PreUni[12];
  char Tiempo[8];
  char Dispositivo[20];
  char AppYPF[4];
  char DeviceSerial[32];
  char Origen[16];
  char Detalle[30];
  char Petrolera[20];
  char Password[16];
  char Desarrollo[4];
  char Tipo[8];
  char Autonomo[4];
  char R1_HIGH[4];
  char R2_HIGH[4];
  char debug[4];
  char MasterKey[32];
  char Esclavo[8];
  char Filebin[200];
  // char IP_Master[16];
};

class ConfigStorage {
public:
  bool begin() { return SPIFFS.begin(true); }

  bool saveConfig(const DeviceConfig *config) {
    File file = SPIFFS.open("/config.dat", FILE_WRITE);
    if (!file)
      return false;
    bool success = (file.write((uint8_t *)config, sizeof(DeviceConfig)) ==
                    sizeof(DeviceConfig));
    file.close();
    Serial.println("SPIFFS.open(/config.dat, FILE_WRITE);");
    return success;
  }

  bool loadConfig(DeviceConfig *config) {
    File file = SPIFFS.open("/config.dat", FILE_READ);
    if (!file)
      return false;
    bool success = (file.read((uint8_t *)config, sizeof(DeviceConfig)) ==
                    sizeof(DeviceConfig));
    file.close();
    Serial.println("SPIFFS.open(/config.dat, FILE_READ)");
    return success;
  }

  bool configExists() {
    Serial.println("return SPIFFS.exists(/config.dat");
    return SPIFFS.exists("/config.dat");
  }

  bool deleteConfig() {
    Serial.println("Intentando borrar /config.dat...");
    // SPIFFS.remove() devuelve true si el archivo se borró.
    // También devuelve true si el archivo no existía (no hay error en ese
    // caso). Devuelve false solo si hay un error real en el sistema de
    // archivos.
    bool success = SPIFFS.remove("/config.dat");

    if (success) {
      Serial.println(
          "Archivo /config.dat borrado exitosamente (o no existía).");
    } else {
      Serial.println("Error al intentar borrar /config.dat.");
    }
    return success;
  }
};

extern ConfigStorage storage;

#endif