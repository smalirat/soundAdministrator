#include "strings.h"
#include <windows.h>

static const Strings kEnglish = {
    L"No Bluetooth headset with a microphone",
    L"Stereo protected",
    L"Headset mic active (may switch to mono)",
    L" [auto]",

    L"Running in the notification area.",
    L"Already running in the notification area.",
    L"There is no other microphone to switch to. Install VB-Cable: "
    L"menu > Alternate microphone > Get VB-Cable.",
    L"No Bluetooth headset with a microphone is connected.",
    L"Automatic mode turned off: you are in control now.",
    L"Could not change the microphone",
    L"Could not create IMMDeviceEnumerator.",

    L"Block headset microphone (keep stereo)",
    L"Use headset microphone",
    L"Automatic mode",
    L"Headset: no Bluetooth headset with a microphone",
    L"Headset: ",
    L"(headset)",
    L"Alternate microphone",
    L"(no other microphone)",
    L"Get VB-Cable (virtual microphone)...",
    L"Apps for automatic mode",
    L"Click an app to remove it:",
    L"(empty list)",
    L"Add an app that is using the microphone",
    L"(no app is using the microphone now)",
    L"Options",
    L"Start with Windows",
    L"Change all 3 roles (otherwise only \"communications\")",
    L"Language",
    L"Automatic (same as Windows)",
    L"Open Sound control panel",
    L"Exit",
};

static const Strings kSpanish = {
    L"Sin auricular Bluetooth con micrófono",
    L"Estéreo protegido",
    L"Mic del auricular activo (puede pasar a mono)",
    L" [auto]",

    L"Funcionando en la bandeja del sistema.",
    L"Ya está abierto en la bandeja del sistema.",
    L"No hay otro micrófono al que cambiar. Instalá VB-Cable: "
    L"menú > Micrófono alternativo > Conseguir VB-Cable.",
    L"No hay un auricular Bluetooth con micrófono conectado.",
    L"Modo automático desactivado: ahora elegís vos.",
    L"No se pudo cambiar el micrófono",
    L"No se pudo crear IMMDeviceEnumerator.",

    L"Bloquear micrófono del auricular (mantener estéreo)",
    L"Usar micrófono del auricular",
    L"Modo automático",
    L"Auricular: ninguno Bluetooth con micrófono",
    L"Auricular: ",
    L"(auricular)",
    L"Micrófono alternativo",
    L"(no hay otro micrófono)",
    L"Conseguir VB-Cable (micrófono virtual)...",
    L"Apps del modo automático",
    L"Clic en una app para quitarla:",
    L"(lista vacía)",
    L"Agregar app que está usando el micrófono",
    L"(ninguna app usa el micrófono ahora)",
    L"Opciones",
    L"Iniciar con Windows",
    L"Cambiar los 3 roles (si no, solo \"comunicaciones\")",
    L"Idioma",
    L"Automático (igual que Windows)",
    L"Abrir panel de Sonido",
    L"Salir",
};

static const Strings* g_current = &kEnglish;

void strings_set_language(int language) {
    bool spanish = language == LANG_ES ||
                   (language == LANG_AUTO &&
                    PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH);
    g_current = spanish ? &kSpanish : &kEnglish;
}

const Strings& strings() {
    return *g_current;
}
