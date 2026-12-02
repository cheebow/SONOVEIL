// SONOVEIL — sensory browser search (SPEC §5). Message thread; no UI dependency (tested).
//  - A tag "applies" when its weight >= threshold (initial 60).
//  - Include tags combine with AND (default) or OR; any applying exclude tag removes a sound.
//  - Text matches name, description, family and tag names (case-insensitive).
//  - Results are ordered by fitness = mean weight of the include tags (missing tag = 0 for fitness).
//    When no sound matches exactly, the closest sounds are returned and marked approximate.
//  - Similarity: distance between normalised tag vectors over the union of both sounds' tags; a tag
//    missing on one side is "unknown", not 0, and counts half (documented in docs/DECISIONS.md D-029).
#pragma once

#include "Presets/PresetLibrary.h"

namespace sonoveil::presets
{
struct TagCategory
{
    const char* name;
    std::vector<const char*> tags;
};
// SPEC §5 vocabulary (initial tags). Presets may carry other tags; they are still searchable.
const std::vector<TagCategory>& tagVocabulary();

// Main categories of the sounds (PRESET_DESIGN §5, one per sound; tags may overlap freely). The id is
// stored in the preset ("category"); a sound without one is listed under All only.
struct SoundCategory
{
    const char* id;
    const char* name;
    const char* hint;
};
const std::vector<SoundCategory>& soundCategories();
juce::String categoryName (const juce::String& id); // empty for an unknown / empty id

enum class SourceFilter { all, factory, user };

struct Query
{
    juce::String text;
    juce::StringArray include, exclude;
    bool matchAll = true;           // AND (default) / OR
    int threshold = 60;
    bool favouritesOnly = false;
    SourceFilter source = SourceFilter::all;
    juce::String familyId;          // non-empty: only this family
    juce::String category;          // non-empty: only this main category (id)
};

struct Result
{
    const Preset* preset = nullptr;
    float fitness = 0.0f;           // 0..1
    bool approximate = false;       // shown when nothing matches exactly
};

// `isFavourite` may be empty (no favourites filter possible).
std::vector<Result> search (const std::vector<const Preset*>& sounds, const Query& q,
                            const std::function<bool (const Preset&)>& isFavourite = {});

// 0 = identical tag profile, 1 = nothing in common.
float tagDistance (const Preset& a, const Preset& b);
// Closest sounds to `reference` (excluding itself), nearest first.
std::vector<Result> similar (const std::vector<const Preset*>& sounds, const Preset& reference, int maxResults = 12);

// Sounds of the same family, in variant order (soft, bloom, open, tender, custom..., then by name).
std::vector<const Preset*> familyMembers (const std::vector<const Preset*>& sounds, const juce::String& familyId);
} // namespace sonoveil::presets
