#include "UI/FxViz.h"

#include <cmath>

namespace ui
{
namespace fxr = sonoveil::fx;
namespace
{
juce::String jstr (std::string_view s) { return juce::String (std::string (s)); }

void background (juce::Graphics& g, juce::Rectangle<float> b)
{
    g.setColour (col::bg);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (col::outline.withAlpha (0.45f));
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
}

void axisLabel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Justification j)
{
    g.setColour (col::textDim.withAlpha (0.8f));
    g.setFont (font (10.5f));
    g.drawText (text, r, j);
}

juce::String ms (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String (juce::roundToInt (v)) + " ms"; }
float lin (float db) { return std::pow (10.0f, db / 20.0f); }
} // namespace

FxViz::Kind FxViz::kindOf (int t)
{
    using T = fxr::Type;
    auto in = [t] (std::initializer_list<T> types) {
        for (auto x : types) if ((int) x == t) return true;
        return false;
    };
    if (t <= 0) return Kind::none;
    if (in ({ T::hall, T::room, T::plate, T::chamber, T::cathedral, T::darkReverb, T::shimmer, T::cloud, T::reverseReverb, T::freezeReverb })) return Kind::reverb;
    if (in ({ T::stereoDelay, T::pingPongDelay, T::tapeDelay, T::diffusionDelay, T::reverseDelay, T::modulatedDelay })) return Kind::delay;
    if (in ({ T::parametricEq })) return Kind::parametricEq;
    if (in ({ T::tiltEq })) return Kind::tiltEq;
    if (in ({ T::compressor })) return Kind::compressor;
    if (in ({ T::limiter })) return Kind::limiter;
    if (in ({ T::tubeSaturation, T::tapeSaturation, T::softClip, T::waveShaper })) return Kind::saturation;
    if (in ({ T::chorus, T::ensemble, T::flanger, T::phaser, T::tremolo, T::autoPan, T::vibrato, T::rotary, T::dimension })) return Kind::modulation;
    return Kind::special;
}

FxViz::FxViz (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens) : state (apvts), tok (tokens), watcher (*this, apvts) {}

void FxViz::setSlot (int s, int t)
{
    if (dragging >= 0)
    {
        // the slot or its type changed under a drag (a preset load, Undo): close the gesture on the
        // parameters it was opened on, and let go of the dot (it belongs to the old picture)
        for (int k : { grabbed.kx, grabbed.ky })
            if (auto* p = paramOf (k)) p->endChangeGesture();
        dragging = -1;
    }
    slot = s;
    type = t;
    kind = kindOf (t);
    reverbSpan = axisSpan = 0.0f;
    runKey.clear();
    watcher.clear();
    if (slot >= 0)
    {
        for (int k = 0; k < fxr::numSlotParams; ++k) watcher.watch (jstr (fxr::slotParamId (slot, "p" + std::to_string (k + 1))));
        watcher.watch (jstr (fxr::slotParamId (slot, "on")));
    }
    switch (kind)
    {
        case Kind::reverb: setTooltip ("Drag the dots: pre-delay (the gap before the reverb) and decay time (where the tail fades out)."); break;
        case Kind::delay: setTooltip ("The echoes: left channel above, right below. Drag a first echo sideways for its time, up / down for the feedback."); break;
        case Kind::parametricEq: setTooltip ("Drag the low, mid and high points: sideways = frequency, up / down = gain."); break;
        case Kind::tiltEq: setTooltip ("Drag the point: sideways = pivot frequency, up / down = tilt."); break;
        case Kind::compressor: setTooltip ("Input level (across) to output level (up). Drag the dot to set the threshold."); break;
        case Kind::limiter: setTooltip ("Input level (across) to output level (up). Drag the dot to set the ceiling."); break;
        case Kind::special: setTooltip ("Drag the dots on the picture."); break;
        case Kind::none: case Kind::saturation: case Kind::modulation: case Kind::other: setTooltip ({}); break;
    }
    hover = dragging = -1;
    updateTimer();
    repaint();
}

void FxViz::updateTimer()
{
    const bool pattern = type == (int) fxr::Type::tranceGate || type == (int) fxr::Type::volumeShaper;
    // the timer runs for these kinds whether shown or not (a parent's visibility change does not reach
    // this component); timerCallback skips the work while it is not on screen
    if (kind == Kind::modulation) startTimerHz (30);
    else if (pattern) startTimerHz (8); // the step pattern is not a parameter: look for edits
    else stopTimer();
}

void FxViz::visibilityChanged() { updateTimer(); }

void FxViz::timerCallback()
{
    if (! isShowing()) return;
    animation = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    if (kind == Kind::modulation) { repaint(); return; }
    if (patternSource) // repaint only when the pattern changed
    {
        const auto now = patternSource();
        if (now != lastPattern) { lastPattern = now; repaint(); }
    }
}

