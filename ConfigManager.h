// ConfigManager.h
#ifndef CONFIG_MANAGER_H
#define CONFIG_MANAGER_H

#include <Preferences.h>
#include <Arduino.h>
#include "Encrypt.h"

class ConfigManager {
private:
    Preferences preferences;
    static const int NUM_LINES = 5;

public:
    struct DeviceConfig {
        String mac;
        String serial;
        String ipDevice;
        String ipVox;
        String serviceName;
        String displayName;
        String dbServer;
        String dbPort;
        String dbUser;
        String dbPassword;
        String dbName;
        
        DeviceConfig() {
            mac = "";
            serial = "";
            ipDevice = "192.168.1.100";
            ipVox = "192.168.1.10";
            serviceName = "VoxData";
            displayName = "Interface de comunicación cartel de precios WFT-02";
            dbServer = "epagos.sys-srl.com.ar";
            dbPort = "3306";
            dbUser = getMySQLUser();
            dbPassword = getMySQLPass();
            dbName = "IOT";
        }
    };

    struct CartelLineConfig {
        String idProducto;
        String producto;
        String precioN1;
        String precioN2;
        String precioN3;
        String precioN4;
        String precioN5;
        int nivel;
        bool automatico;
        
        CartelLineConfig() {
            idProducto = "";
            producto = "SIN DETALLE";
            precioN1 = "0";
            precioN2 = "0";
            precioN3 = "0";
            precioN4 = "0";
            precioN5 = "0";
            nivel = 1;
            automatico = true;
        }
        
        // Obtener precio según nivel activo
        String getPrecioActivo() const {
            switch (nivel) {
                case 1: return precioN1;
                case 2: return precioN2;
                case 3: return precioN3;
                case 4: return precioN4;
                case 5: return precioN5;
                default: return "0000";
            }
        }
    };

    bool begin() {
        return preferences.begin("stilux", false);
    }

    // --- Métodos para Configuración del Dispositivo ---
    void saveDeviceConfig(const DeviceConfig& cfg) {
        preferences.putString("mac", cfg.mac);
        preferences.putString("serial", cfg.serial);
        preferences.putString("ipDevice", cfg.ipDevice);
        preferences.putString("ipVox", cfg.ipVox);
        preferences.putString("serviceName", cfg.serviceName);
        preferences.putString("displayName", cfg.displayName);
        preferences.putString("dbServer", cfg.dbServer);
        preferences.putString("dbPort", cfg.dbPort);
        preferences.putString("dbUser", cfg.dbUser);
        preferences.putString("dbPassword", cfg.dbPassword);
        preferences.putString("dbName", cfg.dbName);
        Serial.println("[CONFIG] Configuración del dispositivo guardada.");
    }

    DeviceConfig loadDeviceConfig() {
        DeviceConfig cfg;
        cfg.mac = preferences.getString("mac", "");
        cfg.serial = preferences.getString("serial", "");
        cfg.ipDevice = preferences.getString("ipDevice", "192.168.1.100");
        cfg.ipVox = preferences.getString("ipVox", "192.168.1.10");
        cfg.serviceName = preferences.getString("serviceName", "VoxData");
        cfg.displayName = preferences.getString("displayName", "Interface de comunicación cartel de precios WFT-02");
        cfg.dbServer = preferences.getString("dbServer", "epagos.sys-srl.com.ar");
        cfg.dbPort = preferences.getString("dbPort", "3306");
        cfg.dbUser = preferences.getString("dbUser", "admin");
        cfg.dbPassword = preferences.getString("dbPassword", "adminsys-srl");
        cfg.dbName = preferences.getString("dbName", "IOT");
        return cfg;
    }

    // --- Métodos para Configuración de Líneas del Cartel ---
    void saveCartelLine(int index, const CartelLineConfig& line) {
        if (index < 0 || index >= NUM_LINES) return;
        char ns[12];
        snprintf(ns, sizeof(ns), "line_%d", index);
        Preferences linePrefs;
        if (!linePrefs.begin(ns, false)) {
            Serial.printf("[CONFIG] Error abriendo namespace %s\n", ns);
            return;
        }
        linePrefs.putString("idProducto", line.idProducto);
        linePrefs.putString("producto", line.producto);
        linePrefs.putString("precioN1", line.precioN1);
        linePrefs.putString("precioN2", line.precioN2);
        linePrefs.putString("precioN3", line.precioN3);
        linePrefs.putString("precioN4", line.precioN4);
        linePrefs.putString("precioN5", line.precioN5);
        linePrefs.putInt("nivel", line.nivel);
        linePrefs.putBool("automatico", line.automatico);
        linePrefs.end();
    }

    CartelLineConfig loadCartelLine(int index) {
        CartelLineConfig line;
        if (index < 0 || index >= NUM_LINES) return line;
        char ns[12];
        snprintf(ns, sizeof(ns), "line_%d", index);
        Preferences linePrefs;
        if (!linePrefs.begin(ns, true)) {
            return line;
        }
        line.idProducto = linePrefs.getString("idProducto", "");
        line.producto = linePrefs.getString("producto", "SIN DETALLE");
        line.precioN1 = linePrefs.getString("precioN1", "0");
        line.precioN2 = linePrefs.getString("precioN2", "0");
        line.precioN3 = linePrefs.getString("precioN3", "0");
        line.precioN4 = linePrefs.getString("precioN4", "0");
        line.precioN5 = linePrefs.getString("precioN5", "0");
        line.nivel = linePrefs.getInt("nivel", 1);
        line.automatico = linePrefs.getBool("automatico", true);
        linePrefs.end();
        return line;
    }

    void loadAllCartelLines(CartelLineConfig lines[]) {
        for (int i = 0; i < NUM_LINES; i++) {
            lines[i] = loadCartelLine(i);
        }
    }

    void saveAllCartelLines(CartelLineConfig lines[]) {
        for (int i = 0; i < NUM_LINES; i++) {
            saveCartelLine(i, lines[i]);
        }
    }
    
    void factoryReset() {
        preferences.clear();
        Serial.println("[CONFIG] Reset de fábrica realizado");
    }
};

#endif