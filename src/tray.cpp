// Sound Administrator (sound_admin.exe): system tray icon that keeps a Bluetooth headset from switching to
// hands-free (HFP, mono) when you don't want it to.
//
// Idea: the headset switches to HFP when an app opens ITS microphone. If the default
// microphone is a different one (e.g. VB-Cable), apps open that one instead and the
// headset stays in stereo.
//
//   Mode E (stereo protected): the default microphone is the alternate one.
//   Mode M (headset mic):      the default microphone is the headset's.
//
//   Left click   -> toggles E / M
//   Right click  -> menu (headset, alternate microphone, automatic mode, options)
#include "audio.h"
#include "sessions.h"
#include "settings.h"
#include "strings.h"
#include "resource.h"
#include <shellapi.h>
#include <commctrl.h>   // LoadIconMetric
#include <windowsx.h>   // GET_X_LPARAM / GET_Y_LPARAM
#include <algorithm>
#include <atomic>
#include <cstdio>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comctl32.lib")

using Microsoft::WRL::ComPtr;

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------
constexpr UINT WM_TRAY          = WM_APP + 1;  // tray icon events (clicks)
constexpr UINT WM_AUDIO_CHANGED = WM_APP + 2;  // notification from IMMNotificationClient
constexpr UINT WM_SHOW_RUNNING  = WM_APP + 3;  // sent by a second instance: "tell the user you're here"
constexpr UINT TRAY_ID          = 1;

constexpr UINT_PTR TIMER_REFRESH = 1;          // merges several notifications into one update
constexpr UINT_PTR TIMER_AUTO    = 2;          // checks which apps use the microphone (automatic mode)
constexpr UINT AUTO_POLL_MS      = 1500;
constexpr ULONGLONG AUTO_RELEASE_MS = 5000;    // time without use before going back to E

// Menu IDs. Lists use ranges: 100+i = headset i, 200+i = microphone i, etc.
enum : UINT {
    ID_TOGGLE = 1, ID_AUTO, ID_SOUND_PANEL, ID_STARTUP, ID_ALL_ROLES, ID_GET_VBCABLE, ID_EXIT,
    ID_LANG_AUTO, ID_LANG_EN, ID_LANG_ES,   // must stay consecutive, in the order of enum Language
    ID_HEADSET_FIRST = 100, ID_ALT_FIRST = 200, ID_APP_FIRST = 300, ID_ADD_APP_FIRST = 400,
    ID_RANGE_SIZE = 100,
};

// Headset state. Also the index of the tray icon.
enum MicMode { MODE_NO_HEADSET = 0, MODE_PROTECTED = 1, MODE_HEADSET_MIC = 2 };

static const wchar_t* const kAppName    = L"Sound Administrator";   // shown to the user
static const wchar_t* const kWindowClass = L"soundAdministratorTray";
static const wchar_t* const kVbCableUrl = L"https://vb-audio.com/Cable/";

// ---------------------------------------------------------------------------
// Global state (only used from the window thread, so no synchronization needed)
// ---------------------------------------------------------------------------
static HINSTANCE g_inst;
static HWND g_hwnd;
static UINT g_taskbarCreated;                 // message Explorer broadcasts when it restarts
static ComPtr<IMMDeviceEnumerator> g_enum;
static Settings g_settings;
static std::vector<Endpoint> g_endpoints;      // active endpoints (reloaded often)
static HICON g_icons[3];
static MicMode g_lastWanted = MODE_NO_HEADSET; // last wanted mode we applied
static ULONGLONG g_lastAppCapture = 0;         // last time an app from the list used the mic
static bool g_warnedNoAlternate = false;

// What each menu list shows, to know what was picked when an item is clicked.
static std::vector<std::wstring> g_menuHeadsets, g_menuAlternates, g_menuAddApps;

// ---------------------------------------------------------------------------
// Queries over the loaded endpoints
// ---------------------------------------------------------------------------
static void load_endpoints() {
    g_endpoints.clear();
    if (FAILED(audio_list_endpoints(g_enum.Get(), DEVICE_STATE_ACTIVE, g_endpoints)))
        g_endpoints.clear();
    audio_mark_defaults(g_enum.Get(), g_endpoints);
}