int FxViz::key (const char* k) const
{
    const auto& ti = fxr::info (type);
    for (int i = 0; i < ti.numParams; ++i)
        if (ti.params[(size_t) i].id == std::string_view (k)) return i;
    return -1;
}

juce::RangedAudioParameter* FxViz::paramOf (int k) const
{
    return slot >= 0 && k >= 0 ? state.getParameter (jstr (fxr::slotParamId (slot, "p" + std::to_string (k + 1)))) : nullptr;
}

float FxViz::get (int k) const
{
    auto* p = paramOf (k);
    return p != nullptr ? fxr::physical ((fxr::Type) type, k, p->convertFrom0to1 (p->getValue())) : 0.0f;
}

void FxViz::set (int k, float physical)
{
    if (auto* p = paramOf (k))
    {
        const auto& d = fxr::info (type).params[(size_t) k];
        const float v = juce::jlimit (d.minValue, d.maxValue, physical);
        p->setValueNotifyingHost (p->convertTo0to1 (fxr::normalised ((fxr::Type) type, k, v)));
    }
}

juce::Rectangle<float> FxViz::plot() const { return getLocalBounds().toFloat().reduced (16.0f, 12.0f).withTrimmedTop (14.0f).withTrimmedBottom (12.0f); }

void FxViz::handle (juce::Graphics& g, juce::Point<float> p, int index, const juce::String& label)
{
    const bool hot = index == hover || index == dragging;
    g.setColour (col::bg);
    g.fillEllipse (juce::Rectangle<float> (13.0f, 13.0f).withCentre (p));
    g.setColour (hot ? col::text : tok.accent);
    g.drawEllipse (juce::Rectangle<float> (hot ? 13.0f : 11.0f, hot ? 13.0f : 11.0f).withCentre (p), 2.2f);
    if (label.isNotEmpty())
    {
        g.setColour (hot ? col::text : col::textDim);
        g.setFont (font (10.5f, true));
        auto box = juce::Rectangle<float> (p.x - 70.0f, p.y - 24.0f, 140.0f, 13.0f);
        const auto inside = getLocalBounds().toFloat().reduced (6.0f);
        box = box.withX (juce::jlimit (inside.getX(), inside.getRight() - box.getWidth(), box.getX())).withY (juce::jmax (inside.getY(), box.getY()));
        g.drawText (label, box, juce::Justification::centred);
    }
}

void FxViz::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    background (g, b);
    handles.clear();
    if (slot < 0 || kind == Kind::none) return;
    const bool on = state.getRawParameterValue (jstr (fxr::slotParamId (slot, "on")))->load() >= 0.5f;
    g.saveState();
    if (! on) g.setOpacity (0.45f);
    const auto r = plot();
    switch (kind)
    {
        case Kind::reverb: paintReverb (g, r); break;
        case Kind::delay: paintDelay (g, r); break;
        case Kind::parametricEq: case Kind::tiltEq: paintEq (g, r); break;
        case Kind::compressor: case Kind::limiter: paintDynamics (g, r); break;
        case Kind::saturation: paintSaturation (g, r); break;
        case Kind::modulation: paintModulation (g, r); break;
        case Kind::special: paintSpecial (g, r); break;
        case Kind::none: case Kind::other: paintOther (g, r); break;
    }
    g.restoreState();
    if (! on) axisLabel (g, b.reduced (12.0f, 8.0f).removeFromTop (14.0f), "OFF", juce::Justification::centredRight);
}

