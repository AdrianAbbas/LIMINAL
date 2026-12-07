#pragma once
// After a saved state is loaded (both plug-ins' setStateInformation; Windows build, 2026-12-07).
#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>

namespace liminal {

// A stepped parameter (on/off, a choice) keeps whatever in-between value a host wrote to it, say 0.31 for
// an on/off switch; the plug-in reads it as its nearest step (off). When a state is then loaded that
// holds the same step, AudioProcessorValueTreeState sees no change and leaves the in-between value
// where it was, so the host goes on showing 0.31 while the state says 0 (pluginval's state restoration
// test at strictness 8). Here every such parameter is put on the step the loaded state holds. A host
// that only writes steps, and every saved session, leaves nothing to do here: the sound and the state
// are unchanged.
inline void settleSteppedParameters(juce::AudioProcessor& processor, juce::AudioProcessorValueTreeState& state) {
    for (auto* p : processor.getParameters()) {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p);
        if (ranged == nullptr || !ranged->isDiscrete()) continue;
        const auto* loaded = state.getRawParameterValue(ranged->getParameterID());
        if (loaded == nullptr) continue;
        const float step = ranged->convertTo0to1(loaded->load());
        if (std::abs(ranged->getValue() - step) > 1.0e-6f) ranged->setValueNotifyingHost(step);
    }
}

} // namespace liminal
