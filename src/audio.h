#pragma once
// Reading audio endpoints with the MMDevice API, and changing the default device.
// Everything here is documented except audio_set_default* (marked below).
#include <windows.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#include <string>
#include <vector>

// One audio endpoint (an entry in the Sound control panel).
struct Endpoint {
    std::wstring id;           // MMDevice ID: "{0.0.1.00000000}.{...}"
    std::wstring name;         // PKEY_Device_FriendlyName:          "Headphones (Razer ... Stereo)"
    std::wstring deviceName;   // PKEY_DeviceInterface_FriendlyName: "Razer ... Stereo"
    std::wstring containerId;  // PKEY_Device_ContainerId: same for every endpoint of one physical device
    EDataFlow flow = eRender;  // eRender (output) or eCapture (input)
    DWORD state = 0;           // DEVICE_STATE_*
    UINT formFactor = UnknownFormFactor;     // EndpointFormFactor: Headset, Speakers, Microphone...
    bool bluetooth = false;    // the physical device is connected over Bluetooth
    bool isDefault[ERole_enum_count] = {};   // index = ERole: eConsole, eMultimedia, eCommunications
};

// One physical device: the endpoints that share a ContainerId.
struct AudioDevice {
    std::wstring containerId;  // grouping key (ContainerId, or the name if it is "the computer")
    std::wstring name;
    std::vector<Endpoint> endpoints;

    bool isHeadset() const;    // has a headphones/headset endpoint
    bool isBluetooth() const;  // its endpoints belong to a Bluetooth device
};

// Creates the device enumerator (CoInitializeEx must be called first).
HRESULT audio_create_enumerator(Microsoft::WRL::ComPtr<IMMDeviceEnumerator>& en);

// Appends to `out` every endpoint (output and input) whose state is in stateMask.
HRESULT audio_list_endpoints(IMMDeviceEnumerator* en, DWORD stateMask, std::vector<Endpoint>& out);

// Marks, on each endpoint, the roles it is the default for.
void audio_mark_defaults(IMMDeviceEnumerator* en, std::vector<Endpoint>& endpoints);

// Groups endpoints by physical device (ContainerId).
std::vector<AudioDevice> audio_group_by_device(const std::vector<Endpoint>& endpoints);

// ⚠️ UNDOCUMENTED (uses IPolicyConfig, see policy_config.h).
// Makes endpoint `id` the default for one role, or for all 3 roles.
HRESULT audio_set_default_role(const std::wstring& id, ERole role);
HRESULT audio_set_default(const std::wstring& id);

// Display names.
const wchar_t* audio_state_name(DWORD state);
const wchar_t* audio_form_factor_name(UINT formFactor);
const wchar_t* audio_role_name(ERole role);