// ---------------------------------------------------------------------------- reverb
void FxViz::paintReverb (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kSize = key ("size"), kDecay = key ("decay"), kPre = key ("predelay"), kTone = key ("tone"), kDiff = key ("diffusion");
    const float size = kSize >= 0 ? get (kSize) / 100.0f : 0.5f;
    const float decay = kDecay >= 0 ? get (kDecay) : 3.0f;
    const float pre = kPre >= 0 ? get (kPre) / 1000.0f : 0.0f; // Reverse / Freeze have no pre-delay
    const float tone = kTone >= 0 ? get (kTone) / 100.0f : 0.5f;
    const float diff = kDiff >= 0 ? get (kDiff) / 100.0f : 0.5f;
    const bool reverse = type == (int) fxr::Type::reverseReverb;
    const int kFreeze = key ("freeze"), kLen = key ("length");
    const bool freeze = type == (int) fxr::Type::freezeReverb && kFreeze >= 0 && get (kFreeze) >= 0.5f; // only while the switch is on
    const float body = reverse && kLen >= 0 ? get (kLen) / 1000.0f : decay; // Reverse: the swell lasts Length
    const bool shimmer = type == (int) fxr::Type::shimmer;
    // the time axis: a round span with room to drag the decay further; it stays put while a dot is dragged
    // (a span that followed the decay would keep the decay dot in the same place)
    // and changes only when the tail no longer fits or has become very short in it (no jump on release)
    const float need = pre + body;
    if (reverbSpan <= 0.0f || (dragging < 0 && (need * 1.1f > reverbSpan || need * 4.0f < reverbSpan)))
    {
        reverbSpan = 90.0f;
        for (float span : { 1.0f, 2.0f, 3.0f, 5.0f, 8.0f, 12.0f, 20.0f, 30.0f, 45.0f, 60.0f, 90.0f })
            if (span >= need * 1.5f) { reverbSpan = span; break; }
    }
    const float tMax = reverbSpan;
    auto xOf = [&] (float t) { return r.getX() + r.getWidth() * t / tMax; };
    auto yOfDb = [&] (float db) { return r.getBottom() - r.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); };
    auto tOfX = [r, tMax] (float x) { return juce::jmax (0.0f, (x - r.getX()) / r.getWidth() * tMax); };

    // grid: seconds
    const float gridStep = tMax > 40.0f ? 10.0f : tMax > 16.0f ? 5.0f : tMax > 6.0f ? 2.0f : tMax > 2.5f ? 1.0f : 0.5f;
    for (float s = gridStep; s < tMax - 0.01f; s += gridStep)
    {
        g.setColour (col::outline.withAlpha (0.3f));
        g.drawVerticalLine (juce::roundToInt (xOf (s)), r.getY(), r.getBottom());
        axisLabel (g, { xOf (s) + 3.0f, r.getBottom() - 12.0f, 40.0f, 12.0f }, juce::String (s, s < 1.0f || std::fmod (s, 1.0f) > 0.01f ? 1 : 0) + " s", juce::Justification::centredLeft);
    }
    // direct sound
    g.setColour (col::text.withAlpha (0.7f));
    g.drawLine (xOf (0.0f), r.getBottom(), xOf (0.0f), yOfDb (0.0f), 2.0f);
    // early reflections: a few spikes after the pre-delay, spread by the room size
    const float erSpan = 0.01f + 0.09f * size;
    juce::Random rnd (1234);
    for (int i = 0; i < 9; ++i)
    {
        const float t = pre + erSpan * ((float) i + rnd.nextFloat() * 0.6f) / 9.0f;
        const float db = -6.0f - 2.0f * (float) i - rnd.nextFloat() * 4.0f;
        g.setColour (tok.accentPartner.withAlpha (0.8f));
        g.drawLine (xOf (t), r.getBottom(), xOf (t), yOfDb (db), 1.6f);
    }
    // the tail: -60 dB at the decay time (reverse: swelling up to the end; freeze: held)
    const auto toneColour = tok.accentPartner.interpolatedWith (tok.accent, tone).interpolatedWith (col::text, tone * 0.25f);
    juce::Path tail;
    const float t0 = pre + (reverse ? 0.0f : erSpan * 0.4f), t1 = pre + body;
    tail.startNewSubPath (xOf (t0), r.getBottom());
    const int n = 80;
    for (int i = 0; i <= n; ++i)
    {
        const float u = (float) i / (float) n, t = t0 + (t1 - t0) * u;
        float db = freeze ? -10.0f : (reverse ? -60.0f + 52.0f * u * u : -10.0f - 50.0f * u);
        if (! freeze && ! reverse && u < 0.04f) db = -10.0f - 50.0f * 0.04f + (0.04f - u) * 30.0f; // smooth onset
        tail.lineTo (xOf (t), yOfDb (db));
    }
    tail.lineTo (xOf (t1), r.getBottom());
    tail.closeSubPath();
    g.setGradientFill (juce::ColourGradient (toneColour.withAlpha (0.55f), 0.0f, r.getY(), toneColour.withAlpha (0.08f), 0.0f, r.getBottom(), false));
    g.fillPath (tail);
    // grain: less diffusion = coarser, more visible texture
    juce::Random grain (99);
    g.setColour (col::bg.withAlpha (0.35f * (1.0f - diff)));
    for (int i = 0; i < 70; ++i)
    {
        const float t = t0 + (t1 - t0) * grain.nextFloat();
        g.drawVerticalLine (juce::roundToInt (xOf (t)), r.getY(), r.getBottom());
    }
    g.setColour (toneColour);
    g.strokePath (tail, juce::PathStrokeType (1.6f));
    if (shimmer) // an octave sparkle riding on the tail
    {
        juce::Random sp (7);
        g.setColour (col::text.withAlpha (0.7f));
        for (int i = 0; i < 18; ++i)
        {
            const float u = sp.nextFloat(), t = t0 + (t1 - t0) * u;
            g.fillEllipse (juce::Rectangle<float> (2.5f, 2.5f).withCentre ({ xOf (t), yOfDb (-12.0f - 44.0f * u) - 6.0f - sp.nextFloat() * 10.0f }));
        }
    }
    if (freeze) axisLabel (g, { xOf (t1) - 80.0f, yOfDb (-10.0f) - 16.0f, 80.0f, 14.0f }, "held while frozen", juce::Justification::centredRight);

    // handles: pre-delay (x) and decay (x)
    if (kPre >= 0)
    {
        Handle h;
        h.pos = { xOf (pre), yOfDb (-6.0f) };
        h.kx = kPre;
        // the pre-delay is short against the tail: a relative, finer drag (about 150 px for the range)
        const auto& d = fxr::info (type).params[(size_t) kPre];
        h.perPixelX = (d.maxValue - d.minValue) / 150.0f;
        handles.push_back (h);
    }
    juce::StringArray labels;
    if (kPre >= 0) labels.add ("Pre-Delay " + ms (pre * 1000.0f));
    if (reverse && kLen >= 0) // the swell's length (Decay shapes the reverb inside it: the knob below)
    {
        Handle h;
        h.pos = { xOf (t1), yOfDb (-8.0f) };
        h.kx = kLen;
        h.fx = [=] (juce::Point<float> p) { return (tOfX (p.x) - pre) * 1000.0f; };
        handles.push_back (h);
        labels.add ("Length " + ms (body * 1000.0f));
    }
    else if (kDecay >= 0)
    {
        Handle h;
        h.pos = { xOf (t1), yOfDb (-60.0f) - 6.0f };
        h.kx = kDecay;
        h.fx = [=] (juce::Point<float> p) { return tOfX (p.x) - pre; };
        handles.push_back (h);
        labels.add ("Decay " + juce::String (decay, 1) + " s");
    }
    for (size_t i = 0; i < handles.size(); ++i) handle (g, handles[i].pos, (int) i, labels[(int) i]);
}

