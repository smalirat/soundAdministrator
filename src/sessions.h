#pragma once
// Which programs are using a microphone right now.
// Uses IAudioSessionManager2 (Core Audio, documented).
#include "audio.h"
#include <set>

// Executable names (lowercase, e.g. "discord.exe") that have an ACTIVE capture
// session on any active microphone.
std::set<std::wstring> sessions_capturing_apps(IMMDeviceEnumerator* en);
