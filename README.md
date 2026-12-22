# AlannaXuper TV (LG webOS Native C++17)

Aplicación nativa en **C++17 + SDL2 + OpenGL ES 2** diseñada para televisores **LG webOS 4+**, con decodificación de video por hardware (**LG `uMediaClient`**), interfaz **Apple TV Dark Glass**, TV en vivo con detección automática de país y actualizaciones OTA directo desde GitHub.

> **Descarga directa (última versión):**  
> 👉 [Ir a Releases (`v2.0.0`)](https://github.com/unlockerstore/alannaxuper-webos/releases/latest) — incluye el paquete `.ipk` para la TV y la APK instaladora para Android.

---

## Características principales
- **Rendimiento nativo**: ~45 MB de RAM en la app y ~29 MB en el servicio Node.js, interfaz fluida a 60 FPS en Full HD (`1920×1080`) escalada a paneles 4K (`3840×2160`) con texturas SDF redondeadas por GPU.
- **Interfaz Apple TV Dark Glass**: barra superior flotante (`Inicio`, `TV en Vivo`, `Películas`, `Deportes`, `Historial`, `Mi Lista`, `Buscar`), Hero Banner panorámico y carruseles horizontales con zoom suave.
- **Reproductor hardware LG (`uMediaClient`)**:
  - **Modo Fluido (MPEG-TS)** con *fail-fast* ante errores `502/503/504`, *backoff* inteligente y auto-reintento automático.
  - **Modo Normal** directo para máxima compatibilidad.
  - Selector de calidad (`720p` / `1080p` / `4K UHD`) y cambio de pista de audio.
- **TV en Vivo inteligente**: detecta automáticamente tu país por IP (**Colombia** por defecto) y lo coloca primero en TV en Vivo y en `Inicio`, con *zapping* con debounce y cajón rápido de canales.
- **Historial y Mi Lista persistentes**: guarda historial de películas (con minuto exacto), historial de canales en vivo y favoritos en memoria interna (`/media/developer/temp/`), sobreviviendo a reinicios y apagados.
- **Actualizador OTA integrado**: actualiza AlannaXuper directamente desde la TV usando este repositorio de GitHub (sin PC).

---

## Requisitos previos en el televisor LG
Antes de instalar por primera vez, activa el **Modo Desarrollador** en tu TV LG:

1. Abre la tienda **LG Content Store / Apps** en el televisor y busca **Developer Mode**.
2. Instálala, ábrela e inicia sesión con tu cuenta de desarrollador LG (puedes crear una gratis en [webostv.developer.lge.com](https://webostv.developer.lge.com/)).
3. Activa el interruptor **Dev Mode Status → ON** (la TV se reiniciará).
4. Vuelve a abrir **Developer Mode** y activa **Key Server → ON**.
5. Anota la **IP del televisor** (ej. `192.168.10.11`) y la **Passphrase** (clave de 6–8 caracteres) que aparecen en pantalla.

---

## Instalación

### Opción 1 (Recomendada): Desde tu celular Android (sin PC)
1. Asegúrate de que tu celular y la TV LG estén en la **misma red Wi-Fi**.
2. En tu celular, descarga e instala **`AlannaXuper-Installer-v1.0.0.apk`** desde [Releases](https://github.com/unlockerstore/alannaxuper-webos/releases/latest).
3. Abre **AlannaXuper Installer**:
   - Pulsa **Buscar TV** (detecta automáticamente la IP de tu LG en el puerto `9922`) o escríbela manualmente.
   - Escribe la **Passphrase** que muestra la app *Developer Mode* en la TV.
   - Deja el origen en **GitHub Releases (automático)** (o elige un `.ipk` local si ya lo descargaste).
   - Pulsa **Instalar AlannaXuper en la TV**.
4. Espera a que termine la barra de progreso: la app se instalará y se abrirá automáticamente en tu televisor.
5. *(Opcional)* Usa el botón **Renovar tiempo de Modo Desarrollador** dentro de la APK cuando necesites extender las horas del Modo Dev.

### Opción 2: Desde PC (Windows / Linux / Mac) con SSH
Con la llave `webos_rsa` obtenida de `http://<IP_TV>:9991/webos_rsa`:

```bash
# 1. Subir el paquete al televisor
sftp -P 9922 -i webos_rsa prisoner@<IP_TV> <<< "put com.alannaxuper.tv_2.0.0_arm.ipk /tmp/"

# 2. Instalar en webOS
ssh -p 9922 -i webos_rsa prisoner@<IP_TV> \
  'luna-send-pub -n 1 luna://com.webos.appInstallService/dev/install "{\"id\":\"com.alannaxuper.tv\",\"ipkUrl\":\"/tmp/com.alannaxuper.tv_2.0.0_arm.ipk\",\"subscribe\":false}"'
```

---

## Actualización directa desde la TV (OTA)
Una vez instalada AlannaXuper, no necesitas PC ni celular para actualizar a futuras versiones:
1. Pulsa el botón **ROJO** del control remoto (o haz clic con el Magic Remote en el botón **Alanna** arriba a la derecha).
2. Si hay una versión nueva publicada en GitHub, pulsa **Instalar vX.Y.Z**.
3. La app descargará el `.ipk`, lo instalará y se reiniciará sola.

---

## Controles del mando LG

### Navegación general
| Botón | Acción |
| --- | --- |
| **Flechas (D-Pad)** / **Magic Remote** | Navegar por menús, carruseles y cuadrículas |
| **OK / Enter** | Abrir detalle de película o sintonizar canal |
| **Atrás (Back)** | Regresar al nivel anterior / doble **Atrás** en barra superior para salir |
| **Botón ROJO** | Abrir **Actualización desde GitHub (OTA)** |
| **Botón VERDE** | Cargar más películas o recargar canales en vivo |
| **Botón AMARILLO** | Cambiar orden del catálogo (`Defecto`, `Año`, `A-Z`, `Nota`) |
| **Botón AZUL** (`F1` / `D`) | Mostrar u ocultar el **Debugger en vivo** |
| **EXIT** | Cerrar la aplicación |

### Durante la reproducción de Películas (VOD)
| Botón | Acción |
| --- | --- |
| **OK** o **⏸ Pausa** / **▶ Play** | Pausar / Reanudar (Play también reintenta si el servidor falló) |
| **◀ / ▶** | Retroceder / Adelantar `±15 s` (con *debounce*) |
| **⏪ / ⏩** | Retroceder / Adelantar `±30 s` |
| **CH+ / CH-** | Saltar `±60 s` |
| **▼ / ▲** | Abrir barra inferior de opciones (`Pausa`, `-30s`, `+30s`, `Modo Fluido/Normal`, `Audio`, `Calidad 720p/1080p/4K`, `Debugger`, `Salir`) |
| **Botón AMARILLO** | Alternar rápido entre **Modo Fluido** y **Modo Normal** |
| **■ Stop** o **Atrás** | Guardar progreso y volver al menú |

### Durante TV en Vivo
| Botón | Acción |
| --- | --- |
| **OK** o **◀** | Abrir cajón rápido translúcido de canales |
| **▲ / ▼** o **CH+ / CH-** | Zapping rápido de canales |
| **Botón AMARILLO** | Reconectar señal del canal actual |
| **Atrás** | Salir al menú |

---

## Solución de problemas frecuentes
- **La película tarda en cargar o dice "Servidor ocupado (503/504)"**: el relay reintenta automáticamente en varias rutas; si el servidor externo sigue saturado, pulsa el botón **AMARILLO** para cambiar a **Modo Normal**.
- **La app tarda unos segundos al abrir recién encendida la TV**: AlannaXuper espera automáticamente hasta ~54 s mientras arranca el servicio interno de webOS y luego carga el catálogo solo.
- **No se conecta la APK instaladora**: verifica que el celular y la TV estén en el mismo Wi-Fi, que **Developer Mode** esté abierto y que **Key Server** esté activado (**ON**).

---

## Estructura del proyecto y compilación
- `src/` — Código fuente nativo C++17 (`main`, `ui`, `player`, `api`, `posters`, `font`, `history`, `watchlist`, `log`).
- `service/` — Servicio local Luna/HTTP (`com.alannaxuper.tv.service`), relay `ffmpeg` y actualizador OTA (`updater.js`).
- `android-installer/` — Proyecto Android de **AlannaXuper Installer** (Java + JSch SSH/SFTP).
- `app/` y `meta/` — Manifiestos, iconos y tipografías del paquete `.ipk`.
- `build-ipk.py` — Compilación cruzada ARMv7 en WSL 2 (`openlgtv/buildroot-nc4` en `~/webos-sdk`) y empaquetado `.ipk`:

```bash
python build-ipk.py
```