// ---------------------------------------------------------------------------- delay
void FxViz::paintDelay (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kL = key ("timeL"), kR = key ("timeR"), kSync = key ("sync"), kFb = key ("feedback");
    const int sync = kSync >= 0 ? juce::roundToInt (get (kSync)) : 0;
    const float bpm = 120.0f;
    auto timeOf = [&] (int k) { return sync > 0 ? (float) fxr::syncBeats (sync) * 60.0f / bpm : (k >= 0 ? get (k) / 1000.0f : 0.4f); };
    const bool pingPong = type == (int) fxr::Type::pingPongDelay;
    const float tl = timeOf (kL), tr = kR >= 0 && ! pingPong ? timeOf (kR) : tl; // Ping Pong: one time for both sides (the unit ignores Time R)
    const float fb = kFb >= 0 ? get (kFb) / 100.0f : 0.3f;
    // the time axis: a round span that stays put while a dot is dragged (a span that followed the time
    // would keep the dot in one place) and changes only when the echoes no longer read well in it
    const float longest = juce::jmax (tl, tr);
    if (axisSpan <= 0.0f || (dragging < 0 && (longest * 2.5f > axisSpan || longest * 16.0f < axisSpan)))
    {
        axisSpan = 16.0f;
        for (float span : { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f })
            if (span >= longest * 5.0f) { axisSpan = span; break; }
    }
    const float tMax = axisSpan;
    auto xOf = [&] (float t) { return r.getX() + r.getWidth() * t / tMax; };
    const float mid = r.getCentreY(), half = r.getHeight() * 0.46f;

    g.setColour (col::outline.withAlpha (0.5f));
    g.drawHorizontalLine (juce::roundToInt (mid), r.getX(), r.getRight());
    axisLabel (g, { r.getX(), r.getY(), 20.0f, 12.0f }, "L", juce::Justification::centredLeft);
    axisLabel (g, { r.getX(), r.getBottom() - 12.0f, 20.0f, 12.0f }, "R", juce::Justification::centredLeft);
    // the dry hit
    g.setColour (col::text.withAlpha (0.7f));
    g.drawLine (xOf (0.0f), mid - half, xOf (0.0f), mid + half, 2.0f);
    // echoes (ping-pong alternates L and R)
    juce::Point<float> firstL, firstR, second;
    for (int ch = 0; ch < 2; ++ch)
    {
        const float t = ch == 0 ? tl : tr;
        float level = 0.85f;
        for (int n = 1; n < 20; ++n)
        {
            const float at = (float) n * t;
            if (at > tMax) break;
            const bool here = ! pingPong || ((n % 2 == 1) == (ch == 0));
            if (here)
            {
                const float y = ch == 0 ? mid - half * level : mid + half * level;
                g.setColour ((ch == 0 ? tok.accent : tok.accentPartner).withAlpha (0.35f + 0.6f * level));
                g.drawLine (xOf (at), mid, xOf (at), y, 3.0f);
                if (n == 1) (ch == 0 ? firstL : firstR) = { xOf (at), y };
            }
            level *= fb;
            if (level < 0.02f) break;
        }
    }
    // the feedback dot: on the second echo (level 0.85 x feedback), also when that echo is too quiet to draw
    second = { xOf (2.0f * tl), pingPong ? mid + half * 0.85f * fb : mid - half * 0.85f * fb }; // Ping Pong: the second echo is on the right
    if (2.0f * tl > tMax) second.x = 0.0f;
    if (sync > 0) axisLabel (g, r.withHeight (14.0f), "synced " + jstr (fxr::syncNames()[(size_t) sync]) + "  (drawn at 120 BPM)", juce::Justification::centredRight);
    // handles: the first echoes (time), the second echo (its height = feedback)
    juce::StringArray labels;
    if (sync == 0)
    {
        if (kL >= 0 && firstL.x > 0.0f)
        {
            Handle h;
            h.pos = firstL;
            h.kx = kL;
            h.fx = [=] (juce::Point<float> p) { return juce::jmax (1.0f, (p.x - r.getX()) / r.getWidth() * tMax * 1000.0f); };
            handles.push_back (h);
            labels.add ("L " + ms (tl * 1000.0f));
        }
        if (kR >= 0 && firstR.x > 0.0f && ! pingPong)
        {
            Handle h;
            h.pos = firstR;
            h.kx = kR;
            h.fx = [=] (juce::Point<float> p) { return juce::jmax (1.0f, (p.x - r.getX()) / r.getWidth() * tMax * 1000.0f); };
            handles.push_back (h);
            labels.add ("R " + ms (tr * 1000.0f));
        }
    }
    if (kFb >= 0 && second.x > 0.0f)
    {
        Handle h;
        h.pos = second;
        h.ky = kFb;
        h.fy = [=] (juce::Point<float> p) { return juce::jlimit (0.0f, 95.0f, std::abs (p.y - mid) / (half * 0.85f) * 100.0f); };
        handles.push_back (h);
        labels.add ("Feedback " + juce::String (juce::roundToInt (fb * 100.0f)) + " %");
    }
    for (size_t i = 0; i < handles.size(); ++i) handle (g, handles[i].pos, (int) i, labels[(int) i]);
}

