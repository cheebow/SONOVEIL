// Parameter values as numbers and as text (docs/PRE_RELEASE_QUALITY_REPORT.md §2.2, §3.1):
// the step arithmetic agrees with the host parameter everywhere, and text that is not a value changes nothing.
#include "Core/ParameterRegistry.h"
#include "Core/ValueText.h"
#include "Plugin/CheckedParameter.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "UI/Common/Widgets.h"

#include <juce_core/juce_core.h>

#include <clocale>

namespace
{
using namespace sonoveil;

juce::String str (std::string_view s) { return juce::String (juce::CharPointer_UTF8 (s.data()), s.size()); }

// What the host is told while something happens to a parameter.
struct Watcher final : juce::AudioProcessorParameter::Listener
{
    explicit Watcher (juce::AudioProcessorParameter& p) : param (p) { param.addListener (this); }
    ~Watcher() override { param.removeListener (this); }
    void parameterValueChanged (int, float) override { ++changes; }
    void parameterGestureChanged (int, bool starting) override { ++(starting ? begins : ends); }
    juce::AudioProcessorParameter& param;
    int changes = 0, begins = 0, ends = 0;
};

juce::Label* textBoxOf (juce::Slider& slider)
{
    for (auto* child : slider.getChildren())
        if (auto* label = dynamic_cast<juce::Label*> (child)) return label;
    return nullptr;
}

template <typename Component>
void collect (juce::Component& root, std::vector<Component*>& out)
{
    if (auto* c = dynamic_cast<Component*> (&root)) out.push_back (c);
    for (auto* child : root.getChildren()) collect (*child, out);
}

const char* const notValues[] = { "loud", "12abc34", "", "   ", "inf", "+inf", "nan", "-", ".", "1.2.3", "--5", "5 5", "1e", "0x10", "1,5", "12 parsecs", "dB", "- 6" };

class ValueTextTests final : public juce::UnitTest
{
public:
    ValueTextTests() : juce::UnitTest ("Value text", "valuetext") {}

