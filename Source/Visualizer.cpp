#include "Visualizer.h"

using namespace juce;

namespace
{
constexpr float kPi    = MathConstants<float>::pi;
constexpr float kTwoPi = MathConstants<float>::twoPi;

// Palette (3 hues) for each built-in theme
const float themeHues[6][3] = {
    { 0.76f, 0.88f, 0.52f },   // Nebula    : violet -> magenta -> cyan
    { 0.00f, 0.05f, 0.13f },   // Inferno   : red -> orange -> gold
    { 0.62f, 0.54f, 0.47f },   // Ocean     : blue -> azure -> aqua
    { 0.36f, 0.31f, 0.40f },   // Matrix    : greens
    { 0.88f, 0.52f, 0.14f },   // Neon City : pink -> cyan -> amber
    { 0.42f, 0.55f, 0.78f }    // Aurora    : green -> blue -> violet
};

std::vector<Point<float>> circlePts (float cx, float cy, float r, int n, float rot)
{
    std::vector<Point<float>> pts;
    pts.reserve ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const float a = rot + (float) i / (float) n * kTwoPi;
        pts.push_back ({ cx + r * std::cos (a), cy + r * std::sin (a) });
    }
    return pts;
}
} // namespace

Visualizer::Visualizer (NeroProcessor& p) : proc (p)
{
    setOpaque (true);
    setInterceptsMouseClicks (false, false);

    Random r (1234);
    for (int i = 0; i < 160; ++i)
    {
        stars.push_back ({ r.nextFloat(), r.nextFloat() });
        starSpeed.push_back (0.4f + r.nextFloat() * 1.8f);
    }
    particles.reserve (800);
    readParams();
    startTimerHz (60);
}

// ---------------------------------------------------------------- parameters
void Visualizer::readParams()
{
    auto P = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };

    theme  = jlimit (0, 5, (int) P ("theme"));
    shape  = jlimit (0, 7, (int) P ("shape"));
    mode   = jlimit (0, 4, (int) P ("colorMode"));
    sat    = P ("saturation");
    sens   = P ("sensitivity");
    speed  = P ("speed");
    glow   = P ("glow");
    smooth = P ("smoothing");
    bgAmt  = P ("background");
    partsOn = P ("particles") > 0.5f;

    if (mode == 0)
        for (int i = 0; i < 3; ++i)
            pal[i] = Colour::fromHSV (themeHues[theme][i], 0.85f, 1.0f, 1.0f);
    else
    {
        pal[0] = Colour::fromHSV (P ("hue1"), sat, 1.0f, 1.0f);
        pal[1] = Colour::fromHSV (P ("hue2"), sat, 1.0f, 1.0f);
        pal[2] = Colour::fromHSV (P ("hue3"), sat, 1.0f, 1.0f);
    }
}

Colour Visualizer::colourAt (float t) const
{
    t = jlimit (0.0f, 1.0f, t);
    switch (mode)
    {
        case 1:  return pal[0];                                  // single
        case 2:  return pal[0].interpolatedWith (pal[1], t);     // dual
        case 4:  return Colour::fromHSV (std::fmod (t + hueShift, 1.0f), sat, 1.0f, 1.0f); // rainbow
        default: return t < 0.5f ? pal[0].interpolatedWith (pal[1], t * 2.0f)               // theme / triple
                                 : pal[1].interpolatedWith (pal[2], (t - 0.5f) * 2.0f);
    }
}

