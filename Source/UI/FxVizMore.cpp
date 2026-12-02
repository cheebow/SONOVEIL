// FX slot pictures for the types without a picture in FxViz.cpp (Phase 7 UI, docs/UI_REDESIGN.md).
// Where a picture shows a response or a level over time it is computed with the engine's own code:
// the filter curves with the DSP's Biquad, Trance Gate / Volume Shaper / Ducker / Transient Shaper by
// running the real unit (fxunits::makeUnit) on a test signal, here on the message thread.
#include "UI/FxViz.h"

#include "DSP/FX/FxUnits.h"

#include <cmath>
#include <complex>

namespace ui
{
namespace fxr = sonoveil::fx;
namespace fxu = sonoveil::dsp::fxunits;
namespace
{
constexpr double uiRate = 48000.0;

void label (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Justification j, float alpha = 0.8f)
{
    g.setColour (col::textDim.withAlpha (alpha));
    g.setFont (font (10.5f));
    g.drawText (text, r, j);
}

// a logarithmic frequency axis over r
struct LogAxis
{
    juce::Rectangle<float> r;
    float lo = 20.0f, hi = 20000.0f;
    float x (float f) const { return r.getX() + r.getWidth() * std::log (juce::jmax (1.0f, f) / lo) / std::log (hi / lo); }
    float f (float px) const { return lo * std::pow (hi / lo, juce::jlimit (0.0f, 1.0f, (px - r.getX()) / r.getWidth())); }
    void grid (juce::Graphics& g) const
    {
        for (float fr : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            if (fr <= lo * 1.05f || fr >= hi * 0.95f) continue;
            const bool major = fr == 100.0f || fr == 1000.0f || fr == 10000.0f;
            g.setColour (col::outline.withAlpha (major ? 0.32f : 0.14f));
            g.drawVerticalLine (juce::roundToInt (x (fr)), r.getY(), r.getBottom());
            if (major || hi / lo < 200.0f)
                label (g, { x (fr) + 3.0f, r.getBottom() - 12.0f, 40.0f, 12.0f }, fr >= 1000.0f ? juce::String ((int) (fr / 1000.0f)) + "k" : juce::String ((int) fr),
                       juce::Justification::centredLeft);
        }
    }
};

// dB up / down around the centre line
struct DbAxis
{
    juce::Rectangle<float> r;
    float range = 18.0f;
    float y (float db) const { return r.getCentreY() - juce::jlimit (-1.1f, 1.1f, db / range) * r.getHeight() * 0.46f; }
    float db (float py) const { return (r.getCentreY() - py) / (r.getHeight() * 0.46f) * range; }
};

std::complex<double> response (const fxu::Biquad& b, double f)
{
    const auto z = std::polar (1.0, -2.0 * juce::MathConstants<double>::pi * f / uiRate);
    return (b.b0 + b.b1 * z + b.b2 * z * z) / (1.0 + b.a1 * z + b.a2 * z * z);
}
float dbOf (double magnitude) { return (float) (20.0 * std::log10 (std::max (1.0e-6, magnitude))); }

juce::Path curvePath (juce::Rectangle<float> r, int n, const std::function<float (float)>& yAt) // yAt(x pixel) -> y pixel
{
    juce::Path p;
    for (int i = 0; i <= n; ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / (float) n;
        const juce::Point<float> pt (x, yAt (x));
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    return p;
}

void strokeCurve (juce::Graphics& g, const juce::Path& p, juce::Colour c, float baseY, juce::Rectangle<float> r, float fillAlpha = 0.16f, float thickness = 2.2f)
{
    if (fillAlpha > 0.0f)
    {
        juce::Path fill (p);
        fill.lineTo (r.getRight(), baseY);
        fill.lineTo (r.getX(), baseY);
        fill.closeSubPath();
        g.setColour (c.withAlpha (fillAlpha));
        g.fillPath (fill);
    }
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (thickness));
}

// runs an effect unit on a test signal; returns the output's level per column (max |x|)
std::vector<float> runUnit (fxr::Type t, const std::array<float, 8>& v, double seconds, double rate, int columns,
                            const std::function<float (double)>& input, const fxr::Pattern* pattern = nullptr, double bpm = 120.0, double warmup = 0.0)
{
    std::vector<float> out ((size_t) juce::jmax (1, columns), 0.0f);
    auto unit = fxu::makeUnit (t);
    if (unit == nullptr) return out;
    const int block = 256;
    unit->prepare (rate, block);
    fxu::Context c;
    c.sampleRate = rate;
    c.bpm = bpm;
    c.playing = true;
    c.pattern = pattern;
    const int total = (int) ((seconds + warmup) * rate), skip = (int) (warmup * rate);
    std::vector<float> l ((size_t) block), r ((size_t) block);
    for (int start = 0; start < total; start += block)
    {
        const int n = std::min (block, total - start);
        for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = input ((double) (start + i) / rate);
        c.beat0 = (double) start / rate * bpm / 60.0;
        unit->process (l.data(), r.data(), n, v.data(), c);
        for (int i = 0; i < n; ++i)
        {
            const int at = start + i - skip;
            if (at < 0) continue;
            const int col = juce::jlimit (0, columns - 1, (int) ((double) at / (seconds * rate) * columns));
            out[(size_t) col] = std::max (out[(size_t) col], std::max (std::abs (l[(size_t) i]), std::abs (r[(size_t) i])));
        }
    }
    return out;
}
// runUnit, but only when something it depends on has changed since the last paint (the pictures are
// repainted while they animate; a 64-step gate takes several milliseconds to run)
const std::vector<float>& cachedRun (std::vector<float>& cacheKey, std::vector<float>& cacheOut, fxr::Type t, const std::array<float, 8>& v, double seconds,
                                     double rate, int columns, const std::function<float (double)>& input, const fxr::Pattern* pattern = nullptr,
                                     double bpm = 120.0, double warmup = 0.0)
{
    std::vector<float> k { (float) t, (float) seconds, (float) rate, (float) columns, (float) bpm, (float) warmup, pattern != nullptr && pattern->custom ? 1.0f : 0.0f };
    k.insert (k.end(), v.begin(), v.end());
    if (pattern != nullptr) k.insert (k.end(), pattern->steps.begin(), pattern->steps.end());
    if (k != cacheKey || cacheOut.empty())
    {
        cacheOut = runUnit (t, v, seconds, rate, columns, input, pattern, bpm, warmup);
        cacheKey = std::move (k);
    }
    return cacheOut;
}
} // namespace

// ---------------------------------------------------------------------------- dispatch
void FxViz::paintSpecial (juce::Graphics& g, juce::Rectangle<float> r)
{
    using T = fxr::Type;
    const auto t = (T) type;
    auto is = [t] (std::initializer_list<T> types) { return std::find (types.begin(), types.end(), t) != types.end(); };
    if (is ({ T::stereoImager })) paintImagerFan (g, r);
    else if (is ({ T::bassMono, T::stereoDecorrelator, T::multibandImager })) paintWidth (g, r);
    else if (t == T::microPitch) paintMicroPitch (g, r);
    else if (t == T::freqShifter) paintFreqShift (g, r);
    else if (t == T::exciter) paintExciter (g, r);
    else if (t == T::bitCrusher) paintBitCrusher (g, r);
    else if (t == T::lofi) paintLofi (g, r);
    else if (is ({ T::resonator, T::combFilter, T::formantFilter })) paintResonant (g, r);
    else if (t == T::spectralBlur) paintBlur (g, r);
    else if (t == T::transientShaper) paintTransient (g, r);
    else if (is ({ T::tranceGate, T::volumeShaper })) paintPattern (g, r);
    else if (t == T::sidechainDucker) paintDucker (g, r);
    else if (t == T::envelopeFilter) paintEnvFilter (g, r);
    else if (is ({ T::midSideEq, T::vocalSpace })) paintMsEq (g, r);
    else if (t == T::depthDesigner) paintDepth (g, r);
    else if (t == T::multiTapDelay) paintMultiTap (g, r);
    else paintOther (g, r);
}

// ---------------------------------------------------------------------------- stereo width over frequency
// The stereo field seen from the front: left to right is the stereo position, low to high frequency
// bottom to top. At each frequency the band is as wide as the stereo width there (a line = mono).
// Drag the band's edges sideways for the width; the dots on the centre line up / down for crossovers.
// ---------------------------------------------------------------------------- Stereo Imager
// The usual half-disc of stereo meters ("polar" vectorscope): the angle is the place between the
// speakers (straight up = centre / mono, the 45 degree lines = hard left / right, beyond them = out of
// phase), the distance from the centre is the level. Drawn from the Width value, not from the audio:
// a typical stereo source (a fan of +-30 degrees) and what the imager makes of it.
void FxViz::paintImagerFan (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kW = key ("width"), kM = key ("monoBass");
    const float w = get (kW);
    const bool monoBass = get (kM) >= 0.5f;
    const auto field = r.withTrimmedTop (18.0f).withTrimmedBottom (16.0f);
    const float radius = juce::jmin (field.getHeight(), field.getWidth() * 0.5f);
    const juce::Point<float> c (field.getCentreX(), field.getBottom());
    const float pi = juce::MathConstants<float>::pi;
    const float sourceTan = std::tan (pi / 6.0f);                    // the source: a fan of +-30 degrees
    const float angle = std::atan (w / 100.0f * sourceTan);          // Width scales the Side: the fan's half angle
    auto at = [c] (float a, float rad) { return juce::Point<float> (c.x + rad * std::sin (a), c.y - rad * std::cos (a)); };
    auto wedge = [&] (float half, float inner, float outer) {
        juce::Path p;
        p.addPieSegment (c.x - outer, c.y - outer, 2.0f * outer, 2.0f * outer, -half, half, outer > 0.0f ? inner / outer : 0.0f);
        return p;
    };

    // the out-of-phase zones beyond the 45 degree lines
    for (float side : { -1.0f, 1.0f })
    {
        juce::Path zone;
        zone.addPieSegment (c.x - radius, c.y - radius, 2.0f * radius, 2.0f * radius, side * pi / 4.0f, side * pi / 2.0f, 0.0f);
        g.setColour (col::warn.withAlpha (0.05f));
        g.fillPath (zone);
    }
    // grid: level rings, centre line, the L / R lines
    g.setColour (col::outline.withAlpha (0.4f));
    for (float k : { 1.0f / 3.0f, 2.0f / 3.0f, 1.0f })
    {
        juce::Path ring;
        ring.addCentredArc (c.x, c.y, radius * k, radius * k, 0.0f, -pi / 2.0f, pi / 2.0f, true);
        g.strokePath (ring, juce::PathStrokeType (1.0f));
    }
    g.drawLine ({ at (-pi / 2.0f, radius), at (pi / 2.0f, radius) }, 1.0f);
    g.drawLine ({ c, at (0.0f, radius) }, 1.0f);
    g.setColour (col::outline.withAlpha (0.75f));
    for (float side : { -1.0f, 1.0f }) g.drawLine ({ c, at (side * pi / 4.0f, radius) }, 1.0f);
    label (g, juce::Rectangle<float> (40.0f, 12.0f).withCentre (at (0.0f, radius + 9.0f)), "centre", juce::Justification::centred, 0.7f);
    label (g, juce::Rectangle<float> (20.0f, 12.0f).withCentre (at (-pi / 4.0f, radius + 10.0f)), "L", juce::Justification::centred);
    label (g, juce::Rectangle<float> (20.0f, 12.0f).withCentre (at (pi / 4.0f, radius + 10.0f)), "R", juce::Justification::centred);
    label (g, { c.x - radius, c.y + 2.0f, 90.0f, 12.0f }, "out of phase", juce::Justification::centredLeft, 0.5f);
    label (g, { c.x + radius - 90.0f, c.y + 2.0f, 90.0f, 12.0f }, "out of phase", juce::Justification::centredRight, 0.5f);

    // the source (faint), then the output fan; with Mono Bass the low part (near the centre) is a line
    const float bassR = radius * 0.34f, outer = radius * 0.92f;
    g.setColour (col::text.withAlpha (0.10f));
    g.fillPath (wedge (pi / 6.0f, 0.0f, outer));
    g.setColour (col::text.withAlpha (0.35f));
    for (float side : { -1.0f, 1.0f }) g.drawLine ({ c, at (side * pi / 6.0f, outer) }, 1.0f);
    const float inner = monoBass ? bassR : 0.0f;
    const auto fan = wedge (juce::jmax (0.004f, angle), inner, outer);
    g.setGradientFill (juce::ColourGradient (tok.accent.withAlpha (0.6f), c.x, c.y - outer, tok.accentPartner.withAlpha (0.25f), c.x, c.y, false));
    g.fillPath (fan);
    g.setColour (tok.accent);
    g.strokePath (fan, juce::PathStrokeType (1.6f));
    if (monoBass)
    {
        g.setColour (tok.accentPartner);
        g.drawLine ({ c, at (0.0f, bassR) }, 3.0f);
        label (g, { c.x + 8.0f, c.y - bassR * 0.6f - 6.0f, 90.0f, 12.0f }, "bass: mono", juce::Justification::centredLeft, 0.8f);
    }
    // the sound as dots inside the fan (the same dots at every width: they open and close with it)
    juce::Random rnd (77);
    g.setColour (col::text.withAlpha (0.55f));
    for (int i = 0; i < 150; ++i)
    {
        const float spread = (rnd.nextFloat() + rnd.nextFloat() + rnd.nextFloat()) / 1.5f - 1.0f; // -1..1, denser in the middle
        const float rad = outer * std::sqrt (rnd.nextFloat());
        const float a = monoBass && rad < bassR ? 0.0f : std::atan (w / 100.0f * std::tan (spread * pi / 6.0f));
        const auto p = at (a, rad);
        g.fillEllipse (p.x - 1.1f, p.y - 1.1f, 2.2f, 2.2f);
    }

    // a dot on each edge of the fan: its angle is the width (the same mapping wherever the fan is)
    const float handleR = radius * 0.7f;
    for (float side : { 1.0f, -1.0f })
    {
        Handle h;
        h.pos = at (side * angle, handleR);
        h.kx = kW;
        h.fx = [c, sourceTan] (juce::Point<float> p) {
            const float a = std::atan2 (std::abs (p.x - c.x), juce::jmax (1.0f, c.y - p.y)); // from straight up
            return std::tan (juce::jmin (a, 1.4f)) / sourceTan * 100.0f;
        };
        handles.push_back (h);
    }
    label (g, r.withHeight (14.0f), w < 1.0f ? juce::String ("mono: everything in the centre")
                                             : (angle > pi / 4.0f ? juce::String ("wider than the speakers: parts of the sound turn out of phase (check in mono)")
                                                                  : juce::String ("faint: the sound before the imager")),
           juce::Justification::centredLeft);
    handle (g, handles[0].pos, 0, "Width " + juce::String (juce::roundToInt (w)) + " %");
    handle (g, handles[1].pos, 1, {});
}

void FxViz::paintWidth (juce::Graphics& g, juce::Rectangle<float> r)
{
    using T = fxr::Type;
    const T t = (T) type;
    const auto field = r.withTrimmedTop (16.0f).withTrimmedBottom (4.0f);
    const float cx = field.getCentreX(), reach = field.getWidth() * 0.46f; // 200 % reaches the sides
    const float fLo = 20.0f, fHi = 20000.0f;
    auto yOf = [field, fLo, fHi] (float f) { return field.getBottom() - field.getHeight() * std::log (juce::jmax (fLo, f) / fLo) / std::log (fHi / fLo); };
    auto fOf = [field, fLo, fHi] (float y) { return fLo * std::pow (fHi / fLo, juce::jlimit (0.0f, 1.0f, (field.getBottom() - y) / field.getHeight())); };
    auto halfOf = [reach] (float w) { return juce::jlimit (0.0f, 2.0f, w / 100.0f) * reach * 0.5f; };
    auto widthOfX = [cx, reach] (float x) { return std::abs (x - cx) / (reach * 0.5f) * 100.0f; };
    auto lowShare = [] (float f, float fc) { const float q = (f / fc) * (f / fc); return 1.0f / (1.0f + q * q); }; // 24 dB/oct split

    // grid: frequencies across, widths up
    for (float f : { 100.0f, 1000.0f, 10000.0f })
    {
        g.setColour (col::outline.withAlpha (0.25f));
        g.drawHorizontalLine (juce::roundToInt (yOf (f)), field.getX(), field.getRight());
        label (g, { field.getX(), yOf (f) - 13.0f, 40.0f, 12.0f }, f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f), juce::Justification::centredLeft, 0.6f);
    }
    for (float w : { 100.0f, 200.0f })
        for (float side : { -1.0f, 1.0f })
        {
            const float x = cx + side * halfOf (w);
            g.setColour (col::outline.withAlpha (0.22f));
            g.drawVerticalLine (juce::roundToInt (x), field.getY(), field.getBottom());
            label (g, { x - 25.0f, field.getBottom() - 12.0f, 50.0f, 12.0f }, juce::String ((int) w) + " %", juce::Justification::centred, 0.55f);
        }
    label (g, { r.getX(), r.getY(), 20.0f, 14.0f }, "L", juce::Justification::centredLeft);
    label (g, { r.getRight() - 20.0f, r.getY(), 20.0f, 14.0f }, "R", juce::Justification::centredRight);
    g.setColour (col::outline.withAlpha (0.6f));
    g.drawVerticalLine (juce::roundToInt (cx), field.getY(), field.getBottom());