    void runTest() override
    {
        beginTest ("steps: the value between two steps lands where the host parameter puts it (-51.75 dB, 0.1 dB steps -> -51.7)");
        {
            ParameterDescriptor d;
            d.id = "test.gain";
            d.minValue = -60.0f;
            d.maxValue = 6.0f;
            d.interval = 0.1f;
            d.unit = "dB";
            const juce::NormalisableRange<float> range (d.minValue, d.maxValue, d.interval);
            expectEquals (sanitise (d, -51.75f), range.snapToLegalValue (-51.75f));
            expectWithinAbsoluteError (sanitise (d, -51.75f), -51.7f, 1.0e-4f);
            // positive and negative values, the ends, values on a step, values between two steps, values beyond the range
            juce::Random rng (3);
            int compared = 0;
            for (int k = 0; k <= 660; ++k)
                for (const float offset : { 0.0f, 0.25f, 0.5f, 0.75f, 0.49999f, 0.50001f })
                {
                    const float v = d.minValue + d.interval * ((float) k + offset);
                    expectEquals (sanitise (d, v), range.snapToLegalValue (juce::jlimit (d.minValue, d.maxValue, v)), "v = " + juce::String (v, 6));
                    ++compared;
                }
            for (int i = 0; i < 20000; ++i)
            {
                const float v = -80.0f + 110.0f * rng.nextFloat();
                expectEquals (sanitise (d, v), range.snapToLegalValue (juce::jlimit (d.minValue, d.maxValue, v)));
            }
            expect (compared > 3000);
            // the values pass through a volatile, so that both sides are computed at run time, as in use: the compiler
            // folds a constant with a fused multiply-add, which an x86_64 Mac (no FMA) does not do at run time
            // (0.0 -> 8.9e-7 folded, 0 at run time). CheebowAudioKit docs/SONOVEIL_RELEASE_CANDIDATE_REPORT.md
            for (const float c : { d.minValue, d.maxValue, 0.0f, -0.05f, 0.05f, 5.95f, -59.95f })
            {
                volatile float opaque = c;
                const float v = opaque;
                expectEquals (sanitise (d, v), range.snapToLegalValue (v));
            }
        }

        beginTest ("steps: every parameter of the registry agrees with its host parameter, bit for bit (steps, choices, toggles, skew)");
        {
            SonoveilAudioProcessor p;
            juce::Random rng (5);
            int stepped = 0, skewed = 0;
            for (const auto& d : params::all())
            {
                auto* hp = p.apvts.getParameter (str (d.id));
                expect (hp != nullptr);
                if (hp == nullptr) continue;
                const auto& range = hp->getNormalisableRange();
                std::vector<float> probes { d.minValue, d.maxValue, d.defaultValue, 0.5f * (d.minValue + d.maxValue) };
                const float step = d.kind == ParamKind::continuous ? d.interval : 1.0f;
                if (step > 0.0f)
                {
                    ++stepped;
                    const int steps = juce::jmin (400, juce::roundToInt ((d.maxValue - d.minValue) / step));
                    for (int k = 0; k <= steps; ++k)
                        for (const float offset : { 0.0f, 0.5f, 0.25f, 0.75f }) probes.push_back (d.minValue + step * ((float) k + offset));
                }
                for (int i = 0; i < 40; ++i) probes.push_back (d.minValue + (d.maxValue - d.minValue) * rng.nextFloat());
                for (const float v : probes)
                {
                    const float inRange = juce::jlimit (d.minValue, d.maxValue, v);
                    expectEquals (sanitise (d, v), range.snapToLegalValue (inRange), str (d.id) + " value " + juce::String (v, 6));
                }
                if (d.isSkewed()) ++skewed;
                for (int i = 0; i <= 200; ++i)
                {
                    const float n = (float) i / 200.0f;
                    expectEquals (fromNormalised (d, n), hp->convertFrom0to1 (n), str (d.id) + " normalised " + juce::String (n, 4));
                }
            }
            expect (stepped > 0 && skewed > 0);
        }

        beginTest ("factory presets: no value sits between two steps, so the step rule cannot move any factory sound");
        {
            int stepped = 0;
            juce::StringArray between;
            for (int kind = 0; kind < presets::numKinds; ++kind)
                for (const auto& preset : presets::factoryOf ((presets::Kind) kind))
                    for (const auto& e : preset.parameters)
                    {
                        const auto* d = params::find (e.id);
                        if (d == nullptr || d->kind != ParamKind::continuous || d->interval <= 0.0f) continue;
                        ++stepped;
                        const double steps = (e.value - (double) d->minValue) / (double) d->interval;
                        const double fraction = steps - std::floor (steps);
                        if (std::abs (fraction - 0.5) < 0.05) between.add (preset.name + " " + str (d->id) + " = " + juce::String (e.value));
                        // and the value as loaded is what the old rule (ties to even) gave
                        const float ties = d->minValue + d->interval * std::nearbyint (((float) e.value - d->minValue) / d->interval);
                        expectEquals (sanitise (*d, (float) e.value), juce::jlimit (d->minValue, d->maxValue, ties), preset.name + " " + str (d->id));
                    }
            expect (stepped > 100, "stepped values checked: " + juce::String (stepped));
            expect (between.isEmpty(), between.joinIntoString ("; "));
        }

        beginTest ("numbers: the whole text must be one decimal number");
        {
            for (const char* ok : { "0", "-0", "+1", "1.", ".5", "-.5", "12.75", "1e3", "1E-3", "-2.5e+2", "0.000000001", "123456789.125" })
                expect (isDecimalNumber (ok) && parseDecimalNumber (ok).has_value(), ok);
            for (const char* bad : { "", " ", "1 ", " 1", "-", "+", ".", "e3", "1e", "1e+", "1.2.3", "--1", "1-", "0x10", "1,5", "inf", "-inf", "nan", "1f", "1e3e3", "١٢" })
                expect (! isDecimalNumber (bad) && ! parseDecimalNumber (bad).has_value(), bad);
            expectEquals (*parseDecimalNumber ("-51.75"), -51.75);
            expectEquals (*parseDecimalNumber ("1e-10"), 1.0e-10);
            expect (! parseDecimalNumber ("1e999").has_value(), "beyond a double: no value, not infinity");
        }

        beginTest ("numbers: a long exponent is read as written (SONOVEIL's rule; FMLUME, POLYBRISK and FXtend refuse it)");
        {
            // the form is a number whatever the length of the exponent; the value is what a double holds of it
            for (const char* t : { "0e99999", "0e-99999", "0E+0000099999", "1e99999", "1e-99999", "-2.5e00000000001" })
                expect (isDecimalNumber (t), t);
            expect (parseDecimalNumber ("0e99999") == std::optional<double> (0.0), "0e99999 is 0");
            expect (parseDecimalNumber ("0E+0000099999") == std::optional<double> (0.0));
            expect (parseDecimalNumber ("-2.5e00000000001") == std::optional<double> (-25.0), "leading zeros do not count");
            expect (! parseDecimalNumber ("1e99999").has_value(), "beyond a double: no value");
            expect (! parseDecimalNumber ("1e-99999").has_value(), "below the smallest normal double: no value, not 0");
            for (const char* t : { "1e-400", "4.9e-324", "1e-310", "2.2250738585072011e-308" })
                expect (! parseDecimalNumber (t).has_value(), juce::String (t) + ": below the normal doubles");
            expect (parseDecimalNumber ("2.2250738585072014e-308").has_value(), "the smallest normal double");
            ParameterDescriptor d;
            d.minValue = -60.0f;
            d.maxValue = 6.0f;
            d.unit = "dB";
            expect (parseValueText (d, "0e99999 dB") == std::optional<float> (0.0f), "with a unit too");
            expect (! parseValueText (d, "1e99999 dB").has_value());
        }

        beginTest ("numbers: the decimal point is '.' whatever the process locale is");
        {
            const std::string previous = std::setlocale (LC_ALL, nullptr);
            const bool comma = std::setlocale (LC_ALL, "de_DE.UTF-8") != nullptr && std::string (std::localeconv()->decimal_point) == ",";
            if (! comma) logMessage ("de_DE.UTF-8 is not installed: checked in the current locale only");
            expectEquals (*parseDecimalNumber ("0.5"), 0.5);
            expectEquals (*parseDecimalNumber ("-51.75"), -51.75);
            expect (! parseDecimalNumber ("0,5").has_value());
            ParameterDescriptor d;
            d.minValue = -60.0f;
            d.maxValue = 6.0f;
            d.unit = "dB";
            expectEquals (*parseValueText (d, "-6.5 dB"), -6.5f);
            std::setlocale (LC_ALL, previous.c_str());
        }

        beginTest ("typed values: a number with the unit shown, nothing else");
        {
            ParameterDescriptor db, hz, seconds, percent, ms, plain, cut;
            db.minValue = -60.0f; db.maxValue = 6.0f; db.unit = "dB";
            cut.minValue = -24.0f; cut.maxValue = 12.0f; cut.unit = "dB";
            hz.minValue = 20.0f; hz.maxValue = 20000.0f; hz.unit = "Hz";
            seconds.minValue = 0.001f; seconds.maxValue = 10.0f; seconds.unit = "s";
            percent.minValue = 0.0f; percent.maxValue = 100.0f; percent.unit = "%";
            ms.minValue = 0.0f; ms.maxValue = 500.0f; ms.unit = "ms";
            plain.minValue = -1.0f; plain.maxValue = 1.0f;

            expectEquals (*parseValueText (db, "-6"), -6.0f);
            expectEquals (*parseValueText (db, " -6.5 dB "), -6.5f);
            expectEquals (*parseValueText (db, "-6.5db"), -6.5f);
            expectEquals (*parseValueText (db, "+3 DB"), 3.0f);
            expectEquals (*parseValueText (db, "-inf"), -60.0f, "a level whose minimum is silence");
            expectEquals (*parseValueText (db, "-inf dB"), -60.0f);
            expect (! parseValueText (cut, "-inf").has_value(), "a -24 dB minimum is -24 dB, not silence");
            expect (! parseValueText (db, "inf").has_value() && ! parseValueText (db, "+inf").has_value(), "no such level");
            expect (! parseValueText (db, "-6 Hz").has_value(), "another parameter's unit");
            expectEquals (*parseValueText (db, "999"), 999.0f, "not clamped here: the parameter does that");

            expectEquals (*parseValueText (hz, "440"), 440.0f);
            expectEquals (*parseValueText (hz, "440 Hz"), 440.0f);
            expectEquals (*parseValueText (hz, "2.4 kHz"), 2400.0f);
            expectEquals (*parseValueText (hz, "2.4k"), 2400.0f);
            expectEquals (*parseValueText (hz, "1e3"), 1000.0f);
            expect (! parseValueText (hz, "2.4 kilo").has_value());

            expectEquals (*parseValueText (seconds, "300 ms"), 0.3f);
            expectEquals (*parseValueText (seconds, "1.5 s"), 1.5f);
            expectEquals (*parseValueText (seconds, "2"), 2.0f);
            expectEquals (*parseValueText (seconds, "500"), 0.5f, "a bare number beyond the range in seconds was meant in ms");
            expectEquals (*parseValueText (percent, "45 %"), 45.0f);
            expectEquals (*parseValueText (percent, "45%"), 45.0f);
            expectEquals (*parseValueText (ms, "12.5 ms"), 12.5f);
            expect (! parseValueText (ms, "12.5 s").has_value());
            expectEquals (*parseValueText (plain, "-0.25"), -0.25f);
            expect (! parseValueText (plain, "0.25 %").has_value(), "a unit on a parameter without one");

            for (const auto* d : { &db, &cut, &hz, &seconds, &percent, &ms, &plain })
                for (const char* text : notValues) expect (! parseValueText (*d, text).has_value(), juce::String (text) + " [" + str (d->unit) + "]");

            static constexpr std::string_view names[] = { "Sine", "Triangle", "Saw" };
            ParameterDescriptor choice;
            choice.kind = ParamKind::choice;
            choice.maxValue = 2.0f;
            choice.choices = names;
            expectEquals (*parseValueText (choice, "triangle"), 1.0f);
            expectEquals (*parseValueText (choice, "2"), 2.0f);
            expect (! parseValueText (choice, "3").has_value() && ! parseValueText (choice, "1.5").has_value() && ! parseValueText (choice, "Square").has_value());
        }

        beginTest ("every float parameter: what it shows can be typed back; text that is no value gives the current value");
        {
            SonoveilAudioProcessor p;
            int checked = 0;
            for (const auto& d : params::all())
            {
                if (d.kind != ParamKind::continuous) continue;
                auto* checkedParam = dynamic_cast<CheckedFloatParameter*> (p.apvts.getParameter (str (d.id)));
                expect (checkedParam != nullptr, str (d.id) + " is a checked parameter");
                if (checkedParam == nullptr) continue;
                juce::RangedAudioParameter* hp = checkedParam; // the host's view of it
                ++checked;
                for (const float n : { 0.0f, 0.2f, 0.5f, 0.83f, 1.0f })
                {
                    const auto shown = hp->getText (n, 64);
                    if (shown == "-") continue; // an FX slot parameter the slot's type does not have (the FX test below types into real ones)
                    const auto typed = checkedParam->valueForText (shown);
                    expect (typed.has_value(), str (d.id) + ": \"" + shown + "\" is not accepted");
                    if (typed) // the display rounds: typing it back lands within what the display can tell apart
                        expectEquals (hp->getText (hp->convertTo0to1 (*typed), 64), shown, str (d.id));
                }
                hp->setValueNotifyingHost (0.37f);
                const float before = hp->getValue();
                for (const char* text : notValues)
                {
                    expect (! checkedParam->valueForText (text).has_value(), str (d.id) + ": \"" + juce::String (text) + "\"");
                    expectEquals (hp->getValueForText (text), before, str (d.id) + ": the host gets the current value back");
                }
                expectEquals (hp->getValue(), before);
            }
            expect (checked > 100);
            // FX slot parameters take their meaning and units from the slot's type
            {
                const auto typeId = str (fx::slotParamId (fx::firstSlot[fx::busMaster], "type"));
                auto* type = p.apvts.getParameter (typeId);
                int typed = 0;
                for (int t = 1; t < fx::numTypes; ++t)
                {
                    type->setValueNotifyingHost (type->convertTo0to1 ((float) t));
                    for (int k = 0; k < fx::numSlotParams; ++k)
                    {
                        auto* slotParam = dynamic_cast<CheckedFloatParameter*> (p.apvts.getParameter (str (fx::slotParamId (fx::firstSlot[fx::busMaster], "p" + std::to_string (k + 1)))));
                        juce::RangedAudioParameter* host = slotParam;
                        for (const float n : { 0.0f, 0.3f, 0.77f, 1.0f })
                        {
                            const auto shown = host->getText (n, 64);
                            if (k >= fx::info (t).numParams) { expect (! slotParam->valueForText ("0.5").has_value(), "no such parameter in this type"); continue; }
                            const auto back = slotParam->valueForText (shown);
                            expect (back.has_value(), str (fx::info (t).name) + " P" + juce::String (k + 1) + ": \"" + shown + "\" is not accepted");
                            if (back) expectEquals (host->getText (host->convertTo0to1 (*back), 64), shown, str (fx::info (t).name) + " P" + juce::String (k + 1));
                            ++typed;
                        }
                        for (const char* text : { "loud", "12abc34", "", "1.2.3" }) expect (! slotParam->valueForText (text).has_value());
                    }
                }
                expect (typed > 200);
            }
            // out of range: clamped to the range, never beyond
            juce::RangedAudioParameter* gain = p.apvts.getParameter (str (params::masterOutputGain));
            expectEquals (gain->getValueForText ("999"), 1.0f);
            expectEquals (gain->getValueForText ("-999 dB"), 0.0f);
        }

        beginTest ("\"-inf dB\" is shown exactly where the engine is silent");
        {
            SonoveilAudioProcessor p;
            int silentMinimum = 0;
            for (const auto& d : params::all())
            {
                if (d.kind != ParamKind::continuous || d.unit != "dB") continue;
                auto* hp = p.apvts.getParameter (str (d.id));
                const auto atMinimum = hp->getText (0.0f, 64);
                expect ((atMinimum == "-inf dB") == minimumIsSilence (d), str (d.id) + " shows " + atMinimum);
                if (minimumIsSilence (d)) ++silentMinimum;
            }
            expect (silentMinimum >= 3, "layer levels, send returns, output gain");

            auto peakWith = [this] (const juce::String& id, float normalised) {
                SonoveilAudioProcessor proc;
                proc.setPlayConfigDetails (0, 2, 48000.0, 256);
                proc.prepareToPlay (48000.0, 256);
                expect (proc.loadFactoryPreset (1));
                // one layer only, no FX: what remains is that layer through its level and the output gain
                for (const char* other : { "layer.b.enabled", "layer.c.enabled", "layer.d.enabled" }) proc.apvts.getParameter (other)->setValueNotifyingHost (0.0f);
                proc.apvts.getParameter ("layer.a.enabled")->setValueNotifyingHost (1.0f);
                proc.apvts.getParameter ("fx.bypassAll")->setValueNotifyingHost (1.0f);
                if (id.isNotEmpty()) proc.apvts.getParameter (id)->setValueNotifyingHost (normalised);
                proc.syncFx();
                juce::AudioBuffer<float> buffer (2, 256);
                juce::MidiBuffer midi;
                float peak = 0.0f;
                for (int block = 0; block < 200; ++block)
                {
                    midi.clear();
                    if (block == 0)
                        for (const int note : { 48, 55, 60, 64 }) midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);
                    buffer.clear();
                    proc.processBlock (buffer, midi);
                    if (block >= 100) peak = juce::jmax (peak, buffer.getMagnitude (0, 256)); // after the parameter smoothing
                }
                return peak;
            };
            expect (peakWith ({}, 0.0f) > 1.0e-3f, "the sound is audible to begin with");
            expectEquals (peakWith ("layer.a.level", 0.0f), 0.0f, "layer level at its minimum (-inf dB)");
            expectEquals (peakWith (str (params::masterOutputGain), 0.0f), 0.0f, "output gain at its minimum (-inf dB)");
        }

