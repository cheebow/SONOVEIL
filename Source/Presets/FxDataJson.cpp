#include "Presets/FxDataJson.h"

#include <cmath>

namespace sonoveil::presets
{
juce::String slotKey (int slot)
{
    const int bus = fx::busOfSlot (slot);
    const auto id = fx::busId (bus);
    return juce::String (id.data(), id.size()) + "." + juce::String (slot - fx::firstSlot[(size_t) bus] + 1);
}

int slotFromKey (const juce::String& key)
{
    for (int s = 0; s < fx::numSlots; ++s)
        if (slotKey (s) == key) return s;
    return -1;
}

juce::var fxDataToVar (const fx::FxData& d)
{
    juce::Array<juce::var> slots;
    for (int s = 0; s < fx::numSlots; ++s)
    {
        const auto& p = d.slots[(size_t) s];
        if (! p.custom) continue;
        juce::Array<juce::var> steps;
        for (const float v : p.steps) steps.add (std::round ((double) v * 10000.0) / 10000.0);
        auto* o = new juce::DynamicObject();
        o->setProperty ("slot", slotKey (s));
        o->setProperty ("steps", steps);
        slots.add (juce::var (o));
    }
    if (slots.isEmpty()) return {};
    auto* root = new juce::DynamicObject();
    root->setProperty ("slots", slots);
    return juce::var (root);
}

juce::String fxDataFromVar (const juce::var& v, fx::FxData& out)
{
    fx::FxData d;
    if (v.getDynamicObject() == nullptr) return "fxData must be an object"; // (an array also answers isObject)
    const auto slots = v["slots"];
    if (! slots.isVoid())
    {
        if (! slots.isArray()) return "fxData.slots must be an array";
        for (const auto& item : *slots.getArray())
        {
            const int s = slotFromKey (item["slot"].toString());
            if (s < 0) return "fxData: unknown slot \"" + item["slot"].toString() + "\"";
            const auto steps = item["steps"];
            if (! steps.isArray() || steps.size() < 1 || steps.size() > fx::maxPatternSteps)
                return "fxData: slot " + slotKey (s) + " needs 1-64 steps";
            auto& p = d.slots[(size_t) s];
            if (p.custom) return "fxData: slot " + slotKey (s) + " appears twice";
            p.custom = true;
            const int n = steps.size();
            for (int k = 0; k < fx::maxPatternSteps; ++k)
            {
                const auto& x = steps[k % n]; // a shorter list repeats
                if (! x.isInt() && ! x.isInt64() && ! x.isDouble()) return "fxData: step values must be numbers";
                const double value = (double) x;
                if (! std::isfinite (value) || value < 0.0 || value > 1.0) return "fxData: step values must be within 0..1";
                p.steps[(size_t) k] = (float) value;
            }
        }
    }
    out = d;
    return {};
}
} // namespace sonoveil::presets