    std::function<float (float)> widthAt;
    juce::String text;
    std::vector<juce::String> names;
    // a width handle on both edges of the band at frequency f
    auto widthHandles = [&] (float f, float w, int k, const juce::String& name) {
        for (float side : { 1.0f, -1.0f })
        {
            Handle h;
            h.pos = { cx + side * halfOf (w), yOf (f) };
            h.kx = k; h.fx = [=] (juce::Point<float> p) { return widthOfX (p.x); };
            handles.push_back (h);
            names.push_back (side > 0.0f ? name : juce::String());
        }
    };
    auto crossover = [&] (float f, int k, const juce::String& name) {
        Handle h;
        h.pos = { cx, yOf (f) };
        h.ky = k; h.fy = [=] (juce::Point<float> p) { return fOf (p.y); };
        handles.push_back (h);
        names.push_back (name);
    };
    if (t == T::stereoImager)
    {
        const int kW = key ("width"), kM = key ("monoBass");
        const float w = get (kW);
        const bool monoBass = get (kM) >= 0.5f;
        widthAt = [=] (float f) {
            if (! monoBass) return w;
            const float q = (f / 150.0f) * (f / 150.0f);
            return w * q / std::sqrt ((1.0f - q) * (1.0f - q) + 2.0f * q); // the Side's 150 Hz high-pass
        };
        widthHandles (2000.0f, w, kW, "Width " + juce::String (juce::roundToInt (w)) + " %");
        text = monoBass ? "bass mono below 150 Hz" : "";
    }
    else if (t == T::bassMono)
    {
        const int kF = key ("frequency"), kW = key ("lowWidth");
        const float fc = get (kF), lw = get (kW);
        widthAt = [=] (float f) { const float s = lowShare (f, fc); return lw * s + 100.0f * (1.0f - s); };
        crossover (fc, kF, juce::String (juce::roundToInt (fc)) + " Hz");
        widthHandles (std::sqrt (20.0f * fc), lw, kW, "Low " + juce::String (juce::roundToInt (lw)) + " %");
        text = "above the frequency: unchanged";
    }
    else if (t == T::stereoDecorrelator)
    {
        const int kA = key ("amount"), kC = key ("lowCut");
        const float amount = get (kA), cut = get (kC);
        widthAt = [=] (float f) { return amount * (1.0f - lowShare (f, cut)); };
        crossover (cut, kC, "Low Cut " + juce::String (juce::roundToInt (cut)) + " Hz");
        widthHandles (juce::jmin (12000.0f, cut * 8.0f), amount, kA, "Amount " + juce::String (juce::roundToInt (amount)) + " %");
        text = "the width it adds (mono sum unchanged)";
    }
    else // Multiband Imager
    {
        std::array<int, 3> kx { key ("xover1"), key ("xover2"), key ("xover3") };
        std::array<int, 4> kw { key ("width1"), key ("width2"), key ("width3"), key ("width4") };
        std::array<float, 3> xo {};
        std::array<float, 4> w {};
        for (int i = 0; i < 3; ++i) xo[(size_t) i] = get (kx[(size_t) i]);
        for (int i = 0; i < 4; ++i) w[(size_t) i] = get (kw[(size_t) i]);
        widthAt = [=] (float f) {
            float out = w[3];
            for (int i = 2; i >= 0; --i) { const float s = lowShare (f, xo[(size_t) i]); out = w[(size_t) i] * s + out * (1.0f - s); }
            return out;
        };
        const std::array<float, 5> edges { 20.0f, xo[0], xo[1], xo[2], 20000.0f };
        static const char* const bandNames[] = { "Low", "Low Mid", "High Mid", "High" };
        for (int i = 0; i < 4; ++i)
            widthHandles (std::sqrt (edges[(size_t) i] * edges[(size_t) i + 1]), w[(size_t) i], kw[(size_t) i],
                          juce::String (bandNames[i]) + " " + juce::String (juce::roundToInt (w[(size_t) i])) + " %");
        for (int i = 0; i < 3; ++i) crossover (xo[(size_t) i], kx[(size_t) i], {});
        text = "the band edges sideways: width   the dots on the centre line: crossovers";
    }
    // the band
    const int n = juce::jmax (120, (int) field.getHeight());
    juce::Path band;
    for (int i = 0; i <= n; ++i) // right edge, bottom to top
    {
        const float y = field.getBottom() - field.getHeight() * (float) i / (float) n;
        const juce::Point<float> pt (cx + halfOf (widthAt (fOf (y))), y);
        if (i == 0) band.startNewSubPath (pt); else band.lineTo (pt);
    }
    juce::Path right (band);
    for (int i = n; i >= 0; --i) // left edge, top to bottom
    {
        const float y = field.getBottom() - field.getHeight() * (float) i / (float) n;
        band.lineTo (cx - halfOf (widthAt (fOf (y))), y);
    }
    band.closeSubPath();
    g.setGradientFill (juce::ColourGradient (tok.accent.withAlpha (0.45f), cx, field.getY(), tok.accentPartner.withAlpha (0.45f), cx, field.getBottom(), false));
    g.fillPath (band);
    g.setColour (tok.accent);
    g.strokePath (right, juce::PathStrokeType (2.0f));
    g.strokePath (right, juce::PathStrokeType (2.0f), juce::AffineTransform::scale (-1.0f, 1.0f, cx, 0.0f));
    label (g, { cx + 6.0f, field.getBottom() - 26.0f, 60.0f, 12.0f }, "mono", juce::Justification::centredLeft, 0.6f);
    if (text.isNotEmpty()) label (g, r.withHeight (14.0f).reduced (24.0f, 0.0f), text, juce::Justification::centred);
    for (size_t i = 0; i < handles.size(); ++i) handle (g, handles[i].pos, (int) i, names[i]);
}

