# F1Zero Dock

**Una barra ligera para Windows 11: logo animado, accesos rápidos, monitor del equipo, reloj con calendario y paleta de comandos.**
Alternativa independiente al Dock de la Paleta de comandos de PowerToys — sin instalar PowerToys, sin .NET, sin navegadores integrados. Un solo programa de menos de 1 MB.

*[English below](#english)*

![F1Zero Dock](docs/dock.png)

## ⬇️ Descargar e instalar

1. Ve a **[Releases](https://github.com/F1Zero/F1ZeroDock/releases/latest)** y descarga **`F1ZeroDock-Setup.exe`**.
2. Ábrelo y pulsa **Instalar**. No pide permisos de administrador: se instala solo para tu usuario.
3. ¡Listo! La barra aparece arriba de tu pantalla y arranca sola con Windows (puedes desactivarlo en el instalador o en el menú).

> **¿Windows muestra “Windows protegió tu PC”?** Es normal en programas nuevos que no tienen firma comercial. Haz clic en **Más información → Ejecutar de todas formas**. El código es abierto y puedes revisarlo aquí mismo.

¿Prefieres no instalar nada? Descarga **`F1ZeroDock-portable.zip`**, descomprímelo y ejecuta `F1ZeroDock.exe`.

**Desinstalar:** Configuración → Aplicaciones → *F1Zero Dock* → Desinstalar.

<details>
<summary><b>Instalación silenciosa (empresas, scripts, Microsoft Store)</b></summary>

| Acción | Comando |
|---|---|
| Instalar sin ventanas | `F1ZeroDock-Setup.exe /S` (también `/silent`, `/quiet`, `/verysilent`) |
| …sin iniciar con Windows | `F1ZeroDock-Setup.exe /S /nostartup` |
| …y abrir la barra al terminar | `F1ZeroDock-Setup.exe /S /launch` |
| Desinstalar sin ventanas | `"%LOCALAPPDATA%\Programs\F1ZeroDock\F1ZeroDock.exe" --uninstall --quiet` |

Se instala por usuario (sin administrador) y no requiere reiniciar. Códigos de salida: `0` correcto · `1602` cancelado · `1618` otra instalación en curso · `112` disco lleno · cualquier otro = código de error de Windows.
</details>

## ✨ Qué hace

| | |
|---|---|
| 🏁 **Logo animado** | Un GIF en la esquina que abre la app que tú elijas. Clic derecho para cambiar la app o poner tu propio GIF. |
| 📌 **Accesos rápidos** | Apps, carpetas y archivos a un clic. **Arrastra** cualquier cosa al dock para anclarla; clic derecho para moverla o quitarla. |
| 📊 **Monitor del equipo** | CPU, RAM, GPU, espacio en disco y red (subida/bajada). Los anillos cambian a amarillo (70 %) y rojo (90 %). |
| 🎵 **Visualizador de música** | Barras estéreo (canal izquierdo y derecho lado a lado) de lo que suena en tu PC, con los colores de los medidores y **polvo de estrellas** que sube desde las barras. Clic: mezclador de volumen. Se apaga solo cuando no suena nada. |
| 🕒 **Reloj y calendario** | Hora con fecha; clic para ver el calendario del mes. |
| 🔎 **Paleta de comandos** | **Win + Alt + Espacio**: busca y abre apps (incluidas las de la Tienda), carpetas, rutas, sitios web, comandos (`>` para ejecutar) y acciones como bloquear o apagar. |
| 🎨 **A tu gusto** | Arriba, abajo, izquierda o derecha · en cualquier monitor · fondo Acrílico, Mica, Desenfoque o Sólido · tema claro/oscuro · 4 tamaños · ocultamiento automático. |
| 🌎 **Español / English** | Se traduce solo según el idioma de Windows, o elígelo en el menú. |

<p align="center">
  <img src="docs/paleta.png" width="49%" alt="Paleta de comandos">
  <img src="docs/calendario.png" width="25%" alt="Calendario">
</p>

### Automatizaciones
- Reserva su espacio en la pantalla: las ventanas maximizadas no lo tapan.
- Se quita solo cuando un juego o video está en pantalla completa.
- Sigue el tema claro/oscuro, el color de acento y el idioma de Windows.
- Tus cambios se guardan al momento.

### Ligero de verdad
Núcleo nativo en C++ (Win32 + Direct2D/DirectWrite). Usa alrededor de **25–30 MB de RAM** y prácticamente nada de CPU. Sin dependencias: un solo `.exe`.

## ⌨️ Atajos y trucos
- **Win + Alt + Espacio** — paleta de comandos (si está ocupado, usa **Ctrl + Alt + Espacio**).
- En la paleta: **Enter** abre · **Ctrl + Enter** como administrador · **Ctrl + D** ancla al dock · escribe `>` para ejecutar un comando.
- **Clic derecho** en el dock: posición, monitor, apariencia, tamaño, qué mostrar, idioma, inicio con Windows.
- **Clic derecho en el logo**: elegir qué app abre, cambiar el GIF, pausar la animación.
- La **barrita** al final de la barra abre **Acerca de**.
- Configuración avanzada: `%APPDATA%\F1ZeroDock\config.ini`.

## 🔒 Privacidad
F1Zero Dock no recopila, almacena ni envía datos a ningún servidor y funciona sin internet. Tu configuración vive solo en tu computadora. El visualizador analiza el audio en memoria, al instante, y no graba ni guarda nada.

## 🛠️ Compilar desde el código
Requiere **Visual Studio 2022** o **Build Tools 2022** con C++.
```bat
build.bat
```
Genera `build\F1ZeroDock.exe` (el dock) y `build\F1ZeroDock-Setup.exe` (instalador con el dock incrustado).

**Paquete para la Microsoft Store (MSIX):** después de `build.bat`, ejecuta
`powershell -ExecutionPolicy Bypass -File msix\empaquetar.ps1` → `build\F1ZeroDock-<versión>.msix` (la Store lo firma). Con `-Prueba` lo firma con un certificado de prueba para instalarlo localmente. La identidad del paquete está en `msix\identidad.ini`.

## 💬 Contacto
¿Dudas, ideas o encontraste un error? Escríbeme a **[fbdxaudio@gmail.com](mailto:fbdxaudio@gmail.com)** o abre un [issue](https://github.com/F1Zero/F1ZeroDock/issues).

## Por qué existe
> Me gustaba la barra de la Paleta de comandos de PowerToys, pero para tenerla había que instalar todo PowerToys, que consume mucha memoria en una computadora de trabajo. Yo quería lo mismo —mis apps a un clic, el estado del equipo y el reloj— sin cargar nada extra. F1Zero Dock es eso: una barra pequeña, rápida y gratuita, hecha para que cualquier persona pueda usarla. Si te sirve, valió la pena.

Hecho en Mérida, México, por **Fernando Eduardo Balmes Moguel**.

---

<a name="english"></a>
## English

**A lightweight bar for Windows 11: animated logo, quick shortcuts, system monitor, clock with calendar and a command palette.**
An independent alternative to the PowerToys Command Palette Dock — no PowerToys, no .NET, no embedded browser. A single program under 1 MB. The interface switches to English automatically when Windows is in English.

### Install
1. Download **`F1ZeroDock-Setup.exe`** from **[Releases](https://github.com/F1Zero/F1ZeroDock/releases/latest)**.
2. Run it and click **Install** (no admin rights needed; installs for your user only).
3. Done — the bar appears at the top of your screen and starts with Windows.

If SmartScreen says *“Windows protected your PC”*, click **More info → Run anyway** (the app is new and not commercially signed; the source code is right here). A portable `.zip` is also available. Uninstall from **Settings → Apps → F1Zero Dock**.

**Silent install:** `F1ZeroDock-Setup.exe /S` (also `/silent`, `/quiet`; add `/nostartup` or `/launch`). Silent uninstall: `"%LOCALAPPDATA%\Programs\F1ZeroDock\F1ZeroDock.exe" --uninstall --quiet`. Per-user, no admin, no reboot. Exit codes: `0` success, `1602` cancelled, `1618` another install running, `112` disk full, otherwise a Windows error code.

### Features
- **Animated logo** that opens the app you pick (right-click to change the app or use your own GIF).
- **Pinned apps, folders and files** — drag anything onto the dock to pin it.
- **CPU, RAM, GPU, disk and network** monitor; **clock** with a monthly **calendar**.
- **Stereo music visualizer** for whatever plays on your PC (left and right channels side by side), in the meters' colours, with **stardust** rising from the bars. Audio is analysed in memory only — nothing is recorded.
- **Command palette** (**Win + Alt + Space**): apps (including Store apps), folders, paths, websites, commands (`>` to run) and system actions.
- Top / bottom / left / right, any monitor, Acrylic / Mica / Blur / Solid, light/dark, auto-hide, **English / Spanish**.
- Native C++ (Win32 + Direct2D), ~25–30 MB of RAM, almost zero CPU. No telemetry, works offline.

### Contact
Questions, ideas or bugs: **[fbdxaudio@gmail.com](mailto:fbdxaudio@gmail.com)** or open an [issue](https://github.com/F1Zero/F1ZeroDock/issues).

---

**Licencia / License:** [MIT](LICENSE) © 2026 Fernando Eduardo Balmes Moguel.
F1Zero Dock no está afiliado ni patrocinado por Microsoft; Windows y PowerToys son marcas de Microsoft. *Not affiliated with or endorsed by Microsoft.*
