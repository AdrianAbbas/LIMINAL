#include "Licensing/LicenseUi.h"
#include <moonbase_licensing/moonbase_licensing.h>

namespace windward {

namespace mj = moonbase::juce_integration;

namespace {
const juce::Colour ink(0xffe6efe9), night(0xff040807), lamp(0xffffc070);

juce::Font labelFont(float height, bool bold = false) {
#if JUCE_WINDOWS
    return juce::Font(juce::FontOptions("Segoe UI", height, bold ? juce::Font::bold : juce::Font::plain)).withExtraKerningFactor(0.12f);
#else
    return juce::Font(juce::FontOptions(height, bold ? juce::Font::bold : juce::Font::plain)).withExtraKerningFactor(0.12f);
#endif
}

void styleButton(juce::TextButton& b, bool primary) {
    b.setColour(juce::TextButton::buttonColourId, primary ? lamp : ink.withAlpha(0.06f));
    b.setColour(juce::TextButton::textColourOffId, primary ? juce::Colour(0xff07100f) : ink);
    b.setColour(juce::ComboBox::outlineColourId, ink.withAlpha(0.25f));
}
} // namespace

//==============================================================================
struct LicenseOverlay::Panel {
    explicit Panel(mj::ActivationController& c) : component(c) {}
    mj::ActivationComponent component;
};

LicenseOverlay::LicenseOverlay(Licensing& l) : licensing(l) {
    setInterceptsMouseClicks(false, true);
    if (auto* controller = licensing.controller()) {
        panel = std::make_unique<Panel>(*controller);
        auto& c = panel->component;
        c.onClose = [this] { if (panel != nullptr) panel->component.dismiss(); };
        // Hidden until needed: the component presents itself while the plug-in is locked (when it
        // opens without a license, and whenever the license is lost) and closes when it returns.
        addChildComponent(c);
        styleButton(trialButton, true);
        styleButton(buyButton, false);
        trialButton.onClick = [this] { startTrial(); };
        buyButton.onClick = [] { juce::URL(Licensing::buyUrl).launchInDefaultBrowser(); };
        addChildComponent(trialButton);
        addChildComponent(buyButton);
        startTimerHz(4);
    }
}

LicenseOverlay::~LicenseOverlay() = default;

bool LicenseOverlay::showing() const { return panel != nullptr && panel->component.isVisible(); }

void LicenseOverlay::present() {
    if (panel == nullptr) return;
    auto* controller = licensing.controller();
    if (controller->license().has_value()) controller->showDetails();
    panel->component.appear();
    timerCallback();
}

void LicenseOverlay::startTrial() {
    auto* controller = licensing.controller();
    if (controller == nullptr) return;
    // On this computer, without the browser, when Moonbase allows it. When it doesn't (the product's
    // trials need a free Moonbase account, which the server decides), the activation page in the
    // browser offers the trial after signing in.
    juce::Component::SafePointer<LicenseOverlay> self(this);
    controller->requestTrial([self](bool started, const juce::String& message) {
        if (self == nullptr || started || message.isEmpty()) return;
        if (auto* c = self->licensing.controller()) c->beginOnlineActivation();
    });
}

void LicenseOverlay::timerCallback() {
    if (panel == nullptr) return;
    auto* controller = licensing.controller();
    const bool shown = panel->component.isVisible();
    const auto status = licensing.status();
    const bool locked = status.kind == Licensing::Status::Kind::locked;
    const bool trialOffer = shown && locked && !controller->isBusy() && controller->screen() == mj::ActivationController::Screen::Welcome;
    const bool buyOffer = shown && status.kind != Licensing::Status::Kind::licensed;
    const bool bar = trialOffer || buyOffer;
    if (trialButton.isVisible() != trialOffer || buyButton.isVisible() != buyOffer || bar != barShown) {
        trialButton.setVisible(trialOffer);
        buyButton.setVisible(buyOffer);
        barShown = bar;
        resized();
        repaint();
    }
}

void LicenseOverlay::resized() {
    if (panel == nullptr) return;
    auto area = getLocalBounds();
    auto bar = barShown ? area.removeFromBottom(barHeight) : juce::Rectangle<int>();
    panel->component.setBounds(area);
    if (barShown) {
        const int w = 190, gap = 12;
        const int count = (trialButton.isVisible() ? 1 : 0) + (buyButton.isVisible() ? 1 : 0);
        auto row = bar.withSizeKeepingCentre(count * w + (count - 1) * gap, 30);
        if (trialButton.isVisible()) { trialButton.setBounds(row.removeFromLeft(w)); row.removeFromLeft(gap); }
        if (buyButton.isVisible()) buyButton.setBounds(row.removeFromLeft(w));
    }
}

void LicenseOverlay::paint(juce::Graphics& g) {
    if (!barShown || !showing()) return;
    const auto bar = getLocalBounds().removeFromBottom(barHeight);
    g.setColour(night);
    g.fillRect(bar);
    g.setColour(ink.withAlpha(0.12f));
    g.fillRect(bar.getX(), bar.getY(), bar.getWidth(), 1);
}

//==============================================================================
LicenseBadge::LicenseBadge(Licensing& l) : licensing(l) {
    addChildComponent(action);
    action.onClick = [this] {
        if (licensing.status().kind == Licensing::Status::Kind::licensed) deactivate();
        else if (onOpen) onOpen();
    };
    refresh();
    if (!Licensing::isTestBypassBuild()) startTimer(1000);
}

void LicenseBadge::refresh() {
    const auto s = licensing.status();
    juce::String next, button;
    switch (s.kind) {
    case Licensing::Status::Kind::testBuild: next = "TEST BUILD - LICENSING BYPASSED"; break;
    case Licensing::Status::Kind::checking: next = "LICENSE: CHECKING"; break;
    case Licensing::Status::Kind::licensed:
        next = "LICENSED TO " + (s.email.isNotEmpty() ? s.email : juce::String("THIS COMPUTER")) + (s.offline ? "  (OFFLINE)" : "");
        button = "DEACTIVATE";
        break;
    case Licensing::Status::Kind::trial:
        next = s.endlessTrial ? juce::String("TRIAL") : "TRIAL: " + juce::String(s.daysLeft) + (s.daysLeft == 1 ? " DAY LEFT" : " DAYS LEFT");
        button = "ACTIVATE";
        break;
    case Licensing::Status::Kind::locked: next = "NOT ACTIVATED"; button = "ACTIVATE"; break;
    }
    if (next == line && button == action.getButtonText() && int(s.kind) == kind) return;
    line = next;
    kind = int(s.kind);
    setTooltip(s.detail.isNotEmpty() ? s.detail : juce::String("License: click for details"));
    action.setButtonText(button);
    action.setVisible(button.isNotEmpty());
    resized();
    repaint();
}

void LicenseBadge::resized() {
    auto area = getLocalBounds();
    if (action.isVisible()) {
        const int w = juce::roundToInt(juce::GlyphArrangement::getStringWidth(labelFont(8.5f), action.getButtonText())) + 18;
        action.setBounds(area.removeFromRight(w).reduced(0, 1));
    }
}

void LicenseBadge::paint(juce::Graphics& g) {
    auto area = getLocalBounds();
    if (action.isVisible()) area.removeFromRight(action.getWidth() + 8);
    g.setFont(labelFont(9.0f));
    g.setColour(ink.withAlpha(kind == int(Licensing::Status::Kind::locked) ? 0.85f : 0.6f));
    g.drawFittedText(line, area, juce::Justification::centredRight, 1, 0.7f);
}

void LicenseBadge::mouseUp(const juce::MouseEvent& e) {
    if (e.mouseWasClicked() && onOpen && !Licensing::isTestBypassBuild()) onOpen();
}

void LicenseBadge::deactivate() {
    auto* controller = licensing.controller();
    if (controller == nullptr) return;
    juce::Component::SafePointer<LicenseBadge> self(this);
    juce::AlertWindow::showOkCancelBox(
        juce::MessageBoxIconType::QuestionIcon, "Deactivate on this computer?",
        "This hands back this computer's activation, so you can activate VACANCY and VACANCY FX on another computer. "
        "Both plug-ins stop making sound here (your songs and settings are kept) until you activate again.",
        "Deactivate", "Cancel", this,
        juce::ModalCallbackFunction::create([self](int result) {
            if (result != 1 || self == nullptr) return;
            if (auto* c = self->licensing.controller()) c->deactivate();   // (the overlay presents itself once locked)
        }));
}

} // namespace windward