// ---------------------------------------------------------------------------- Micro Pitch
void FxViz::paintMicroPitch (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kD = key ("detune"), kT = key ("delay"), kW = key ("width");
    const float cents = get (kD), delayMs = get (kT), width = get (kW) / 100.0f;
    const float tMax = 60.0f, mid = r.getCentreY(), span = r.getHeight() * 0.42f;
    auto xOf = [r, tMax] (float ms) { return r.getX() + r.getWidth() * 0.08f + r.getWidth() * 0.88f * ms / tMax; };
    auto msOf = [r, tMax] (float x) { return (x - r.getX() - r.getWidth() * 0.08f) / (r.getWidth() * 0.88f) * tMax; };
    auto yOf = [mid, span] (float ct) { return mid - ct / 50.0f * span; };
    auto ctOf = [mid, span] (float y) { return std::abs (mid - y) / span * 50.0f; };
    for (float ct : { -50.0f, -25.0f, 25.0f, 50.0f })
    {
        g.setColour (col::outline.withAlpha (0.18f));
        g.drawHorizontalLine (juce::roundToInt (yOf (ct)), r.getX(), r.getRight());
        label (g, { r.getX(), yOf (ct) - 12.0f, 60.0f, 12.0f }, (ct > 0 ? "+" : "") + juce::String ((int) ct) + " ct", juce::Justification::centredLeft, 0.6f);
    }
    // the dry note, and the two shifted copies (L up, R down) starting after the delay
    g.setColour (col::text.withAlpha (0.55f));
    g.drawLine (xOf (0.0f), mid, r.getRight(), mid, 3.0f);
    label (g, { xOf (0.0f), mid + 2.0f, 60.0f, 12.0f }, "dry", juce::Justification::centredLeft);
    const float alpha = 0.35f + 0.65f * width;
    for (int ch = 0; ch < 2; ++ch)
    {
        const float y = yOf (ch == 0 ? cents : -cents);
        const auto c = (ch == 0 ? tok.accent : tok.accentPartner).withAlpha (alpha);
        juce::ColourGradient grad (c.withAlpha (0.0f), xOf (delayMs), 0.0f, c, xOf (delayMs) + 40.0f, 0.0f, false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (juce::Rectangle<float> (xOf (delayMs), y - 4.0f, r.getRight() - xOf (delayMs), 8.0f), 4.0f);
        label (g, { r.getRight() - 120.0f, y + (ch == 0 ? -16.0f : 5.0f), 120.0f, 12.0f },
               juce::String (ch == 0 ? "L  +" : "R  -") + juce::String (cents, 1) + " ct", juce::Justification::centredRight);
    }
    Handle h;
    h.pos = { xOf (delayMs), yOf (cents) };
    h.kx = kT; h.fx = [=] (juce::Point<float> p) { return msOf (p.x); };
    h.ky = kD; h.fy = [=] (juce::Point<float> p) { return ctOf (p.y); };
    handles.push_back (h);
    label (g, r.withHeight (14.0f), "two slightly detuned copies, left up and right down, arriving " + juce::String (juce::roundToInt (delayMs)) + " - " + juce::String (juce::roundToInt (delayMs + 80.0f))
               + " ms late (the shifter sweeps an 80 ms window); width " + juce::String (juce::roundToInt (width * 100.0f)) + " %",
           juce::Justification::centredLeft);
    label (g, { r.getX(), r.getBottom() - 12.0f, r.getWidth(), 12.0f }, "time (ms)", juce::Justification::centredRight, 0.5f);
    handle (g, h.pos, 0, "Delay from " + juce::String (delayMs, 1) + " ms");
}

// ---------------------------------------------------------------------------- Frequency Shifter
void FxViz::paintFreqShift (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kS = key ("shift"), kDir = key ("direction"), kSt = key ("stereo"), kFb = key ("feedback");
    const float shift = get (kS), fb = get (kFb) / 100.0f;
    const float dir = get (kDir) >= 0.5f ? -1.0f : 1.0f;
    const bool mirror = get (kSt) >= 0.5f;
    const float base = 110.0f, fMax = 2400.0f, mid = r.getCentreY(), half = r.getHeight() * 0.44f;
    auto xOf = [r, fMax] (float f) { return r.getX() + r.getWidth() * f / fMax; };
    auto fOf = [r, fMax] (float x) { return (x - r.getX()) / r.getWidth() * fMax; };
    for (float f = 500.0f; f < fMax; f += 500.0f)
    {
        g.setColour (col::outline.withAlpha (0.2f));
        g.drawVerticalLine (juce::roundToInt (xOf (f)), r.getY(), r.getBottom());
        label (g, { xOf (f) + 3.0f, r.getBottom() - 12.0f, 50.0f, 12.0f }, juce::String ((int) f) + " Hz", juce::Justification::centredLeft, 0.6f);
    }
    g.setColour (col::outline.withAlpha (0.6f));
    g.drawHorizontalLine (juce::roundToInt (mid), r.getX(), r.getRight());
    label (g, { r.getX(), r.getY(), 20.0f, 12.0f }, "L", juce::Justification::centredLeft);
    label (g, { r.getX(), r.getBottom() - 12.0f, 20.0f, 12.0f }, "R", juce::Justification::centredLeft);
    // the input's harmonics (faint) and the shifted partials: every partial moves by the same Hz,
    // so they are no longer harmonic; feedback adds further shifted copies
    for (int ch = 0; ch < 2; ++ch)
    {
        const float d = ch == 1 && mirror ? -dir : dir, sign = ch == 0 ? -1.0f : 1.0f;
        for (int n = 1; (float) n * base < fMax; ++n)
        {
            const float level = 1.0f / std::sqrt ((float) n);
            g.setColour (col::text.withAlpha (0.18f));
            g.drawLine (xOf ((float) n * base), mid, xOf ((float) n * base), mid + sign * half * level, 2.0f);
            float amp = level;
            for (int gen = 1; gen <= 4; ++gen)
            {
                const float f = (float) n * base + d * shift * (float) gen;
                if (f > 0.0f && f < fMax)
                {
                    g.setColour ((ch == 0 ? tok.accent : tok.accentPartner).withAlpha (gen == 1 ? 0.95f : 0.6f * amp));
                    g.drawLine (xOf (f), mid, xOf (f), mid + sign * half * amp * 0.92f, gen == 1 ? 2.4f : 1.4f);
                }
                amp *= fb;
                if (amp < 0.03f) break;
            }
        }
    }
    // the dot: along the top, x = the shift itself (0 Hz at the left), the same for Up and Down
    Handle h;
    h.pos = { xOf (juce::jlimit (0.0f, fMax, shift)), r.getY() + 20.0f };
    h.kx = kS; h.fx = [=] (juce::Point<float> p) { return juce::jmax (0.0f, fOf (p.x)); };
    handles.push_back (h);
    g.setColour (col::outline.withAlpha (0.5f));
    g.drawLine (xOf (0.0f), r.getY() + 20.0f, h.pos.x, r.getY() + 20.0f, 1.5f);
    label (g, r.withTrimmedTop (r.getHeight() - 28.0f).withHeight (14.0f).withTrimmedLeft (24.0f),
           "every partial moves by the same Hz (faint: the input's harmonics)" + juce::String (shift < 5.0f ? "   - below 5 Hz: a slow phasing" : ""),
           juce::Justification::centredLeft);
    handle (g, h.pos, 0, "Shift " + juce::String (shift, shift < 10.0f ? 1 : 0) + " Hz " + (dir > 0.0f ? "up" : "down"));
}

// ---------------------------------------------------------------------------- Exciter
void FxViz::paintExciter (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kF = key ("frequency"), kA = key ("amount"), kM = key ("mode");
    const float fc = get (kF), amount = get (kA) / 100.0f;
    const bool even = get (kM) < 0.5f;
    const LogAxis ax { r, 100.0f, 20000.0f };
    ax.grid (g);
    const float lift = r.getHeight() * 0.6f;
    auto baseY = [r] (float f) { return r.getY() + r.getHeight() * (0.32f + 0.42f * std::log (f / 100.0f) / std::log (200.0f)); }; // a falling spectrum
    auto added = [fc] (float f) { const float q = (f / fc) * (f / fc); return q * q / (1.0f + q * q); };
    juce::Path input = curvePath (r, 160, [&] (float x) { return baseY (ax.f (x)); });
    strokeCurve (g, input, col::text.withAlpha (0.45f), r.getBottom(), r, 0.08f, 1.4f);
    juce::Path out = curvePath (r, 160, [&] (float x) { const float f = ax.f (x); return baseY (f) - lift * amount * added (f); });
    strokeCurve (g, out, tok.accent, r.getBottom(), r, 0.12f);
    // sparkle above the frequency (even: in pairs, odd: single)
    juce::Random rnd (21);
    g.setColour (col::text.withAlpha (0.25f + 0.6f * amount));
    for (int i = 0; i < 40; ++i)
    {
        const float f = fc * std::pow (20000.0f / fc, rnd.nextFloat());
        const float y = baseY (f) - lift * amount * added (f) - 4.0f - rnd.nextFloat() * 18.0f * amount;
        g.fillEllipse (juce::Rectangle<float> (2.6f, 2.6f).withCentre ({ ax.x (f), y }));
        if (even) g.fillEllipse (juce::Rectangle<float> (2.0f, 2.0f).withCentre ({ ax.x (f) + 5.0f, y - 3.0f }));
    }
    Handle h;
    h.pos = { ax.x (fc), baseY (fc) - lift * amount * 0.5f };
    h.kx = kF; h.fx = [=] (juce::Point<float> p) { return ax.f (p.x); };
    // the height is measured from the input curve at the frequency the dot will really have (the
    // parameter stops at its range ends although the mouse goes on)
    const auto& fd = sonoveil::fx::info (type).params[(size_t) juce::jmax (0, kF)];
    const float fLo = fd.minValue, fHi = fd.maxValue;
    h.ky = kA; h.fy = [=] (juce::Point<float> p) { return (baseY (juce::jlimit (fLo, fHi, ax.f (p.x))) - p.y) / (lift * 0.5f) * 100.0f; };
    handles.push_back (h);
    label (g, r.withHeight (14.0f), juce::String (even ? "even" : "odd") + " harmonics added above the frequency (faint: the input)", juce::Justification::centredLeft);
    handle (g, h.pos, 0, juce::String (juce::roundToInt (fc)) + " Hz   " + juce::String (juce::roundToInt (amount * 100.0f)) + " %");
}

// ---------------------------------------------------------------------------- Bit Crusher
void FxViz::paintBitCrusher (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float bits = get (key ("bits")), ds = juce::jmax (1.0f, get (key ("downsample")));
    const float mid = r.getCentreY(), amp = r.getHeight() * 0.42f;
    const float cycles = 2.0f, samplesPerCycle = 48.0f; // the drawn wave: 48 samples a cycle before the crusher
    const float levels = std::pow (2.0f, juce::jlimit (1.0f, 24.0f, bits) - 1.0f);
    juce::Path smooth = curvePath (r, 200, [&] (float x) { return mid - amp * std::sin (juce::MathConstants<float>::twoPi * cycles * (x - r.getX()) / r.getWidth()); });
    g.setColour (col::text.withAlpha (0.3f));
    g.strokePath (smooth, juce::PathStrokeType (1.4f));
    juce::Path crushed;
    const int total = (int) (cycles * samplesPerCycle);
    float held = 0.0f;
    for (int i = 0; i <= total; ++i)
    {
        if (i % juce::jmax (1, juce::roundToInt (ds)) == 0)
        {
            const float s = std::sin (juce::MathConstants<float>::twoPi * (float) i / samplesPerCycle);
            held = std::round (s * levels) / levels;
        }
        const float x0 = r.getX() + r.getWidth() * (float) i / (float) total, x1 = r.getX() + r.getWidth() * (float) (i + 1) / (float) total;
        const float y = mid - amp * held;
        if (i == 0) crushed.startNewSubPath (x0, y); else crushed.lineTo (x0, y);
        crushed.lineTo (juce::jmin (r.getRight(), x1), y);
    }
    g.setColour (tok.accent);
    g.strokePath (crushed, juce::PathStrokeType (2.2f));
    label (g, r.withHeight (14.0f), juce::String (juce::roundToInt (bits)) + " bit (steps up / down)   1/" + juce::String (juce::roundToInt (ds)) + " rate (steps across)   faint: the input",
           juce::Justification::centredLeft);
}

// ---------------------------------------------------------------------------- Lo-Fi
void FxViz::paintLofi (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float tone = get (key ("tone")), wobble = get (key ("wobble")) / 100.0f, noise = get (key ("noise")) / 100.0f, crackle = get (key ("crackle")) / 100.0f;
    const float mid = r.getCentreY(), amp = r.getHeight() * 0.32f;
    const float soft = juce::jlimit (0.0f, 1.0f, 1.0f - std::log (tone / 2000.0f) / std::log (10.0f)); // darker tone = rounder wave
    juce::Random rnd (5);
    const int n = juce::jmax (200, (int) r.getWidth());
    juce::Path wave;
    for (int i = 0; i <= n; ++i)
    {
        const float u = (float) i / (float) n;
        const float ph = juce::MathConstants<float>::twoPi * (3.0f * u + wobble * 0.25f * std::sin (juce::MathConstants<float>::twoPi * 0.7f * u));
        const float bright = std::sin (ph) + 0.12f * (1.0f - soft) * std::sin (5.0f * ph); // a brighter tone keeps more edge
        const float y = mid - amp * bright / (1.0f + 0.12f * (1.0f - soft)) - amp * 0.18f * noise * (rnd.nextFloat() * 2.0f - 1.0f);
        if (i == 0) wave.startNewSubPath (r.getX(), y); else wave.lineTo (r.getX() + r.getWidth() * u, y);
    }
    g.setColour (tok.accent);
    g.strokePath (wave, juce::PathStrokeType (2.0f));
    // crackle: short clicks
    g.setColour (col::text.withAlpha (0.8f));
    const int clicks = juce::roundToInt (crackle * 14.0f);
    for (int i = 0; i < clicks; ++i)
    {
        const float x = r.getX() + r.getWidth() * rnd.nextFloat(), h = amp * (0.3f + 0.7f * rnd.nextFloat());
        g.drawLine (x, mid - h, x, mid + h * 0.6f, 1.2f);
    }
    label (g, r.withHeight (14.0f), "Tone " + juce::String (juce::roundToInt (tone)) + " Hz   wobble " + juce::String (juce::roundToInt (wobble * 100.0f)) + " %   hiss and crackle follow the input",
           juce::Justification::centredLeft);
}

// ---------------------------------------------------------------------------- Resonator / Comb / Formant
void FxViz::paintResonant (juce::Graphics& g, juce::Rectangle<float> r)
{
    using T = fxr::Type;
    const T t = (T) type;
    // Comb: a linear axis (its peaks are evenly spaced); the others: logarithmic
    const LogAxis logAx { r, 20.0f, 20000.0f };
    // (a round span that stays put while a dot is dragged and changes only when the peaks no longer
    // read well in it: a span that followed the frequency would keep the first peak in one place)
    float linMax = 0.0f;
    if (t == T::combFilter)
    {
        const float fc = get (key ("frequency"));
        if (axisSpan <= 0.0f || (dragging < 0 && (fc * 3.0f > axisSpan || fc * 30.0f < axisSpan)))
        {
            axisSpan = 20000.0f;
            for (float span : { 250.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f })
                if (span >= fc * 10.0f) { axisSpan = span; break; }
        }
        linMax = axisSpan;
    }
    struct Axis
    {
        LogAxis log; // by value: the drag handles keep a copy after paint() returns
        juce::Rectangle<float> r;
        float linMax;
        float x (float f) const { return linMax > 0.0f ? r.getX() + r.getWidth() * f / linMax : log.x (f); }
        float f (float px) const { return linMax > 0.0f ? juce::jmax (1.0f, (px - r.getX()) / r.getWidth() * linMax) : log.f (px); }
    };
    const Axis ax { logAx, r, linMax };
    if (linMax > 0.0f)
    {
        const float step = linMax > 8000.0f ? 2000.0f : linMax > 3000.0f ? 1000.0f : linMax > 1200.0f ? 500.0f : 100.0f;
        for (float f = step; f < linMax; f += step)
        {
            g.setColour (col::outline.withAlpha (0.18f));
            g.drawVerticalLine (juce::roundToInt (ax.x (f)), r.getY(), r.getBottom());
            label (g, { ax.x (f) + 3.0f, r.getBottom() - 12.0f, 50.0f, 12.0f }, f >= 1000.0f ? juce::String (f / 1000.0f, 1) + "k" : juce::String ((int) f), juce::Justification::centredLeft, 0.6f);
        }
    }
    else
        logAx.grid (g);
    const float top = 12.0f, bottom = -36.0f;
    auto yOf = [r, top, bottom] (float db) { return r.getY() + 16.0f + (r.getHeight() - 16.0f) * juce::jlimit (0.0f, 1.0f, (top - db) / (top - bottom)); };
    std::function<double (double)> magnitude;
    juce::String text;
    if (t == T::resonator)
    {
        static const char* const notes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        constexpr float ratios[3][4] = { { 1.0f, 2.0f, 3.0f, 4.0f }, { 1.0f, 2.0f, 4.0f, 8.0f }, { 1.0f, 1.5f, 2.0f, 3.0f } };
        const int note = juce::jlimit (0, 11, juce::roundToInt (get (key ("note")))), octave = juce::jlimit (0, 5, juce::roundToInt (get (key ("octave"))));
        const int structure = juce::jlimit (0, 2, juce::roundToInt (get (key ("structure"))));
        const double t60 = juce::jlimit (0.05, 5.0, (double) get (key ("decay")));
        const float brightness = 0.25f + 0.75f * juce::jlimit (0.0f, 1.0f, get (key ("brightness")) / 100.0f);
        const double f0 = 440.0 * std::exp2 ((note + 12 * (octave + 2) - 69) / 12.0);
        std::array<fxu::Biquad, 4> bands;
        std::array<float, 4> weight {};
        float sum = 0.0f;
        for (int k = 0; k < 4; ++k)
        {
            const double f = std::min (f0 * ratios[structure][k], 0.45 * uiRate);
            bands[(size_t) k].bandPass (uiRate, f, std::clamp (juce::MathConstants<double>::pi * f * t60 / std::log (1000.0), 0.7, 2000.0));
            weight[(size_t) k] = std::pow (brightness, (float) k);
            sum += weight[(size_t) k];
        }
        for (auto& w : weight) w *= 2.0f / sum;
        magnitude = [bands, weight] (double f) {
            std::complex<double> h;
            for (int k = 0; k < 4; ++k) h += (double) weight[(size_t) k] * response (bands[(size_t) k], f);
            return std::abs (h);
        };
        static const char* const structures[] = { "harmonics 1-4", "octaves", "fifths" };
        text = juce::String (notes[note]) + juce::String (octave + 1) + "  (" + juce::String (juce::roundToInt (f0)) + " Hz)   " + structures[structure]
               + "   ring " + juce::String (t60, 2) + " s";
    }
    else if (t == T::combFilter)
    {
        const int kF = key ("frequency"), kFb = key ("feedback");
        const double fc = get (kF), fb = juce::jlimit (-0.95, 0.95, (double) get (kFb) / 100.0);
        const double lp = 1.0 - 0.9 * juce::jlimit (0.0, 1.0, (double) get (key ("damping")) / 100.0);
        magnitude = [=] (double f) { // y = x + fb * damp(y delayed by 1 / fc); damp = one-pole low-pass
            const auto z = std::polar (1.0, -2.0 * juce::MathConstants<double>::pi * f / uiRate);
            const auto damp = lp / (1.0 - (1.0 - lp) * z);
            const auto delay = std::polar (1.0, -2.0 * juce::MathConstants<double>::pi * f / fc);
            return std::sqrt (1.0 - fb * fb) / std::abs (1.0 - fb * damp * delay);
        };
        const float peakF = (float) (fb >= 0.0 ? fc : fc * 0.5);
        Handle h;
        h.pos = { ax.x (peakF), yOf (dbOf (magnitude (peakF))) };
        h.kx = kF; h.fx = [=] (juce::Point<float> p) { return ax.f (p.x) * (fb >= 0.0 ? 1.0f : 2.0f); };
        handles.push_back (h);
        text = "peaks every " + juce::String (juce::roundToInt (fc)) + " Hz" + (fb < 0.0 ? " (odd multiples of half: hollow)" : "") + "   feedback " + juce::String (juce::roundToInt (fb * 100.0)) + " %";
    }
    else // Formant
    {
        constexpr float formants[5][3] = { { 800, 1150, 2900 }, { 400, 1600, 2700 }, { 300, 2100, 2950 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
        constexpr float gains[3] = { 1.0f, 0.56f, 0.32f };
        const int kV = key ("vowel"), kS = key ("shift");
        const float vowel = get (kV);
        const float pos = juce::jlimit (0.0f, 1.0f, vowel / 100.0f) * 4.0f;
        const int a = juce::jmin (3, (int) pos);
        const float tt = pos - (float) a, shift = std::exp2 (juce::jlimit (-12.0f, 12.0f, get (kS)) / 12.0f);
        const double q = 4.0 + 16.0 * juce::jlimit (0.0, 1.0, (double) get (key ("resonance")) / 100.0);
        std::array<fxu::Biquad, 3> bands;
        for (int k = 0; k < 3; ++k) bands[(size_t) k].bandPass (uiRate, (formants[a][k] * (1.0f - tt) + formants[a + 1][k] * tt) * shift, q);
        double peak = 1.0e-6;
        auto raw = [bands] (double f) {
            std::complex<double> h;
            for (int k = 0; k < 3; ++k) h += (double) gains[k] * response (bands[(size_t) k], f);
            return std::abs (h);
        };
        for (int i = 0; i < 200; ++i) peak = std::max (peak, raw (100.0 * std::pow (80.0, i / 199.0)));
        magnitude = [raw, peak] (double f) { return raw (f) / peak * 2.0; }; // the unit matches the level
        // the vowel strip on top: drag along it
        const auto strip = r.withHeight (14.0f).reduced (r.getWidth() * 0.25f, 0.0f);
        static const char* const vowels[] = { "A", "E", "I", "O", "U" };
        for (int i = 0; i < 5; ++i)
        {
            const float x = strip.getX() + strip.getWidth() * (float) i / 4.0f;
            label (g, { x - 10.0f, strip.getY(), 20.0f, 14.0f }, vowels[i], juce::Justification::centred, std::abs (pos - (float) i) < 0.5f ? 1.0f : 0.5f);
        }
        g.setColour (col::outline.withAlpha (0.4f));
        g.drawHorizontalLine (juce::roundToInt (strip.getBottom() + 2.0f), strip.getX(), strip.getRight());
        Handle h;
        h.pos = { strip.getX() + strip.getWidth() * pos / 4.0f, strip.getBottom() + 2.0f };
        h.kx = kV; h.fx = [=] (juce::Point<float> p) { return (p.x - strip.getX()) / strip.getWidth() * 100.0f; };
        handles.push_back (h);
        const float f1 = (formants[a][0] * (1.0f - tt) + formants[a + 1][0] * tt) * shift;
        Handle s;
        s.pos = { ax.x (f1), yOf (dbOf (magnitude (f1))) };
        const float f1Unshifted = f1 / shift;
        s.kx = kS; s.fx = [=] (juce::Point<float> p) { return 12.0f * std::log2 (ax.f (p.x) / f1Unshifted); };
        handles.push_back (s);
        text = {};
    }
    juce::Path curve = curvePath (r, juce::jmax (200, (int) r.getWidth()), [&] (float x) { return yOf (dbOf (magnitude (ax.f (x)))); });
    strokeCurve (g, curve, tok.accent, r.getBottom(), r);
    g.setColour (col::outline.withAlpha (0.4f));
    g.drawHorizontalLine (juce::roundToInt (yOf (0.0f)), r.getX(), r.getRight());
    if (text.isNotEmpty()) label (g, r.withHeight (14.0f), text, juce::Justification::centredLeft);
    for (size_t i = 0; i < handles.size(); ++i)
        handle (g, handles[i].pos, (int) i, t == T::formantFilter ? (i == 0 ? juce::String() : juce::String ("Shift")) : juce::String());
}

// ---------------------------------------------------------------------------- Spectral Blur
void FxViz::paintBlur (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float blur = get (key ("blur")) / 100.0f, time = get (key ("time")) / 100.0f, diffuse = get (key ("diffuse")) / 100.0f;
    const LogAxis ax { r, 50.0f, 16000.0f };
    ax.grid (g);
    const float base = r.getBottom() - 14.0f, height = r.getHeight() - 34.0f;
    // the input: a few sharp partials; the output: the same smeared across frequency (Blur) and time
    auto sharp = [] (float oct) {
        float s = 0.0f;
        for (int n = 1; n <= 24; ++n)
        {
            const float d = oct - std::log2 (220.0f * (float) n / 50.0f);
            s += std::exp (-d * d / (2.0f * 0.012f * 0.012f)) / std::sqrt ((float) n);
        }
        return juce::jmin (1.0f, s);
    };
    const float sigma = 0.02f + 0.6f * blur;
    auto blurred = [&] (float oct) {
        float s = 0.0f, w = 0.0f;
        for (int i = -20; i <= 20; ++i)
        {
            const float d = (float) i / 20.0f * 3.0f * sigma, k = std::exp (-d * d / (2.0f * sigma * sigma));
            s += k * sharp (oct + d);
            w += k;
        }
        return juce::jmin (1.0f, s / w * (1.0f + 6.0f * blur));
    };
    const float octs = std::log2 (16000.0f / 50.0f);
    auto octOf = [&] (float x) { return (x - r.getX()) / r.getWidth() * octs; };
    juce::Path in = curvePath (r, 400, [&] (float x) { return base - height * sharp (octOf (x)); });
    g.setColour (col::text.withAlpha (0.35f));
    g.strokePath (in, juce::PathStrokeType (1.2f));
    juce::Random rnd (3);
    for (int layer = 3; layer >= 0; --layer) // later frames (time smear), fainter and lower
    {
        if (layer > 0 && time < 0.05f) continue;
        const float drop = (float) layer * 12.0f * time, fade = layer == 0 ? 1.0f : 0.5f * time / (float) layer;
        juce::Path out = curvePath (r, 200, [&] (float x) {
            return base + drop - height * blurred (octOf (x)) * (1.0f - 0.18f * (float) layer) * (1.0f + 0.12f * diffuse * (rnd.nextFloat() - 0.5f));
        });
        strokeCurve (g, out, tok.accent.withAlpha (juce::jmin (1.0f, fade)), base + drop, r, layer == 0 ? 0.16f : 0.0f, layer == 0 ? 2.2f : 1.2f);
    }
    label (g, r.withHeight (14.0f), "Blur " + juce::String (juce::roundToInt (blur * 100.0f)) + " % (smeared across pitch)   Time " + juce::String (juce::roundToInt (time * 100.0f))
           + " % (lingering)   faint: the input", juce::Justification::centredLeft);
}

// ---------------------------------------------------------------------------- Transient Shaper
void FxViz::paintTransient (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kA = key ("attack"), kS = key ("sustain"), kSp = key ("speed");
    std::array<float, 8> v {};
    for (int k = 0; k < 3; ++k) v[(size_t) k] = get (k);
    const double seconds = 0.5;
    const int cols = juce::jmax (60, (int) r.getWidth() / 2);
    auto hit = [] (double t) { // a plucked note: quick attack, a long fall
        const double env = t < 0.04 ? 0.0 : std::min (1.0, (t - 0.04) / 0.002) * (0.25 + 0.75 * std::exp (-(t - 0.04) / 0.05)) * std::exp (-(t - 0.04) / 0.6);
        return (float) (env * std::sin (2.0 * juce::MathConstants<double>::pi * 1500.0 * t));
    };
    const auto& out = cachedRun (runKey, runOut, fxr::Type::transientShaper, v, seconds, 16000.0, cols, hit);
    std::vector<float> in ((size_t) cols, 0.0f);
    for (int i = 0; i < 16000 * (int) (seconds * 1000) / 1000; ++i)
    {
        const double t = (double) i / 16000.0;
        auto& c = in[(size_t) juce::jlimit (0, cols - 1, (int) (t / seconds * cols))];
        c = std::max (c, std::abs (hit (t)));
    }
    float peak = 1.0e-4f; // in dB: the input's peak at 3/4 of the height, 12 dB of room above it for a boosted attack
    for (float x : in) peak = std::max (peak, x);
    auto level = [peak] (float e) { return juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (std::max (1.0e-6f, e) / peak) + 36.0f) / 48.0f); };
    const float base = r.getBottom() - 4.0f, h = r.getHeight() - 22.0f;
    auto xOf = [&] (int i) { return r.getX() + r.getWidth() * (float) i / (float) (cols - 1); };
    auto pathOf = [&] (const std::vector<float>& e) {
        juce::Path p;
        for (int i = 0; i < cols; ++i) { const juce::Point<float> pt (xOf (i), base - h * level (e[(size_t) i])); if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt); }
        return p;
    };
    g.setColour (col::text.withAlpha (0.35f));
    g.strokePath (pathOf (in), juce::PathStrokeType (1.4f));
    strokeCurve (g, pathOf (out), tok.accent, base, r);
    // handles: the attack (at the peak) and the sustain (on the tail); up = more
    int peakCol = 0;
    for (int i = 0; i < cols; ++i) if (out[(size_t) i] > out[(size_t) peakCol]) peakCol = i;
    const int tailCol = (int) ((float) cols * 0.6f);
    Handle a;
    a.pos = { xOf (peakCol), base - h * level (out[(size_t) peakCol]) };
    a.ky = kA; a.perPixelY = -200.0f / 160.0f;
    handles.push_back (a);
    Handle s;
    s.pos = { xOf (tailCol), base - h * level (out[(size_t) tailCol]) };
    s.ky = kS; s.perPixelY = -200.0f / 160.0f;
    handles.push_back (s);
    label (g, r.withHeight (14.0f), "a plucked note through it (faint: unchanged)   speed " + juce::String (juce::roundToInt (get (kSp))) + " ms   drag the dots up / down",
           juce::Justification::centredLeft);
    handle (g, a.pos, 0, "Attack " + juce::String (juce::roundToInt (get (kA))) + " %");
    handle (g, s.pos, 1, "Sustain " + juce::String (juce::roundToInt (get (kS))) + " %");
}

