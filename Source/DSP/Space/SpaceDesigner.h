// SONOVEIL — Space Designer (SPEC §7, Phase 3). Plain 2-channel processing only: no HRTF, no binaural.
//
// LayerSpace  (per layer bus, before the layer pan / width):
//   Elevation : low shelf 250 Hz (weight) + high shelf 7 kHz (air), level-compensated
//   Depth     : high-frequency damping (shelf 3.5 kHz), less direct sound, more send to the shared Hall
//               (the Hall is the prototype reverb of Phase 1; the dependency is documented in D-031)
//   Diffusion : extra Side made from Mid through an all-pass chain (mono sum unchanged)
// GlobalSpace (last stage, after the prototype FX):
//   Pan -> Elevation / Depth shelves -> early reflections (Depth, spacing by Size) -> Diffusion ->
//   4-band M/S imager (crossovers 120 / 600 / 3k by default, LR4 + all-pass compensation: flat sum),
//   per band width x global width (x Elevation tilt x Motion), capped at 200 %, Low Mono, mono, gain, solo.
//
// Timing: parameters are smoothed and coefficients recomputed every `tick` samples aligned to the absolute
// sample position, so the output does not depend on the host block size (tested).
#pragma once

#include "DSP/EngineParams.h"
#include "DSP/Space/SpaceDsp.h"

#include <cstdint>

namespace sonoveil::dsp::space
{
inline constexpr int tick = 16;

inline float dbToLin (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline bool nonZero (float x) noexcept { return std::abs (x) > 0.0f; }   // smoothed values snap to exact targets

// Elevation shelf gains (dB) and level compensation. Grounded: more weight, less air; floating: the reverse.
struct ElevationShape
{
    float lowDb = 0, airDb = 0, compDb = 0;
    static ElevationShape of (float e) noexcept
    {
        ElevationShape s;
        s.lowDb = e >= 0 ? -8.0f * e : -5.0f * e;
        s.airDb = e >= 0 ? 5.0f * e : 7.0f * e; // shelf at 2.5 kHz: pads have little energy at 8 kHz (review 2026-11-26)
        // keeps the loudness of a pad spectrum roughly constant (tested: within 1 dB at the extremes)
        s.compDb = e >= 0 ? -0.2f * e : 2.75f * e;
        return s;
    }
};

class LayerSpace
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        decor.prepare (sr);
        smooth = (float) (1.0 - std::exp (-(double) tick / (0.03 * sr)));
        reset();
    }
    void reset() noexcept
    {
        decor.reset();
        low.reset(); air.reset(); damp.reset();
        initialised = false;
        wasActive = false;
    }
    // In place on the layer bus; adds the depth send to sendL / sendR.
    void process (float* l, float* r, float* sendL, float* sendR, int n, std::uint64_t blockStart, const LayerValues& v) noexcept
    {
        const float tD = std::clamp (v.depth, 0.0f, 1.0f), tE = std::clamp (v.elevation, -1.0f, 1.0f), tF = std::clamp (v.diffusion, 0.0f, 1.0f);
        if (! initialised) { d = tD; e = tE; f = tF; initialised = true; update(); }
        for (int i = 0; i < n; ++i)
        {
            if (((blockStart + (std::uint64_t) i) % (std::uint64_t) tick) == 0)
            {
                d += (tD - d) * smooth; e += (tE - e) * smooth; f += (tF - f) * smooth;
                if (std::abs (tD - d) < 1.0e-5f) d = tD;
                if (std::abs (tE - e) < 1.0e-5f) e = tE;
                if (std::abs (tF - f) < 1.0e-5f) f = tF;
                update();
            }
            if (! active) continue;
            float xl = l[i], xr = r[i];
            xl = damp.tick (0, air.tick (0, low.tick (0, xl)));
            xr = damp.tick (1, air.tick (1, low.tick (1, xr)));
            const float m = 0.5f * (xl + xr);
            float s = 0.5f * (xl - xr);
            s += diffK * decor.tick (m);
            xl = (m + s) * comp;
            xr = (m - s) * comp;
            sendL[i] += xl * send;
            sendR[i] += xr * send;
            l[i] = xl * dry;
            r[i] = xr * dry;
        }
    }

private:
    void update() noexcept
    {
        const bool nowActive = d > 0.0f || nonZero (e) || f > 0.0f;
        if (nowActive && ! wasActive) { decor.reset(); low.reset(); air.reset(); damp.reset(); }
        wasActive = active = nowActive;
        if (! active) return;
        const auto shape = ElevationShape::of (e);
        low.set (false, 400.0, shape.lowDb, sampleRate);
        air.set (true, 2500.0, shape.airDb, sampleRate);
        damp.set (true, 3500.0, -8.0 * d, sampleRate);
        diffK = 0.6f * f;
        comp = dbToLin (shape.compDb + 2.0f * d); // diffusion adds Side only: the mono sum is untouched
        dry = 1.0f - 0.55f * d;
        send = 0.9f * d;
    }
    double sampleRate = 48000.0;
    float smooth = 0.1f;
    float d = 0, e = 0, f = 0;
    float diffK = 0, comp = 1, dry = 1, send = 0;
    bool initialised = false, active = false, wasActive = false;
    Shelf low, air, damp;
    Decorrelator decor;
};

