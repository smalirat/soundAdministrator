<img src="res/logo.png" alt="logo de Sound Administrator" width="96" align="right">

# Sound Administrator

*[Read in English](README.md)*

Herramienta para Windows que evita que tus **auriculares Bluetooth pasen a modo manos libres** (HFP: mono, calidad de teléfono) cuando no lo querés, y te deja elegir cuándo sí. Vive como un ícono en la bandeja del sistema, está escrita en C++ con la API de Win32 y no usa librerías externas.

## El problema

Un auricular Bluetooth puede funcionar de dos formas, pero nunca de las dos a la vez:

| Perfil | Calidad | Micrófono |
|---|---|---|
| **A2DP** (estéreo) | Alta | No |
| **HFP** (manos libres) | Mono, de teléfono | Sí |

Windows pasa el auricular a HFP **apenas una app abre su micrófono**: Discord, Zoom, Teams, el navegador. En ese momento tu música o tu juego se cortan o empiezan a sonar como un teléfono.

## La solución

Si el **micrófono predeterminado** de Windows es otro (un micrófono virtual como VB-Cable, o uno real), las apps abren ese micrófono y el auricular **se queda en estéreo**. Sound Administrator cambia el micrófono predeterminado con un clic:

| Ícono en la bandeja | Modo | Qué pasa |
|---|---|---|
| Auricular verde | **Estéreo protegido** | El micrófono predeterminado es el alternativo. El auricular nunca pasa a mono. |
| Micrófono naranja | **Micrófono del auricular** | El micrófono predeterminado es el del auricular. Podés hablar, pero el auricular pasa a mono mientras se usa. |
| Auricular gris (contorno) | **Sin auricular** | No hay un auricular Bluetooth con micrófono conectado. |

> En modo **estéreo protegido** con VB-Cable, en una llamada **nadie te escucha**: VB-Cable entrega silencio. Usá el modo **micrófono del auricular** para hablar, o el **modo automático** (abajo).

## Requisitos

- Windows 10 u 11.
- Un **micrófono alternativo**. Si no tenés otro micrófono, instalá **VB-Cable** (gratis, de VB-Audio): https://vb-audio.com/Cable/. La app ofrece el enlace en *Micrófono alternativo → Conseguir VB-Cable*.
  - VB-Cable es software de terceros con su propia licencia, y no se incluye en este proyecto.
  - Después de instalarlo, revisá que **"CABLE Input"** no haya quedado como **salida** predeterminada. Si quedó así, no vas a escuchar nada: volvé a elegir tus auriculares como salida.
- Que el servicio **"Telefonía de manos libres"** del auricular esté habilitado (Panel de control → Dispositivos e impresoras → tu auricular → Propiedades → Servicios). Si no lo está, Windows no ofrece el micrófono del auricular.

## Uso

Abrí **Sound Administrator** desde el menú Inicio (o ejecutá `sound_admin.exe`). El ícono aparece en el área de notificación; si no lo ves, buscalo en la flechita `^` junto al reloj.

- **Clic izquierdo:** alterna entre **estéreo protegido** y **micrófono del auricular**.
- **Clic derecho:** abre el menú.
  - **Usar / Bloquear micrófono del auricular:** lo mismo que el clic izquierdo.
  - **Modo automático:** la app pasa sola a micrófono del auricular cuando una app de la lista (Discord, Zoom, Teams…) usa el micrófono, y vuelve a estéreo protegido 5 segundos después de que deja de usarlo.
  - **Auricular:** cuál controlar, si tenés más de uno.
  - **Micrófono alternativo:** cuál usar en modo estéreo protegido.
  - **Apps del modo automático:** quitar apps de la lista o agregar las que están usando el micrófono en ese momento.
  - **Opciones:** iniciar con Windows; cambiar los 3 roles de Windows (consola, multimedia, comunicaciones) o solo "comunicaciones"; idioma (automático, inglés, español).

Por defecto, el menú sigue el idioma de Windows (español o inglés); se puede cambiar en *Opciones → Idioma*.

La configuración se guarda en `HKEY_CURRENT_USER\Software\soundAdministrator`. No requiere permisos de administrador.

### Comportamiento a tener en cuenta

- **Windows deshace el modo estéreo protegido cada vez que el auricular se reconecta**, porque vuelve a poner el manos libres como predeterminado. La app lo detecta y lo vuelve a aplicar sola.
- Las apps que tienen el micrófono del auricular **elegido a mano** (no "Predeterminado") lo van a abrir igual. Configurá Discord, Zoom, etc. con el micrófono **"Predeterminado"**.
- El modo automático depende de que la app (por ejemplo Discord) **siga el cambio de micrófono predeterminado** mientras está abierta. La mayoría lo hace, pero no todas.

## APIs que usa

| API | Para qué | Estado |
|---|---|---|
| MMDevice API (`mmdeviceapi.h`) | Listar endpoints de audio, leer los predeterminados y recibir avisos de cambios | Documentada |
| Audio sessions (`audiopolicy.h`) | Saber qué app usa el micrófono (modo automático) | Documentada |
| SetupAPI (`setupapi.h`) | Saber qué dispositivos son Bluetooth (`BTHENUM`, `ContainerId`) | Documentada |
| Shell (`Shell_NotifyIcon`) y registro | Ícono, menú y configuración | Documentada |
| **`IPolicyConfig`** (`src/policy_config.h`) | **Cambiar** el dispositivo predeterminado | ⚠️ **No documentada.** La usan el panel de Sonido de Windows y herramientas como SoundSwitch o EarTrumpet. Es estable desde Windows 7, pero Microsoft no la garantiza. |

## Estructura

```
src/
  audio.h / audio.cpp        lectura de endpoints, agrupación por aparato, cambio de predeterminado
  policy_config.h            declaración de IPolicyConfig (no documentada)
  sessions.h / sessions.cpp  apps que usan el micrófono
  settings.h / settings.cpp  configuración en el registro
  strings.h / strings.cpp    textos de la interfaz (inglés / español)
  resource.h                 IDs de recursos (íconos)
  tray.cpp                   app de bandeja (ícono, menú, modos)
  audio_state.cpp            herramienta de diagnóstico
  list_devices.cpp           ejemplo mínimo
res/
  app.rc, app.manifest       recursos: íconos, manifest, datos de versión
  *.ico, logo.png            íconos generados
  make_icons.ps1             generador de íconos
  icons/fluent/              SVG de origen (Fluent UI System Icons) y su licencia
installer/
  soundAdministrator.iss     script de Inno Setup
```

## Licencia

[MIT](LICENSE). Los íconos son de [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons) de Microsoft, también MIT ([licencia](res/icons/fluent/LICENSE)).
