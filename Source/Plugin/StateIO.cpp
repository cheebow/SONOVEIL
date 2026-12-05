#include "Plugin/StateIO.h"

#include "Core/FxMigration.h"
#include "Core/ParameterRegistry.h"
#include "Core/ValueText.h"
#include "Presets/FxDataJson.h"
#include "Presets/ModDataJson.h"

#include <cheebow/audio/JsonSafety.h>

#include <juce_audio_processors/juce_audio_processors.h>

namespace sonoveil::stateio
{
juce::MemoryBlock encode (std::span<const state::Entry> entries, const Meta& meta)
{
    juce::XmlElement root (rootTag);
    root.setAttribute ("stateVersion", state::currentStateVersion);
    if (meta.presetName.isNotEmpty()) root.setAttribute ("presetName", meta.presetName);
    if (meta.presetUuid.isNotEmpty()) root.setAttribute ("presetUuid", meta.presetUuid);
    if (meta.spaceName.isNotEmpty()) root.setAttribute ("spaceName", meta.spaceName);
    if (meta.motionName.isNotEmpty()) root.setAttribute ("motionName", meta.motionName);
    if (meta.fxName.isNotEmpty()) root.setAttribute ("fxName", meta.fxName);
    if (meta.soundJson.isNotEmpty()) root.createNewChildElement ("SOUND")->addTextElement (meta.soundJson);
    if (! meta.routes.empty())
    {
        auto* routesXml = root.createNewChildElement ("ROUTES");
        for (const auto& r : meta.routes)
        {
            auto* x = routesXml->createNewChildElement ("ROUTE");
            x->setAttribute ("source", juce::String (r.source));
            x->setAttribute ("destination", juce::String (r.destination));
            if (! r.via.empty()) x->setAttribute ("via", juce::String (r.via));
            x->setAttribute ("amount", (double) r.amount);
            x->setAttribute ("bipolar", r.bipolar);
            x->setAttribute ("enabled", r.enabled);
            if (r.curve != mod::linear) x->setAttribute ("curve", juce::String (std::string (mod::curveId (r.curve))));
            if (r.smoothing > 0.0f) x->setAttribute ("smoothing", (double) r.smoothing);
        }
    }
    if (auto md = presets::modDataToVar (meta.modData); ! md.isVoid())
        root.createNewChildElement ("MODDATA")->addTextElement (juce::JSON::toString (md, true));
    if (auto fd = presets::fxDataToVar (meta.fxData); ! fd.isVoid())
        root.createNewChildElement ("FXDATA")->addTextElement (juce::JSON::toString (fd, true));
    auto* paramsXml = root.createNewChildElement ("PARAMS");
    for (const auto& e : entries)
    {
        auto* p = paramsXml->createNewChildElement ("PARAM");
        p->setAttribute ("id", juce::String (e.id));
        p->setAttribute ("value", e.value);
    }
    juce::MemoryBlock block;
    juce::AudioProcessor::copyXmlToBinary (root, block);
    return block;
}

Decoded decode (const void* data, int sizeInBytes)
{
    Decoded d;
    if (data == nullptr || sizeInBytes <= 0)
    {
        d.error = "empty state";
        return d;
    }
    const auto xml = juce::AudioProcessor::getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
    {
        d.error = "state is not a readable SONOVEIL state blob";
        return d;
    }
    if (! xml->hasTagName (rootTag))
    {
        d.error = "unexpected state root <" + xml->getTagName() + ">";
        return d;
    }
    const auto versionText = xml->getStringAttribute ("stateVersion");
    if (versionText.isEmpty() || ! versionText.containsOnly ("0123456789"))
    {
        d.error = "missing or malformed stateVersion";
        return d;
    }
    // more digits than an int holds is a version this build cannot know: "newer" for state::validate, not a wrapped number
    d.stateVersion = versionText.length() > 9 ? std::numeric_limits<int>::max() : versionText.getIntValue();
    // The elements the encoder writes: PARAMS always, the others at most once. A blob with the right root
    // and version but without PARAMS is not a state of all defaults - it is damaged, and loading it would
    // silently replace the sound by Init. A second copy of an element is ambiguous (which one counts?).
    for (const auto* name : { "PARAMS", "ROUTES", "MODDATA", "FXDATA", "SOUND" })
    {
        int count = 0;
        for (auto* child : xml->getChildWithTagNameIterator (name)) { juce::ignoreUnused (child); ++count; }
        if (count > 1)
        {
            d.error = "more than one <" + juce::String (name) + "> element";
            return d;
        }
        if (count == 0 && juce::String (name) == "PARAMS")
        {
            d.error = "no <PARAMS> element";
            return d;
        }
    }
    // A list holds its own elements and nothing else. A child with another name (<PARM .../>, a typo or
    // damage) would be skipped when the list is read: the parameter would silently take its default.
    for (const auto& [listName, itemName] : { std::pair { "PARAMS", "PARAM" }, std::pair { "ROUTES", "ROUTE" } })
        if (auto* list = xml->getChildByName (listName))
            for (auto* child : list->getChildIterator())
                if (! child->hasTagName (itemName) && ! (child->isTextElement() && child->getText().trim().isEmpty()))
                {
                    d.error = "<" + juce::String (listName) + "> holds something that is not a <" + juce::String (itemName) + ">"
                              + (child->isTextElement() ? juce::String() : ": <" + child->getTagName() + ">");
                    return d;
                }
    d.meta.presetName = xml->getStringAttribute ("presetName");
    d.meta.presetUuid = xml->getStringAttribute ("presetUuid");
    d.meta.spaceName = xml->getStringAttribute ("spaceName");
    d.meta.motionName = xml->getStringAttribute ("motionName");
    d.meta.fxName = xml->getStringAttribute ("fxName");
    if (auto* sound = xml->getChildByName ("SOUND")) d.meta.soundJson = sound->getAllSubText();
    if (auto* routesXml = xml->getChildByName ("ROUTES"))
        for (auto* x : routesXml->getChildWithTagNameIterator ("ROUTE"))
        {
            mod::Route r;
            r.source = x->getStringAttribute ("source").toStdString();
            r.destination = x->getStringAttribute ("destination").toStdString();
            r.via = x->getStringAttribute ("via").toStdString();
            // text that is not a number ("abc" would read as 0): NaN, so read() keeps the route but switched off
            const auto number = [x] (const char* attribute, double missing) {
                if (! x->hasAttribute (attribute)) return missing;
                // (parseDecimalNumber: no locale, and a number out of a double's range is "not a number" too)
                const auto value = parseDecimalNumber (x->getStringAttribute (attribute).trim().toStdString());
                return value ? *value : std::numeric_limits<double>::quiet_NaN();
            };
            r.amount = (float) number ("amount", std::numeric_limits<double>::quiet_NaN());
            r.bipolar = x->getBoolAttribute ("bipolar", true);
            r.enabled = x->getBoolAttribute ("enabled", true);
            const auto smoothing = number ("smoothing", 0.0);
            r.smoothing = std::isfinite (smoothing) ? (float) juce::jlimit (0.0, 1.0, smoothing) : 0.0f;
            r.curve = x->hasAttribute ("curve") ? mod::curveFromId (x->getStringAttribute ("curve").toStdString()) : (int) mod::linear; // -1 is rejected by compile()
            d.meta.routes.push_back (r);
        }

    if (auto* paramsXml = xml->getChildByName ("PARAMS"))
    {
        for (auto* p : paramsXml->getChildWithTagNameIterator ("PARAM"))
        {
            const auto id = p->getStringAttribute ("id");
            const auto valueText = p->getStringAttribute ("value").trim();
            if (id.isEmpty() || valueText.isEmpty())
            {
                d.error = "PARAM without id or value";
                return d;
            }
            // The whole text must be one number: "abc", "-", "." and "1.2.3" would otherwise read as 0 or 1.2.
            const bool nonFinite = valueText.equalsIgnoreCase ("nan") || valueText.trimCharactersAtStart ("+-").equalsIgnoreCase ("inf")
                                   || valueText.trimCharactersAtStart ("+-").equalsIgnoreCase ("infinity");
            if (! nonFinite && ! isDecimalNumber (valueText.toStdString()))
            {
                d.error = "non-numeric value for " + id;
                return d;
            }
            // parseDecimalNumber: independent of the process locale, and it reports a number no double holds.
            // (juce::String::getDoubleValue adds the exponent's digits up in an int: "1e4294967296" overflowed
            // it - undefined behaviour - and read as 1.)
            const auto parsed = nonFinite ? std::optional<double> (std::numeric_limits<double>::quiet_NaN()) // validation rejects it explicitly
                                          : parseDecimalNumber (valueText.toStdString());
            if (! parsed)
            {
                d.error = "value out of range for " + id;
                return d;
            }
            d.entries.push_back ({ id.toStdString(), *parsed });
        }
    }
    // Phase 1-3 states carry the prototype FX ids (proto.*): convert them (D-038)
    fx::migrateProtoFx (d.entries, d.meta.routes);
    // an FX type removed before the first release (Spectral Blur, 55) is Off, not clamped into another type (D-076)
    fx::migrateRemovedTypes (d.entries, d.meta.routes);
    // An element that is there holds a JSON object. (An empty <MODDATA/> parses as "no value", which the
    // shape reader takes for "absent": the shapes would silently become the defaults.)
    const auto jsonObjectOf = [&d] (const juce::XmlElement& element, juce::var& v) {
        const auto text = element.getAllSubText();
        if (cheebow::audio::jsonHasUnsafeNumber (text.toStdString())) d.error = element.getTagName() + " holds a number out of range";
        else if (juce::JSON::parse (text, v).failed()) d.error = element.getTagName() + " is not valid JSON";
        else if (v.getDynamicObject() == nullptr) d.error = element.getTagName() + " must hold a JSON object";
        return d.error.isEmpty();
    };
    if (auto* md = xml->getChildByName ("MODDATA"))
    {
        juce::var v;
        if (! jsonObjectOf (*md, v)) return d;
        if (const auto e = presets::modDataFromVar (v, d.meta.modData); e.isNotEmpty())
        {
            d.error = "MODDATA: " + e;
            return d;
        }
    }
    if (auto* fd = xml->getChildByName ("FXDATA"))
    {
        juce::var v;
        if (! jsonObjectOf (*fd, v)) return d;
        if (const auto e = presets::fxDataFromVar (v, d.meta.fxData); e.isNotEmpty())
        {
            d.error = "FXDATA: " + e;
            return d;
        }
    }
    mod::migrateSeqSteps (d.entries, d.meta.modData); // Phase 1-4A: Step Seq 1 steps were parameters (D-042)
    d.ok = true;
    return d;
}

state::Result read (const void* data, int sizeInBytes, Meta* metaOut)
{
    auto d = decode (data, sizeInBytes);
    if (! d.ok)
    {
        if (metaOut != nullptr) *metaOut = d.meta;
        state::Result r;
        r.error = d.error.toStdString();
        return r;
    }
    // One route this build cannot run (an id from another build, a broken number) must not cost the
    // whole project its sound: a route that cannot be represented is left out, one with a broken
    // number is kept but switched off. Routes that only clash with each other (a cycle, Poly into
    // Global) are switched off by the processor, which knows the real context.
    std::vector<mod::Route> kept;
    int dropped = 0, off = 0;
    for (auto r : d.meta.routes)
    {
        const auto index = params::indexOf (r.destination);
        if (mod::sourceFromId (r.source) < 0 || (! r.via.empty() && mod::sourceFromId (r.via) < 0) || ! index || ! params::all()[*index].modulatable)
        {
            ++dropped;
            continue;
        }
        if (! std::isfinite (r.amount) || r.curve < 0 || r.curve >= mod::numCurves)
        {
            if (! std::isfinite (r.amount)) r.amount = 0.0f;
            if (r.curve < 0 || r.curve >= mod::numCurves) r.curve = mod::linear;
            if (r.enabled) ++off;
            r.enabled = false;
        }
        kept.push_back (r);
    }
    d.meta.routes = std::move (kept);
    if (metaOut != nullptr) *metaOut = d.meta;
    auto result = state::validate (d.stateVersion, d.entries);
    if (result.ok && dropped > 0) result.warnings.push_back (std::to_string (dropped) + " modulation route(s) left out (unknown source or destination)");
    if (result.ok && off > 0) result.warnings.push_back (std::to_string (off) + " modulation route(s) switched off (unreadable amount or curve)");
    return result;
}
} // namespace sonoveil::stateio
