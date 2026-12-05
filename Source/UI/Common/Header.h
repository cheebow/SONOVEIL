// Series header: the CheebowAudioKit header (cheebow::audio::ui::Header, extracted from this product's header, originally
// FMLUME's) set up as SONOVEIL's (stage 6E-1, docs/DECISIONS.md D-079): logo mark + wordmark (+ DEV tag; the logo only
// below 1100 px), preset stepper + name (opens the browser), Save, SIMPLE / ADVANCED, OUT slider with a slim stereo meter
// and LIMIT indicator. OUT is the real master.outputGainDb parameter: SONOVEIL's value text, filled from 0 dB, double-click
// = 0 dB.
#pragma once
#include "UI/Common/Widgets.h"

#include <cheebow/audio/ui/Header.h>

namespace ui
{
using Header = kit::Header;

Header::Options sonoveilHeaderOptions (bool devBuild);

// SIMPLE / ADVANCED as in the series: two joined buttons with every corner rounded, 90 : 108 wide (76 : 92 below 1100 px).
void setUpViewSwitch (kit::SegmentedControl& viewSwitch);

// Logo, SIMPLE / ADVANCED (in the header's place for a product's part) and OUT.
void setUpHeader (Header& header, kit::SegmentedControl& viewSwitch, juce::AudioProcessorValueTreeState& apvts, const juce::String& outputGainId);
} // namespace ui