// ---------------------------------------------------------------------------- EQ
void FxViz::paintEq (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float fMin = 20.0f, fMax = 20000.0f, dbRange = 18.0f;
    auto xOf = [&] (float f) { return r.getX() + r.getWidth() * std::log (f / fMin) / std::log (fMax / fMin); };
    auto fOf = [r, fMin, fMax] (float x) { return fMin * std::pow (fMax / fMin, juce::jlimit (0.0f, 1.0f, (x - r.getX()) / r.getWidth())); };
    auto yOf = [&] (float db) { return r.getCentreY() - juce::jlimit (-1.0f, 1.0f, db / dbRange) * r.getHeight() * 0.46f; };
    auto dbOf = [r, dbRange] (float y) { return (r.getCentreY() - y) / (r.getHeight() * 0.46f) * dbRange; };
    for (float f : { 100.0f, 1000.0f, 10000.0f })
    {
        g.setColour (col::outline.withAlpha (0.3f));
        g.drawVerticalLine (juce::roundToInt (xOf (f)), r.getY(), r.getBottom());
        axisLabel (g, { xOf (f) + 3.0f, r.getBottom() - 12.0f, 40.0f, 12.0f }, f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f), juce::Justification::centredLeft);
    }
    g.setColour (col::outline.withAlpha (0.5f));
    g.drawHorizontalLine (juce::roundToInt (yOf (0.0f)), r.getX(), r.getRight());

    std::function<float (float)> response;
    if (kind == Kind::tiltEq)
    {
        const int kTilt = key ("tilt"), kPivot = key ("pivot");
        const float tilt = get (kTilt), pivot = get (kPivot);
        response = [=] (float f) { return 0.5f * tilt * juce::jlimit (-1.0f, 1.0f, std::log2 (f / pivot) / 5.0f); }; // the unit's shelves are +-tilt / 2
        Handle h;
        h.pos = { xOf (pivot), yOf (tilt * 0.5f) };
        h.kx = kPivot; h.fx = [=] (juce::Point<float> p) { return fOf (p.x); };
        h.ky = kTilt; h.fy = [=] (juce::Point<float> p) { return dbOf (p.y) * 2.0f; };
        handles.push_back (h);
    }
    else
    {
        const int kLf = key ("lowFreq"), kLg = key ("lowGain"), kMf = key ("midFreq"), kMg = key ("midGain"), kQ = key ("midQ"), kHf = key ("highFreq"), kHg = key ("highGain"), kCut = key ("lowCut");
        const float lf = get (kLf), lg = get (kLg), mf = get (kMf), mg = get (kMg), q = juce::jmax (0.3f, get (kQ)), hf = get (kHf), hg = get (kHg), cut = kCut >= 0 ? get (kCut) : 10.0f;
        response = [=] (float f) {
            const float lr = (f / lf) * (f / lf), hr = (f / hf) * (f / hf), m = q * (f / mf - mf / f);
            float db = lg / (1.0f + lr) + hg * hr / (1.0f + hr) + mg / (1.0f + m * m);
            if (cut > 10.5f) db -= 10.0f * std::log10 (1.0f + std::pow (cut / f, 4.0f));
            return db;
        };
        for (const auto& [kf, kg, f, gdb] : { std::tuple<int, int, float, float> { kLf, kLg, lf, lg }, { kMf, kMg, mf, mg }, { kHf, kHg, hf, hg } })
        {
            Handle h;
            h.pos = { xOf (f), yOf (gdb) };
            h.kx = kf; h.fx = [=] (juce::Point<float> p) { return fOf (p.x); };
            h.ky = kg; h.fy = [=] (juce::Point<float> p) { return dbOf (p.y); };
            handles.push_back (h);
        }
    }
    juce::Path curve;
    const int n = juce::jmax (100, (int) r.getWidth());
    for (int i = 0; i <= n; ++i)
    {
        const float f = fMin * std::pow (fMax / fMin, (float) i / (float) n);
        const juce::Point<float> pt (r.getX() + r.getWidth() * (float) i / (float) n, yOf (response (f)));
        if (i == 0) curve.startNewSubPath (pt); else curve.lineTo (pt);
    }
    juce::Path fill (curve);
    fill.lineTo (r.getRight(), yOf (0.0f));
    fill.lineTo (r.getX(), yOf (0.0f));
    fill.closeSubPath();
    g.setColour (tok.accent.withAlpha (0.18f));
    g.fillPath (fill);
    g.setColour (tok.accent);
    g.strokePath (curve, juce::PathStrokeType (2.2f));
    static const char* const names[] = { "Low", "Mid", "High" };
    for (size_t i = 0; i < handles.size(); ++i) handle (g, handles[i].pos, (int) i, kind == Kind::tiltEq ? "Pivot / Tilt" : names[i]);
}

