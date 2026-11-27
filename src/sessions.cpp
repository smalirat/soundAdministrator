#include "sessions.h"
#include <audiopolicy.h>
#include <cwctype>

using Microsoft::WRL::ComPtr;

// "C:\...\Discord.exe" -> "discord.exe"
static std::wstring process_exe_name(DWORD pid) {
    std::wstring result;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return result;
    wchar_t path[MAX_PATH];
    DWORD size = MAX_PATH;
    if (QueryFullProcessImageNameW(h, 0, path, &size)) {
        const wchar_t* name = wcsrchr(path, L'\\');
        result = name ? name + 1 : path;
        for (wchar_t& c : result) c = (wchar_t)towlower(c);
    }
    CloseHandle(h);
    return result;
}

std::set<std::wstring> sessions_capturing_apps(IMMDeviceEnumerator* en) {
    std::set<std::wstring> apps;
    ComPtr<IMMDeviceCollection> col;
    if (FAILED(en->EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE, &col))) return apps;
    UINT n = 0;
    col->GetCount(&n);

    for (UINT i = 0; i < n; i++) {
        ComPtr<IMMDevice> dev;
        if (FAILED(col->Item(i, &dev))) continue;

        // Activate: IMMDevice's "door" to the other Core Audio APIs.
        // We ask for the session manager of THIS microphone.
        ComPtr<IAudioSessionManager2> mgr;
        if (FAILED(dev->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                                 (void**)mgr.GetAddressOf())))
            continue;

        ComPtr<IAudioSessionEnumerator> sessions;
        if (FAILED(mgr->GetSessionEnumerator(&sessions))) continue;
        int count = 0;
        sessions->GetCount(&count);

        for (int s = 0; s < count; s++) {
            ComPtr<IAudioSessionControl> ctl;
            if (FAILED(sessions->GetSession(s, &ctl))) continue;

            AudioSessionState state;   // Active = the program is capturing right now
            if (FAILED(ctl->GetState(&state)) || state != AudioSessionStateActive) continue;

            // The process ID lives in another interface of the same session object.
            ComPtr<IAudioSessionControl2> ctl2;
            if (FAILED(ctl.As(&ctl2))) continue;
            DWORD pid = 0;
            ctl2->GetProcessId(&pid);
            if (pid == 0) continue;    // system session

            std::wstring exe = process_exe_name(pid);
            if (!exe.empty()) apps.insert(exe);
        }
    }
    return apps;
}