// ---------------------------------------------------------------------------- Trance Gate / Volume Shaper
void FxViz::paintPattern (juce::Graphics& g, juce::Rectangle<float> r)
{
    std::array<float, 8> v {};
    for (int k = 0; k < 5; ++k) v[(size_t) k] = get (k);
    const int steps = juce::jlimit (1, fxr::maxPatternSteps, juce::roundToInt (v[1]));
    const double stepBeats = fxr::patternStepBeats (juce::roundToInt (v[0])), bpm = 120.0;
    const double cycle = steps * stepBeats * 60.0 / bpm;
    fxr::Pattern pattern;
    if (patternSource) { pattern.custom = true; pattern.steps = patternSource(); }
    const int cols = juce::jmax (80, (int) r.getWidth());
    const auto& out = cachedRun (runKey, runOut, (fxr::Type) type, v, cycle, 4000.0, cols, [] (double) { return 1.0f; }, &pattern, bpm, cycle);
    const float base = r.getBottom() - 4.0f, h = r.getHeight() - 22.0f;
    for (int k = 0; k <= steps; ++k)
    {
        const float x = r.getX() + r.getWidth() * (float) k / (float) steps;
        g.setColour (col::outline.withAlpha (k % 4 == 0 ? 0.35f : 0.12f));
        g.drawVerticalLine (juce::roundToInt (x), r.getY() + 16.0f, base);
    }
    juce::Path p;
    for (int i = 0; i < cols; ++i)
    {
        const juce::Point<float> pt (r.getX() + r.getWidth() * (float) i / (float) (cols - 1), base - h * juce::jlimit (0.0f, 1.0f, out[(size_t) i]));
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    strokeCurve (g, p, tok.accent, base, r, 0.25f);
    label (g, r.withHeight (14.0f), "the level over one cycle (" + juce::String (steps) + " steps)   draw the steps below; Depth, Gate Length / Curve and Smoothing shape it",
           juce::Justification::centredLeft);
}

// ---------------------------------------------------------------------------- Sidechain Ducker
void FxViz::paintDucker (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kD = key ("depth"), kR = key ("release"), kSrc = key ("source");
    std::array<float, 8> v {};
    for (int k = 0; k < 6; ++k) v[(size_t) k] = get (k);
    v[0] = 2.0f; // drawn with the internal beat (the external one follows the sidechain the same way)
    const double bpm = 120.0, rateBeats = fxr::duckRateBeats (juce::roundToInt (v[5])), seconds = 4.0 * 60.0 / bpm * 2.0; // two bars
    const int cols = juce::jmax (80, (int) r.getWidth());
    const auto& out = cachedRun (runKey, runOut, fxr::Type::sidechainDucker, v, seconds, 8000.0, cols, [] (double) { return 1.0f; }, nullptr, bpm, 0.0);
    const float top = r.getY() + 18.0f, base = r.getBottom() - 4.0f, h = base - top;
    const double divSeconds = rateBeats * 60.0 / bpm;
    for (double t = 0.0; t < seconds; t += divSeconds)
    {
        const float x = r.getX() + r.getWidth() * (float) (t / seconds);
        g.setColour (col::outline.withAlpha (0.3f));
        g.drawVerticalLine (juce::roundToInt (x), top, base);
        g.setColour (tok.accentPartner.withAlpha (0.8f));
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ x, top - 4.0f }));
    }
    juce::Path p;
    for (int i = 0; i < cols; ++i)
    {
        const juce::Point<float> pt (r.getX() + r.getWidth() * (float) i / (float) (cols - 1), base - h * juce::jlimit (0.0f, 1.0f, out[(size_t) i]));
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    strokeCurve (g, p, tok.accent, base, r, 0.22f);
    // handles in the second division: the dip (depth) and the recovery (release)
    const float att = v[2] / 1000.0f, rel = v[3] / 1000.0f, depth = v[1] / 100.0f;
    const double t0 = divSeconds;
    auto xOfT = [r, seconds] (double t) { return r.getX() + r.getWidth() * (float) (t / seconds); };
    auto tOfX = [r, seconds] (float x) { return (double) (x - r.getX()) / r.getWidth() * seconds; };
    Handle d;
    d.pos = { (float) xOfT (t0 + att), top + h * depth };
    d.ky = kD; d.fy = [=] (juce::Point<float> m) { return (m.y - top) / h * 100.0f; };
    handles.push_back (d);
    Handle rl;
    const double tr = t0 + att + rel / 3.0; // 1 / e of the dip left
    rl.pos = { (float) xOfT (tr), top + h * depth * (float) std::exp (-1.0) };
    rl.kx = kR; rl.fx = [=] (juce::Point<float> m) { return (float) juce::jmax (0.01, (tOfX (m.x) - t0 - att) * 3.0) * 1000.0f; };
    handles.push_back (rl);
    const int src = juce::roundToInt (get (kSrc));
    label (g, r.withHeight (14.0f).withTrimmedLeft (4.0f),
           juce::String (src == 1 ? "follows the sidechain input (drawn on the beat)" : src == 0 ? "the sidechain if there is one, otherwise the beat" : "on the beat")
               + "   attack " + juce::String (att * 1000.0f, 1) + " ms",
           juce::Justification::centredRight);
    handle (g, d.pos, 0, "Depth " + juce::String (juce::roundToInt (depth * 100.0f)) + " %");
    handle (g, rl.pos, 1, "Release " + juce::String (juce::roundToInt (rel * 1000.0f)) + " ms");
}