// ---------------------------------------------------------------------------- dynamics
void FxViz::paintDynamics (juce::Graphics& g, juce::Rectangle<float> r)
{
    auto sq = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight() * 1.6f), r.getHeight());
    auto xOf = [&] (float db) { return sq.getX() + sq.getWidth() * (db + 60.0f) / 60.0f; };
    auto yOf = [&] (float db) { return sq.getBottom() - sq.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); };
    g.setColour (col::outline.withAlpha (0.35f));
    for (float d : { -48.0f, -36.0f, -24.0f, -12.0f })
    {
        g.drawVerticalLine (juce::roundToInt (xOf (d)), sq.getY(), sq.getBottom());
        g.drawHorizontalLine (juce::roundToInt (yOf (d)), sq.getX(), sq.getRight());
    }
    g.setColour (col::outline.withAlpha (0.6f));
    g.drawLine (xOf (-60.0f), yOf (-60.0f), xOf (0.0f), yOf (0.0f), 1.0f); // 1:1
    std::function<float (float)> transfer;
    juce::String label;
    if (kind == Kind::compressor)
    {
        const int kT = key ("threshold"), kR = key ("ratio"), kK = key ("knee"), kM = key ("makeup");
        const float t = get (kT), ratio = juce::jmax (1.0f, get (kR)), knee = get (kK), makeup = get (kM);
        transfer = [=] (float in) {
            float out;
            if (in < t - knee * 0.5f) out = in;
            else if (in > t + knee * 0.5f || knee <= 0.0f) out = t + (in - t) / ratio;
            else { const float x = in - t + knee * 0.5f; out = in + (1.0f / ratio - 1.0f) * x * x / (2.0f * knee); }
            return out + makeup;
        };
        Handle h;
        h.pos = { xOf (t), yOf (transfer (t)) };
        h.kx = kT; h.fx = [=] (juce::Point<float> p) { return juce::jlimit (-60.0f, 0.0f, (p.x - sq.getX()) / sq.getWidth() * 60.0f - 60.0f); };
        handles.push_back (h);
        label = "Threshold " + juce::String (t, 1) + " dB   " + juce::String (ratio, 1) + ":1";
    }
    else
    {
        const int kC = key ("ceiling");
        const float c = get (kC);
        transfer = [=] (float in) { return juce::jmin (in, c); };
        Handle h;
        h.pos = { xOf (c), yOf (c) };
        h.ky = kC; h.fy = [=] (juce::Point<float> p) { return juce::jlimit (-24.0f, 0.0f, (sq.getBottom() - p.y) / sq.getHeight() * 60.0f - 60.0f); };
        handles.push_back (h);
        label = "Ceiling " + juce::String (c, 1) + " dB";
    }
    juce::Path curve;
    for (int i = 0; i <= 120; ++i)
    {
        const float in = -60.0f + 60.0f * (float) i / 120.0f;
        const juce::Point<float> pt (xOf (in), yOf (transfer (in)));
        if (i == 0) curve.startNewSubPath (pt); else curve.lineTo (pt);
    }
    g.setColour (tok.accent);
    g.strokePath (curve, juce::PathStrokeType (2.4f));
    axisLabel (g, { sq.getX(), sq.getBottom() + 0.0f, sq.getWidth(), 12.0f }, "input", juce::Justification::centred);
    for (size_t i = 0; i < handles.size(); ++i) handle (g, handles[i].pos, (int) i, label);
}