// ------------------------------------------------------------------ analysis
void Visualizer::analyse()
{
    for (int i = 0; i < fftSize; ++i)
        fftData[(size_t) i] = 0.5f * (wl[(size_t) i] + wr[(size_t) i]);
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);

    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    const float sr = (float) jmax (8000.0, proc.getSampleRateHz());
    const float ratio = 16000.0f / 30.0f;

    for (int b = 0; b < numBands; ++b)
    {
        const float f0 = 30.0f * std::pow (ratio, (float) b / (float) numBands);
        const float f1 = 30.0f * std::pow (ratio, (float) (b + 1) / (float) numBands);
        const int b0 = jlimit (1, fftSize / 2 - 1, (int) std::floor (f0 * (float) fftSize / sr));
        const int b1 = jlimit (b0, fftSize / 2 - 1, (int) std::ceil  (f1 * (float) fftSize / sr));

        float m = 0.0f;
        for (int k = b0; k <= b1; ++k) m = jmax (m, fftData[(size_t) k]);
        m /= (float) fftSize * 0.25f;

        const float db = Decibels::gainToDecibels (m, -90.0f);
        const float tilt = 1.0f + 0.5f * (float) b / (float) numBands;     // treble is naturally quieter
        float v = jlimit (0.0f, 1.0f, ((db + 66.0f) / 66.0f) * sens * tilt);

        const float idle = 0.05f * (0.5f + 0.5f * std::sin (time * 1.3f + (float) b * 0.35f));
        v = jmax (v, idle);                                                // gentle motion when silent

        float& cur = bands[(size_t) b];
        if (v > cur) cur += (v - cur) * 0.75f;
        else         cur = cur * smooth + v * (1.0f - smooth);
        peaks[(size_t) b] = jmax (cur, peaks[(size_t) b] - 0.006f);
    }

    auto avg = [this] (int a, int b) { float s = 0; for (int i = a; i < b; ++i) s += bands[(size_t) i]; return s / (float) (b - a); };
    bass  = avg (0, 10);
    mid   = avg (10, 35);
    high  = avg (35, numBands);
    level = avg (0, numBands);
}

void Visualizer::timerCallback()
{
    const float dt = 1.0f / 60.0f;
    readParams();
    proc.copyLatest (wl.data(), wr.data(), fftSize);
    analyse();

    // beat detection on the bass band
    bassAvg += (bass - bassAvg) * 0.05f;
    beatCooldown -= dt;
    if (bass > bassAvg * 1.3f + 0.04f && bass > 0.25f && beatCooldown <= 0.0f)
    {
        beat = 1.0f;
        beatCooldown = 0.18f;
        if (partsOn) spawn (20 + (int) (bass * 40.0f), true);
    }
    beat *= 0.88f;

    time     += dt * speed;
    phase    += dt * speed * (0.6f + level * 2.5f + beat);
    tunnelZ  += dt * speed * (0.08f + level * 0.5f + beat * 0.2f);
    fallT    += dt * speed * (0.15f + level * 0.8f);
    gridT    += dt * speed * (0.10f + level * 0.6f + beat * 0.1f);
    hueShift  = time * 0.05f;

    if (partsOn)
    {
        spawnAcc += dt * (10.0f + level * 120.0f);
        while (spawnAcc >= 1.0f) { spawn (1, false); spawnAcc -= 1.0f; }
    }
    updateParticles (dt);
    repaint();
}

// ----------------------------------------------------------------- particles
void Visualizer::spawn (int n, bool burst)
{
    const float w = (float) getWidth(), h = (float) getHeight();
    if (w < 10 || h < 10 || particles.size() > 700) return;

    for (int i = 0; i < n; ++i)
    {
        Particle q;
        q.t = rng.nextFloat();
        q.size = 1.5f + rng.nextFloat() * 3.0f;
        q.maxLife = q.life = 1.5f + rng.nextFloat() * 2.0f;

        if (burst || theme == 0 || theme == 4)
        {
            const float ang = rng.nextFloat() * kTwoPi;
            const float sp = (40.0f + rng.nextFloat() * 220.0f) * (burst ? 1.5f : 0.6f) * (0.5f + bass);
            q.p = { w * 0.5f, h * 0.5f };
            q.v = { std::cos (ang) * sp, std::sin (ang) * sp };
        }
        else if (theme == 1) { q.p = { rng.nextFloat() * w, h + 5.0f };  q.v = { 0.0f, -(60.0f + rng.nextFloat() * 180.0f) }; }
        else if (theme == 2) { q.p = { rng.nextFloat() * w, h + 5.0f };  q.v = { 0.0f, -(30.0f + rng.nextFloat() * 80.0f) }; }
        else if (theme == 3) { q.p = { rng.nextFloat() * w, -5.0f };     q.v = { 0.0f,  80.0f + rng.nextFloat() * 220.0f }; }
        else                 { q.p = { rng.nextFloat() * w, h * (0.6f + 0.4f * rng.nextFloat()) }; q.v = { 0.0f, -(20.0f + rng.nextFloat() * 60.0f) }; }
        particles.push_back (q);
    }
}

