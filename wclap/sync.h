// What the editor (ui.wasm) tells the plugin (module.wasm) beside parameters and states, as frames of the kit's protocol.
#pragma once

#include <wclap_juce/protocol.h>

namespace ts_m1n3_sync
{
enum Type : std::uint8_t
{
    kSwitch = juce::webclap::protocol::firstPluginType // page to module: 1 byte, whether the foot switch is on
};
} // namespace ts_m1n3_sync