        beginTest ("knobs and the OUT box: text that is no value changes nothing and sends no gesture; a value sends one gesture");
        {
            SonoveilAudioProcessor p;
            std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
            std::vector<ui::HostKnob*> knobs;
            collect (*editor, knobs);
            expect (knobs.size() > 4);
            int tested = 0;
            for (auto* knob : knobs)
            {
                auto* param = knob->getParameter();
                auto* box = textBoxOf (knob->slider);
                if (param == nullptr || box == nullptr || dynamic_cast<CheckedFloatParameter*> (param) == nullptr) continue;
                if (++tested > 12) break;
                param->setValueNotifyingHost (0.4f);
                const float before = param->getValue();
                const double sliderBefore = knob->slider.getValue();
                {
                    Watcher w (*param);
                    for (const char* text : notValues)
                    {
                        box->setText (text, juce::sendNotificationSync);
                        expectEquals (param->getValue(), before, param->getName (64) + ": \"" + juce::String (text) + "\"");
                        expectEquals (knob->slider.getValue(), sliderBefore);
                    }
                    expectEquals (w.changes, 0, param->getName (64) + ": value changes reported to the host");
                    expectEquals (w.begins + w.ends, 0, param->getName (64) + ": gestures reported to the host");
                }
                {
                    Watcher w (*param);
                    box->setText (param->getText (0.7f, 64), juce::sendNotificationSync);
                    expect (std::abs (param->getValue() - 0.7f) < 0.05f, param->getName (64) + ": a typed value is applied");
                    expectEquals (w.begins, 1);
                    expectEquals (w.ends, 1);
                    expect (w.changes >= 1);
                }
            }
            expect (tested > 4);

            // the header's OUT box
            auto* gain = p.apvts.getParameter (str (params::masterOutputGain));
            std::vector<ui::Header*> headers;
            collect (*editor, headers);
            expectEquals ((int) headers.size(), 1);
            auto* outBox = textBoxOf (*headers.front()->outputSlider());
            expect (outBox != nullptr);
            gain->setValueNotifyingHost (gain->convertTo0to1 (-12.0f));
            const float before = gain->getValue();
            {
                Watcher w (*gain);
                for (const char* text : notValues)
                {
                    outBox->setText (text, juce::sendNotificationSync);
                    expectEquals (gain->getValue(), before, "OUT: \"" + juce::String (text) + "\"");
                }
                expectEquals (w.changes + w.begins + w.ends, 0, "OUT: nothing reported to the host");
            }
            {
                Watcher w (*gain);
                outBox->setText ("-3 dB", juce::sendNotificationSync);
                expectWithinAbsoluteError (gain->convertFrom0to1 (gain->getValue()), -3.0f, 0.051f);
                expectEquals (w.begins, 1);
                expectEquals (w.ends, 1);
            }
        }

        beginTest ("sliders that are not parameters (route amount): text that is no value keeps the value");
        {
            expectEquals (ui::valueFromPlainText ("25", "%", 10.0), 25.0);
            expectEquals (ui::valueFromPlainText ("-12.5 %", "%", 10.0), -12.5);
            expectEquals (ui::valueFromPlainText ("12.5%", "%", 10.0), 12.5);
            for (const char* text : notValues) expectEquals (ui::valueFromPlainText (text, "%", 10.0), 10.0, text);
        }
    }
};

ValueTextTests valueTextTests;
} // namespace
