#include "Arduino.h"
#include "Encrypt.h"          // Libreria para encriptaciond de datos
#include <WiFi.h>
#include <WiFiClient.h>
#include <ESP32_FTPClient.h>
#include <Update.h>

String  ftp_server = getFTPServer();
String  ftp_user   = getFTPUser();
String  ftp_pass   = getFTPPass();

// Variable para el nombre del archivo binario
String sFilebin="";

// Cambiar timeout a 30000 (máximo para uint16_t es 65535)
ESP32_FTPClient ftp(
    (char*)ftp_server.c_str(), 
    (char*)ftp_user.c_str(), 
    (char*)ftp_pass.c_str(), 
    65530, 
    1
);

// Declaraciones anticipadas (prototipos de función)
bool TriggerFTP(String firmwareFile);  // Cambiar void por bool
bool performOTAUpdate(String firmwareFile);
void normalOperation(String firmwareFile);
void listFiles();
void changeFirmwareFile();
bool verifyWiFiConnection();
bool processOTAChunk(unsigned char *chunk, size_t chunkSize, size_t totalReceived, size_t totalSize);

// Callback para procesar fragmentos durante la descarga
bool processOTAChunk(unsigned char *chunk, size_t chunkSize, size_t totalReceived, size_t totalSize) {
  static bool updateStarted = false;
  

  if(!updateStarted) {
    Serial.print("Iniciando OTA para ");
    Serial.print(totalSize);
    Serial.println(" bytes");
    
    if(Update.begin(totalSize)) {
      updateStarted = true;
      Serial.println("OTA iniciada correctamente");
    } else {
      Serial.println("Error al iniciar OTA");
      return false;
    }
  }
  
  // Escribir fragmento en la partición de update
  size_t written = Update.write(chunk, chunkSize);
  if(written != chunkSize) {
    Serial.print("Error escribiendo fragmento. Esperado: ");
    Serial.print(chunkSize);
    Serial.print(", Escrito: ");
    Serial.println(written);
    return false;
  }
  
  // Mostrar progreso
  if (totalReceived % 100000 == 0 || totalReceived == totalSize) {
    Serial.print("Progreso: ");
    Serial.print(totalReceived);
    Serial.print("/");
    Serial.print(totalSize);
    Serial.print(" bytes (");
    Serial.print((totalReceived * 100) / totalSize);
    Serial.println("%)");
  }
  
  // Si hemos recibido todo, finalizar OTA
  if(totalReceived == totalSize) {
    Serial.println("Descarga completada. Finalizando OTA...");
    if(Update.end()) {
      Serial.println("OTA finalizada correctamente");
    } else {
      Serial.print("Error finalizando OTA: ");
      Serial.println(Update.getError());
      return false;
    }
  }
  
  return true;
}

// Verificar conexión WiFi
bool verifyWiFiConnection() {
  if(WiFi.status() == WL_CONNECTED) {
    Serial.print("WiFi OK - RSSI: ");
    Serial.println(WiFi.RSSI());
    return true;
  } else {
    Serial.println("ERROR: WiFi no conectado");
    return false;
  }
}

bool TriggerFTP(String firmwareFile) {
  Serial.println("\n=== SISTEMA OTA PARA ARCHIVOS GRANDES (hasta 3.7MB) ===");
  Serial.print("Buscando archivo: ");
  Serial.println(firmwareFile);
  
  // Verificar conexión WiFi primero
  if(!verifyWiFiConnection()) {
    Serial.println("No se puede proceder con OTA - WiFi no disponible");
    Serial.println("Iniciando modo normal...");
    return false; // Retorna false si no hay WiFi
  }
  
  Serial.print("Memoria libre: ");
  Serial.println(ESP.getFreeHeap());
  Serial.print("Espacio para update: ");
  Serial.println(ESP.getFreeSketchSpace());
  
  sFilebin = firmwareFile;
  
  // Intentar actualizar con el archivo especificado
  if (performOTAUpdate(firmwareFile)) {
    Serial.println("\n✅ OTA EXITOSA! Reiniciando en 3 segundos...");
    delay(3000);
    return true; // Retorna true si la OTA fue exitosa
  } else {
    Serial.println("\n❌ OTA fallida. Iniciando modo normal...");
    return false; // Retorna false si la OTA falló
  }
}


