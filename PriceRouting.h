// PriceRouting.h
#ifndef PRICE_ROUTING_H
#define PRICE_ROUTING_H

#include <Preferences.h>
#include <Arduino.h>

class PriceRouting {
private:
    static const int NUM_LINES = 5;

public:
    struct LineRoute {
        String source;          // "UDP" o "WEBSERVICE"
        int voxProduct;         // 1-9
        bool autoUpdate;        // true = actualización automática
        String displayName;     // Label del producto
        String manualPrice;     // Precio manual (cuando autoUpdate = false)
        int decimalPos;         // Posición del punto decimal (-1 si no tiene)
        bool thousandSep;       // true = separador de miles (punto tras primer dígito)
        
        LineRoute() {
            source = "WEBSERVICE";
            voxProduct = 1;
            autoUpdate = true;
            displayName = "SIN DETALLE";
            manualPrice = "";
            decimalPos = -1;
            thousandSep = false;
        }
    };

    bool begin() {
        Preferences testPrefs;
        const bool ok = testPrefs.begin("stilux_route", false);
        testPrefs.end();
        return ok;
    }

    void saveRoute(int index, const LineRoute& route) {
        if (index < 0 || index >= NUM_LINES) return;
        char ns[12];
        snprintf(ns, sizeof(ns), "route_%d", index);
        Preferences prefsRoute;
        if (!prefsRoute.begin(ns, false)) {
            Serial.printf("[ROUTING] Error abriendo namespace %s\n", ns);
            return;
        }
        prefsRoute.putString("source", route.source);
        prefsRoute.putInt("voxprod", route.voxProduct);
        prefsRoute.putBool("auto", route.autoUpdate);
        prefsRoute.putString("name", route.displayName);
        prefsRoute.putString("manual", route.manualPrice);
        prefsRoute.putInt("decpos", route.decimalPos);
        prefsRoute.putBool("ts", route.thousandSep);   // Guardar el flag
        prefsRoute.end();
    }

    LineRoute loadRoute(int index) {
        LineRoute route;
        if (index < 0 || index >= NUM_LINES) return route;
        char ns[12];
        snprintf(ns, sizeof(ns), "route_%d", index);
        Preferences prefsRoute;
        if (!prefsRoute.begin(ns, true)) {
            return route;
        }
        route.source = prefsRoute.getString("source", "WEBSERVICE");
        route.voxProduct = prefsRoute.getInt("voxprod", index + 1);
        route.autoUpdate = prefsRoute.getBool("auto", true);
        route.displayName = prefsRoute.getString("name", "SIN DETALLE");
        route.manualPrice = prefsRoute.getString("manual", "");
        route.decimalPos = prefsRoute.getInt("decpos", -1);
        route.thousandSep = prefsRoute.getBool("ts", false);   // Cargar el flag
        prefsRoute.end();
        return route;
    }

    void loadAllRoutes(LineRoute routes[]) {
        for (int i = 0; i < NUM_LINES; i++) {
            routes[i] = loadRoute(i);
        }
    }

    void saveAllRoutes(LineRoute routes[]) {
        for (int i = 0; i < NUM_LINES; i++) {
            saveRoute(i, routes[i]);
        }
    }
};

// Instancia global (ya declarada en Stilux_3_2.ino)
extern PriceRouting priceRouting;

#endif