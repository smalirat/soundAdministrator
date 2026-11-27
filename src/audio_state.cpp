// audio_state: diagnostic tool. Shows the audio setup grouped by physical device,
// the defaults of each role, and which apps are using a microphone. Read-only.
#include "audio.h"
#include "sessions.h"
#include <cstdio>
#include <io.h>
#include <fcntl.h>

using Microsoft::WRL::ComPtr;

static void print_device(const AudioDevice& d) {
    wprintf(L"\nDEVICE: %ls%ls%ls\n",
            d.name.empty() ? L"(no name)" : d.name.c_str(),
            d.isHeadset() ? L"   [headset]" : L"",
            d.isBluetooth() ? L" [bluetooth]" : L"");

    for (const Endpoint& ep : d.endpoints) {
        wprintf(L"  %-7ls %-13ls %-12ls",
                ep.flow == eRender ? L"output" : L"input",
                audio_form_factor_name(ep.formFactor),
                audio_state_name(ep.state));
        for (int r = 0; r < ERole_enum_count; r++)
            if (ep.isDefault[r]) wprintf(L" *%ls", audio_role_name((ERole)r));
        wprintf(L"\n          %ls\n", ep.name.c_str());
    }
}

int main() {
    _setmode(_fileno(stdout), _O_U16TEXT);   // so accented characters print correctly

    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 1;
    int exitCode = 0;
    {
        ComPtr<IMMDeviceEnumerator> en;
        std::vector<Endpoint> endpoints;

        if (FAILED(audio_create_enumerator(en))) {
            wprintf(L"Could not create IMMDeviceEnumerator\n");
            exitCode = 1;
        } else if (FAILED(audio_list_endpoints(en.Get(),
                       DEVICE_STATE_ACTIVE | DEVICE_STATE_DISABLED | DEVICE_STATE_UNPLUGGED,
                       endpoints))) {
            wprintf(L"Could not list the endpoints\n");
            exitCode = 1;
        } else {
            audio_mark_defaults(en.Get(), endpoints);
            for (const AudioDevice& d : audio_group_by_device(endpoints))
                print_device(d);
            wprintf(L"\n(* = default for that role)\n");

            wprintf(L"\nApps using a microphone now:");
            std::set<std::wstring> apps = sessions_capturing_apps(en.Get());
            for (const std::wstring& app : apps) wprintf(L" %ls", app.c_str());
            wprintf(L"%ls\n", apps.empty() ? L" (none)" : L"");
        }
    }   // ComPtrs are released here, before CoUninitialize
    CoUninitialize();
    return exitCode;
}