static bool role_managed(int role) {
    return g_settings.allRoles || role == eCommunications;
}

// Microphone of a Bluetooth headset (the one that triggers HFP when opened).
static bool is_headset_mic(const Endpoint& ep) {
    return ep.flow == eCapture && ep.bluetooth;
}

// One microphone per connected Bluetooth headset.
static std::vector<const Endpoint*> headset_mics() {
    std::vector<const Endpoint*> list;
    for (const Endpoint& ep : g_endpoints) {
        if (!is_headset_mic(ep)) continue;
        bool seen = false;
        for (const Endpoint* other : list) seen |= other->containerId == ep.containerId;
        if (!seen) list.push_back(&ep);
    }
    return list;
}

// The headset chosen in the settings, or the first one if none was chosen.
static const Endpoint* find_headset_mic() {
    std::vector<const Endpoint*> list = headset_mics();
    for (const Endpoint* ep : list)
        if (ep->containerId == g_settings.headsetContainer) return ep;
    return list.empty() ? nullptr : list.front();
}

// Microphones that can be the alternate: anything that is not a Bluetooth headset.
static std::vector<const Endpoint*> alternate_candidates() {
    std::vector<const Endpoint*> list;
    for (const Endpoint& ep : g_endpoints)
        if (ep.flow == eCapture && !ep.bluetooth) list.push_back(&ep);
    return list;
}

// The chosen alternate; if missing or disconnected: VB-Cable; otherwise: the first one.
static const Endpoint* find_alternate() {
    std::vector<const Endpoint*> list = alternate_candidates();
    for (const Endpoint* ep : list)
        if (ep->id == g_settings.alternateMicId) return ep;
    for (const Endpoint* ep : list)
        if (ep->name.find(L"CABLE Output") != std::wstring::npos) return ep;
    return list.empty() ? nullptr : list.front();
}

// Output of the same headset: the Hands-Free one ("headset" form factor) or the stereo one.
static const Endpoint* find_output(const std::wstring& container, bool handsFree) {
    for (const Endpoint& ep : g_endpoints)
        if (ep.flow == eRender && ep.containerId == container &&
            (ep.formFactor == Headset) == handsFree)
            return &ep;
    return nullptr;
}

static std::wstring device_name(const std::wstring& container) {
    for (const AudioDevice& d : audio_group_by_device(g_endpoints))
        if (d.containerId == container) return d.name;
    return strings().headsetUnknown;
}

// Which mode is Windows actually in right now?
static MicMode current_mode() {
    const Endpoint* hs = find_headset_mic();
    if (!hs) return MODE_NO_HEADSET;
    for (int r = 0; r < ERole_enum_count; r++)
        if (role_managed(r) && hs->isDefault[r]) return MODE_HEADSET_MIC;
    // An app that PLAYS through the Hands-Free output also forces HFP.
    const Endpoint* hfOut = find_output(hs->containerId, true);
    if (hfOut && hfOut->isDefault[eCommunications]) return MODE_HEADSET_MIC;
    return MODE_PROTECTED;
}

// Which mode do we WANT? (manual: what you picked; automatic: based on the apps)
static MicMode wanted_mode() {
    if (!g_settings.autoMode) return (MicMode)g_settings.mode;
    bool recentlyUsed = g_lastAppCapture != 0 &&
                        GetTickCount64() - g_lastAppCapture < AUTO_RELEASE_MS;
    return recentlyUsed ? MODE_HEADSET_MIC : MODE_PROTECTED;
}

// ---------------------------------------------------------------------------
// Tray icon
// ---------------------------------------------------------------------------