// ---------------------------------------------------------------------------- saturation
void FxViz::paintSaturation (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kD = key ("drive"), kC = key ("ceiling"), kShape = key ("shape");
    const float drive = kD >= 0 ? get (kD) : 6.0f;
    const float ceiling = kC >= 0 ? lin (get (kC)) : 1.0f;
    const float gain = lin (drive);
    auto sq = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight() * 1.6f), r.getHeight());
    g.setColour (col::outline.withAlpha (0.5f));
    g.drawHorizontalLine (juce::roundToInt (sq.getCentreY()), sq.getX(), sq.getRight());
    g.drawVerticalLine (juce::roundToInt (sq.getCentreX()), sq.getY(), sq.getBottom());
    g.drawLine (sq.getX(), sq.getBottom(), sq.getRight(), sq.getY(), 1.0f);
    const bool clip = type == (int) fxr::Type::softClip;
    juce::Path curve;
    for (int i = 0; i <= 160; ++i)
    {
        const float x = -1.0f + 2.0f * (float) i / 160.0f;
        float y;
        if (clip)
        {
            const float c = juce::jlimit (-1.5f, 1.5f, x * gain / ceiling);
            y = (c - (4.0f / 27.0f) * c * c * c) * ceiling;
        }
        else
        {
            const float u = x * gain;
            const int shape = type == (int) fxr::Type::waveShaper && kShape >= 0 ? juce::roundToInt (get (kShape)) : 0;
            // SaturationUnit::shapeCurve: Soft (tanh), Fold (sine fold), Hard, Asymmetric; the level is matched afterwards (D-050)
            y = shape == 1 ? std::sin (1.5707963f * juce::jlimit (-64.0f, 64.0f, u))
              : shape == 2 ? juce::jlimit (-1.0f, 1.0f, u)
              : shape == 3 ? (u >= 0.0f ? std::tanh (u) : 0.6f * std::tanh (1.6f * u))
              : std::tanh (u) / std::tanh (gain);
        }
        const juce::Point<float> pt (sq.getX() + sq.getWidth() * (x + 1.0f) * 0.5f, sq.getCentreY() - y * sq.getHeight() * 0.48f);
        if (i == 0) curve.startNewSubPath (pt); else curve.lineTo (pt);
    }
    g.setGradientFill (juce::ColourGradient (tok.accentPartner, sq.getX(), 0.0f, tok.accent, sq.getRight(), 0.0f, false));
    g.strokePath (curve, juce::PathStrokeType (2.6f));
    axisLabel (g, r.withHeight (14.0f), "Drive " + juce::String (drive, 1) + " dB   (input across, output up)", juce::Justification::centredLeft);
}

