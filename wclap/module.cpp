/*
    TS-M1N3 as module.wasm: the original's processor, wrapped by the kit's plugin.cpp. TSM1N3_HEADLESS leaves out the editor, which
    is ui.wasm (editor.cpp).
*/

#include "PluginProcessor.h"
#include "sync.h"

#include <wclap_juce/plugin.h>

#include <clap/plugin-features.h>

namespace
{
/** Runs on the main thread, while the audio thread may be processing. */
struct Page final : wclap_juce::PageExtension
{
    void receive (juce::AudioProcessor& p, std::uint8_t type, const void* payload, std::size_t size) override
    {
        const auto* bytes = static_cast<const std::uint8_t*> (payload);
        if (type != ts_m1n3_sync::kSwitch || size != 1 || bytes[0] > 1)
            return;

        auto& processor = static_cast<TSM1N3AudioProcessor&> (p);
        processor.fw_state = bytes[0];
        pageEditedState = true;
    }
};
} // namespace

std::unique_ptr<wclap_juce::PageExtension> wclap_juce::createPageExtension() { return std::make_unique<Page>(); }

const wclap_juce::PluginInfo& wclap_juce::getPluginInfo()
{
    static const char* const features[] = { CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_DISTORTION, CLAP_PLUGIN_FEATURE_STEREO,
                                            nullptr };

    static const PluginInfo info {
        "com.GuitarML.TS-M1N3", // the original's bundle identifier
        "TS-M1N3",
        "GuitarML",
        "https://github.com/GuitarML/TS-M1N3",
        JucePlugin_VersionString,
        "Overdrive pedal, played by a neural network",
        features,
        "/ui/index.html",
        340,
        500
    };

    return info;
}
