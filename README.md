<img src="res/logo.png" alt="Sound Administrator logo" width="96" align="right">

# Sound Administrator

*[Leer en español](README.es.md)*

A Windows tray app that keeps your **Bluetooth headset from switching to hands-free mode** (HFP: mono, phone-call quality) when you don't want it to, and lets you choose when it should. It is written in C++ on the Win32 API and uses no external libraries.

## The problem

A Bluetooth headset can work in two ways, but never both at once:

| Profile | Quality | Microphone |
|---|---|---|
| **A2DP** (stereo) | High | No |
| **HFP** (hands-free) | Mono, phone-call quality | Yes |

Windows switches the headset to HFP **as soon as any app opens its microphone**: Discord, Zoom, Teams, a browser. At that moment your music or game cuts out or starts sounding like a phone call.

## The solution

If Windows' **default microphone** is a different one (a virtual microphone such as VB-Cable, or a real one), apps open that microphone instead and the headset **stays in stereo**. Sound Administrator switches the default microphone with one click:

| Tray icon | Mode | What happens |
|---|---|---|
| Green headphones | **Stereo protected** | The default microphone is the alternate one. The headset never switches to mono. |
| Orange microphone | **Headset microphone** | The default microphone is the headset's. You can talk, but the headset switches to mono while the microphone is in use. |
| Gray headphones (outline) | **No headset** | No Bluetooth headset with a microphone is connected. |

> In **stereo protected** mode with VB-Cable, **nobody hears you** in a call: VB-Cable delivers silence. Use **headset microphone** mode to talk, or **automatic mode** (below).

## Requirements

- Windows 10 or 11.
- An **alternate microphone**. If you don't have another one, install **VB-Cable** (free, by VB-Audio): https://vb-audio.com/Cable/. The app links to it under *Alternate microphone → Get VB-Cable*.
  - VB-Cable is third-party software with its own license and is not bundled with this project.
  - After installing it, check that **"CABLE Input"** did not become your default **output**. If it did, you will hear nothing: pick your headset as the output again.
- The headset's **"Handsfree Telephony"** service must be enabled (Control Panel → Devices and Printers → your headset → Properties → Services). If it is not, Windows does not offer the headset's microphone at all.

## Usage

Open **Sound Administrator** from the Start menu (or run `sound_admin.exe`). The icon appears in the notification area; if you don't see it, look under the `^` arrow next to the clock.

- **Left click:** toggles between **stereo protected** and **headset microphone**.
- **Right click:** opens the menu.
  - **Use / Block headset microphone:** same as left click.
  - **Automatic mode:** the app switches to headset microphone by itself when an app from the list (Discord, Zoom, Teams…) uses the microphone, and goes back to stereo protected 5 seconds after it stops.
  - **Headset:** which one to control, if you have more than one.
  - **Alternate microphone:** which one to use in stereo protected mode.
  - **Apps for automatic mode:** remove apps from the list, or add the ones using the microphone right now.
  - **Options:** start with Windows; change all 3 Windows roles (console, multimedia, communications) or only "communications"; language (automatic, English, Spanish).

By default the menu follows the Windows language (Spanish or English); you can change it under *Options → Language*.

Settings are stored in `HKEY_CURRENT_USER\Software\soundAdministrator`. No administrator rights are needed.

### Things to know

- **Windows undoes stereo protected mode every time the headset reconnects**, because it makes the hands-free endpoint the default again. The app notices and applies it again by itself.
- Apps that have the headset microphone **selected explicitly** (not "Default") will open it anyway. Set Discord, Zoom, etc. to the **"Default"** microphone.
- Automatic mode relies on the app (e.g. Discord) **following a change of the default microphone** while it is running. Most apps do, but not all.

## APIs used

| API | Purpose | Status |
|---|---|---|
| MMDevice API (`mmdeviceapi.h`) | List audio endpoints, read defaults, get change notifications | Documented |
| Audio sessions (`audiopolicy.h`) | Find out which app is using the microphone (automatic mode) | Documented |
| SetupAPI (`setupapi.h`) | Find out which devices are Bluetooth (`BTHENUM`, `ContainerId`) | Documented |
| Shell (`Shell_NotifyIcon`) and registry | Icon, menu, settings | Documented |
| **`IPolicyConfig`** (`src/policy_config.h`) | **Change** the default device | ⚠️ **Undocumented.** Used by Windows' own Sound panel and by tools like SoundSwitch and EarTrumpet. Stable since Windows 7, but not guaranteed by Microsoft. |

## Project layout

```
src/
  audio.h / audio.cpp        endpoint reading, grouping by device, changing the default
  policy_config.h            IPolicyConfig declaration (undocumented)
  sessions.h / sessions.cpp  apps using the microphone
  settings.h / settings.cpp  settings stored in the registry
  strings.h / strings.cpp    UI texts (English / Spanish)
  resource.h                 resource IDs (icons)
  tray.cpp                   tray app (icon, menu, modes)
  audio_state.cpp            diagnostic tool
  list_devices.cpp           minimal example
res/
  app.rc, app.manifest       resources: icons, manifest, version info
  *.ico, logo.png            generated icons
  make_icons.ps1             icon generator
  icons/fluent/              source SVGs (Fluent UI System Icons) and their license
installer/
  soundAdministrator.iss     Inno Setup script
```

## License

[MIT](LICENSE). The icons are from [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons) by Microsoft, also MIT ([license](res/icons/fluent/LICENSE)).