// Loads the state icons from the .exe resources. LoadIconMetric (LIM_SMALL) picks
// the image of the right size for the current display scaling (16 px at 100%,
// 24 px at 150%, ...), so the icon stays sharp.
static void load_tray_icons(HINSTANCE inst) {
    const int ids[3] = { IDI_TRAY_NONE, IDI_TRAY_STEREO, IDI_TRAY_MIC };   // order of MicMode
    for (int i = 0; i < 3; i++) {
        if (g_icons[i]) DestroyIcon(g_icons[i]);
        g_icons[i] = nullptr;
        LoadIconMetric(inst, MAKEINTRESOURCEW(ids[i]), LIM_SMALL, &g_icons[i]);
    }
}

static NOTIFYICONDATAW base_nid() {
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_hwnd;
    nid.uID = TRAY_ID;
    return nid;
}

// msg: NIM_ADD the first time (or after Explorer restarts), NIM_MODIFY to update.
// Uses the endpoints already loaded.
static void update_tray(DWORD msg) {
    const Strings& t = strings();
    MicMode mode = current_mode();
    const Endpoint* hs = find_headset_mic();

    const wchar_t* modeText =
        mode == MODE_NO_HEADSET ? t.modeNoHeadset :
        mode == MODE_PROTECTED  ? t.modeProtected : t.modeHeadsetMic;

    NOTIFYICONDATAW nid = base_nid();
    nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE | NIF_SHOWTIP;
    nid.uCallbackMessage = WM_TRAY;
    nid.hIcon = g_icons[mode];
    _snwprintf_s(nid.szTip, _TRUNCATE, L"%ls%ls\n%ls",
                 modeText, g_settings.autoMode ? t.autoTag : L"",
                 hs ? device_name(hs->containerId).c_str() : L"");
    Shell_NotifyIconW(msg, &nid);

    if (msg == NIM_ADD) {
        nid.uVersion = NOTIFYICON_VERSION_4;   // modern click and menu behavior
        Shell_NotifyIconW(NIM_SETVERSION, &nid);
    }
}

