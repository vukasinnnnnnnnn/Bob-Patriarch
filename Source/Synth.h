#pragma once
// Bob Patriarch - DSP core. Pure C++17, no JUCE dependency.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace bp
{
struct OscParams { int oct = 2; int wave = 1; float tune = 0.f; float pw = 0.5f; float level = 0.f; };

struct Params
{
    OscParams osc[4];
    float noise = 0.f, glide = 0.f, master = 0.7f;
    float cutoff = 900.f, reso = 0.25f, spacing = 0.3f, drive = 0.2f, envAmt = 0.35f, keyTrack = 0.5f;
    int fmode = 0;     // 0 LP, 1 BP, 2 HP
    int routing = 1;   // 0 series, 1 parallel (stereo)
    float fA = 0.005f, fD = 0.35f, fS = 0.25f, fR = 0.3f;
    float aA = 0.005f, aD = 0.3f, aS = 0.8f, aR = 0.3f;
    float lfoRate = 4.f, lfoPitch = 0.f, lfoCut = 0.f;
    int lfoShape = 0;
    float dTime = 0.35f, dFb = 0.35f, dMix = 0.15f;
    bool ping = true;
    bool arpOn = false;
    int arpMode = 0, arpRate = 2;
    float arpGate = 0.6f;
};

class Rng
{
    uint32_t s = 2463534242u;
    uint32_t step() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
public:
    float bipolar() { return (float) (step() >> 8) * (1.f / 8388608.f) - 1.f; }
    int below (int n) { return (int) (step() % (uint32_t) n); }
};

struct Osc
{
    float phase = 0.f;
    static float blep (float t, float dt)
    {
        if (t < dt)        { t /= dt;           return t + t - t * t - 1.f; }
        if (t > 1.f - dt)  { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
        return 0.f;
    }
    float next (float freq, int wave, float pw, float sr)
    {
        const float dt = std::min (freq / sr, 0.45f);
        float y;
        if (wave == 0)
            y = 4.f * std::fabs (phase - 0.5f) - 1.f;
        else if (wave == 1)
            y = 2.f * phase - 1.f - blep (phase, dt);
        else
        {
            y = phase < pw ? 1.f : -1.f;
            y += blep (phase, dt);
            float t2 = phase + 1.f - pw; if (t2 >= 1.f) t2 -= 1.f;
            y -= blep (t2, dt);
        }
        phase += dt; if (phase >= 1.f) phase -= 1.f;
        return y;
    }
};

struct Adsr
{
    enum class St { Idle, A, D, S, R };
    St st = St::Idle;
    float v = 0.f, aRate = 0.01f, dCoef = 0.01f, rCoef = 0.01f, sus = 0.5f;
    void set (float a, float d, float s, float r, float sr)
    {
        aRate = 1.f / (std::max (a, 0.0005f) * sr);
        dCoef = 1.f - std::exp (-1.f / (std::max (d, 0.001f) * sr * 0.25f));
        rCoef = 1.f - std::exp (-1.f / (std::max (r, 0.001f) * sr * 0.25f));
        sus = s;
    }
    void gateOn()  { st = St::A; }
    void gateOff() { if (st != St::Idle) st = St::R; }
    float tick()
    {
        switch (st)
        {
            case St::Idle: v = 0.f; break;
            case St::A: v += aRate; if (v >= 1.f) { v = 1.f; st = St::D; } break;
            case St::D: v += (sus - v) * dCoef; if (v <= sus + 0.0005f) { v = sus; st = St::S; } break;
            case St::S: v = sus; break;
            case St::R: v -= v * rCoef; if (v < 0.0005f) { v = 0.f; st = St::Idle; } break;
        }
        return v;
    }
};

// 4-pole transistor-ladder style filter with tanh saturation in every stage.
struct Ladder
{
    float s[4] { 0, 0, 0, 0 };
    void reset() { s[0] = s[1] = s[2] = s[3] = 0.f; }
    float process (float in, float fc, float res, float drive, int mode, float sr)
    {
        const float g = 1.f - std::exp (-6.2831853f * fc / sr);
        const float k = 4.2f * res;
        const float x = std::tanh (in * drive - k * s[3]);
        const float t0 = std::tanh (s[0]), t1 = std::tanh (s[1]), t2 = std::tanh (s[2]), t3 = std::tanh (s[3]);
        s[0] += g * (x  - t0);
        s[1] += g * (t0 - t1);
        s[2] += g * (t1 - t2);
        s[3] += g * (t2 - t3);
        if (! std::isfinite (s[3])) { reset(); return 0.f; }
        if (mode == 0) return s[3];
        if (mode == 1) return 2.f * (s[1] - s[3]);
        return x - 4.f * s[0] + 6.f * s[1] - 4.f * s[2] + s[3];
    }
};

class Synth
{
public:
    Synth() { held.reserve (256); sorted.reserve (256); sounding.reserve (8); }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int size = (int) (sr * 2.1) + 8;
        dlyL.assign ((size_t) size, 0.f);
        dlyR.assign ((size_t) size, 0.f);
        dWrite = 0;
        for (auto& f : filt) f.reset();
        fEnv = {}; aEnv = {};
        inited = false;
    }

    void setBpm (double b) { bpm = b > 20.0 ? b : 120.0; }
    void setBend (float semis) { bend = semis; }
    void setMod (float m) { mod = m; }

    void setParams (const Params& p)
    {
        const bool arpChanged = (p.arpOn != prm.arpOn);
        prm = p;
        const float srf = (float) sr;
        fEnv.set (prm.fA, prm.fD, prm.fS, prm.fR, srf);
        aEnv.set (prm.aA, prm.aD, prm.aS, prm.aR, srf);
        glideCoef = prm.glide < 0.002f ? 1.f : 1.f - std::exp (-1.f / (prm.glide * srf * 0.3f));
        if (! inited) { cutSm = prm.cutoff; dTimeSm = prm.dTime; masterSm = prm.master; inited = true; }
        if (arpChanged)
        {
            if (prm.arpOn) { arpCounter = 0.0; arpIdx = -1; arpDir = 1; if (gateOpen) closeGate(); }
            else if (held.empty()) closeGate();
            else { updateSounding(); openGate(); }
        }
    }

    void noteOn (int note, float vel)
    {
        held.erase (std::remove (held.begin(), held.end(), note), held.end());
        held.push_back (note);
        velTarget = 0.5f + 0.5f * vel;
        if (! prm.arpOn)
        {
            const bool first = held.size() == 1;
            updateSounding();
            if (first || ! gateOpen) openGate();
        }
    }

    void noteOff (int note)
    {
        held.erase (std::remove (held.begin(), held.end(), note), held.end());
        if (prm.arpOn) return; // arp closes its own gate
        if (held.empty()) closeGate(); else updateSounding();
    }

    void allNotesOff() { held.clear(); closeGate(); }

    void render (float* L, float* R, int n)
    {
        const float srf = (float) sr;
        const int size = (int) dlyL.size();
        for (int i = 0; i < n; ++i)
        {
            tickArp();
            const float fe = fEnv.tick();
            const float ae = aEnv.tick();

            lfoPhase += prm.lfoRate / srf;
            if (lfoPhase >= 1.f) { lfoPhase -= 1.f; shVal = rng.bipolar(); }
            float lfo;
            switch (prm.lfoShape)
            {
                case 0:  lfo = 4.f * std::fabs (lfoPhase - 0.5f) - 1.f; break;
                case 1:  lfo = 2.f * lfoPhase - 1.f; break;
                case 2:  lfo = lfoPhase < 0.5f ? 1.f : -1.f; break;
                default: lfo = shVal; break;
            }

            cutSm    += (prm.cutoff - cutSm) * 0.002f;
            dTimeSm  += (prm.dTime  - dTimeSm) * 0.0004f;
            masterSm += (prm.master - masterSm) * 0.002f;
            velSm    += (velTarget  - velSm) * 0.002f;

            float dryL = 0.f, dryR = 0.f;

            if (aEnv.st != Adsr::St::Idle)
            {
                float x = 0.f, keyAvg = 0.f;
                for (int k = 0; k < 4; ++k)
                {
                    pitchCur[k] += (pitchTgt[k] - pitchCur[k]) * glideCoef;
                    keyAvg += pitchCur[k];
                    const auto& o = prm.osc[k];
                    if (o.level <= 0.0001f) continue;
                    const float st = pitchCur[k] + (float) (o.oct - 2) * 12.f + o.tune + bend
                                   + lfo * (prm.lfoPitch * 2.f + mod * 2.f);
                    const float f = 440.f * std::exp2 ((st - 69.f) / 12.f);
                    x += osc[k].next (std::min (f, 0.45f * srf), o.wave, o.pw, srf) * o.level;
                }
                x += rng.bipolar() * prm.noise;
                x *= 0.3f;
                keyAvg *= 0.25f;

                const float oct = prm.envAmt * 5.f * fe + prm.lfoCut * lfo * 2.f
                                + prm.keyTrack * (keyAvg - 60.f) / 12.f;
                const float fc1 = std::clamp (cutSm * std::exp2 (oct), 20.f, 0.45f * srf);
                const float fc2 = std::clamp (fc1 * std::exp2 (prm.spacing), 20.f, 0.45f * srf);
                const float drv = 1.f + prm.drive * 6.f;
                const float gain = ae * velSm * masterSm * 1.4f;

                if (prm.routing == 1)
                {
                    dryL = filt[0].process (x, fc1, prm.reso, drv, prm.fmode, srf);
                    dryR = filt[1].process (x, fc2, prm.reso, drv, prm.fmode, srf);
                }
                else
                {
                    const float y = filt[1].process (filt[0].process (x, fc1, prm.reso, drv, prm.fmode, srf),
                                                     fc2, prm.reso, 1.f, prm.fmode, srf);
                    dryL = dryR = y;
                }
                dryL = std::tanh (dryL * gain);
                dryR = std::tanh (dryR * gain);
            }
            else
            {
                filt[0].reset(); filt[1].reset();
            }

            // stereo / ping-pong delay
            float rp = (float) dWrite - std::clamp (dTimeSm * srf, 1.f, (float) (size - 4));
            if (rp < 0.f) rp += (float) size;
            const int i0 = (int) rp; const float fr = rp - (float) i0;
            const int i1 = (i0 + 1) % size;
            const float dl = dlyL[(size_t) i0] + (dlyL[(size_t) i1] - dlyL[(size_t) i0]) * fr;
            const float dr = dlyR[(size_t) i0] + (dlyR[(size_t) i1] - dlyR[(size_t) i0]) * fr;
            if (prm.ping)
            {
                dlyL[(size_t) dWrite] = std::tanh (0.5f * (dryL + dryR) + dr * prm.dFb);
                dlyR[(size_t) dWrite] = std::tanh (dl * prm.dFb);
            }
            else
            {
                dlyL[(size_t) dWrite] = std::tanh (dryL + dl * prm.dFb);
                dlyR[(size_t) dWrite] = std::tanh (dryR + dr * prm.dFb);
            }
            dWrite = (dWrite + 1) % size;

            L[i] = dryL + dl * prm.dMix;
            R[i] = dryR + dr * prm.dMix;
        }
    }

private:
    void openGate()  { fEnv.gateOn();  aEnv.gateOn();  gateOpen = true; }
    void closeGate() { fEnv.gateOff(); aEnv.gateOff(); gateOpen = false; }

    void assignTargets()
    {
        if (sounding.empty()) return;
        for (int k = 0; k < 4; ++k)
        {
            pitchTgt[k] = (float) sounding[(size_t) k % sounding.size()];
            if (aEnv.st == Adsr::St::Idle) pitchCur[k] = pitchTgt[k];
        }
    }

    // paraphonic: up to the 4 most recent notes, shared across the 4 oscillators
    void updateSounding()
    {
        sounding.clear();
        const size_t cnt = std::min<size_t> (4, held.size());
        for (size_t j = held.size() - cnt; j < held.size(); ++j) sounding.push_back (held[j]);
        assignTargets();
    }

    void tickArp()
    {
        if (! prm.arpOn) return;
        if (held.empty())
        {
            if (gateOpen) closeGate();
            arpCounter = 0.0; arpIdx = -1; arpDir = 1;
            return;
        }
        if (arpCounter <= 0.0)
        {
            sorted = held;
            std::sort (sorted.begin(), sorted.end());
            const int n = (int) sorted.size();
            switch (prm.arpMode)
            {
                case 0: arpIdx = (arpIdx + 1) % n; break;
                case 1: arpIdx = (arpIdx <= 0 || arpIdx >= n) ? n - 1 : arpIdx - 1; break;
                case 2:
                    if (n == 1) arpIdx = 0;
                    else
                    {
                        arpIdx += arpDir;
                        if (arpIdx >= n)     { arpIdx = n - 2; arpDir = -1; }
                        else if (arpIdx < 0) { arpIdx = 1;     arpDir =  1; }
                    }
                    break;
                default: arpIdx = rng.below (n); break;
            }
            arpIdx = std::clamp (arpIdx, 0, n - 1);
            sounding.assign (1, sorted[(size_t) arpIdx]);
            assignTargets();
            openGate();
            static const double beats[4] { 1.0, 0.5, 0.25, 0.125 };
            const double stepLen = sr * 60.0 / bpm * beats[std::clamp (prm.arpRate, 0, 3)];
            arpCounter += stepLen;
            gateCounter = stepLen * (double) std::clamp (prm.arpGate, 0.05f, 1.f);
        }
        arpCounter -= 1.0;
        if (gateOpen && --gateCounter <= 0.0) closeGate();
    }

    double sr = 44100.0, bpm = 120.0;
    Params prm;
    Osc osc[4];
    Ladder filt[2];
    Adsr fEnv, aEnv;
    Rng rng;
    float pitchTgt[4] { 57, 57, 57, 57 }, pitchCur[4] { 57, 57, 57, 57 };
    float glideCoef = 1.f, bend = 0.f, mod = 0.f;
    float lfoPhase = 0.f, shVal = 0.f;
    float cutSm = 900.f, dTimeSm = 0.35f, masterSm = 0.7f, velSm = 0.8f, velTarget = 0.8f;
    bool inited = false, gateOpen = false;
    std::vector<int> held, sorted, sounding;
    double arpCounter = 0.0, gateCounter = 0.0;
    int arpIdx = -1, arpDir = 1;
    std::vector<float> dlyL, dlyR;
    int dWrite = 0;
};
} // namespace bp