void Visualizer::updateParticles (float dt)
{
    const bool radial = (theme == 0 || theme == 4);
    for (auto& q : particles)
    {
        if (! radial)
            q.v.x += std::sin (time * 2.0f + q.p.y * 0.02f) * 20.0f * dt;
        else
            q.v *= (1.0f - 0.4f * dt);
        q.p += q.v * dt * speed;
        q.life -= dt;
    }
    particles.erase (std::remove_if (particles.begin(), particles.end(),
                                     [] (const Particle& q) { return q.life <= 0.0f; }),
                     particles.end());
}

void Visualizer::drawParticles (Graphics& g)
{
    for (auto& q : particles)
    {
        const float a = jlimit (0.0f, 1.0f, q.life / q.maxLife);
        const auto c = colourAt (q.t);
        if (glow > 0.02f)
        {
            g.setColour (c.withAlpha (a * 0.18f * glow));
            const float s = q.size * 4.0f;
            g.fillEllipse (q.p.x - s * 0.5f, q.p.y - s * 0.5f, s, s);
        }
        g.setColour (c.brighter (0.4f).withAlpha (a));
        g.fillEllipse (q.p.x - q.size * 0.5f, q.p.y - q.size * 0.5f, q.size, q.size);
    }
}

// ------------------------------------------------------------- glow drawing
void Visualizer::glowLine (Graphics& g, const std::vector<Point<float>>& pts, bool closed,
                           float width, float alpha, bool pingPong, const Colour* flat) const
{
    const int n = (int) pts.size();
    if (n < 2) return;
    const int segs = closed ? n : n - 1;

    static const float mul[4] = { 6.0f, 3.2f, 1.8f, 1.0f };
    static const float al[4]  = { 0.06f, 0.12f, 0.25f, 1.0f };

    for (int layer = 0; layer < 4; ++layer)
    {
        if (layer < 3 && glow < 0.02f) continue;
        const float a = jlimit (0.0f, 1.0f, (layer < 3 ? al[layer] * glow * 1.6f : 1.0f) * alpha);
        for (int i = 0; i < segs; ++i)
        {
            float t = (float) i / (float) segs;
            if (pingPong) t = 1.0f - std::abs (2.0f * t - 1.0f);
            auto c = flat != nullptr ? *flat : colourAt (t);
            if (layer == 3) c = c.brighter (0.3f);
            g.setColour (c.withAlpha (a));
            g.drawLine (Line<float> (pts[(size_t) i], pts[(size_t) ((i + 1) % n)]), width * mul[layer]);
        }
    }
}

