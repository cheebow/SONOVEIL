// SONOVEIL — the parameter registry: the single list of stable parameter descriptors.
// Phase 0 registers only parameters whose meaning is already fixed by SPEC (master gain and the
// 16 macro slots, SPEC §6). Layer / engine / FX parameters are added in later phases; nothing
// here is a placeholder for unimplemented DSP except where documented in docs/PARAMETER_IDS.md.
#pragma once

#include "Core/ParameterDescriptor.h"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace sonoveil::params
{
// Ids (string constants so call sites cannot drift from the registry).
inline constexpr std::string_view masterOutputGain = "master.outputGainDb";
// The sound's own level trim (D-088): saved with a Full Sound and the host state, kept through Motion / Space / FX
// loads. A plain gain next to OUT (after every FX); OUT stays the mix level of the project.
inline constexpr std::string_view presetLevel = "preset.level";

inline constexpr int numSoundMacros = 8;
inline constexpr int numFxMacros = 8;

// "macro.sound.1" .. "macro.sound.8", "macro.fx.1" .. "macro.fx.8" (SPEC §6: 16 stable ids)
std::string soundMacroId (int oneBasedIndex);
std::string fxMacroId (int oneBasedIndex);

// Default display names (a preset may rename them; SPEC §6).
inline constexpr std::array<std::string_view, numSoundMacros> defaultSoundMacroNames {
    "Brightness", "Attack", "Release", "Character", "Presence", "Sparkle", "Motion", "Air"
};
inline constexpr std::array<std::string_view, numFxMacros> defaultFxMacroNames {
    "Space", "Shimmer", "Width", "Depth", "Movement", "Texture", "Warmth", "Echo"
};

// All descriptors in registration (= host) order.
std::span<const ParameterDescriptor> all() noexcept;
// The same descriptors without SONOVEIL's additions (smoothing, Mod Matrix flag), in the same order: for the
// CheebowAudioKit functions that take a descriptor table (state::validate).
std::span<const cheebow::audio::ParameterDescriptor> kitTable() noexcept;
const ParameterDescriptor* find (std::string_view id) noexcept;
std::optional<std::size_t> indexOf (std::string_view id) noexcept;

// Self-check used by tests and debug builds: ids unique / non-empty / well-formed, ranges valid,
// defaults inside range. Returns an empty string when valid, otherwise a description.
std::string validateRegistry();
} // namespace sonoveil::params