class GlobalSpace
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        decor.prepare (sr);
        er.prepare (sr);
        smooth = (float) (1.0 - std::exp (-(double) tick / (0.03 * sr)));
        panSmooth = (float) (1.0 - std::exp (-1.0 / (0.01 * sr)));
        reset();
    }
    void reset() noexcept
    {
        decor.reset(); er.reset();
        low.reset(); air.reset(); tone.reset();
        for (auto& b : split) b.reset();
        initialised = false;
        motionPhase[0] = 0.0; motionPhase[1] = 0.25;
    }
    // Gain applied to the shared Hall return by the global Depth (near: less, far: more).
    static float hallScale (float depth) noexcept { return 1.0f + std::clamp (depth, -1.0f, 1.0f); } // 0 .. 2

    void process (float* l, float* r, int n, std::uint64_t blockStart, const SpaceValues& v) noexcept
    {
        if (! initialised) { cur = v; clampValues (cur); initialised = true; panNow = cur.pan; update(); }
        target = v;
        clampValues (target);
        const double motionInc[2] = { 0.09 / sampleRate, 0.061 / sampleRate }; // ~11 s / 16 s periods (0.043 / 0.029 Hz were inaudible in review, D-036)
        for (int i = 0; i < n; ++i)
        {
            if (((blockStart + (std::uint64_t) i) % (std::uint64_t) tick) == 0) { step(); update(); }
            panNow += (target.pan - panNow) * panSmooth;
            float xl = l[i], xr = r[i];
            // motion: slow width breathing and a small drift of the position
            motionPhase[0] += motionInc[0]; if (motionPhase[0] >= 1.0) motionPhase[0] -= 1.0;
            motionPhase[1] += motionInc[1]; if (motionPhase[1] >= 1.0) motionPhase[1] -= 1.0;
            const float mo = cur.motion;
            const float drift = mo > 0 ? 0.18f * mo * (float) std::sin (2.0 * pi * motionPhase[1]) : 0.0f;
            // pan: balance with a constant-power law, unity at the centre
            const float p = std::clamp (panNow + drift, -1.0f, 1.0f);
            if (nonZero (p))
            {
                const float angle = (p + 1.0f) * 0.78539816f;
                xl *= std::cos (angle) * 1.41421356f;
                xr *= std::sin (angle) * 1.41421356f;
            }
            if (shelvesActive)
            {
                xl = tone.tick (0, air.tick (0, low.tick (0, xl))) * shelfComp;
                xr = tone.tick (1, air.tick (1, low.tick (1, xr))) * shelfComp;
            }
            if (erActive)
            {
                float el, eR;
                er.tick (0.5f * (xl + xr), erScale, el, eR);
                xl = xl * direct + el * erMix;
                xr = xr * direct + eR * erMix;
            }
            double m = 0.5 * (xl + xr), s = 0.5 * (xl - xr);
            if (diffK > 0.0f) s += diffK * decor.tick ((float) m);
            const float widthMotion = mo > 0 ? 1.0f + 0.4f * mo * (float) std::sin (2.0 * pi * motionPhase[0]) : 1.0f;
            double bm[4], bs[4];
            split[0].tick (m, bm);
            split[1].tick (s, bs);
            double om = 0, os = 0;
            for (int b = 0; b < numSpaceBands; ++b)
            {
                om += bm[b] * bandGain[b];
                os += bs[b] * bandGain[b] * std::min (2.0f, bandW[b] * widthMotion);
            }
            l[i] = (float) (om + os);
            r[i] = (float) (om - os);
        }
    }