bool performOTAUpdate(String firmwareFile) {
  Serial.println("\n--- BUSCANDO FIRMWARE PARA ACTUALIZAR ---");
  Serial.print("Archivo objetivo: ");
  Serial.println(firmwareFile);
  
  ftp.OpenConnection();
  ftp.ChangeWorkDir("/private/firmware");
  
  String list[100];
  ftp.InitFile("Type A");
  ftp.ContentList("", list);
  
  size_t fileSize = 0;
  String foundFileName = "";
  bool fileFound = false;
  
  // Buscar el archivo especificado en sFilebin
  for (uint8_t i = 0; i < sizeof(list) / sizeof(list[0]); i++) {
    if (list[i].length() > 0 && list[i].indexOf(firmwareFile) != -1) {
      // Extraer tamaño
      int sizePos = list[i].indexOf("size=");
      if (sizePos != -1) {
        int endPos = list[i].indexOf(";", sizePos + 5);
        if (endPos != -1) {
          String sizeStr = list[i].substring(sizePos + 5, endPos);
          fileSize = sizeStr.toInt();
          foundFileName = firmwareFile;
          fileFound = true;
          Serial.print("Archivo encontrado: ");
          Serial.print(foundFileName);
          Serial.print(" (");
          Serial.print(fileSize);
          Serial.println(" bytes)");
          break;
        }
      }
    }
  }
  
  if (!fileFound) {
    Serial.println("No se encontró el archivo especificado.");
    Serial.println("Archivos disponibles en el servidor:");
    for (uint8_t i = 0; i < sizeof(list) / sizeof(list[0]); i++) {
      if (list[i].length() > 0) {
        Serial.println(list[i]);
      } else {
        break;
      }
    }
    ftp.CloseConnection();
    return false;
  }
  
  // Verificar tamaño (máximo 3.7MB)
  if (fileSize > 3700000) {
    Serial.println("ERROR: Archivo demasiado grande (> 3.7MB)");
    ftp.CloseConnection();
    return false;
  }
  
  // Verificar espacio disponible
  if (fileSize > ESP.getFreeSketchSpace()) {
    Serial.println("ERROR: No hay suficiente espacio para el update");
    ftp.CloseConnection();
    return false;
  }
  
  Serial.println("Iniciando descarga fragmentada...");
  
  ftp.InitFile("Type I");  // Modo binario
  
  bool downloadSuccess = ftp.DownloadFileChunked(
    foundFileName.c_str(), 
    fileSize, 
    processOTAChunk
  );
  
  ftp.CloseConnection();
  
  if (!downloadSuccess) {
    Serial.println("Error en la descarga fragmentada");
    // Verificar si la OTA se completó de todos modos
    if (Update.isFinished()) {
      Serial.println("⚠️ Descarga falló pero OTA está marcada como finalizada");
      return true;
    }
    return false;
  }
  
  Serial.println("Descarga completada correctamente");
  
  // Verificar que la OTA se finalizó correctamente
  if (!Update.isFinished()) {
    Serial.println("⚠️ Descarga exitosa pero OTA no finalizada. Intentando finalizar...");
    if (Update.end()) {
      Serial.println("OTA finalizada exitosamente");
      return true;
    } else {
      Serial.print("Error finalizando OTA: ");
      Serial.println(Update.getError());
      return false;
    }
  }
  
  return true;
}

void normalOperation(String firmwareFile) {
  Serial.println("\n=== MODO NORMAL INICIADO ===");
  Serial.print("Archivo configurado para OTA: ");
  Serial.println(firmwareFile);
  
  while (true) {
    Serial.println("\n--- MENU ---");
    Serial.println("1. Listar archivos en servidor");
    Serial.println("2. Intentar OTA con archivo configurado");
    Serial.println("3. Cambiar nombre de archivo para OTA");
    Serial.println("4. Verificar memoria y espacio");
    Serial.println("5. Salir/Reiniciar");
    
    Serial.print("Opcion: ");
    
    // Esperar entrada por serial con timeout
    unsigned long startTime = millis();
    int option = -1;
    
    while (millis() - startTime < 10000) { // Timeout de 10 segundos
      if (Serial.available() > 0) {
        option = Serial.read() - '0';
        break;
      }
      delay(100);
    }
    
    if (option < 1 || option > 5) {
    Serial.println("Timeout. Continuando...");
      option = 2; // Por defecto, intentar OTA
    }
    
    switch(option) {
      case 1:
        listFiles();
        break;
      case 2:
        if (performOTAUpdate(firmwareFile)) {
          Serial.println("OTA exitosa! Reiniciando...");
          //ChekUpdate();
          delay(3000);
          //ESP.restart();
        }
        break;
      case 3:
        changeFirmwareFile();
        break;
      case 4:
        Serial.print("Memoria libre: ");
        Serial.println(ESP.getFreeHeap());
        Serial.print("Espacio para update: ");
        Serial.println(ESP.getFreeSketchSpace());
        break;
      case 5:
        Serial.println("Reiniciando en 5 segundos...");
        delay(5000);
        //ESP.restart();
        break;
      default:
        Serial.println("Opcion invalida");
    }
    
    delay(1000);
  }
}

void listFiles() {
  Serial.println("\nListando archivos...");
  
  if (!verifyWiFiConnection()) {
    Serial.println("No se puede listar archivos - WiFi no disponible");
    return;
  }
  
  ftp.OpenConnection();
  ftp.ChangeWorkDir("/private/firmware");
  
  String list[50];
  ftp.InitFile("Type A");
  ftp.ContentList("", list);
  
  Serial.println("Archivos en servidor FTP:");
  for (uint8_t i = 0; i < sizeof(list) / sizeof(list[0]); i++) {
    if (list[i].length() > 0) {
      Serial.println(list[i]);
    } else {
      break;
    }
  }
  
  ftp.CloseConnection();
}

void changeFirmwareFile() {
  Serial.println("\n--- CAMBIAR ARCHIVO DE FIRMWARE ---");
  Serial.print("Archivo actual: ");
  Serial.println(sFilebin);
  Serial.println("Ingrese el nuevo nombre del archivo (ej: firmware_v2.bin)");
  Serial.println("Presione ENTER para mantener el actual");
  
  // Limpiar buffer serial
  while (Serial.available() > 0) {
    Serial.read();
  }
  
  // Esperar entrada por serial
  String newFileName = "";
  unsigned long startTime = millis();
  
  while (millis() - startTime < 30000) { // Timeout de 30 segundos
    if (Serial.available() > 0) {
      char c = Serial.read();
      if (c == '\n' || c == '\r') {
        if (newFileName.length() > 0) {
          sFilebin = newFileName;
          Serial.print("Archivo cambiado a: ");
          Serial.println(sFilebin);
        } else {
          Serial.println("Manteniendo archivo actual");
        }
        break;
      } else {
        newFileName += c;
        Serial.print(c); // Echo
      }
    }
    delay(10);
  }
  
  if (newFileName.length() == 0 && millis() - startTime >= 30000) {
    Serial.println("Timeout. Manteniendo archivo actual.");
  }
}

