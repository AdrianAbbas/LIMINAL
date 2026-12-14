#include "Licensing/Licensing.h"

#if WINDWARD_TEST_LICENSE_BYPASS
//==============================================================================
// Test build (CMake option WINDWARD_TEST_LICENSE_BYPASS): no licensing, the gate is open. Only CI's
// test and render trees are configured this way; packaging refuses binaries with this marker.
namespace windward {

namespace {
// The marker CI looks for in shipped binaries (scripts/ci-check-no-license-bypass.py). It is used
// below (status().detail), so the linker keeps it.
const char* const bypassMarker = "WINDWARD_TEST_LICENSE_BYPASS_BUILD: licensing bypassed, not for release";
}

struct Licensing::Impl {
    std::atomic<bool> open { true };
};

Licensing::Licensing(const juce::String&) : impl(std::make_unique<Impl>()) { allowedFlag = &impl->open; }
Licensing::~Licensing() = default;
moonbase::juce_integration::ActivationController* Licensing::controller() noexcept { return nullptr; }
bool Licensing::isTestBypassBuild() noexcept { return true; }
void Licensing::setAllowedForTests(bool allowed) noexcept { impl->open.store(allowed); }

Licensing::Status Licensing::status() const {
    Status s;
    s.kind = Status::Kind::testBuild;
    s.detail = bypassMarker;
    return s;
}

juce::File Licensing::licenseFile() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Windward Audio").getChildFile("VACANCY").getChildFile("license.mb");
}

} // namespace windward

#else
//==============================================================================
// The shipped build: Moonbase's JUCE module (moonbase_licensing).
#include <moonbase_licensing/moonbase_licensing.h>
#include "LicenseKeys.h"   // config/moonbase_keyset.json, embedded at build time (juce_add_binary_data)

namespace windward {

namespace mj = moonbase::juce_integration;

namespace {

// VACANCY's look: the viewfinder's near-black green, its pale ink and the lamp's warm amber.
void applyTheme(mj::ActivationConfig& c) {
    const juce::Colour ink(0xffe6efe9), night(0xff07100f), panel(0xff0b1412), deep(0xff0a0e0d), lamp(0xffffc070);
    c.accent = lamp;
    auto& p = c.palette;
    p.backgroundTop = juce::Colour(0xff0d1a17);
    p.backgroundMid = night;
    p.backgroundBottom = juce::Colour(0xff040807);
    p.panelTop = panel;
    p.panelMid = deep;
    p.panelBottom = juce::Colour(0xff060908);
    p.panelBorder = ink.withAlpha(0.14f);
    p.hairline = ink.withAlpha(0.12f);
    p.cardFill = ink.withAlpha(0.04f);
    p.trackFill = ink.withAlpha(0.08f);
    p.skeleton = ink.withAlpha(0.07f);
    p.scrollThumb = ink.withAlpha(0.5f);
    p.scrollTrack = ink.withAlpha(0.1f);
    p.textPrimary = ink;
    p.textBody = ink.withAlpha(0.86f);
    p.textBright = ink.withAlpha(0.72f);
    p.textSecondary = ink.withAlpha(0.55f);
    p.textMuted = ink.withAlpha(0.4f);
    p.ghostFill = ink.withAlpha(0.04f);
    p.ghostBorder = ink.withAlpha(0.18f);
    p.ghostHover = ink.withAlpha(0.08f);
    p.link = lamp;
    p.onAccent = night;
    p.seatEmpty = ink.withAlpha(0.1f);
    p.glow = lamp;
    p.spinnerTrack = ink.withAlpha(0.15f);
    // The editor's own font: JUCE's sans serif (Lucida Grande on macOS), Segoe UI on Windows,
    // with the same wide letter spacing as every label of the viewfinder.
    c.fonts.makeFont = [](mj::ActivationFonts::Role role, float height) {
        const auto style = role == mj::ActivationFonts::Role::heading ? juce::Font::bold : juce::Font::plain;
        if (role == mj::ActivationFonts::Role::mono)
            return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), height, juce::Font::plain));
#if JUCE_WINDOWS
        return juce::Font(juce::FontOptions("Segoe UI", height, style)).withExtraKerningFactor(0.04f);
#else
        return juce::Font(juce::FontOptions(height, style)).withExtraKerningFactor(0.04f);
#endif
    };
}

mj::ActivationConfig makeConfig(const juce::String& productName) {
    mj::ActivationConfig c;
    c.endpoint = Licensing::endpoint;
    c.productId = Licensing::productId;
    c.keySet = juce::String::fromUTF8(LicenseKeys::moonbase_keyset_json, LicenseKeys::moonbase_keyset_jsonSize);
    c.productName = productName;
    c.manufacturerName = "Windward Audio";
    c.licenseFile = Licensing::licenseFile();   // one file for both plug-ins (one product)
    c.trialLengthDays = Licensing::trialDays;   // shown on the Trial screen; Moonbase sets the real length
    c.enableOffline = true;
    c.overlayBackdrop = false;                  // an opaque backdrop: the editor is covered, not dimmed
    c.strings.welcomeBody = "Activate with your Windward Audio account, or start a free 7-day trial. "
                            "One license unlocks VACANCY and VACANCY FX.";
    applyTheme(c);
    c.onDiagnostic = [](const juce::String& message) { DBG("[licensing] " << message); juce::ignoreUnused(message); };
    return c;
}

} // namespace

struct Licensing::Impl {
    explicit Impl(const juce::String& productName) : controller(makeConfig(productName)) {}
    mj::ActivationController controller;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
};

Licensing::Licensing(const juce::String& productName) : impl(std::make_unique<Impl>(productName)) {
    allowedFlag = &impl->controller.licensedFlag();   // false until the stored license has been checked
    // start(): reads and validates the stored license on the module's worker threads and reports back
    // on the message thread. Hosts create plug-ins on the message thread; if one does not, start there.
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    if (mm != nullptr && mm->isThisTheMessageThread()) {
        impl->controller.start();
    } else if (mm != nullptr) {
        std::weak_ptr<bool> alive = impl->alive;
        auto* controller = &impl->controller;
        juce::MessageManager::callAsync([alive, controller] {
            if (alive.lock() != nullptr) controller->start();
        });
    }
}

Licensing::~Licensing() {
    impl->alive.reset();   // (a pending start on the message thread is dropped)
}

moonbase::juce_integration::ActivationController* Licensing::controller() noexcept { return &impl->controller; }
bool Licensing::isTestBypassBuild() noexcept { return false; }
void Licensing::setAllowedForTests(bool) noexcept {}   // never opens a shipped build's gate

Licensing::Status Licensing::status() const {
    Status s;
    const auto& c = impl->controller;
    const auto& license = c.license();
    if (c.screen() == mj::ActivationController::Screen::Loading) {
        s.kind = Status::Kind::checking;
    } else if (!c.licensedFlag().load() || !license.has_value()) {
        s.kind = Status::Kind::locked;
    } else {
        s.kind = license->trial ? Status::Kind::trial : Status::Kind::licensed;
        s.email = juce::String::fromUTF8(license->issued_to.email.c_str());
        if (s.email.isEmpty()) s.email = juce::String::fromUTF8(license->issued_to.name.c_str());
        s.offline = license->method == moonbase::activation_method::offline;
        if (license->trial) {
            s.endlessTrial = c.trialIsEndless();
            s.daysLeft = c.trialDaysRemaining();
        }
    }
    return s;
}

juce::File Licensing::licenseFile() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Windward Audio").getChildFile("VACANCY").getChildFile("license.mb");
}

} // namespace windward
#endif
