# Punto de restauración

Copia de referencia del firmware para volver atrás si un cambio posterior no funciona.

## Etiqueta Git (Stilux_4)

| Campo | Valor |
|-------|--------|
| **Etiqueta** | `punto-restauracion-2026-06-16` |
| **Versión firmware** | STL4.2x8 |
| **Fecha** | 2026-06-16 |

## Etiqueta Git (librería easyRep)

| Campo | Valor |
|-------|--------|
| **Etiqueta** | `punto-restauracion-2026-06-16` |
| **Ruta** | `Electronica/libraries/easyRep` |

## Contenido de este punto

- Modo LAN sin Internet (`wifiLanOk`, cloud diferido)
- WiFi: escaneo, portal WFT-02, credenciales NVS, SSID similar
- AP Service al arranque (excepto modo difusión / portal WFT-02)
- HTTP: arranque tras AP+STA, RS-485 sin busy-wait, `/health`
- NAPT diferido en easyRep

## Cómo restaurar Stilux_4

Desde la carpeta del proyecto:

```bash
git fetch --tags
git checkout punto-restauracion-2026-06-16
```

Para dejar la rama `main` exactamente en este punto (destructivo en cambios locales):

```bash
git checkout main
git reset --hard punto-restauracion-2026-06-16
```

## Cómo restaurar easyRep

```bash
cd ../../libraries/easyRep
git checkout punto-restauracion-2026-06-16
```

## Pedir restauración al asistente

Puedes decir: *«Restaura todo al punto de restauración 2026-06-16»* o *«Deshaz los cambios al punto de restauración»*.

## Nuevos puntos

Crear otra etiqueta con fecha cuando el firmware esté probado en campo:

```bash
git tag -a punto-restauracion-AAAA-MM-DD -m "Descripción breve"
```