// ---------------------------------------------------------------------------- modulation
void FxViz::paintModulation (juce::Graphics& g, juce::Rectangle<float> r)
{
    using T = fxr::Type;
    const T t = (T) type;
    int kRate = key ("rate");
    if (kRate < 0) kRate = key ("modRate");
    const int kDepth = key ("depth"), kSync = key ("sync"), kShape = key ("shape"), kSpeed = key ("speed");
    // the rate the unit really runs at: tempo-synced (drawn at 120 BPM), Rotary's Slow / Fast horn, or Rate
    const int sync = kSync >= 0 ? juce::roundToInt (get (kSync)) : 0;
    double rate = kRate >= 0 ? juce::jmax (0.02, (double) get (kRate)) : 0.5;
    juce::String rateText = juce::String (rate, 2) + " Hz";
    if (sync > 0) { rate = 2.0 / fxr::syncBeats (sync); rateText = "synced " + jstr (fxr::syncNames()[(size_t) sync]) + " (drawn at 120 BPM)"; }
    if (t == T::rotary) { const bool fast = kSpeed >= 0 && get (kSpeed) >= 0.5f; rate = fast ? 6.7 : 0.8; rateText = fast ? "Fast (horn 6.7 Hz)" : "Slow (horn 0.8 Hz)"; }
    if (t == T::dimension) rateText = "a fixed slow sweep";
    const float depth = kDepth >= 0 ? juce::jlimit (0.0f, 1.0f, get (kDepth) / 100.0f) : 0.5f;
    const int shape = kShape >= 0 ? juce::jlimit (0, 2, juce::roundToInt (get (kShape))) : 0;
    const double now = animation;
    const double window = 4.0; // seconds shown
    const bool tremolo = t == T::tremolo, pan = t == T::autoPan;
    // the phase is reduced in double before any float maths (the clock counts from boot: large)
    auto lfo = [rate, shape, depth] (double seconds) {
        const double ph = rate * seconds - std::floor (rate * seconds);
        const double sn = std::sin (juce::MathConstants<double>::twoPi * ph);
        const double v = shape == 1 ? (ph < 0.25 ? 4.0 * ph : ph < 0.75 ? 2.0 - 4.0 * ph : 4.0 * ph - 4.0) // fxunits::lfoShape
                       : shape == 2 ? std::tanh (5.0 * sn) / std::tanh (5.0) : sn;
        return (float) v * (0.15f + 0.8f * depth);
    };
    g.setColour (col::outline.withAlpha (0.5f));
    g.drawHorizontalLine (juce::roundToInt (r.getCentreY()), r.getX(), r.getRight());
    juce::Path wave;
    const int n = juce::jmax (100, (int) r.getWidth());
    for (int i = 0; i <= n; ++i)
    {
        const double at = (double) i / (double) n * window;
        const juce::Point<float> pt (r.getX() + r.getWidth() * (float) i / (float) n, r.getCentreY() - lfo (now - (window - at)) * r.getHeight() * 0.45f);
        if (i == 0) wave.startNewSubPath (pt); else wave.lineTo (pt);
    }
    g.setGradientFill (juce::ColourGradient (tok.accentPartner.withAlpha (0.3f), r.getX(), 0.0f, tok.accent, r.getRight(), 0.0f, false));
    g.strokePath (wave, juce::PathStrokeType (2.4f));
    const float v = lfo (now);
    const juce::Point<float> head (r.getRight(), r.getCentreY() - v * r.getHeight() * 0.45f);
    g.setColour (tok.accent);
    g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (head));
    if (pan) // a ball moving between L and R
    {
        const float x = r.getCentreX() + v * r.getWidth() * 0.4f;
        g.setColour (col::text.withAlpha (0.85f));
        g.fillEllipse (juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ x, r.getY() + 10.0f }));
        axisLabel (g, { r.getX(), r.getY() + 2.0f, 20.0f, 14.0f }, "L", juce::Justification::centredLeft);
        axisLabel (g, { r.getRight() - 20.0f, r.getY() + 2.0f, 20.0f, 14.0f }, "R", juce::Justification::centredRight);
    }
    if (tremolo) axisLabel (g, r.withHeight (14.0f), "level", juce::Justification::centredLeft);
    juce::String text = rateText;
    if (kDepth >= 0) text << "   depth " << juce::String (juce::roundToInt (get (kDepth))) << (t == T::vibrato ? " ct" : " %");
    axisLabel (g, r.withTrimmedTop (r.getHeight() - 14.0f), text + "   (last 4 s)", juce::Justification::centredLeft);
}

// ---------------------------------------------------------------------------- other
void FxViz::paintOther (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& ti = fxr::info (type);
    g.setColour (tok.accent.withAlpha (0.12f));
    g.fillRoundedRectangle (r.reduced (r.getWidth() * 0.2f, r.getHeight() * 0.18f), 14.0f);
    g.setColour (col::text);
    g.setFont (font (22.0f, true));
    g.drawText (jstr (ti.name), r.withTrimmedBottom (r.getHeight() * 0.15f), juce::Justification::centred);
    g.setColour (col::textDim);
    g.setFont (font (12.0f));
    g.drawText (jstr (ti.category), r.withTrimmedTop (r.getHeight() * 0.3f), juce::Justification::centred);
}

// ---------------------------------------------------------------------------- mouse
void FxViz::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (size_t i = 0; i < handles.size(); ++i)
        if (handles[i].pos.getDistanceFrom (e.position) < 14.0f) h = (int) i;
    if (h != hover)
    {
        hover = h;
        setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void FxViz::mouseExit (const juce::MouseEvent&)
{
    if (hover != -1) { hover = -1; repaint(); }
}

void FxViz::mouseDown (const juce::MouseEvent& e)
{
    mouseMove (e);
    dragging = hover;
    if (dragging < 0) return;
    grabbed = handles[(size_t) dragging]; // the mapping of the picture as it was when the drag started
    grabOffset = grabbed.pos - e.position; // no jump when the dot is grabbed off its centre
    grabbedValueX = get (grabbed.kx);
    grabbedValueY = get (grabbed.ky);
    for (int k : { grabbed.kx, grabbed.ky })
        if (auto* p = paramOf (k)) p->beginChangeGesture();
}

void FxViz::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    const auto at = e.position + grabOffset;
    if (grabbed.kx >= 0 && grabbed.perPixelX != 0.0f) set (grabbed.kx, grabbedValueX + (float) e.getDistanceFromDragStartX() * grabbed.perPixelX);
    else if (grabbed.kx >= 0 && grabbed.fx) set (grabbed.kx, grabbed.fx (at));
    if (grabbed.ky >= 0 && grabbed.perPixelY != 0.0f) set (grabbed.ky, grabbedValueY + (float) e.getDistanceFromDragStartY() * grabbed.perPixelY);
    else if (grabbed.ky >= 0 && grabbed.fy) set (grabbed.ky, grabbed.fy (at));
}

void FxViz::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        for (int k : { grabbed.kx, grabbed.ky })
            if (auto* p = paramOf (k)) p->endChangeGesture();
    dragging = -1;
    repaint();
}
} // namespace ui