// ---------------------------------------------------------------------------- Envelope Filter
void FxViz::paintEnvFilter (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kT = key ("type"), kC = key ("cutoff"), kRange = key ("range"), kRes = key ("resonance");
    const int mode = juce::jlimit (0, 2, juce::roundToInt (get (kT)));
    const float base = get (kC), range = juce::jlimit (-1.0f, 1.0f, get (kRange) / 100.0f) * 5.0f;
    const float k = 2.0f * (1.0f - 0.95f * juce::jlimit (0.0f, 1.0f, get (kRes) / 100.0f));
    const float peakF = juce::jlimit (20.0f, 20000.0f, base * std::exp2 (range));
    const LogAxis ax { r };
    ax.grid (g);
    const DbAxis dy { r.withTrimmedTop (14.0f), 24.0f };
    auto svf = [mode, k] (float f, float fc) { // the state-variable filter's analogue response
        const std::complex<double> s (0.0, f / fc);
        const auto den = 1.0 + (double) k * s + s * s;
        const auto h = mode == 0 ? 1.0 / den : mode == 1 ? (double) k * s / den : s * s / den;
        return dbOf (std::abs (h));
    };
    juce::Path rest = curvePath (r, 240, [&] (float x) { return dy.y (svf (ax.f (x), base) + 12.0f); });
    juce::Path open = curvePath (r, 240, [&] (float x) { return dy.y (svf (ax.f (x), peakF) + 12.0f); });
    g.setColour (tok.accentPartner.withAlpha (0.55f));
    juce::Path dashed;
    const float dashes[] = { 5.0f, 4.0f };
    juce::PathStrokeType (1.6f).createDashedStroke (dashed, open, dashes, 2);
    g.fillPath (dashed);
    strokeCurve (g, rest, tok.accent, r.getBottom(), r);
    // the sweep: an arrow from the resting cutoff to where a loud input takes it
    const float y = r.getY() + 26.0f;
    g.setColour (col::text.withAlpha (0.6f));
    juce::Path arrow;
    arrow.addArrow ({ ax.x (base), y, ax.x (peakF), y }, 1.6f, 9.0f, 9.0f);
    if (std::abs (ax.x (peakF) - ax.x (base)) > 10.0f) g.fillPath (arrow);
    Handle a;
    a.pos = { ax.x (base), dy.y (svf (base, base) + 12.0f) };
    a.kx = kC; a.fx = [=] (juce::Point<float> p) { return ax.f (p.x); };
    handles.push_back (a);
    Handle b;
    b.pos = { ax.x (peakF), y };
    b.kx = kRange; b.fx = [=] (juce::Point<float> p) { return std::log2 (ax.f (p.x) / base) / 5.0f * 100.0f; };
    handles.push_back (b);
    static const char* const modes[] = { "low pass", "band pass", "high pass" };
    label (g, r.withHeight (14.0f), juce::String (modes[mode]) + "   solid: quiet input   dashed: loud input", juce::Justification::centredLeft);
    handle (g, a.pos, 0, "Cutoff " + juce::String (juce::roundToInt (base)) + " Hz");
    handle (g, b.pos, 1, "Range " + juce::String (juce::roundToInt (range / 5.0f * 100.0f)) + " %");
}