static void show_balloon(const wchar_t* text) {
    NOTIFYICONDATAW nid = base_nid();
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = NIIF_INFO;
    _snwprintf_s(nid.szInfoTitle, _TRUNCATE, L"%ls", kAppName);
    _snwprintf_s(nid.szInfo, _TRUNCATE, L"%ls", text);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

static void show_error(const wchar_t* what, HRESULT hr) {
    wchar_t msg[160];
    _snwprintf_s(msg, _TRUNCATE, L"%ls (error 0x%08lX).", what, (unsigned long)hr);
    show_balloon(msg);
}

// ---------------------------------------------------------------------------
// Applying a mode
// ---------------------------------------------------------------------------

// Makes `id` the default microphone for the roles we manage.
static HRESULT set_mic_roles(const std::wstring& id) {
    for (int r = 0; r < ERole_enum_count; r++) {
        if (!role_managed(r)) continue;
        HRESULT hr = audio_set_default_role(id, (ERole)r);
        if (FAILED(hr)) return hr;
    }
    return S_OK;
}

static void apply_mode(MicMode target) {
    const Endpoint* hs = find_headset_mic();
    if (!hs) return;
    // Copies: the pointers point into g_endpoints, which may be reloaded.
    std::wstring hsId = hs->id, container = hs->containerId;

    if (target == MODE_PROTECTED) {
        // 1) Microphone: the alternate one instead of the headset's.
        bool micIsHeadset = false;
        for (int r = 0; r < ERole_enum_count; r++)
            micIsHeadset |= role_managed(r) && hs->isDefault[r];
        if (micIsHeadset) {
            const Endpoint* alt = find_alternate();
            if (!alt) {
                if (!g_warnedNoAlternate) {
                    show_balloon(strings().noAlternate);
                    g_warnedNoAlternate = true;
                }
            } else {
                HRESULT hr = set_mic_roles(alt->id);
                if (FAILED(hr)) show_error(strings().errChangeMic, hr);
            }
        }
        // 2) Output: if Windows picked the Hands-Free output for any role, switch to stereo.
        const Endpoint* hfOut  = find_output(container, true);
        const Endpoint* stereo = find_output(container, false);
        if (hfOut && stereo) {
            std::wstring stereoId = stereo->id;
            bool hfDefault[ERole_enum_count];
            for (int r = 0; r < ERole_enum_count; r++) hfDefault[r] = hfOut->isDefault[r];
            for (int r = 0; r < ERole_enum_count; r++)
                if (hfDefault[r]) audio_set_default_role(stereoId, (ERole)r);
        }
    } else if (target == MODE_HEADSET_MIC) {
        bool all = true;
        for (int r = 0; r < ERole_enum_count; r++)
            if (role_managed(r) && !hs->isDefault[r]) all = false;
        if (!all) {
            HRESULT hr = set_mic_roles(hsId);
            if (FAILED(hr)) show_error(strings().errChangeMic, hr);
        }
    }
}

// Brings Windows to the wanted mode and updates the icon.
//  - Mode E is ALWAYS enforced: Windows undoes it on its own every time the headset
//    reconnects (it makes the Hands-Free endpoint the default again).
//  - Mode M is only applied when the wanted mode changes (or force), so we don't fight
//    you if you pick another microphone by hand in Windows.
static void enforce(bool force) {
    load_endpoints();
    MicMode wanted = wanted_mode();
    MicMode now = current_mode();
    bool wantedChanged = wanted != g_lastWanted;
    g_lastWanted = wanted;

    if (now != MODE_NO_HEADSET && now != wanted &&
        (wanted == MODE_PROTECTED || force || wantedChanged)) {
        apply_mode(wanted);
        load_endpoints();   // reload so the icon shows the result
    }
    update_tray(NIM_MODIFY);
}

// ---------------------------------------------------------------------------
// User actions
// ---------------------------------------------------------------------------
static void set_auto_mode(bool enable) {
    g_settings.autoMode = enable;
    settings_save(g_settings);
    if (enable) SetTimer(g_hwnd, TIMER_AUTO, AUTO_POLL_MS, nullptr);
    else        KillTimer(g_hwnd, TIMER_AUTO);
}

static void toggle() {
    load_endpoints();
    if (!find_headset_mic()) {
        show_balloon(strings().noHeadset);
        return;
    }
    if (g_settings.autoMode) {
        set_auto_mode(false);
        show_balloon(strings().autoTurnedOff);
    }
    g_settings.mode = (current_mode() == MODE_HEADSET_MIC) ? MODE_PROTECTED : MODE_HEADSET_MIC;
    settings_save(g_settings);
    enforce(true);
}

// Automatic mode: is any app from the list using a microphone?
static void poll_apps() {
    std::set<std::wstring> usingMic = sessions_capturing_apps(g_enum.Get());
    for (const std::wstring& app : g_settings.autoApps)
        if (usingMic.count(app)) { g_lastAppCapture = GetTickCount64(); break; }
    enforce(false);
}

static void open_sound_panel() {
    // Classic Sound control panel, "Recording" tab (index 1).
    ShellExecuteW(nullptr, L"open", L"control.exe", L"mmsys.cpl,,1", nullptr, SW_SHOWNORMAL);
}

static bool in_range(UINT cmd, UINT first, size_t count) {
    return cmd >= first && cmd < first + count && cmd < first + ID_RANGE_SIZE;
}

static void handle_command(UINT cmd) {
    switch (cmd) {
    case 0:              return;                      // menu closed without a choice
    case ID_TOGGLE:      toggle(); return;
    case ID_AUTO:        set_auto_mode(!g_settings.autoMode); enforce(true); return;
    case ID_SOUND_PANEL: open_sound_panel(); return;
    case ID_STARTUP:     settings_set_run_at_startup(!settings_get_run_at_startup()); return;
    case ID_ALL_ROLES:
        g_settings.allRoles = !g_settings.allRoles;
        settings_save(g_settings);
        enforce(true);
        return;
    case ID_GET_VBCABLE:
        ShellExecuteW(nullptr, L"open", kVbCableUrl, nullptr, nullptr, SW_SHOWNORMAL);
        return;
    case ID_EXIT:        DestroyWindow(g_hwnd); return;
    case ID_LANG_AUTO:
    case ID_LANG_EN:
    case ID_LANG_ES:
        g_settings.language = (int)(cmd - ID_LANG_AUTO);   // same order as enum Language
        settings_save(g_settings);
        strings_set_language(g_settings.language);
        update_tray(NIM_MODIFY);                           // tooltip in the new language
        return;
    }

    if (in_range(cmd, ID_HEADSET_FIRST, g_menuHeadsets.size())) {
        g_settings.headsetContainer = g_menuHeadsets[cmd - ID_HEADSET_FIRST];
        settings_save(g_settings);
        enforce(true);
    } else if (in_range(cmd, ID_ALT_FIRST, g_menuAlternates.size())) {
        g_settings.alternateMicId = g_menuAlternates[cmd - ID_ALT_FIRST];
        settings_save(g_settings);
        load_endpoints();
        if (current_mode() == MODE_PROTECTED) {        // already in E: use the new alternate now
            HRESULT hr = set_mic_roles(g_settings.alternateMicId);
            if (FAILED(hr)) show_error(strings().errChangeMic, hr);
        }
        enforce(false);
    } else if (in_range(cmd, ID_APP_FIRST, g_settings.autoApps.size())) {
        g_settings.autoApps.erase(g_settings.autoApps.begin() + (cmd - ID_APP_FIRST));
        settings_save(g_settings);
    } else if (in_range(cmd, ID_ADD_APP_FIRST, g_menuAddApps.size())) {
        g_settings.autoApps.push_back(g_menuAddApps[cmd - ID_ADD_APP_FIRST]);
        settings_save(g_settings);
    }
}

// ---------------------------------------------------------------------------
// Context menu (right click)
// ---------------------------------------------------------------------------
static void append_checked(HMENU menu, bool checked, UINT id, const wchar_t* text) {
    AppendMenuW(menu, MF_STRING | (checked ? MF_CHECKED : 0), id, text);
}

static void show_menu(int x, int y) {
    const Strings& t = strings();
    load_endpoints();
    const Endpoint* hs = find_headset_mic();
    MicMode mode = current_mode();
    HMENU menu = CreatePopupMenu();

    // --- Main action (bold, same as left click) ---
    AppendMenuW(menu, MF_STRING | (hs ? 0 : MF_GRAYED), ID_TOGGLE,
                mode == MODE_HEADSET_MIC ? t.toggleBlock : t.toggleUse);
    SetMenuDefaultItem(menu, ID_TOGGLE, FALSE);
    append_checked(menu, g_settings.autoMode, ID_AUTO, t.autoMode);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

    // --- Headset ---
    std::vector<const Endpoint*> headsets = headset_mics();
    g_menuHeadsets.clear();
    if (headsets.empty()) {
        AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, t.headsetNone);
    } else {
        HMENU sub = CreatePopupMenu();
        for (size_t i = 0; i < headsets.size() && i < ID_RANGE_SIZE; i++) {
            g_menuHeadsets.push_back(headsets[i]->containerId);
            append_checked(sub, headsets[i] == hs, ID_HEADSET_FIRST + (UINT)i,
                           device_name(headsets[i]->containerId).c_str());
        }
        std::wstring label = t.headsetLabel + device_name(hs->containerId);
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)sub, label.c_str());
    }

    // --- Alternate microphone ---
    {
        HMENU sub = CreatePopupMenu();
        std::vector<const Endpoint*> alts = alternate_candidates();
        const Endpoint* alt = find_alternate();
        bool hasCable = false;
        g_menuAlternates.clear();
        for (size_t i = 0; i < alts.size() && i < ID_RANGE_SIZE; i++) {
            g_menuAlternates.push_back(alts[i]->id);
            append_checked(sub, alts[i] == alt, ID_ALT_FIRST + (UINT)i, alts[i]->name.c_str());
            hasCable |= alts[i]->name.find(L"CABLE Output") != std::wstring::npos;
        }
        if (alts.empty())
            AppendMenuW(sub, MF_STRING | MF_GRAYED, 0, t.noOtherMic);
        if (!hasCable) {
            AppendMenuW(sub, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(sub, MF_STRING, ID_GET_VBCABLE, t.getVbCable);
        }
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)sub, t.alternateMenu);
    }

    // --- Apps for automatic mode ---
    {
        HMENU sub = CreatePopupMenu();
        AppendMenuW(sub, MF_STRING | MF_GRAYED, 0, t.appsClickToRemove);
        for (size_t i = 0; i < g_settings.autoApps.size() && i < ID_RANGE_SIZE; i++)
            append_checked(sub, true, ID_APP_FIRST + (UINT)i, g_settings.autoApps[i].c_str());
        if (g_settings.autoApps.empty())
            AppendMenuW(sub, MF_STRING | MF_GRAYED, 0, t.appsEmpty);

        // Add: the apps that are using a microphone right now.
        HMENU add = CreatePopupMenu();
        g_menuAddApps.clear();
        for (const std::wstring& app : sessions_capturing_apps(g_enum.Get())) {
            if (std::find(g_settings.autoApps.begin(), g_settings.autoApps.end(), app) !=
                g_settings.autoApps.end()) continue;
            if (g_menuAddApps.size() >= ID_RANGE_SIZE) break;
            AppendMenuW(add, MF_STRING, ID_ADD_APP_FIRST + (UINT)g_menuAddApps.size(), app.c_str());
            g_menuAddApps.push_back(app);
        }
        if (g_menuAddApps.empty())
            AppendMenuW(add, MF_STRING | MF_GRAYED, 0, t.appsNoneUsing);
        AppendMenuW(sub, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(sub, MF_POPUP, (UINT_PTR)add, t.appsAdd);
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)sub, t.appsMenu);
    }

    // --- Options ---
    {
        HMENU sub = CreatePopupMenu();
        append_checked(sub, settings_get_run_at_startup(), ID_STARTUP, t.optStartup);
        append_checked(sub, g_settings.allRoles, ID_ALL_ROLES, t.optAllRoles);

        // Language: each one written in its own language, so anyone can find theirs.
        HMENU lang = CreatePopupMenu();
        AppendMenuW(lang, MF_STRING, ID_LANG_AUTO, t.langAuto);
        AppendMenuW(lang, MF_STRING, ID_LANG_EN, L"English");
        AppendMenuW(lang, MF_STRING, ID_LANG_ES, L"Español");
        CheckMenuRadioItem(lang, ID_LANG_AUTO, ID_LANG_ES,
                           ID_LANG_AUTO + (UINT)g_settings.language, MF_BYCOMMAND);
        AppendMenuW(sub, MF_POPUP, (UINT_PTR)lang, t.optLanguage);

        AppendMenuW(menu, MF_POPUP, (UINT_PTR)sub, t.optionsMenu);
    }

    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_SOUND_PANEL, t.openSoundPanel);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_EXIT, t.exit);

    // Without this the menu does not close when clicking outside (known Windows behavior).
    SetForegroundWindow(g_hwnd);
    UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                              x, y, 0, g_hwnd, nullptr);
    DestroyMenu(menu);   // also destroys the submenus
    handle_command(cmd);
}

