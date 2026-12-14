#pragma once
// Licensing (1.0.1): Moonbase activation, a 7-day trial and offline activation for VACANCY and
// VACANCY FX. One Moonbase product ("vacancy") covers both plug-ins: one license or trial unlocks
// both, and both read the same device-bound license file (the module's own storage, bound to this
// computer's device id; nothing about the license is ever written into a song's saved state).
//
// The processor owns one Licensing. Everything it does - reading and validating the stored license,
// the network, writing the license file - runs on the message thread and the module's own worker
// threads, never on the audio thread. The audio thread only reads allowed(), a lock-free flag.
//
// Not licensed (never activated, the trial over, deactivated): the plug-in still loads, keeps every
// parameter and its saved state, and its editor shows the activation overlay. VACANCY is silent and
// VACANCY FX passes its input through (a clean, latency-compensated bypass), so a mix never breaks.
//
// Test builds (CMake option WINDWARD_TEST_LICENSE_BYPASS, CI's test and render trees only): this
// file's .cpp is compiled with the bypass and the gate is open without a license. Shipped builds
// are built with the option OFF; CI fails a shipped binary that carries the bypass build's marker
// (scripts/ci-check-no-license-bypass.py).
#include <juce_core/juce_core.h>
#include <atomic>
#include <memory>

namespace moonbase::juce_integration { class ActivationController; }

namespace windward {

class Licensing {
public:
    // productName: what the activation overlay calls this plug-in ("VACANCY" or "VACANCY FX").
    explicit Licensing(const juce::String& productName);
    ~Licensing();

    // Audio thread (and anywhere): may the plug-in make sound now. Lock-free, never blocks.
    bool allowed() const noexcept { return allowedFlag->load(std::memory_order_relaxed); }

    // Message thread. The module's controller, shared with the editor's overlay; nullptr in a
    // test (bypass) build, which has no licensing at all.
    moonbase::juce_integration::ActivationController* controller() noexcept;

    // Whether this binary was built with WINDWARD_TEST_LICENSE_BYPASS (never true for a shipped build).
    static bool isTestBypassBuild() noexcept;

    // What the settings / about line shows. Message thread.
    struct Status {
        enum class Kind { testBuild, checking, licensed, trial, locked };
        Kind kind = Kind::checking;
        juce::String email;          // licensed / trial: the account it was issued to
        int daysLeft = 0;            // trial
        bool endlessTrial = false;   // trial with no end date
        bool offline = false;        // licensed through offline activation
        juce::String detail;         // a line for a tooltip
    };
    Status status() const;

    // Tests only (a bypass build): close or open the gate as an unlicensed or licensed plug-in
    // would. Does nothing in a shipped build.
    void setAllowedForTests(bool allowed) noexcept;

    static constexpr const char* endpoint = "https://ljprecords.moonbase.sh";
    static constexpr const char* productId = "vacancy";
    static constexpr const char* buyUrl = "https://windwardaudio.ca/vacancy";
    static constexpr int trialDays = 7;
    // Both plug-ins keep the license here: ~/Library/Windward Audio/VACANCY/license.mb on macOS,
    // %APPDATA%\Windward Audio\VACANCY\license.mb on Windows.
    static juce::File licenseFile();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    const std::atomic<bool>* allowedFlag = nullptr;

    JUCE_DECLARE_NON_COPYABLE(Licensing)
};

} // namespace windward
