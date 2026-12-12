#include "UI/Common/Header.h"

#include <CheebowBuildInfo.h> // the build kind (Release / Trial / Dev), written by CMake
#include <cheebow/audio/ui/UpdateCheck.h>

namespace ui
{
Header::Options sonoveilHeaderOptions (bool devBuild)
{
    Header::Options o;
    o.devBuild = devBuild;
    // A trial build carries the release's name and ids: the TRIAL tag (where DEV goes) keeps it from being mistaken for the release.
    if (kit::buildKindFromString (CHEEBOW_BUILD_KIND) == kit::BuildKind::trial)
        o.buildTag = "TRIAL";
    o.showPresets = true;
    o.showSave = true;
    o.compactLogoOnly = true; // as the series' header: below 1100 px the logo mark only
    return o;
}

void setUpViewSwitch (kit::SegmentedControl& viewSwitch)
{
    viewSwitch.setLabels ({ "SIMPLE", "ADVANCED" });
    viewSwitch.setRoundedInnerCorners (true); // joined, but every corner rounded (as the series has always drawn them)
    viewSwitch.widthProportions = { 90.0f, 108.0f };
    viewSwitch.button (0).setTooltip ("Simple view: macros and effects");
    viewSwitch.button (1).setTooltip ("Advanced view: layers, modulation, motion, space, FX, macros");
}

void setUpHeader (Header& header, kit::SegmentedControl& viewSwitch, juce::AudioProcessorValueTreeState& apvts, const juce::String& outputGainId)
{
    header.drawLogo = [] (juce::Graphics& g, juce::Rectangle<float> area, const kit::Theme& theme) { drawLogoMark (g, area, theme); };
    setUpViewSwitch (viewSwitch);
    header.setExtraComponent (&viewSwitch, 90 + 108, 76 + 92);

    header.attachOutput (apvts, outputGainId, parseParameterText);
    auto* out = header.outputSlider();
    auto* p = apvts.getParameter (outputGainId);
    if (out == nullptr || p == nullptr) return;
    kit::setBipolar (*out); // fill from the 0 dB centre
    out->setNumDecimalPlacesToDisplay (1);
    out->textFromValueFunction = [] (double v) { return juce::String (std::abs (v) < 0.05 ? 0.0 : v, 1) + " dB"; };
    out->onDoubleClick = [p] { setHostParam (*p, p->convertTo0to1 (0.0f)); }; // as in the series: 0 dB
    out->updateText();
    out->setTooltip ("Output level (host automatable). Double-click the slider = 0 dB, click the number to type a value. The line below shows the output meter.");
}
} // namespace ui