// ---------------------------------------------------------------------------- Mid/Side EQ, Vocal Space
void FxViz::paintMsEq (juce::Graphics& g, juce::Rectangle<float> r)
{
    const LogAxis ax { r };
    ax.grid (g);
    const DbAxis dy { r, 15.0f };
    g.setColour (col::outline.withAlpha (0.5f));
    g.drawHorizontalLine (juce::roundToInt (dy.y (0.0f)), r.getX(), r.getRight());
    if ((fxr::Type) type == fxr::Type::vocalSpace)
    {
        const int kA = key ("amount"), kC = key ("center"), kW = key ("width"), kF = key ("focus");
        const float amount = get (kA), center = get (kC);
        const double octaves = juce::jlimit (0.5, 3.0, (double) get (kW)), span = std::pow (2.0, octaves), q = std::sqrt (span) / (span - 1.0);
        fxu::Biquad b;
        b.peak (uiRate, center, q, std::min (0.0f, amount));
        juce::Path c = curvePath (r, 240, [&] (float x) { return dy.y (dbOf (std::abs (response (b, ax.f (x))))); });
        strokeCurve (g, c, tok.accent, dy.y (0.0f), r);
        Handle h;
        h.pos = { ax.x (center), dy.y (amount) };
        h.kx = kC; h.fx = [=] (juce::Point<float> p) { return ax.f (p.x); };
        h.ky = kA; h.fy = [=] (juce::Point<float> p) { return dy.db (p.y); };
        handles.push_back (h);
        static const char* const focus[] = { "on everything", "on the centre (Mid)", "on the sides (Side)" };
        label (g, r.withHeight (14.0f), "room for a voice: a dip " + juce::String (focus[juce::jlimit (0, 2, juce::roundToInt (get (kF)))]) + ", " + juce::String (octaves, 1) + " octaves wide",
               juce::Justification::centredLeft);
        handle (g, h.pos, 0, juce::String (juce::roundToInt (center)) + " Hz  " + juce::String (amount, 1) + " dB");
        return;
    }
    const int kLf = key ("lowFreq"), kMl = key ("midLow"), kSl = key ("sideLow"), kHf = key ("highFreq"), kMh = key ("midHigh"), kSh = key ("sideHigh");
    const int kCut = key ("sideLowCut"), kSg = key ("sideGain");
    const float lf = get (kLf), hf = get (kHf), cut = get (kCut), sideGain = get (kSg);
    fxu::Biquad ml, mh, sl, sh, hp;
    ml.shelf (false, uiRate, lf, get (kMl));
    mh.shelf (true, uiRate, hf, get (kMh));
    sl.shelf (false, uiRate, lf, get (kSl));
    sh.shelf (true, uiRate, hf, get (kSh));
    hp.highPass (uiRate, cut);
    auto midDb = [&] (float f) { return dbOf (std::abs (response (ml, f) * response (mh, f))); };
    auto sideDb = [&] (float f) {
        auto h = response (sl, f) * response (sh, f);
        if (cut > 10.5f) h *= response (hp, f);
        return dbOf (std::abs (h)) + sideGain;
    };
    juce::Path side = curvePath (r, 240, [&] (float x) { return dy.y (sideDb (ax.f (x))); });
    juce::Path mid = curvePath (r, 240, [&] (float x) { return dy.y (midDb (ax.f (x))); });
    strokeCurve (g, side, tok.accentPartner, dy.y (0.0f), r, 0.1f);
    strokeCurve (g, mid, tok.accent, dy.y (0.0f), r, 0.12f);
    // gain dots near the ends, where the shelves have reached their gain (the dot sits on its curve and
    // follows the mouse); the two shelf frequencies as dots on the 0 dB line
    auto gainDot = [&] (float at, int kg, float db, bool onSide) {
        Handle h;
        h.pos = { ax.x (at), dy.y (db) };
        h.ky = kg; h.fy = [=] (juce::Point<float> p) { return dy.db (p.y) - (onSide ? sideGain : 0.0f); };
        handles.push_back (h);
    };
    gainDot (24.0f, kMl, midDb (24.0f), false);
    gainDot (17000.0f, kMh, midDb (17000.0f), false);
    gainDot (70.0f, kSl, sideDb (70.0f), true);
    gainDot (6500.0f, kSh, sideDb (6500.0f), true);
    for (const auto& [kf, f] : { std::pair<int, float> { kLf, lf }, { kHf, hf } })
    {
        Handle h;
        h.pos = { ax.x (f), dy.y (0.0f) };
        h.kx = kf; h.fx = [=] (juce::Point<float> p) { return ax.f (p.x); };
        handles.push_back (h);
    }
    label (g, r.withHeight (14.0f), "Mid (centre)", juce::Justification::centredLeft);
    g.setColour (tok.accentPartner);
    g.setFont (font (10.5f));
    g.drawText ("Side (edges)" + (cut > 10.5f ? "  low cut " + juce::String (juce::roundToInt (cut)) + " Hz" : juce::String()), r.withHeight (14.0f).withTrimmedLeft (90.0f), juce::Justification::centredLeft);
    static const char* const names[] = { "Mid", "Mid", "Side", "Side", "Low Freq", "High Freq" };
    for (size_t i = 0; i < handles.size(); ++i) handle (g, handles[i].pos, (int) i, names[i]);
}

