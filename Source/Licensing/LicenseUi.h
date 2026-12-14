#pragma once
// The licensing parts of both editors (1.0.1):
//  - LicenseOverlay: Moonbase's built-in activation overlay (moonbase_licensing's ActivationComponent,
//    sharing the processor's controller), styled in VACANCY's colours and font, with a bar under it
//    for starting the 7-day trial and buying. It presents itself whenever the plug-in is locked.
//    A child of the editor, over the whole window.
//  - LicenseBadge: the license line in the viewfinder's header, beside the product name (the
//    editor's about area): "TRIAL: 6 DAYS LEFT", "LICENSED TO name@example.com" with DEACTIVATE,
//    "NOT ACTIVATED" with ACTIVATE.
// In a test (bypass) build there is no overlay and the badge says so.
#include "Licensing/Licensing.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

namespace windward {

class LicenseOverlay final : public juce::Component, private juce::Timer {
public:
    explicit LicenseOverlay(Licensing&);
    ~LicenseOverlay() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    bool hitTest(int, int) override { return false; }   // only its children (when shown) take clicks
    // Shows the overlay: the license's details when there is one, the welcome screen otherwise.
    void present();
    bool showing() const;   // (tests and the editor)

private:
    void timerCallback() override;
    void startTrial();
    Licensing& licensing;
    struct Panel;
    std::unique_ptr<Panel> panel;   // the Moonbase component (nullptr in a test build)
    juce::TextButton trialButton { "START 7-DAY TRIAL" }, buyButton { "BUY VACANCY" };
    bool barShown = false;
    static constexpr int barHeight = 54;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LicenseOverlay)
};

class LicenseBadge final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    explicit LicenseBadge(Licensing&);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent&) override;
    std::function<void()> onOpen;   // show the overlay
    juce::String text() const { return line; }   // (tests)
    void refresh();

private:
    void timerCallback() override { refresh(); }
    void deactivate();
    Licensing& licensing;
    juce::String line;
    juce::TextButton action;
    int kind = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LicenseBadge)
};

} // namespace windward
