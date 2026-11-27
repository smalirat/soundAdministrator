#pragma once
// Persistent settings of Sound Administrator.
// Stored in the user's registry (HKCU\Software\soundAdministrator): no admin rights needed.
#include <string>
#include <vector>

struct Settings {
    int  mode = 1;              // manually chosen mode: 1 = stereo protected (E), 2 = headset mic (M)
    bool autoMode = false;      // the app picks the mode based on which programs use the microphone
    bool allRoles = true;       // change all 3 roles (true) or only "communications" (false)
    int  language = 0;          // 0 = automatic (Windows language), 1 = English, 2 = Spanish
    std::wstring alternateMicId;     // microphone used in mode E (empty = pick automatically)
    std::wstring headsetContainer;   // headset to control (empty = the first one found)
    std::vector<std::wstring> autoApps = {   // lowercase .exe names that trigger mode M in automatic mode
        L"discord.exe", L"zoom.exe", L"teams.exe", L"ms-teams.exe", L"slack.exe",
    };
};

Settings settings_load();
void settings_save(const Settings& s);

// "Start with Windows": a value under HKCU\Software\Microsoft\Windows\CurrentVersion\Run.
bool settings_get_run_at_startup();
void settings_set_run_at_startup(bool enable);