// ---------------------------------------------------------------- backgrounds
void Visualizer::drawBackground (Graphics& g, float w, float h)
{
    static const uint32 bgCols[6] = { 0xff07031a, 0xff120301, 0xff011426, 0xff000a03, 0xff0a0218, 0xff020e12 };
    const Colour bg (bgCols[theme]);
    g.fillAll (bg);

    const float pulse = bgAmt * (0.35f + bass * 1.2f + beat * 0.3f);

    switch (theme)
    {
        case 0: // Nebula: drifting colour clouds + twinkling stars
        {
            for (int k = 0; k < 3; ++k)
            {
                const auto c = colourAt ((float) k * 0.5f);
                const float cx = w * (0.5f + 0.35f * std::sin (time * 0.2f + (float) k * 2.1f));
                const float cy = h * (0.5f + 0.30f * std::cos (time * 0.17f + (float) k * 1.7f));
                const float R = jmax (w, h) * (0.45f + 0.1f * bass);
                g.setGradientFill (ColourGradient (c.withAlpha (jlimit (0.0f, 1.0f, 0.22f * pulse)), cx, cy,
                                                   c.withAlpha (0.0f), cx + R, cy, true));
                g.fillRect (0.0f, 0.0f, w, h);
            }
            for (size_t i = 0; i < stars.size(); ++i)
            {
                const float tw = 0.25f + 0.75f * std::abs (std::sin (time * starSpeed[i] * 2.0f + (float) i));
                g.setColour (Colours::white.withAlpha (jlimit (0.0f, 1.0f, tw * (0.3f + high * 1.5f) * bgAmt)));
                const float sz = 1.0f + (float) (i % 3) * 0.7f;
                g.fillEllipse (stars[i].x * w, stars[i].y * h, sz, sz);
            }
            break;
        }
        case 1: // Inferno: heat rising from the floor
        {
            for (int k = 0; k < 2; ++k)
            {
                const auto c = colourAt (k * 0.5f);
                g.setGradientFill (ColourGradient (c.withAlpha (jlimit (0.0f, 1.0f, (0.55f - 0.2f * (float) k) * pulse)), 0.0f, h,
                                                   c.withAlpha (0.0f), 0.0f, h * (0.35f + 0.25f * (float) k), false));
                g.fillRect (0.0f, 0.0f, w, h);
            }
            break;
        }
        case 2: // Ocean: deep water + sweeping light rays
        {
            g.setGradientFill (ColourGradient (Colour (0xff04345c).withAlpha (0.35f * bgAmt), 0.0f, 0.0f,
                                               Colours::transparentBlack, 0.0f, h, false));
            g.fillRect (0.0f, 0.0f, w, h);
            for (int k = 0; k < 6; ++k)
            {
                const float x0 = w * (0.05f + (float) k * 0.18f) + std::sin (time * 0.4f + (float) k) * w * 0.05f;
                const float wd = w * 0.05f * (1.0f + mid * 2.0f);
                Path p;
                p.startNewSubPath (x0, 0.0f);
                p.lineTo (x0 + wd, 0.0f);
                p.lineTo (x0 + wd + w * 0.18f, h);
                p.lineTo (x0 + w * 0.18f, h);
                p.closeSubPath();
                g.setColour (colourAt ((float) k / 5.0f).withAlpha (jlimit (0.0f, 1.0f, 0.05f * bgAmt * (1.0f + mid * 3.0f))));
                g.fillPath (p);
            }
            break;
        }
        case 3: // Matrix: falling streams of light
        {
            const int cols = 56;
            const float a = jlimit (0.0f, 1.0f, (0.35f + level * 1.5f) * bgAmt);
            for (int c = 0; c < cols; ++c)
            {
                const float fx = std::fmod ((float) c * 0.61803f, 1.0f);
                const float fy = std::fmod ((float) c * 0.37f + 0.13f, 1.0f);
                const float x = (float) c * w / (float) cols;
                const float len = h * (0.12f + fy * 0.30f);
                const float head = std::fmod (fallT * (0.3f + fx * 0.7f) + fy, 1.0f) * (h + len);
                const auto col = colourAt (fx);
                g.setGradientFill (ColourGradient (col.withAlpha (0.0f), x, head - len, col.withAlpha (a), x, head, false));
                g.fillRect (x, head - len, 2.0f, len);
                g.setColour (Colours::white.withAlpha (a));
                g.fillRect (x, head - 2.0f, 2.0f, 3.0f);
            }
            break;
        }
        case 4: // Neon City: synthwave sun + endless grid
        {
            const float hor = h * 0.55f;
            const float sr = jmin (w, h) * (0.22f + 0.02f * bass);
            const float cx = w * 0.5f, sy = hor - sr * 0.35f;
            g.setGradientFill (ColourGradient (colourAt (1.0f).withAlpha (0.9f * bgAmt), cx, sy - sr,
                                               colourAt (0.0f).withAlpha (0.9f * bgAmt), cx, sy + sr, false));
            g.fillEllipse (cx - sr, sy - sr, sr * 2.0f, sr * 2.0f);

            g.setColour (bg.withAlpha (0.93f));
            g.fillRect (0.0f, hor, w, h - hor);

            const float la = jlimit (0.0f, 1.0f, (0.3f + beat * 0.4f) * bgAmt);
            for (int k = -14; k <= 14; ++k)
            {
                g.setColour (colourAt ((float) (k + 14) / 28.0f).withAlpha (la));
                g.drawLine (cx + (float) k * w * 0.012f, hor, cx + (float) k * w * 0.12f, h, 1.2f);
            }
            for (int i = 0; i < 14; ++i)
            {
                const float zf = std::fmod ((float) i / 14.0f + gridT, 1.0f);
                const float y = hor + (h - hor) * std::pow (zf, 2.4f);
                g.setColour (colourAt (0.5f).withAlpha (jlimit (0.0f, 1.0f, (0.1f + 0.6f * zf) * bgAmt)));
                g.drawLine (0.0f, y, w, y, 1.0f + zf * 2.0f);
            }
            g.setColour (colourAt (0.5f).withAlpha (0.7f * bgAmt));
            g.drawLine (0.0f, hor, w, hor, 2.0f);
            break;
        }
        default: // Aurora: slow glowing curtains
        {
            for (int k = 0; k < 3; ++k)
                for (int layer = 0; layer < 4; ++layer)
                {
                    Path p;
                    const int steps = 60;
                    for (int s = 0; s <= steps; ++s)
                    {
                        const float u = (float) s / (float) steps;
                        const float y = h * (0.28f + 0.14f * (float) k)
                                      + std::sin (u * (2.5f + (float) k) * kPi + time * 0.5f + (float) k * 1.9f) * h * (0.07f + 0.10f * mid)
                                      + std::sin (u * 7.0f + time * 0.9f) * h * 0.02f;
                        if (s == 0) p.startNewSubPath (0.0f, y); else p.lineTo (u * w, y);
                    }
                    g.setColour (colourAt ((float) k / 2.0f).withAlpha (jlimit (0.0f, 1.0f, (0.025f + 0.01f * (float) layer) * pulse * 2.5f)));
                    g.strokePath (p, PathStrokeType (h * (0.28f - 0.06f * (float) layer), PathStrokeType::curved, PathStrokeType::rounded));
                }
            break;
        }
    }
}