// ---------------------------------------------------------------------------- Depth Designer
void FxViz::paintDepth (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kD = key ("distance"), kS = key ("size"), kDamp = key ("damping"), kR = key ("reflections");
    const float d = juce::jlimit (-100.0f, 100.0f, get (kD)) / 100.0f, size = get (kS) / 100.0f, damping = get (kDamp) / 100.0f, refl = get (kR) / 100.0f;
    // a floor in perspective: near at the bottom, far towards the horizon
    const float horizon = r.getY() + r.getHeight() * 0.18f, floor = r.getBottom() - 6.0f, cx = r.getCentreX();
    auto yOfD = [horizon, floor] (float dist) { return floor - (floor - horizon) * (0.12f + 0.8f * (dist + 1.0f) * 0.5f); };
    auto dOfY = [horizon, floor] (float y) { return ((floor - y) / (floor - horizon) - 0.12f) / 0.8f * 200.0f - 100.0f; };
    for (int i = 0; i <= 6; ++i)
    {
        const float u = (float) i / 6.0f, y = horizon + (floor - horizon) * u * u;
        g.setColour (col::outline.withAlpha (0.12f + 0.25f * u));
        g.drawHorizontalLine (juce::roundToInt (y), cx - r.getWidth() * (0.12f + 0.38f * u), cx + r.getWidth() * (0.12f + 0.38f * u));
    }
    for (int i = -4; i <= 4; ++i)
    {
        g.setColour (col::outline.withAlpha (0.15f));
        g.drawLine (cx + (float) i * r.getWidth() * 0.03f, horizon, cx + (float) i * r.getWidth() * 0.125f, floor, 1.0f);
    }
    // the listener
    g.setColour (col::text.withAlpha (0.7f));
    g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ cx, floor - 2.0f }));
    // reflections: dots on the walls of a room of Size, brighter with Reflections and distance
    const float far = juce::jmax (0.0f, d);
    juce::Random rnd (17);
    for (int i = 0; i < 14; ++i)
    {
        const float side = i % 2 == 0 ? -1.0f : 1.0f, u = rnd.nextFloat();
        const float x = cx + side * r.getWidth() * (0.18f + 0.25f * size) * (0.5f + 0.5f * u), y = horizon + (floor - horizon) * (0.2f + 0.6f * rnd.nextFloat());
        g.setColour (tok.accentPartner.withAlpha (0.08f + 0.6f * refl * far));
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ x, y }));
    }
    // the sound: smaller, dimmer and hazier (Damping) as it moves away
    const juce::Point<float> at (cx, yOfD (d));
    const float radius = 26.0f - 14.0f * (d + 1.0f) * 0.5f;
    const float haze = 0.3f + 0.7f * far * damping;
    g.setGradientFill (juce::ColourGradient (tok.accent.withAlpha (0.5f), at, tok.accent.withAlpha (0.0f), at.translated (radius * (1.5f + 2.0f * haze), 0.0f), true));
    g.fillEllipse (juce::Rectangle<float> (radius * (3.0f + 4.0f * haze), radius * (3.0f + 4.0f * haze)).withCentre (at));
    g.setColour (tok.accent.interpolatedWith (col::text, 0.3f * (1.0f - far)).withAlpha (1.0f - 0.45f * far));
    g.fillEllipse (juce::Rectangle<float> (radius, radius).withCentre (at));
    Handle h;
    h.pos = at;
    h.ky = kD; h.fy = [=] (juce::Point<float> p) { return dOfY (p.y); };
    handles.push_back (h);
    label (g, r.withHeight (14.0f), "drag the sound nearer or farther (farther: darker, quieter, narrower, with reflections)", juce::Justification::centredLeft);
    label (g, { cx + 10.0f, floor - 14.0f, 80.0f, 12.0f }, "you", juce::Justification::centredLeft, 0.6f);
    handle (g, at, 0, d < -0.02f ? "closer " + juce::String (juce::roundToInt (-d * 100.0f)) + " %" : d > 0.02f ? "farther " + juce::String (juce::roundToInt (d * 100.0f)) + " %" : "as it is");
}

