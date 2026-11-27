// initguid.h BEFORE the other headers: makes DEFINE_PROPERTYKEY/DEFINE_GUID emit the
// definition of the keys (e.g. PKEY_AudioEndpoint_FormFactor), not just a declaration.
// It must be in exactly one .cpp of the project.
#include <initguid.h>
#include "audio.h"
#include "policy_config.h"
#include <functiondiscoverykeys_devpkey.h>
#include <setupapi.h>
#include <devpkey.h>
#include <set>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "setupapi.lib")

using Microsoft::WRL::ComPtr;

// Special ContainerId that Windows gives to everything built into the PC or virtual
// (Realtek card, VB-Cable, network...): it means "the computer itself", not a device.
static const wchar_t* const kComputerContainer = L"{00000000-0000-0000-FFFF-FFFFFFFFFFFF}";

// ---------------------------------------------------------------------------
// Private helpers: read a PROPVARIANT and convert it right away to C++ types,
// so the rest of the code never deals with PROPVARIANT or CoTaskMemFree.
// ---------------------------------------------------------------------------

static std::wstring read_string(IPropertyStore* ps, const PROPERTYKEY& key) {
    std::wstring result;
    PROPVARIANT pv;
    PropVariantInit(&pv);
    if (SUCCEEDED(ps->GetValue(key, &pv)) && pv.vt == VT_LPWSTR)
        result = pv.pwszVal;
    PropVariantClear(&pv);
    return result;
}

static std::wstring read_guid(IPropertyStore* ps, const PROPERTYKEY& key) {
    std::wstring result;
    PROPVARIANT pv;
    PropVariantInit(&pv);
    if (SUCCEEDED(ps->GetValue(key, &pv)) && pv.vt == VT_CLSID && pv.puuid) {
        wchar_t buf[40];
        if (StringFromGUID2(*pv.puuid, buf, 40))   // GUID -> "{xxxxxxxx-...}"
            result = buf;
    }
    PropVariantClear(&pv);
    return result;
}

static UINT read_uint(IPropertyStore* ps, const PROPERTYKEY& key, UINT fallback) {
    UINT result = fallback;
    PROPVARIANT pv;
    PropVariantInit(&pv);
    if (SUCCEEDED(ps->GetValue(key, &pv)) && pv.vt == VT_UI4)
        result = pv.ulVal;
    PropVariantClear(&pv);
    return result;
}

static std::wstring get_id(IMMDevice* dev) {
    std::wstring result;
    LPWSTR id = nullptr;
    if (SUCCEEDED(dev->GetId(&id))) {
        result = id;
        CoTaskMemFree(id);
    }
    return result;
}

// ContainerIds of the Bluetooth devices present. Walks the device tree (SetupAPI,
// documented) looking for nodes created by the "BTHENUM" enumerator (the headset
// and its profiles) and records which container each one belongs to.
static std::set<std::wstring> bluetooth_containers() {
    std::set<std::wstring> result;
    HDEVINFO di = SetupDiGetClassDevsW(nullptr, L"BTHENUM", nullptr, DIGCF_ALLCLASSES | DIGCF_PRESENT);
    if (di == INVALID_HANDLE_VALUE) return result;

    SP_DEVINFO_DATA dd = {};
    dd.cbSize = sizeof(dd);
    for (DWORD i = 0; SetupDiEnumDeviceInfo(di, i, &dd); i++) {
        GUID container;
        DEVPROPTYPE type;
        if (SetupDiGetDevicePropertyW(di, &dd, &DEVPKEY_Device_ContainerId, &type,
                                      (PBYTE)&container, sizeof(container), nullptr, 0) &&
            type == DEVPROP_TYPE_GUID) {
            wchar_t buf[40];
            if (StringFromGUID2(container, buf, 40)) result.insert(buf);
        }
    }
    SetupDiDestroyDeviceInfoList(di);
    result.erase(kComputerContainer);   // just in case: "the computer" is not a Bluetooth device
    return result;
}

// Common beginning of two names, without trailing spaces or a dangling "(".
// "Razer Barracuda X (BT) Stereo" + "Razer Barracuda X (BT) Hands-Free AG Audio"
//   -> "Razer Barracuda X (BT)"
static std::wstring common_prefix(const std::wstring& a, const std::wstring& b) {
    size_t n = 0;
    while (n < a.size() && n < b.size() && a[n] == b[n]) n++;
    std::wstring p = a.substr(0, n);
    while (!p.empty() && (p.back() == L' ' || p.back() == L'(')) p.pop_back();
    return p.empty() ? a : p;
}

// ---------------------------------------------------------------------------
// Public API (declared in audio.h)
// ---------------------------------------------------------------------------

HRESULT audio_create_enumerator(ComPtr<IMMDeviceEnumerator>& en) {
    return CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                            IID_PPV_ARGS(&en));
}

