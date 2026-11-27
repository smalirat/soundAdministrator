#pragma once
// ============================================================================
//  IPolicyConfig  --  ⚠️ UNDOCUMENTED INTERFACE
// ----------------------------------------------------------------------------
//  Windows has no public API to CHANGE the default audio device. This is the
//  interface the Sound control panel itself uses. There is no official header:
//  the GUIDs and the ORDER of the methods come from community reverse
//  engineering (used by SoundSwitch, EarTrumpet, AudioSwitcher...). It has been
//  stable since Windows 7, but Microsoft does not guarantee it.
//
//  The order matters: it is the vtable. We only call SetDefaultEndpoint, but
//  the methods before it must be declared so it lands in the right slot
//  (3 from IUnknown + 10 = slot 13).
// ============================================================================
#include <windows.h>
#include <mmdeviceapi.h>
#include <mmreg.h>   // WAVEFORMATEX

struct DeviceShareMode;  // only used as a pointer in methods we never call

// CLSID of the object that implements IPolicyConfig.
class DECLSPEC_UUID("870af99c-171d-4f9e-af0d-e63df40c2bc9") CPolicyConfigClient;

MIDL_INTERFACE("f8679f50-850a-41cf-9c72-430f290290c8")
IPolicyConfig : public IUnknown {
public:
    virtual HRESULT STDMETHODCALLTYPE GetMixFormat(PCWSTR, WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceFormat(PCWSTR, INT, WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE ResetDeviceFormat(PCWSTR) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDeviceFormat(PCWSTR, WAVEFORMATEX*, WAVEFORMATEX*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProcessingPeriod(PCWSTR, INT, PINT64, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProcessingPeriod(PCWSTR, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetShareMode(PCWSTR, DeviceShareMode*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetShareMode(PCWSTR, DeviceShareMode*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR deviceId, ERole role) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEndpointVisibility(PCWSTR deviceId, INT visible) = 0;
};