// --------------------------------------------------------------------- shapes
void Visualizer::drawWave (Graphics& g, float w, float h)
{
    const int n = 256, step = fftSize / n;
    const float idleMix = 1.0f - jmin (1.0f, level * 6.0f);
    for (int pass = 0; pass < 2; ++pass)
    {
        std::vector<Point<float>> pts;
        pts.reserve ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) (n - 1);
            const float taper = std::pow (std::sin (t * kPi), 0.5f);
            float s = wl[(size_t) (i * step)] * sens * (1.0f + bass * 0.5f);
            s += 0.05f * idleMix * std::sin (t * 12.0f + phase * 2.0f);
            const float y = h * 0.5f + (pass == 0 ? -1.0f : 1.0f) * jlimit (-1.0f, 1.0f, s) * h * 0.45f * taper;
            pts.push_back ({ t * w, y });
        }
        glowLine (g, pts, false, pass == 0 ? 2.8f : 1.6f, pass == 0 ? 1.0f : 0.35f);
    }
}

void Visualizer::drawBars (Graphics& g, float w, float h)
{
    const float bw = w / (float) numBands, cy = h * 0.5f, maxH = h * 0.42f;
    for (int b = 0; b < numBands; ++b)
    {
        const float ht = 3.0f + bands[(size_t) b] * maxH;
        const auto c = colourAt ((float) b / (float) (numBands - 1));
        const float x = (float) b * bw;
        if (glow > 0.02f)
        {
            g.setColour (c.withAlpha (0.10f * glow));
            g.fillRoundedRectangle (x - bw * 0.2f, cy - ht - 4.0f, bw * 1.4f, ht * 2.0f + 8.0f, bw * 0.5f);
        }
        g.setColour (c);
        g.fillRoundedRectangle (x + bw * 0.14f, cy - ht, bw * 0.72f, ht * 2.0f, bw * 0.3f);
        const float ph = 8.0f + peaks[(size_t) b] * maxH;
        g.setColour (Colours::white.withAlpha (0.8f));
        g.fillRect (x + bw * 0.14f, cy - ph, bw * 0.72f, 2.0f);
        g.fillRect (x + bw * 0.14f, cy + ph - 2.0f, bw * 0.72f, 2.0f);
    }
}

