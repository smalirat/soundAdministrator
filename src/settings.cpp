#include "settings.h"
#include <windows.h>

#pragma comment(lib, "advapi32.lib")

static const wchar_t* const kKey      = L"Software\\soundAdministrator";
static const wchar_t* const kRunKey   = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t* const kRunValue = L"soundAdministrator";

// ---------------------------------------------------------------------------
// Registry helpers. RegGetValueW / RegSetKeyValueW read and write one value of
// a key in a single call (RegSetKeyValueW creates the key if it does not exist).
// ---------------------------------------------------------------------------

static bool get_dword(const wchar_t* name, DWORD& out) {
    DWORD size = sizeof(out);
    return RegGetValueW(HKEY_CURRENT_USER, kKey, name, RRF_RT_REG_DWORD,
                        nullptr, &out, &size) == ERROR_SUCCESS;
}

static void set_dword(const wchar_t* name, DWORD value) {
    RegSetKeyValueW(HKEY_CURRENT_USER, kKey, name, REG_DWORD, &value, sizeof(value));
}

// type: RRF_RT_REG_SZ (one string) or RRF_RT_REG_MULTI_SZ (list of strings separated by \0)
static bool get_raw_string(const wchar_t* key, const wchar_t* name, DWORD type, std::wstring& out) {
    DWORD size = 0;   // first call: only asks how many bytes are needed
    if (RegGetValueW(HKEY_CURRENT_USER, key, name, type, nullptr, nullptr, &size) != ERROR_SUCCESS)
        return false;
    std::wstring buf(size / sizeof(wchar_t) + 1, L'\0');
    if (RegGetValueW(HKEY_CURRENT_USER, key, name, type, nullptr, &buf[0], &size) != ERROR_SUCCESS)
        return false;
    buf.resize(size / sizeof(wchar_t));
    out = buf;
    return true;
}

static bool get_string(const wchar_t* key, const wchar_t* name, std::wstring& out) {
    if (!get_raw_string(key, name, RRF_RT_REG_SZ, out)) return false;
    out.resize(wcslen(out.c_str()));   // drop the trailing \0
    return true;
}

static void set_string(const wchar_t* key, const wchar_t* name, const std::wstring& value) {
    RegSetKeyValueW(HKEY_CURRENT_USER, key, name, REG_SZ, value.c_str(),
                    (DWORD)((value.size() + 1) * sizeof(wchar_t)));
}

static bool get_list(const wchar_t* name, std::vector<std::wstring>& out) {
    std::wstring raw;
    if (!get_raw_string(kKey, name, RRF_RT_REG_MULTI_SZ, raw)) return false;
    out.clear();
    for (size_t pos = 0; pos < raw.size(); ) {        // "a\0b\0c\0\0" -> {a, b, c}
        size_t end = raw.find(L'\0', pos);
        if (end == std::wstring::npos) end = raw.size();
        if (end > pos) out.push_back(raw.substr(pos, end - pos));
        pos = end + 1;
    }
    return true;
}

static void set_list(const wchar_t* name, const std::vector<std::wstring>& list) {
    std::wstring raw;
    for (const std::wstring& item : list) { raw += item; raw += L'\0'; }
    raw += L'\0';                                     // the list ends with an extra \0
    RegSetKeyValueW(HKEY_CURRENT_USER, kKey, name, REG_MULTI_SZ, raw.c_str(),
                    (DWORD)(raw.size() * sizeof(wchar_t)));
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

Settings settings_load() {
    Settings s;   // starts with the defaults; whatever is stored replaces them
    DWORD v;
    if (get_dword(L"Mode", v) && (v == 1 || v == 2)) s.mode = (int)v;
    if (get_dword(L"AutoMode", v)) s.autoMode = v != 0;
    if (get_dword(L"AllRoles", v)) s.allRoles = v != 0;
    if (get_dword(L"Language", v) && v <= 2) s.language = (int)v;
    get_string(kKey, L"AlternateMic", s.alternateMicId);
    get_string(kKey, L"Headset", s.headsetContainer);
    get_list(L"AutoApps", s.autoApps);
    return s;
}

void settings_save(const Settings& s) {
    set_dword(L"Mode", (DWORD)s.mode);
    set_dword(L"AutoMode", s.autoMode ? 1 : 0);
    set_dword(L"AllRoles", s.allRoles ? 1 : 0);
    set_dword(L"Language", (DWORD)s.language);
    set_string(kKey, L"AlternateMic", s.alternateMicId);
    set_string(kKey, L"Headset", s.headsetContainer);
    set_list(L"AutoApps", s.autoApps);
}

bool settings_get_run_at_startup() {
    std::wstring value;
    return get_string(kRunKey, kRunValue, value);
}

void settings_set_run_at_startup(bool enable) {
    if (!enable) {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, kRunValue);
        return;
    }
    wchar_t path[MAX_PATH];
    DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);   // path of this .exe
    if (len == 0 || len == MAX_PATH) return;
    // "--startup" tells the app it was started by Windows, so it starts silently.
    set_string(kRunKey, kRunValue, L"\"" + std::wstring(path) + L"\" --startup");
}