private:
    static void clampValues (SpaceValues& v) noexcept
    {
        v.pan = std::clamp (v.pan, -1.0f, 1.0f);
        v.width = std::clamp (v.width, 0.0f, 2.0f);
        v.depth = std::clamp (v.depth, -1.0f, 1.0f);
        v.elevation = std::clamp (v.elevation, -1.0f, 1.0f);
        v.diffusion = std::clamp (v.diffusion, 0.0f, 1.0f);
        v.size = std::clamp (v.size, 0.0f, 1.0f);
        v.motion = std::clamp (v.motion, 0.0f, 1.0f);
        v.lowMono = std::clamp (v.lowMono, 0.0f, 1.0f);
        // ordered crossovers (SPEC §7 "順序制約"): each at least 1.25x the previous
        v.crossoverHz[0] = std::clamp (v.crossoverHz[0], 40.0f, 500.0f);
        v.crossoverHz[1] = std::clamp (std::max (v.crossoverHz[1], v.crossoverHz[0] * 1.25f), 150.0f, 4000.0f);
        v.crossoverHz[2] = std::clamp (std::max (v.crossoverHz[2], v.crossoverHz[1] * 1.25f), 800.0f, 16000.0f);
        for (int b = 0; b < numSpaceBands; ++b)
        {
            v.bandWidth[b] = std::clamp (v.bandWidth[b], 0.0f, 2.0f);
            v.bandGainDb[b] = std::clamp (v.bandGainDb[b], -24.0f, 12.0f);
        }
    }
    void step() noexcept
    {
        auto sm = [this] (float& c, float t) { c += (t - c) * smooth; if (std::abs (t - c) < 1.0e-5f) c = t; };
        sm (cur.width, target.width); sm (cur.depth, target.depth); sm (cur.elevation, target.elevation);
        sm (cur.diffusion, target.diffusion); sm (cur.size, target.size); sm (cur.motion, target.motion); sm (cur.lowMono, target.lowMono);
        for (int k = 0; k < 3; ++k)
        {
            // log-domain smoothing of the crossover frequencies
            float lc = std::log (cur.crossoverHz[k]);
            sm (lc, std::log (target.crossoverHz[k]));
            cur.crossoverHz[k] = std::exp (lc);
        }
        for (int b = 0; b < numSpaceBands; ++b)
        {
            sm (cur.bandWidth[b], target.bandWidth[b]);
            sm (cur.bandGainDb[b], target.bandGainDb[b]);
            sm (monoNow[b], target.bandMono[b] ? 1.0f : 0.0f);
        }
        bool anySolo = false;
        for (bool s : target.bandSolo) anySolo = anySolo || s;
        for (int b = 0; b < numSpaceBands; ++b) sm (soloGain[b], (! anySolo || target.bandSolo[b]) ? 1.0f : 0.0f);
    }
    void update() noexcept
    {
        const double hz[3] = { cur.crossoverHz[0], cur.crossoverHz[1], cur.crossoverHz[2] };
        if (std::abs (hz[0] - lastHz[0]) + std::abs (hz[1] - lastHz[1]) + std::abs (hz[2] - lastHz[2]) > 1.0e-9)
        {
            split[0].set (hz, sampleRate);
            split[1].set (hz, sampleRate);
            lastHz[0] = hz[0]; lastHz[1] = hz[1]; lastHz[2] = hz[2];
        }
        const auto shape = ElevationShape::of (cur.elevation);
        const float dFar = std::max (0.0f, cur.depth), dNear = std::max (0.0f, -cur.depth);
        const bool shelvesOn = nonZero (cur.elevation) || nonZero (cur.depth);
        if (shelvesOn && ! shelvesActive) { low.reset(); air.reset(); tone.reset(); } // no stale state on re-entry
        shelvesActive = shelvesOn;
        if (shelvesActive)
        {
            low.set (false, 400.0, shape.lowDb, sampleRate);
            air.set (true, 2500.0, shape.airDb, sampleRate);
            tone.set (true, 3500.0, -6.0 * dFar + 3.0 * dNear, sampleRate);
            // the band-width tilt below adds Side energy on wide material: compensate ~70 % of it (a mono
            // input gets no extra energy from it, so a full correction would make mono material quieter)
            const float tiltComp = cur.elevation >= 0 ? -1.3f * cur.elevation : 1.4f * cur.elevation;
            shelfComp = dbToLin (shape.compDb + tiltComp + 3.0f * dFar - 1.0f * dNear);
        }
        erMix = 0.45f * dFar;
        if (erMix > 0.0f && ! erActive) er.reset();
        erActive = erMix > 0.0f;
        direct = 1.0f - 0.3f * dFar;
        erScale = 0.5f + cur.size;
        if (cur.diffusion > 0.0f && diffK <= 0.0f) decor.reset();
        diffK = 0.6f * cur.diffusion;
        // Elevation tilts the width per band (floating: airy highs wider, lows narrower)
        static constexpr float tilt[numSpaceBands] = { -0.5f, -0.2f, 0.25f, 0.5f };
        for (int b = 0; b < numSpaceBands; ++b)
        {
            float w = cur.width * cur.bandWidth[b] * (1.0f + tilt[b] * cur.elevation);
            if (b == 0) w *= 1.0f - cur.lowMono;
            w *= 1.0f - monoNow[b];
            bandW[b] = std::clamp (w, 0.0f, 2.0f);  // product cap (SPEC §7)
            bandGain[b] = dbToLin (cur.bandGainDb[b]) * soloGain[b];
        }
    }

    double sampleRate = 48000.0;
    float smooth = 0.1f, panSmooth = 0.01f, panNow = 0.0f;
    SpaceValues cur, target;
    bool initialised = false, shelvesActive = false, erActive = false;
    float shelfComp = 1, erMix = 0, direct = 1, erScale = 1, diffK = 0;
    float bandW[numSpaceBands] { 1, 1, 1, 1 }, bandGain[numSpaceBands] { 1, 1, 1, 1 };
    float monoNow[numSpaceBands] {}, soloGain[numSpaceBands] { 1, 1, 1, 1 };
    double lastHz[3] { -1, -1, -1 };
    double motionPhase[2] {};
    Shelf low, air, tone;
    FourBandSplit split[2]; // Mid, Side
    Decorrelator decor;
    EarlyReflections er;
};
} // namespace sonoveil::dsp::space