void Visualizer::drawRadial (Graphics& g, float w, float h)
{
    const float cx = w * 0.5f, cy = h * 0.5f, md = jmin (w, h);
    const float base = md * (0.18f + 0.04f * bass) + beat * md * 0.015f;
    const float rot = phase * 0.25f;
    const int N = 192;

    std::vector<Point<float>> pts;
    std::vector<float> rad;
    pts.reserve ((size_t) N);
    for (int i = 0; i < N; ++i)
    {
        const float a = rot + (float) i / (float) N * kTwoPi;
        const int k = i < N / 2 ? i : N - 1 - i;                                // mirrored
        const int idx = jlimit (0, numBands - 1, (int) ((float) k * (float) numBands / (float) (N / 2)));
        const float r = base + bands[(size_t) idx] * md * 0.30f;
        rad.push_back (r);
        pts.push_back ({ cx + r * std::cos (a), cy + r * std::sin (a) });
    }

    Path fill;
    fill.startNewSubPath (pts[0]);
    for (size_t i = 1; i < pts.size(); ++i) fill.lineTo (pts[i]);
    fill.closeSubPath();
    g.setColour (colourAt (0.5f).withAlpha (0.06f + bass * 0.12f));
    g.fillPath (fill);

    for (int i = 0; i < N; i += 2)
    {
        const float a = rot + (float) i / (float) N * kTwoPi;
        float t = (float) i / (float) N; t = 1.0f - std::abs (2.0f * t - 1.0f);
        g.setColour (colourAt (t).withAlpha (0.35f));
        g.drawLine (cx + base * 0.92f * std::cos (a), cy + base * 0.92f * std::sin (a),
                    cx + rad[(size_t) i] * std::cos (a), cy + rad[(size_t) i] * std::sin (a), 1.2f);
    }

    glowLine (g, pts, true, 2.5f, 1.0f, true);
    glowLine (g, circlePts (cx, cy, base * 0.85f, 72, -rot), true, 1.4f, 0.5f, true);

    if (beat > 0.05f)   // shockwave ring on every kick
        glowLine (g, circlePts (cx, cy, base + (1.0f - beat) * md * 0.35f, 90, 0.0f), true, 2.0f, beat * 0.6f, true);
}

void Visualizer::drawRibbons (Graphics& g, float w, float h)
{
    const int steps = 128;
    for (int layer = 0; layer < 6; ++layer)
    {
        std::vector<Point<float>> pts;
        pts.reserve ((size_t) steps + 1);
        for (int s = 0; s <= steps; ++s)
        {
            const float t = (float) s / (float) steps;
            const float m = 1.0f - std::abs (2.0f * t - 1.0f);
            const float v = bands[(size_t) jlimit (0, numBands - 1, (int) (m * (float) (numBands - 1) * 0.7f))];
            const float y = h * 0.5f + std::sin (t * (3.0f + (float) layer * 1.3f) * kPi + phase * (1.0f + (float) layer * 0.35f))
                                         * h * (0.06f + 0.32f * v) * (1.0f - (float) layer * 0.08f);
            pts.push_back ({ t * w, y });
        }
        glowLine (g, pts, false, 2.2f, 1.0f - (float) layer * 0.13f);
    }
}

void Visualizer::drawSpiral (Graphics& g, float w, float h)
{
    const float cx = w * 0.5f, cy = h * 0.5f, md = jmin (w, h);
    const int N = 220;
    for (int arm = 0; arm < 3; ++arm)
    {
        std::vector<Point<float>> pts;
        pts.reserve ((size_t) N);
        for (int i = 0; i < N; ++i)
        {
            const float t = (float) i / (float) (N - 1);
            const float a = t * kPi * 6.0f + (float) arm * kTwoPi / 3.0f + phase * 0.6f;
            const float v = bands[(size_t) jlimit (0, numBands - 1, (int) (t * (float) (numBands - 1)))];
            const float r = t * md * 0.46f * (1.0f + 0.25f * v) + bass * 10.0f * t;
            pts.push_back ({ cx + r * std::cos (a), cy + r * std::sin (a) });
        }
        glowLine (g, pts, false, 2.4f, 0.9f);
    }
}

