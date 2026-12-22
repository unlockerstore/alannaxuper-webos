# AlannaXuper TV (LG webOS Native C++17)

Aplicación nativa en **C++17 + SDL2 + OpenGL ES 2** diseñada para televisores **LG webOS 4+**, con decodificación de video por hardware (**LG `uMediaClient`**) e interfaz **Apple TV Dark Glass**.

## Características
- **Rendimiento nativo**: ~45 MB de RAM en la app y ~29 MB en el servicio Node.js, interfaz fluida a 60 FPS en Full HD (`1920×1080`) escalada a paneles 4K (`3840×2160`).
- **Apple TV Dark Glass UI**: barra superior flotante en píldora (`Inicio`, `TV en Vivo`, `Películas`, `Deportes`, `Historial`, `Mi Lista`, `Buscar`), Hero Banner cinematográfico, carruseles horizontales y tarjetas redondeadas SDF por GPU.
- **TV en Vivo inteligente**: detección automática de país por IP (Colombia por defecto), *zapping* con debounce y cajón rápido de canales.
- **Reproductor hardware LG (`uMediaClient`)**: soporte para Modo Fluido (MPEG-TS relay con *fail-fast* y auto-reintento) y Modo Normal, selección de calidad (`720p` / `1080p` / `4K`), pistas de audio y teclas multimedia del control LG.
- **Historial persistente**: guarda historial de películas, historial de canales en vivo y **Mi Lista** en memoria interna del televisor.
- **Debugger en vivo**: botón **AZUL** del control remoto (o `F1` / `D`).

## Estructura del proyecto
- `src/` — Código fuente C++17 (`main`, `ui`, `player`, `api`, `posters`, `font`, `history`, `watchlist`, `log`).
- `service/` — Servicio local Luna/HTTP (`com.alannaxuper.tv.service`) y relay `ffmpeg`.
- `app/` — `appinfo.json`, iconos y tipografías.
- `meta/` — Manifiestos del paquete `.ipk` (`control`, `packageinfo.json`).
- `build-ipk.py` — Script de compilación cruzada (WSL 2 ARMv7) y empaquetado `.ipk`.

## Compilación
Requiere WSL 2 (`Ubuntu-22.04`) con el SDK `openlgtv/buildroot-nc4` en `~/webos-sdk`, Node.js y Python 3:

```bash
python build-ipk.py
```

El paquete generado queda en `dist/com.alannaxuper.tv_<version>_arm.ipk`.

## Releases y actualizaciones
Los paquetes `.ipk` listos para instalar se publican en la sección **[Releases](https://github.com/unlockerstore/alannaxuper-webos/releases)** de este repositorio.