// ---------------------------------------------------------------------------
// IMMNotificationClient: Windows tells us when something about audio changes.
// Here WE implement the COM interface and Windows calls our methods.
// ---------------------------------------------------------------------------
class AudioNotifier : public IMMNotificationClient {
public:
    // --- IUnknown ---
    ULONG STDMETHODCALLTYPE AddRef() override { return ++m_refs; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --m_refs;
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IMMNotificationClient)) {
            *ppv = static_cast<IMMNotificationClient*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    // --- IMMNotificationClient ---
    // Windows calls these from ANOTHER thread: we touch nothing here,
    // we just post a message so the window thread does the update.
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow, ERole, LPCWSTR) override { notify(); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override              { notify(); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override                            { notify(); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override                          { notify(); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }

private:
    std::atomic<ULONG> m_refs{ 1 };   // atomic: AddRef/Release may come from several threads
    static void notify() { PostMessageW(g_hwnd, WM_AUDIO_CHANGED, 0, 0); }
};

// ---------------------------------------------------------------------------
// Hidden window: receives tray clicks, notifications and timers
// ---------------------------------------------------------------------------
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g_taskbarCreated) {        // Explorer restarted: add the icon again
        load_tray_icons(g_inst);          // display scaling may have changed too
        load_endpoints();
        update_tray(NIM_ADD);
        return 0;
    }
    switch (msg) {
    case WM_TRAY:
        switch (LOWORD(lp)) {             // with NOTIFYICON_VERSION_4 the event is in LOWORD(lParam)
        case NIN_SELECT:
        case NIN_KEYSELECT:
            toggle();
            break;
        case WM_CONTEXTMENU:
            show_menu(GET_X_LPARAM(wp), GET_Y_LPARAM(wp));   // and the position is in wParam
            break;
        }
        return 0;

    case WM_SHOW_RUNNING:
        show_balloon(strings().alreadyRunning);
        return 0;

    case WM_AUDIO_CHANGED:
        // Changing the default sends several notifications in a row (one per role):
        // wait a bit and update once.
        SetTimer(hwnd, TIMER_REFRESH, 500, nullptr);
        return 0;

    case WM_TIMER:
        if (wp == TIMER_REFRESH) {
            KillTimer(hwnd, TIMER_REFRESH);
            enforce(false);
        } else if (wp == TIMER_AUTO) {
            poll_apps();
        }
        return 0;

    case WM_DESTROY: {
        NOTIFYICONDATAW nid = base_nid();
        Shell_NotifyIconW(NIM_DELETE, &nid);
        PostQuitMessage(0);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// Entry point of a windowed app (instead of main)
// ---------------------------------------------------------------------------
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmdLine, int) {
    g_inst = inst;
    // "--startup" is added by "Start with Windows": then we start silently.
    bool startedByWindows = cmdLine && wcsstr(cmdLine, L"--startup") != nullptr;

    // Single instance: if it is already running, ask that copy to show itself and exit.
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\soundAdministratorTray");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND running = FindWindowW(kWindowClass, nullptr);
        if (running && !startedByWindows) PostMessageW(running, WM_SHOW_RUNNING, 0, 0);
        if (mutex) CloseHandle(mutex);
        return 0;
    }

    // STA: the thread that owns a window/tray icon must be apartment-threaded.
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
    int exitCode = 0;

    g_settings = settings_load();
    strings_set_language(g_settings.language);

    if (FAILED(audio_create_enumerator(g_enum))) {
        MessageBoxW(nullptr, strings().errEnumerator, kAppName, MB_ICONERROR);
        exitCode = 1;
    } else {
        g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

        WNDCLASSW wc = {};
        wc.lpfnWndProc = WndProc;
        wc.hInstance = inst;
        wc.lpszClassName = kWindowClass;
        RegisterClassW(&wc);
        // Top-level window that is never shown (no WS_VISIBLE). Not HWND_MESSAGE,
        // because message-only windows do not receive the TaskbarCreated broadcast.
        g_hwnd = CreateWindowW(wc.lpszClassName, kAppName, 0, 0, 0, 0, 0,
                               nullptr, nullptr, inst, nullptr);

        load_tray_icons(inst);

        load_endpoints();
        update_tray(NIM_ADD);
        if (!startedByWindows) show_balloon(strings().started);   // opened by hand: say where we are
        enforce(true);                     // apply the saved mode at startup
        if (g_settings.autoMode) SetTimer(g_hwnd, TIMER_AUTO, AUTO_POLL_MS, nullptr);

        AudioNotifier* notifier = new AudioNotifier();   // refs = 1 (our reference)
        g_enum->RegisterEndpointNotificationCallback(notifier);

        // Message loop: the app lives here until "Exit" is chosen.
        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        g_enum->UnregisterEndpointNotificationCallback(notifier);
        notifier->Release();
        for (HICON icon : g_icons) DestroyIcon(icon);
    }

    g_endpoints.clear();
    g_enum.Reset();        // release COM objects before CoUninitialize
    CoUninitialize();
    CloseHandle(mutex);
    return exitCode;
}
