// SPDX-License-Identifier: GPL-3.0+
#include "IOSRuntime.h"
#include "pcsx2/Host.h"
#include "pcsx2/VMManager.h"
#include "pcsx2/ImGui/StereoscopyOverlay.h"
#include "pcsx2/ImGui/StereoscopyInputCapture.h"
#include "pcsx2/Input/InputManager.h"
#include "pcsx2/SIO/Pad/Pad.h"
#include "pcsx2/SIO/Pad/PadDualshock2.h"

namespace {
StereoscopyInputCapture s_capture;
GenericInputBinding GenericButton(unsigned int key)
{
    using P = PadDualshock2;
    switch (key) {
        case P::PAD_UP: return GenericInputBinding::DPadUp;
        case P::PAD_RIGHT: return GenericInputBinding::DPadRight;
        case P::PAD_DOWN: return GenericInputBinding::DPadDown;
        case P::PAD_LEFT: return GenericInputBinding::DPadLeft;
        case P::PAD_CROSS: return GenericInputBinding::Cross;
        case P::PAD_CIRCLE: return GenericInputBinding::Circle;
        case P::PAD_TRIANGLE: return GenericInputBinding::Triangle;
        case P::PAD_SQUARE: return GenericInputBinding::Square;
        case P::PAD_L1: return GenericInputBinding::L1;
        case P::PAD_L2: return GenericInputBinding::L2;
        case P::PAD_L3: return GenericInputBinding::L3;
        case P::PAD_R1: return GenericInputBinding::R1;
        case P::PAD_R2: return GenericInputBinding::R2;
        case P::PAD_R3: return GenericInputBinding::R3;
        default: return GenericInputBinding::Unknown;
    }
}
}

void ARMSX2ResetStereoInput()
{
    s_capture.Reset();
    StereoscopyOverlay::SetDefaultPadChordEnabled(true);
    Pad::ClearInputState();
}

void ARMSX2SubmitStereoPadInput(unsigned int port, unsigned int key, float value, unsigned long long source)
{
    if (std::this_thread::get_id() != s_cpuThreadId) {
        Host::RunOnCPUThread([=] { ARMSX2SubmitStereoPadInput(port, key, value, source); });
        return;
    }
    if (!VMManager::HasValidVM()) return;
    const bool was_open = StereoscopyOverlay::IsOpen();
    if (port == 0)
        StereoscopyOverlay::OnPadInput(GenericButton(key), value, source + key);
    const auto result = s_capture.Observe(port, key, value, key < PadDualshock2::PAD_L_UP,
        was_open, StereoscopyOverlay::IsOpen());
    if (result.began) Pad::ClearInputState();
    if (!result.consume)
        if (auto* pad = Pad::GetPad(static_cast<u8>(port))) pad->Set(key, value);
}
