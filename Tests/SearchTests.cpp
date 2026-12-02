// Browser search (SPEC §5): weighted tags, AND / OR / exclude, approximate results, similarity, families.
#include "Presets/Search.h"

#include <map>

#include <juce_core/juce_core.h>

namespace
{
using namespace sonoveil::presets;

Preset make (const char* name, std::vector<std::pair<juce::String, int>> tags, bool factory = true, const char* family = "", const char* role = "")
{
    Preset p;
    p.uuid = name;
    p.name = name;
    p.tags = std::move (tags);
    p.isFactory = factory;
    p.familyId = family;
    p.variantRole = role;
    return p;
}

class SearchTests final : public juce::UnitTest
{
public:
    SearchTests() : juce::UnitTest ("Search", "presets") {}

    void runTest() override
    {
        const std::vector<Preset> all {
            make ("Ice", { { "Cold", 90 }, { "Airy", 80 } }),
            make ("Frost", { { "Cold", 70 }, { "Airy", 40 }, { "Dark", 65 } }),
            make ("Sun", { { "Warm", 90 }, { "Bright", 80 } }),
            make ("Mine", { { "Cold", 61 }, { "Airy", 61 } }, false),
            make ("Fam Soft", { { "Soft", 80 } }, true, "f1", "soft"),
            make ("Fam Open", { { "Open", 80 } }, true, "f1", "open"),
            make ("Fam Bloom", { { "Bloom", 80 } }, true, "f1", "bloom"),
        };
        std::vector<const Preset*> sounds;
        for (const auto& p : all) sounds.push_back (&p);
        auto names = [] (const std::vector<Result>& r) {
            juce::StringArray n;
            for (const auto& x : r) n.add (x.preset->name + (x.approximate ? "~" : ""));
            return n.joinIntoString (",");
        };

        beginTest ("factory set: every sound has a main category, every category and every tag at least two sounds; sounds 41-60 are layered");
        {
            std::map<juce::String, int> tagCount, categoryCount;
            const auto& f = factory();
            for (const auto& p : f)
            {
                if (p.name == "Init") { expect (p.category.isEmpty(), "Init has no category"); continue; }
                expect (categoryName (p.category).isNotEmpty(), p.name + ": category \"" + p.category + "\"");
                ++categoryCount[p.category];
                for (const auto& t : p.tags) ++tagCount[t.first];
            }
            for (const auto& c : soundCategories()) expect (categoryCount[c.id] >= 2, juce::String (c.name) + ": " + juce::String (categoryCount[c.id]) + " sound(s)");
            for (const auto& [tag, n] : tagCount)
                expect (n >= 2, "tag " + tag + " is on " + juce::String (n) + " sound only");
            // the layered sounds (Phase 7-10): three or four layers switched on
            int layered = 0;
            for (size_t i = 41; i < f.size() && i <= 60; ++i)
            {
                int on = 1; // Layer A is on by default
                for (const auto& e : f[i].parameters)
                    if ((e.id == "layer.b.enabled" || e.id == "layer.c.enabled" || e.id == "layer.d.enabled") && e.value >= 0.5) ++on;
                expect (on >= 3, f[i].name + ": " + juce::String (on) + " layers");
                ++layered;
            }
            expectEquals (layered, 20);
            // a sound that describes its second layer switches it on (sounds 21-40 once did not)
            for (const auto& p : f)
            {
                bool describesB = false, enablesB = false;
                for (const auto& e : p.parameters)
                {
                    if (e.id == "layer.b.enabled") enablesB = true;
                    else if (e.id.rfind ("layer.b.", 0) == 0) describesB = true;
                }
                expect (! describesB || enablesB, p.name + ": Layer B has settings but is not switched on or off");
            }
            // the category filter
            Query q;
            q.category = "rhythm";
            std::vector<const Preset*> fs;
            for (const auto& p : f) fs.push_back (&p);
            const auto r = search (fs, q);
            expectEquals ((int) r.size(), categoryCount["rhythm"]);
            for (const auto& x : r) expectEquals (x.preset->category, juce::String ("rhythm"));
        }
        beginTest ("AND (default): every tag must reach the threshold; ranked by fitness");
        {
            Query q;
            q.include = { "Cold", "Airy" };
            expectEquals (names (search (sounds, q)), juce::String ("Ice,Mine"));
        }
        beginTest ("OR: any tag");
        {
            Query q;
            q.include = { "Cold", "Warm" };
            q.matchAll = false;
            expectEquals (names (search (sounds, q)), juce::String ("Ice,Sun,Frost,Mine")); // fitness: mean weight of both tags
        }
        beginTest ("exclude removes sounds where the tag applies");
        {
            Query q;
            q.include = { "Cold" };
            q.exclude = { "Dark" };
            expectEquals (names (search (sounds, q)), juce::String ("Ice,Mine"));
        }
        beginTest ("no exact match: closest sounds, marked approximate");
        {
            Query q;
            q.include = { "Cold", "Bright" };
            expectEquals (names (search (sounds, q)), juce::String ("Ice~,Sun~,Frost~,Mine~"));
        }
        beginTest ("text, source and favourites filters");
        {
            Query q;
            q.text = "fam";
            expectEquals (search (sounds, q).size(), (size_t) 3);
            q = {};
            q.source = SourceFilter::user;
            expectEquals (names (search (sounds, q)), juce::String ("Mine"));
            q = {};
            q.favouritesOnly = true;
            expectEquals (names (search (sounds, q, [] (const Preset& p) { return p.name == "Sun"; })), juce::String ("Sun"));
        }
        beginTest ("similarity: closest tag profile first; a missing tag is not the same as 0");
        {
            const auto r = similar (sounds, all[0]);
            expectEquals (r.front().preset->name, juce::String ("Mine"));
            const auto a = make ("A", { { "Cold", 0 } }), b = make ("B", {}), c = make ("C", { { "Cold", 0 } });
            expect (tagDistance (a, c) < tagDistance (a, b) || tagDistance (a, b) == 0.0f, "explicit 0 equals explicit 0");
            const auto d = make ("D", { { "Cold", 100 } }), e = make ("E", {});
            expect (tagDistance (d, e) > 0.0f && tagDistance (d, e) < tagDistance (d, make ("F", { { "Cold", 0 } })), "unknown is between equal and opposite");
        }
        beginTest ("family members in variant order");
        {
            juce::StringArray n;
            for (const auto* p : familyMembers (sounds, "f1")) n.add (p->name);
            expectEquals (n.joinIntoString (","), juce::String ("Fam Soft,Fam Bloom,Fam Open"));
        }
    }
};

static SearchTests searchTests;
} // namespace
