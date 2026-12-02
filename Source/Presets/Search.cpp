#include "Presets/Search.h"

#include <cmath>
#include <set>

namespace sonoveil::presets
{
const std::vector<TagCategory>& tagVocabulary()
{
    static const std::vector<TagCategory> v {
        { "Brightness", { "Bright", "Dark", "Neutral" } },
        { "Temperature", { "Warm", "Cold" } },
        { "Texture", { "Soft", "Hard", "Smooth", "Rough", "Glassy", "Airy", "Clear", "Hazy" } },
        { "Density", { "Thin", "Thick", "Dense", "Sparse", "Light", "Full", "Rich" } },
        { "Emotion", { "Happy", "Sad", "Nostalgic", "Dreamy", "Mysterious", "Calm", "Hopeful", "Tender", "Peaceful", "Bittersweet", "Melancholic" } },
        { "Youth / Shine", { "Fresh", "Innocent", "Youthful", "Sparkling", "Shimmering", "Glowing" } },
        { "Section", { "Verse", "Pre-Chorus", "Chorus", "Bridge" } },
        { "Presence", { "Background", "Support", "Featured" } },
        { "Motion", { "Still", "Flowing", "Evolving", "Pulsing", "Swirling", "Gentle" } },
        { "Space", { "Wide", "Narrow", "Near", "Distant", "Floating", "Grounded", "Intimate", "Deep", "Open" } },
        { "Material", { "Organic", "Metallic", "Digital", "Analog" } },
        { "Atmosphere", { "Cinematic", "Ethereal", "Cosmic", "Fantasy" } },
    };
    return v;
}

const std::vector<SoundCategory>& soundCategories()
{
    static const std::vector<SoundCategory> v {
        { "analog", "Analog", "Classic analog pads: detuned saws and pulses, ensemble" },
        { "sparkle", "Sparkle", "Clear, glassy, glittering pads" },
        { "warm", "Warm", "Warm and soft pads" },
        { "lyrical", "Lyrical", "Sad, nostalgic, tender pads" },
        { "airy", "Airy", "Thin, light pads that leave room" },
        { "motion", "Motion", "Pads that change slowly by themselves" },
        { "rhythm", "Rhythm", "Pads with an arpeggio or a rhythmic gate" },
        { "special", "Special", "Unusual, cinematic, experimental" },
    };
    return v;
}

juce::String categoryName (const juce::String& id)
{
    for (const auto& c : soundCategories())
        if (id == c.id) return c.name;
    return {};
}

namespace
{
bool textMatches (const Preset& p, const juce::String& text)
{
    if (text.trim().isEmpty()) return true;
    for (const auto& word : juce::StringArray::fromTokens (text.trim(), true))
    {
        bool found = p.name.containsIgnoreCase (word) || p.description.containsIgnoreCase (word) || p.familyName.containsIgnoreCase (word)
                     || categoryName (p.category).containsIgnoreCase (word);
        for (const auto& t : p.tags) found = found || t.first.containsIgnoreCase (word);
        if (! found) return false;
    }
    return true;
}
} // namespace

std::vector<Result> search (const std::vector<const Preset*>& sounds, const Query& q, const std::function<bool (const Preset&)>& isFavourite)
{
    std::vector<Result> exact, near;
    for (const auto* p : sounds)
    {
        if (p == nullptr) continue;
        if (q.source == SourceFilter::factory && ! p->isFactory) continue;
        if (q.source == SourceFilter::user && p->isFactory) continue;
        if (q.favouritesOnly && (! isFavourite || ! isFavourite (*p))) continue;
        if (q.familyId.isNotEmpty() && p->familyId != q.familyId) continue;
        if (q.category.isNotEmpty() && p->category != q.category) continue;
        if (! textMatches (*p, q.text)) continue;
        bool excluded = false;
        for (const auto& t : q.exclude) excluded = excluded || p->tagWeight (t) >= q.threshold;
        if (excluded) continue;

        if (q.include.isEmpty())
        {
            exact.push_back ({ p, 1.0f, false });
            continue;
        }
        int applying = 0;
        float sum = 0.0f;
        for (const auto& t : q.include)
        {
            const int w = p->tagWeight (t);
            if (w >= q.threshold) ++applying;
            sum += (float) std::max (0, w) / 100.0f;
        }
        const float fitness = sum / (float) q.include.size();
        const bool isExact = q.matchAll ? applying == q.include.size() : applying > 0;
        if (isExact) exact.push_back ({ p, fitness, false });
        else if (fitness > 0.0f) near.push_back ({ p, fitness, true });
    }
    auto byFitness = [] (const Result& a, const Result& b) {
        if (std::abs (a.fitness - b.fitness) > 1.0e-6f) return a.fitness > b.fitness;
        return a.preset->name.compareNatural (b.preset->name) < 0;
    };
    auto byName = [] (const Result& a, const Result& b) { return a.preset->name.compareNatural (b.preset->name) < 0; };
    if (q.include.isEmpty())
    {
        // keep the factory order (file order), then user presets by name
        std::stable_sort (exact.begin(), exact.end(), [&] (const Result& a, const Result& b) {
            if (a.preset->isFactory != b.preset->isFactory) return a.preset->isFactory;
            return a.preset->isFactory ? false : byName (a, b);
        });
        return exact;
    }
    if (! exact.empty())
    {
        std::stable_sort (exact.begin(), exact.end(), byFitness);
        return exact;
    }
    std::stable_sort (near.begin(), near.end(), byFitness);
    if (near.size() > 12) near.resize (12);
    return near;
}

float tagDistance (const Preset& a, const Preset& b)
{
    std::set<juce::String> names;
    for (const auto& t : a.tags) names.insert (t.first.toLowerCase());
    for (const auto& t : b.tags) names.insert (t.first.toLowerCase());
    if (names.empty()) return 1.0f;
    double sum = 0.0;
    for (const auto& n : names)
    {
        const int wa = a.tagWeight (n), wb = b.tagWeight (n);
        double d;
        if (wa >= 0 && wb >= 0) d = (double) (wa - wb) / 100.0;
        else d = (double) std::max (wa, wb) / 100.0 * 0.5; // unknown on one side counts half (D-029)
        sum += d * d;
    }
    return (float) std::sqrt (sum / (double) names.size());
}

std::vector<Result> similar (const std::vector<const Preset*>& sounds, const Preset& reference, int maxResults)
{
    std::vector<Result> out;
    for (const auto* p : sounds)
        if (p != nullptr && p->uuid != reference.uuid) out.push_back ({ p, 1.0f - tagDistance (reference, *p), false });
    std::stable_sort (out.begin(), out.end(), [] (const Result& a, const Result& b) { return a.fitness > b.fitness; });
    if ((int) out.size() > maxResults) out.resize ((size_t) maxResults);
    return out;
}

std::vector<const Preset*> familyMembers (const std::vector<const Preset*>& sounds, const juce::String& familyId)
{
    std::vector<const Preset*> out;
    if (familyId.isEmpty()) return out;
    for (const auto* p : sounds)
        if (p != nullptr && p->familyId == familyId) out.push_back (p);
    static const juce::StringArray order { "soft", "bloom", "open", "tender" };
    std::stable_sort (out.begin(), out.end(), [] (const Preset* a, const Preset* b) {
        const int ia = order.indexOf (a->variantRole), ib = order.indexOf (b->variantRole);
        const int ra = ia < 0 ? 99 : ia, rb = ib < 0 ? 99 : ib;
        if (ra != rb) return ra < rb;
        return a->name.compareNatural (b->name) < 0;
    });
    return out;
}
} // namespace sonoveil::presets
