// list_devices: minimal example of the MMDevice API.
// Prints every audio endpoint (output and input) with its name, state and ID.
#include <windows.h>                       // Win32 data types: DWORD, HRESULT, LPWSTR, FAILED/SUCCEEDED macros...
#include <mmdeviceapi.h>                   // COM interfaces: IMMDeviceEnumerator, IMMDevice, eRender/eCapture, DEVICE_STATE_*
#include <functiondiscoverykeys_devpkey.h> // property keys (PKEY_...) used to ask a device for its properties
#include <wrl/client.h>                    // ComPtr
#include <cstdio>                          // wprintf (wide-character printf, Windows strings are UTF-16)
#include <io.h>                            // Microsoft C runtime low-level I/O (_setmode)
#include <fcntl.h>                         // _O_U16TEXT

#pragma comment(lib, "ole32.lib")

using Microsoft::WRL::ComPtr;

// Windows aliases where we touch the API, standard types in our own code
// (wchar_t* instead of LPWSTR, etc.).
static const wchar_t *state_parser(DWORD s) {
    switch (s) {
    case DEVICE_STATE_ACTIVE:     return L"active";
    case DEVICE_STATE_DISABLED:   return L"disabled";
    case DEVICE_STATE_NOTPRESENT: return L"not present";
    case DEVICE_STATE_UNPLUGGED:  return L"unplugged";
    default:                      return L"?";
    }
}

// Prints every audio endpoint of one direction.
// en:   the enumerator object (seen through its IMMDeviceEnumerator interface),
//       which lists endpoints as IMMDevice objects.
// flow: EDataFlow enum from mmdeviceapi.h, the audio direction (output, input, both).
static void list_flow(IMMDeviceEnumerator *en, EDataFlow flow) {
    ComPtr<IMMDeviceCollection> col;   // pointer to the COM collection object
    // Everything except NOTPRESENT, so disabled endpoints are listed too.
    if (FAILED(en->EnumAudioEndpoints(flow,
            DEVICE_STATE_ACTIVE | DEVICE_STATE_DISABLED | DEVICE_STATE_UNPLUGGED, &col)))
        return;

    UINT n = 0;
    col->GetCount(&n);
    wprintf(L"\n== %ls ==\n", flow == eRender ? L"OUTPUT (render)" : L"INPUT (capture)");

    // For each endpoint, ask for its ID, state and friendly name.
    for (UINT i = 0; i < n; i++) {
        ComPtr<IMMDevice> dev;
        if (FAILED(col->Item(i, &dev))) continue;   // in COM, always check the HRESULT

        LPWSTR id = nullptr;   // wchar_t*
        DWORD st = 0;
        dev->GetId(&id);
        dev->GetState(&st);

        PROPVARIANT pv;        // container that can hold a value of any type, and records which type
        PropVariantInit(&pv);
        ComPtr<IPropertyStore> ps;
        if (SUCCEEDED(dev->OpenPropertyStore(STGM_READ, &ps)))
            ps->GetValue(PKEY_Device_FriendlyName, &pv);

        wprintf(L"[%u] %-60ls %-13ls\n     %ls\n", i,
                pv.vt == VT_LPWSTR ? pv.pwszVal : L"(no name)", state_parser(st), id);

        PropVariantClear(&pv);
        CoTaskMemFree(id);   // memory handed out by COM is freed with CoTaskMemFree
    }
}

int main() {
    _setmode(_fileno(stdout), _O_U16TEXT);   // so accented characters print correctly

    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 1;
    {
        // __uuidof gets the GUID from the type: no need to copy GUIDs by hand.
        //   MMDeviceEnumerator  -> CLSID: Windows' audio device enumerator
        //   IMMDeviceEnumerator -> IID:   the interface we want from that object
        ComPtr<IMMDeviceEnumerator> en;
        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                    IID_PPV_ARGS(&en)))) {
            wprintf(L"Could not create IMMDeviceEnumerator\n");
            CoUninitialize();
            return 1;
        }
        list_flow(en.Get(), eRender);    // list output endpoints
        list_flow(en.Get(), eCapture);   // list input endpoints
    }   // ComPtrs are destroyed (Release) here, BEFORE CoUninitialize
    CoUninitialize();
    return 0;
}