void Visualizer::drawLissajous (Graphics& g, float w, float h)
{
    const float cx = w * 0.5f, cy = h * 0.5f, scale = jmin (w, h) * 0.42f * sens;
    const int n = 512, step = fftSize / n;
    const float idleMix = 1.0f - jmin (1.0f, level * 6.0f);
    for (int copy = 0; copy < 2; ++copy)
    {
        const float rot = (float) copy * kPi * 0.5f + phase * 0.12f;
        const float cr = std::cos (rot), sr = std::sin (rot);
        std::vector<Point<float>> pts;
        pts.reserve ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const float x = wl[(size_t) (i * step)] + 0.15f * idleMix * std::sin ((float) i * 0.05f + phase);
            const float y = 0.6f * wr[(size_t) (i * step)]
                          + 0.4f * wl[(size_t) ((i * step + 16) % fftSize)]
                          + 0.15f * idleMix * std::cos ((float) i * 0.07f + phase * 1.3f);
            const float px = (x - y) * 0.7071f, py = (x + y) * 0.7071f;
            pts.push_back ({ cx + scale * (px * cr - py * sr), cy - scale * (px * sr + py * cr) });
        }
        glowLine (g, pts, false, 1.8f, copy == 0 ? 1.0f : 0.45f);
    }
}

void Visualizer::drawTunnel (Graphics& g, float w, float h)
{
    const float cx = w * 0.5f, cy = h * 0.5f, maxR = std::hypot (w, h) * 0.6f;
    const int rings = 16, sides = 6;
    for (int r = 0; r < rings; ++r)
    {
        const float z = std::fmod (tunnelZ + (float) r / (float) rings, 1.0f);
        const float rad = z * z * maxR * (1.0f + bass * 0.3f);
        const float a = jlimit (0.0f, 1.0f, z * 4.0f) * (1.0f - z * 0.4f);
        const float rotA = phase * 0.2f + z * 1.8f;

        std::vector<Point<float>> pts;
        for (int s = 0; s < sides; ++s)
        {
            const float v = bands[(size_t) ((s * (numBands / sides) + r * 3) % numBands)];
            const float rr = rad * (1.0f + v * 0.35f);
            const float ang = rotA + (float) s / (float) sides * kTwoPi;
            pts.push_back ({ cx + rr * std::cos (ang), cy + rr * std::sin (ang) });
        }
        const auto col = colourAt (z);
        glowLine (g, pts, true, 1.0f + z * 3.0f, a, false, &col);
    }
}

// ---------------------------------------------------------------------- paint
void Visualizer::paint (Graphics& g)
{
    const float w = (float) getWidth(), h = (float) getHeight();

    drawBackground (g, w, h);

    switch (shape)
    {
        case 0: drawWave (g, w, h); break;
        case 1: drawBars (g, w, h); break;
        case 2: drawRadial (g, w, h); break;
        case 3: drawRibbons (g, w, h); break;
        case 4: drawSpiral (g, w, h); break;
        case 5: drawLissajous (g, w, h); break;
        case 6: drawTunnel (g, w, h); break;
        default: drawRadial (g, w, h); drawWave (g, w, h); break;   // Fusion
    }

    if (partsOn) drawParticles (g);

    // beat flash + vignette
    g.setColour (colourAt (0.5f).withAlpha (beat * 0.10f));
    g.fillAll();
    g.setGradientFill (ColourGradient (Colours::transparentBlack, w * 0.5f, h * 0.5f,
                                       Colours::black.withAlpha (0.65f), 0.0f, 0.0f, true));
    g.fillAll();

    // logo
    const auto logoCol = colourAt (0.5f);
    g.setFont (Font (FontOptions (26.0f, Font::bold)));
    g.setColour (logoCol.withAlpha (0.25f + 0.3f * beat));
    g.drawText ("NERO", 17, 13, 200, 34, Justification::topLeft);
    g.setColour (Colours::white.withAlpha (0.9f));
    g.drawText ("NERO", 16, 12, 200, 34, Justification::topLeft);
}