HRESULT audio_list_endpoints(IMMDeviceEnumerator* en, DWORD stateMask, std::vector<Endpoint>& out) {
    ComPtr<IMMDeviceCollection> col;
    HRESULT hr = en->EnumAudioEndpoints(eAll, stateMask, &col);   // eAll: output and input together
    if (FAILED(hr)) return hr;

    UINT n = 0;
    hr = col->GetCount(&n);
    if (FAILED(hr)) return hr;

    std::set<std::wstring> btContainers = bluetooth_containers();

    for (UINT i = 0; i < n; i++) {
        ComPtr<IMMDevice> dev;
        if (FAILED(col->Item(i, &dev))) continue;

        Endpoint ep;
        ep.id = get_id(dev.Get());
        dev->GetState(&ep.state);

        // Since we asked for eAll, each endpoint must be asked whether it is output or input.
        // That lives in ANOTHER interface of the same object (IMMEndpoint): As() does QueryInterface.
        ComPtr<IMMEndpoint> mmep;
        if (SUCCEEDED(dev.As(&mmep)))
            mmep->GetDataFlow(&ep.flow);

        ComPtr<IPropertyStore> ps;
        if (SUCCEEDED(dev->OpenPropertyStore(STGM_READ, &ps))) {
            ep.name        = read_string(ps.Get(), PKEY_Device_FriendlyName);
            ep.deviceName  = read_string(ps.Get(), PKEY_DeviceInterface_FriendlyName);
            ep.containerId = read_guid(ps.Get(), PKEY_Device_ContainerId);
            ep.formFactor  = read_uint(ps.Get(), PKEY_AudioEndpoint_FormFactor, UnknownFormFactor);
        }
        ep.bluetooth = btContainers.count(ep.containerId) > 0;
        out.push_back(ep);
    }
    return S_OK;
}

void audio_mark_defaults(IMMDeviceEnumerator* en, std::vector<Endpoint>& endpoints) {
    const EDataFlow flows[] = { eRender, eCapture };
    for (EDataFlow flow : flows) {
        for (int r = 0; r < ERole_enum_count; r++) {
            ComPtr<IMMDevice> dev;
            // Fails with E_NOTFOUND when there is no device in that direction.
            if (FAILED(en->GetDefaultAudioEndpoint(flow, (ERole)r, &dev))) continue;
            std::wstring id = get_id(dev.Get());
            for (Endpoint& ep : endpoints)
                if (ep.id == id) ep.isDefault[r] = true;
        }
    }
}

std::vector<AudioDevice> audio_group_by_device(const std::vector<Endpoint>& endpoints) {
    std::vector<AudioDevice> devices;
    for (const Endpoint& ep : endpoints) {
        // Grouping key: the ContainerId, unless it is "the computer"'s;
        // in that case group by device name (Realtek with Realtek, CABLE with CABLE).
        std::wstring key = (ep.containerId == kComputerContainer) ? ep.deviceName : ep.containerId;

        AudioDevice* found = nullptr;
        if (!key.empty())
            for (AudioDevice& d : devices)
                if (d.containerId == key) { found = &d; break; }

        if (!found) {
            devices.push_back({ key, ep.deviceName, {} });
            found = &devices.back();
        } else {
            found->name = common_prefix(found->name, ep.deviceName);
        }
        found->endpoints.push_back(ep);
    }
    return devices;
}

HRESULT audio_set_default_role(const std::wstring& id, ERole role) {
    ComPtr<IPolicyConfig> pc;
    HRESULT hr = CoCreateInstance(__uuidof(CPolicyConfigClient), nullptr, CLSCTX_ALL,
                                  IID_PPV_ARGS(&pc));
    if (FAILED(hr)) return hr;
    return pc->SetDefaultEndpoint(id.c_str(), role);
}

HRESULT audio_set_default(const std::wstring& id) {
    for (int r = 0; r < ERole_enum_count; r++) {
        HRESULT hr = audio_set_default_role(id, (ERole)r);
        if (FAILED(hr)) return hr;
    }
    return S_OK;
}

bool AudioDevice::isBluetooth() const {
    for (const Endpoint& ep : endpoints)
        if (ep.bluetooth) return true;
    return false;
}

bool AudioDevice::isHeadset() const {
    for (const Endpoint& ep : endpoints)
        if (ep.formFactor == Headset || ep.formFactor == Headphones) return true;
    return false;
}

const wchar_t* audio_state_name(DWORD state) {
    switch (state) {
    case DEVICE_STATE_ACTIVE:     return L"active";
    case DEVICE_STATE_DISABLED:   return L"disabled";
    case DEVICE_STATE_NOTPRESENT: return L"not present";
    case DEVICE_STATE_UNPLUGGED:  return L"unplugged";
    default:                      return L"?";
    }
}

const wchar_t* audio_form_factor_name(UINT formFactor) {
    switch (formFactor) {
    case RemoteNetworkDevice:       return L"network";
    case Speakers:                  return L"speakers";
    case LineLevel:                 return L"line";
    case Headphones:                return L"headphones";
    case Microphone:                return L"microphone";
    case Headset:                   return L"headset";
    case Handset:                   return L"handset";
    case UnknownDigitalPassthrough: return L"digital";
    case SPDIF:                     return L"S/PDIF";
    case DigitalAudioDisplayDevice: return L"display/HDMI";
    default:                        return L"unknown";
    }
}

const wchar_t* audio_role_name(ERole role) {
    switch (role) {
    case eConsole:        return L"console";
    case eMultimedia:     return L"multimedia";
    case eCommunications: return L"communications";
    default:              return L"?";
    }
}