// ---------------------------------------------------------------------------- Multi Tap Delay
void FxViz::paintMultiTap (juce::Graphics& g, juce::Rectangle<float> r)
{
    std::array<int, 2> kt { key ("tap1Time"), key ("tap2Time") }, kl { key ("tap1Level"), key ("tap2Level") }, kp { key ("tap1Pan"), key ("tap2Pan") };
    const float fb = juce::jlimit (0.0f, 0.9f, get (key ("feedback")) / 100.0f);
    std::array<float, 2> t {}, lv {}, pan {};
    for (int i = 0; i < 2; ++i) { t[(size_t) i] = get (kt[(size_t) i]) / 1000.0f; lv[(size_t) i] = get (kl[(size_t) i]) / 100.0f; pan[(size_t) i] = get (kp[(size_t) i]) / 100.0f; }
    const float tMax = 2.4f, mid = r.getCentreY(), half = r.getHeight() * 0.40f;
    auto xOf = [r, tMax] (float s) { return r.getX() + r.getWidth() * s / tMax; };
    auto yOf = [mid, half] (float p) { return mid + p * half; }; // L (-100) on top
    g.setColour (col::outline.withAlpha (0.5f));
    g.drawHorizontalLine (juce::roundToInt (mid), r.getX(), r.getRight());
    for (float s = 0.5f; s < tMax; s += 0.5f)
    {
        g.setColour (col::outline.withAlpha (0.18f));
        g.drawVerticalLine (juce::roundToInt (xOf (s)), r.getY(), r.getBottom());
        label (g, { xOf (s) + 3.0f, r.getBottom() - 12.0f, 40.0f, 12.0f }, juce::String (s, 1) + " s", juce::Justification::centredLeft, 0.6f);
    }
    label (g, { r.getX(), r.getY(), 20.0f, 12.0f }, "L", juce::Justification::centredLeft);
    label (g, { r.getX(), r.getBottom() - 12.0f, 20.0f, 12.0f }, "R", juce::Justification::centredLeft);
    g.setColour (col::text.withAlpha (0.7f));
    g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ xOf (0.0f), mid }));
    // the feedback repeats: the taps' sum goes back in, so each repeat comes again at both tap times
    const float fbScaled = fb / juce::jmax (1.0f, lv[0] + lv[1]);
    struct Echo { float time, level; int tap; };
    std::vector<Echo> echoes { { t[0], lv[0], 0 }, { t[1], lv[1], 1 } };
    for (size_t i = 0; i < echoes.size() && echoes.size() < 60; ++i)
        for (int k = 0; k < 2; ++k)
        {
            const Echo e { echoes[i].time + t[(size_t) k], echoes[i].level * fbScaled * lv[(size_t) k], k };
            if (e.level > 0.03f && e.time < tMax) echoes.push_back (e);
        }
    for (size_t i = echoes.size(); i-- > 0;)
    {
        const auto& e = echoes[i];
        const auto c = (e.tap == 0 ? tok.accent : tok.accentPartner).withAlpha (i < 2 ? 1.0f : 0.25f + 0.6f * e.level);
        const juce::Point<float> p (xOf (e.time), yOf (pan[(size_t) e.tap]));
        g.setColour (c.withAlpha (c.getFloatAlpha() * 0.5f));
        g.drawLine (p.x, mid, p.x, p.y, 1.4f);
        const float d = 6.0f + 16.0f * e.level;
        g.setColour (c);
        g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (p));
    }
    for (int i = 0; i < 2; ++i)
    {
        Handle h;
        h.pos = { xOf (t[(size_t) i]), yOf (pan[(size_t) i]) };
        h.kx = kt[(size_t) i]; h.fx = [=] (juce::Point<float> p) { return (p.x - r.getX()) / r.getWidth() * tMax * 1000.0f; };
        h.ky = kp[(size_t) i]; h.fy = [=] (juce::Point<float> p) { return (p.y - mid) / half * 100.0f; };
        handles.push_back (h);
    }
    label (g, r.withHeight (14.0f).withTrimmedLeft (24.0f), "two taps: across = time, up / down = pan, size = level; faint: the feedback repeats", juce::Justification::centredLeft);
    for (int i = 0; i < 2; ++i) handle (g, handles[(size_t) i].pos, i, "Tap " + juce::String (i + 1) + "  " + juce::String (juce::roundToInt (t[(size_t) i] * 1000.0f)) + " ms");
}
} // namespace ui
