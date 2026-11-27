#pragma once
// User-facing texts of Sound Administrator.
// English is the default; Spanish is used when the Windows UI language is Spanish.

struct Strings {
    // Tray tooltip
    const wchar_t* modeNoHeadset;
    const wchar_t* modeProtected;
    const wchar_t* modeHeadsetMic;
    const wchar_t* autoTag;

    // Notifications
    const wchar_t* started;
    const wchar_t* alreadyRunning;
    const wchar_t* noAlternate;
    const wchar_t* noHeadset;
    const wchar_t* autoTurnedOff;
    const wchar_t* errChangeMic;
    const wchar_t* errEnumerator;

    // Menu
    const wchar_t* toggleBlock;
    const wchar_t* toggleUse;
    const wchar_t* autoMode;
    const wchar_t* headsetNone;
    const wchar_t* headsetLabel;
    const wchar_t* headsetUnknown;
    const wchar_t* alternateMenu;
    const wchar_t* noOtherMic;
    const wchar_t* getVbCable;
    const wchar_t* appsMenu;
    const wchar_t* appsClickToRemove;
    const wchar_t* appsEmpty;
    const wchar_t* appsAdd;
    const wchar_t* appsNoneUsing;
    const wchar_t* optionsMenu;
    const wchar_t* optStartup;
    const wchar_t* optAllRoles;
    const wchar_t* optLanguage;
    const wchar_t* langAuto;
    const wchar_t* openSoundPanel;
    const wchar_t* exit;
};

// Language choices (stored in the settings).
enum Language { LANG_AUTO = 0, LANG_EN = 1, LANG_ES = 2 };

// Chooses the texts to use. LANG_AUTO follows the Windows UI language.
void strings_set_language(int language);

// Texts for the current language (English until strings_set_language is called).
const Strings& strings();
