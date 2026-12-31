#pragma once
// DW8000 sound engine, framework independent.
//
// The control side (envelopes, MG, auto bend, portamento, velocity, key assigner, pitch
// quantisation) follows the integer arithmetic of the original control firmware:
//   control frame = 13920 cycles at 2 MHz = 6.96 ms.
// The audio side (NJM2069-style 4-pole filter, VCA, delay) is a model. See docs/TECHNIK.md for
// what is exact and what is estimated.
#include "Params.h"
#include "WaveRom.h"
#include <cstring>
#include <memory>

namespace dw {

constexpr double kPi = 3.14159265358979323846;
constexpr double kFrameSec = 13920.0 / 2.0e6;

namespace tab {
constexpr int rate[32]   = {65535,32768,21845,16384,13107,9363,7282,5958,4682,3641,2850,2341,1821,1490,1214,937,754,619,486,398,330,272,223,185,152,127,106,87,71,58,48,39};
constexpr int coef[32]   = {255,240,192,128,79,52,38,30,24,19,15,12,10,8,7,12,11,10,9,8,7,11,10,9,8,7,6,5,4,3,2,1};
constexpr int porta[32]  = {3840,1920,1280,960,768,549,427,349,280,220,170,138,115,98,80,64,55,47,38,31,26,22,19,16,13,11,9,7,6,5,4,3};
constexpr int abInt[32]  = {0,1,2,4,6,8,10,12,14,16,18,20,22,24,28,32,36,40,44,48,52,56,64,72,80,88,96,112,128,144,168,192};
constexpr int abTime[32] = {255,200,160,128,105,87,74,63,55,49,44,40,36,33,30,27,24,22,20,18,16,14,12,10,8,7,6,5,4,3,2,1};
constexpr int velIdx[32] = {1,1,1,1,1,1,1,2,2,2,2,3,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,11,12,13,14,15};
constexpr int mgFreq[32] = {1,2,3,4,6,8,10,12,14,16,18,20,22,24,26,29,31,32,35,37,40,43,47,52,57,64,74,86,103,128,171,256};
constexpr int mgSq[32]   = {512,255,171,128,86,64,52,43,37,32,29,26,24,22,20,18,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2};
constexpr int mgDelay[32]= {0,1,2,3,4,6,8,10,12,15,18,21,25,29,34,40,46,53,62,72,83,95,108,122,137,153,170,187,204,221,238,255};
constexpr int interval[5]= {0,192,256,320,448};
constexpr int detune[7]  = {0,1,3,5,8,10,16};
constexpr int vcfVelBase[8] = {15,13,11,9,7,5,3,1};
constexpr int vcaVel[8][16] = {
    {8,8,8,8,8,8,8,8,8,8,8,8,8,8,8,8},{7,7,7,7,7,8,8,8,8,8,8,9,9,9,9,9},{6,6,6,7,7,7,8,8,8,8,9,9,9,10,10,10},
    {5,5,5,6,6,7,7,8,8,9,9,10,10,11,11,11},{4,4,5,5,6,6,7,7,8,8,9,10,11,12,13,13},{3,3,4,4,5,5,6,7,8,9,10,11,12,13,14,14},
    {2,2,3,3,4,5,6,7,8,9,10,11,12,13,14,15},{1,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15}};
// Two cascaded electronic attenuators: 10 dB and 2 dB steps.
constexpr float attenDb[16] = {-120,-50,-42,-36,-30,-24,-20,-16,-14,-12,-10,-8,-6,-4,-2,0};
}

// ---- pitch -------------------------------------------------------------------------------
// Pitch value: 64 steps per semitone. Result: 16-bit oscillator increment, Hz = reg * 25000 / 65536.
struct PitchTable
{
    int t[386];
    PitchTable() { for (int i = 0; i < 386; ++i) t[i] = (int) std::lround (31037.4 * std::pow (2.0, i / 384.0)); }
    int reg (int p) const
    {
        if (p >= 0x2100) return 0xf27b;
        if (p < 0) return 30;
        const int oct = p / 768, f = p % 768;
        const int v = (f & 1) ? (t[f >> 1] + t[(f >> 1) + 1]) >> 1 : t[f >> 1];
        return v >> (10 - oct);
    }
};
inline const PitchTable& pitchTable() { static const PitchTable p; return p; }
constexpr double regToHz (int reg) { return reg * (25000.0 / 65536.0); }

// The octave table follows the leading bit of the increment.
inline int octaveTable (int reg)
{ int o = 0; for (int lim = 128; o < 7 && reg >= lim; lim <<= 1) ++o; return o; }

// ---- envelope ----------------------------------------------------------------------------
struct Env
{
    int level = 0, state = 0, pre = 0;   // 0 idle 1 attack 2 decay 3 slope up 4 slope down 5 sustain 6 release
    struct Set { int a, d, b, sl, s, r; };

    void trigger() { level = 0; state = 1; pre = 0; }
    void release() { if (state) state = 6; }

    static int prescale (int v) { return v < 15 ? 0 : v < 21 ? 1 : 3; }

    void tick (const Set& q)
    {
        const int bp = q.b * 8, su = q.s * 8, hi = level >> 8;
        switch (state)
        {
            case 1:
                level += tab::rate[q.a];
                if (level > 0xffff) { level = 0xffff; state = 2; }
                break;
            case 2:
                if (pre > 0) { --pre; break; }
                pre = prescale (q.d);
                if (hi > bp) level = std::max (0, level - (hi - bp) * tab::coef[q.d] - 1);
                else { level = bp << 8; state = q.b < q.s ? 3 : 4; }
                break;
            case 3:
                level += tab::rate[q.sl];
                if (level > 0xffff || (level >> 8) >= su) { level = su << 8; state = 5; }
                break;
            case 4:
                level -= tab::rate[q.sl];
                if (level <= 0 || (level >> 8) <= su) { level = su << 8; state = 5; }
                break;
            case 5:
                level = su << 8;      // follows edits of the sustain level
                break;
            case 6:
                if (pre > 0) { --pre; break; }
                pre = prescale (q.r);
                level -= hi * tab::coef[q.r] + 1;
                if (level <= 0) { level = 0; state = 0; }
                break;
            default: level = 0;
        }
    }
};

// ---- 4-pole low-pass ------------------------------------------------------------------------
struct Ladder
{
    static constexpr float drive = 3.05f;                              // sets the self-oscillation level: 0.9 Vpp against 0.7 Vpp per oscillator
    float s[4] {};
    void reset() { s[0] = s[1] = s[2] = s[3] = 0; }
    static float sat (float x) { x = std::max (-3.0f, std::min (3.0f, x)); const float q = x * x; return x * (27 + q) / (27 + 9 * q); }

    float process (float in, float g, float k)
    {
        const float G = g / (1 + g), H = 1 / (1 + g);
        const float S = H * (s[3] + G * (s[2] + G * (s[1] + G * s[0])));
        const float G4 = G * G * G * G;
        float u = drive * sat ((in * (1 + 0.35f * k) - k * S) / (1 + k * G4) / drive);
        for (auto& z : s) { const float v = (u - z) * G, y = v + z; z = y + v; u = y; }
        return u;
    }
};

struct Voice
{
    int id = -1;                 // assigned key, -1 = released
    int pitch = 2304, target = 2304, bend = 0;
    int velVca = 8, velVcf = 15;
    Env vcf, vca;
    int reg1 = 343, reg2 = 343;
    double ph1 = 0, ph2 = 0;
    float cutCv = 256, cutS = 256, ampCv = 0, ampS = 0;
    Ladder f;
    double envAcc = 0; float drift = 0, driftTo = 0;
    bool active() const { return vca.state != 0 || ampS > 1e-5f; }
};

// ---- modulated digital delay ------------------------------------------------------------------
// Fixed memory length with a variable clock, so modulation bends pitch as on the hardware.
// Response and level are fitted to recordings of a real unit (docs/TECHNIK.md): one pole at 4.9 kHz
// plus a 6th-order low-pass at 7.63 kHz, independent of the clock, and -1.1 dB at full effect level.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void lowpass (double fs, double fc, double q)
    {
        const double w = std::tan (kPi * std::min (fc, fs * 0.45) / fs), n = 1 / (1 + w / q + w * w);
        b0 = (float) (w * w * n); b1 = 2 * b0; b2 = b0; a1 = (float) (2 * (w * w - 1) * n); a2 = (float) ((1 - w / q + w * w) * n);
    }
    float process (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
};

struct Delay
{
    static constexpr double groupDelay = 0.00011;                    // of the filters, part of the measured time
    std::vector<float> buf; std::vector<double> clk;
    long long wAbs = 0, r = 0; double phase = 0;
    Biquad f1, f2, f3; float lp = 0, lpA = 1, fb = 0;
    double fs = 48000;

    void prepare (double sr) { fs = sr; const int n = (int) (sr * 1.2) + 64; buf.assign ((size_t) n, 0); clk.assign ((size_t) n, 0); reset(); }
    void reset()
    {
        std::fill (buf.begin(), buf.end(), 0.f); std::fill (clk.begin(), clk.end(), 0.0); wAbs = r = 0; phase = 0; lp = fb = 0;
        f1 = f2 = f3 = Biquad(); f1.lowpass (fs, 7630, 0.5176); f2.lowpass (fs, 7630, 0.7071); f3.lowpass (fs, 7630, 1.9319);
        lpA = 1 - std::exp ((float) (-2 * kPi * 4904.0 / fs));
    }

    // lenSec: nominal delay at clock factor 1; speed: clock multiplier 1..~3
    float process (float x, double lenSec, double speed, float fbGain)
    {
        const long long n = (long long) buf.size();
        const float in = f3.process (f1.process (x + Ladder::sat (fb * fbGain)));
        const float q = std::round (in * 0.5f * 2048.0f) / 1024.0f;      // 12 bit
        phase += speed / fs;
        buf[(size_t) (wAbs % n)] = q; clk[(size_t) (wAbs % n)] = phase;
        const double want = phase - std::max (1.5 * speed / fs, lenSec - groupDelay * speed);
        float out = 0;
        if (r < wAbs - n + 2) r = wAbs - n + 2;
        while (r < wAbs && clk[(size_t) ((r + 1) % n)] <= want) ++r;
        while (r > 0 && r > wAbs - n + 2 && clk[(size_t) (r % n)] > want) --r;
        const double c0 = clk[(size_t) (r % n)];
        if (want >= c0 && r < wAbs)
        {
            const double c1 = clk[(size_t) ((r + 1) % n)];
            const float t = c1 > c0 ? (float) ((want - c0) / (c1 - c0)) : 0.f;
            out = buf[(size_t) (r % n)] * (1 - t) + buf[(size_t) ((r + 1) % n)] * t;
        }
        ++wAbs;
        out = f2.process (out); lp += lpA * (out - lp);
        return fb = lp;
    }
};

struct ArpSettings { bool on = false, latch = false, assign = false; int octaves = 0; double stepsPerSec = 8; };

class Engine
{
public:
    static constexpr int nv = 8;
    int p[NumParams];
    int tune = 31;               // 0..63, about +-50 cent
    int waveBank = 0;            // 0 standard, 1 expansion
    float volume = 0.8f;
    float analog = 0;            // 0 = factory calibration, 1 = strongly aged voices
    ArpSettings arp;
    std::shared_ptr<const WaveRom> rom;

    Engine()
    {
        for (int i = 0; i < NumParams; ++i) p[i] = info (i).def;
        held.reserve (130); stack.reserve (16); arpList.reserve (64); arpKeys.reserve (64); arpSeq.reserve (600);
    }

    // The hardware phase registers run freely, so the phases at power-up are random. Evenly spaced
    // phases would cancel the fundamental in unison.
    void setPhaseSeed (uint32_t s) { phaseRng = s | 1u; }

    void prepare (double sampleRate)
    {
        fs = sampleRate; os = 2; fsOs = fs * os;
        dl.prepare (fs);
        cutK  = 1 - std::exp ((float) (-1 / (0.00065 * fsOs)));
        ampK  = 1 - std::exp ((float) (-1 / (0.00134 * fsOs)));
        dryA = 1 - std::exp ((float) (-2 * kPi * 26800.0 / fs));
        out2.lowpass (fs, std::min (19000.0, fs * 0.43), 0.98);
        {   // R13 6.8k parallel to R66 13k + C99 27n: pole 298 Hz, zero 453 Hz
            const double wp = 2 * kPi * 297.7, wz = 2 * kPi * 453.4, c = 2 * fs, g = 1 / (c + wp);
            const double hf = wp / wz;
            out1 = Biquad(); out1.b0 = (float) (hf * (c + wz) * g); out1.b1 = (float) (hf * (wz - c) * g); out1.b2 = 0; out1.a1 = (float) ((wp - c) * g); out1.a2 = 0;
        }
        // 63-tap half-band style decimator
        double sum = 0;
        for (int i = 0; i < taps; ++i)
        {
            const double m = i - (taps - 1) * 0.5, w = 0.42 - 0.5 * std::cos (2 * kPi * i / (taps - 1)) + 0.08 * std::cos (4 * kPi * i / (taps - 1));
            const double c = 0.46 / 2 * 2;
            fir[i] = (float) ((m == 0 ? c : std::sin (kPi * c * m) / (kPi * m)) * w); sum += fir[i];
        }
        for (auto& c : fir) c = (float) (c / sum);
        reset();
    }

    void reset()
    {
        for (int i = 0; i < nv; ++i) { v[i] = Voice(); v[i].ph1 = randomPhase(); v[i].ph2 = randomPhase(); }
        held.clear(); stack.clear(); arpList.clear(); damper = false; lastVoice = nv - 1;
        mgLevel = 0x8000; mgDir = 0; mgWait = 0; mgSqCnt = 1; dlPh = 0; dlFlip = false;
        frameAcc = 0; frame = 0; arpAcc = 1; arpPos = 0; arpNote = -1; std::fill (std::begin (hist), std::end (hist), 0.f); dl.reset();
        controlFrame();
    }

    // ---- performance input --------------------------------------------------------------
    void setBend (float x)        { joyX = std::max (0, std::min (127, 64 + (int) std::lround (x * 64))); }   // -1..1
    void setOscMod (int x)        { joyOsc = x; }
    void setVcfMod (int x)        { joyVcf = x; }
    void setAfterTouch (int x)    { at = x; }
    void setExpression (int x)    { expr = x; }
    void setPortamento (bool b)   { portaOn = b; }

    void setDamper (bool on)
    {
        if (damper && ! on) for (auto& x : v) if (x.id < 0) { x.vcf.release(); x.vca.release(); }
        damper = on;
    }

    void noteOn (int note, int vel)
    {
        if (vel <= 0) { noteOff (note); return; }
        const bool first = held.empty();
        held.erase (std::remove_if (held.begin(), held.end(), [&] (const Key& k) { return k.n == note; }), held.end());
        held.push_back ({ note, vel });
        if (first) mgWait = tab::mgDelay[p[MgDelay]] * 4;
        if (arp.on)
        {
            if (first) { if (arp.latch || arpList.empty()) { arpList.clear(); arpPos = 0; } if (! arpSync) arpAcc = 1; }
            if (arp.latch && arpList.size() < 64) arpList.push_back ({ note, vel }); else arpAdd (note, vel);
            return;
        }
        start (note, vel);
    }

    void noteOff (int note)
    {
        held.erase (std::remove_if (held.begin(), held.end(), [&] (const Key& k) { return k.n == note; }), held.end());
        if (arp.on || arpNote >= 0)
        {
            if (! arp.latch)
            {
                arpList.erase (std::remove_if (arpList.begin(), arpList.end(), [&] (const Key& k) { return k.n == note; }), arpList.end());
                if (arpList.empty()) stopArpNote();
            }
            if (arp.on) return;
        }
        stop (note);
    }

    void allNotesOff()
    { held.clear(); stack.clear(); arpList.clear(); arpNote = -1; damper = false; for (auto& x : v) { x.id = -1; x.vcf.release(); x.vca.release(); } }

    void setArp (const ArpSettings& a)
    {
        const bool was = arp.on, wasLatch = arp.latch; arp = a;
        if (was && ! a.on) { arpList.clear(); stopArpNote(); }
        if (! was && a.on) { for (auto& k : held) { stop (k.n); arpAdd (k.n, k.v); } arpPos = 0; arpAcc = 1; }
        if (wasLatch && ! a.latch && a.on)
        { arpList.clear(); for (auto& k : held) arpAdd (k.n, k.v); if (arpList.empty()) stopArpNote(); }
    }
    // Host sync: position in arpeggio steps at the start of the block, or negative for free run.
    void setArpHostPosition (double steps) { if (steps >= 0 && ! arpSync) arpLast = std::floor (steps) - 1; arpSync = steps >= 0; arpHost = steps; }

    void assignModeChanged() { for (auto& x : v) if (x.id >= 0) { x.id = -1; x.vcf.release(); x.vca.release(); } stack.clear(); }

    int  activeVoices() const { int n = 0; for (auto& x : v) n += x.active(); return n; }
    const Voice& voice (int i) const { return v[i]; }
    float mgValue() const { return mgLevel / 65535.0f; }

    // ---- audio ----------------------------------------------------------------------------
    void process (float* L, float* R, int n)
    {
        const float l1 = p[Osc1Level] / 31.0f, l2 = p[Osc2Level] / 31.0f;
        const float nl = noiseLevel (p[NoiseLevel]) * 0.69f * (float) std::sqrt (fsOs / 40000.0);   // -15 dBm against 0.7 Vpp
        const float res = p[Resonance] / 31.0f, k = 4.25f * std::pow (res, 2.1f);
        const float wet = 0.881f * attenGain (p[DlLevel]), fbk = 0.95f * attenGain (p[DlFeedback]);
        const double dlLen = 0.004 * ((1 << p[DlTime]) - 0.178);
        const double frameInc = 1.0 / (kFrameSec * fs);
        float kv[nv]; for (int i = 0; i < nv; ++i) kv[i] = k * (1 + 0.12f * analog * tol[i].res);
        const int w1 = p[Osc1Wave] + 16 * waveBank, w2 = p[Osc2Wave] + 16 * waveBank;

        for (int i = 0; i < n; ++i)
        {
            if (arp.on && ! arpList.empty())
            {
                if (arpSync)
                {
                    const double s = std::floor (arpHost + i * arp.stepsPerSec / fs + 1e-6);
                    if (s != arpLast) { arpLast = s; arpStep(); }
                }
                else if ((arpAcc += arp.stepsPerSec / fs) >= 1) { arpAcc -= std::floor (arpAcc); arpStep(); }
            }
            if ((frameAcc += frameInc) >= 1) { frameAcc -= 1; controlFrame(); }

            for (int o = 0; o < os; ++o)
            {
                rng = rng * 1664525u + 1013904223u;
                const float noise = (float) (int32_t) rng * (1.0f / 2147483648.0f) * nl;
                float sum = 0;
                for (auto& x : v)
                {
                    // oscillators run free, like the hardware dividers
                    x.ph1 += inc1[&x - v]; if (x.ph1 >= 1) x.ph1 -= 1;
                    x.ph2 += inc2[&x - v]; if (x.ph2 >= 1) x.ph2 -= 1;
                    x.ampS += ampK * (x.ampCv - x.ampS);
                    if (x.ampS < 1e-5f && x.vca.state == 0) { x.f.reset(); x.cutS = x.cutCv; continue; }
                    x.cutS += cutK * (x.cutCv - x.cutS);
                    const float g = cutoffG (x.cutS);
                    const float s = 0.42f * (l1 * read (w1, x.reg1, x.ph1) + l2 * read (w2, x.reg2, x.ph2) + noise);
                    sum += x.ampS * x.f.process (s, g, kv[&x - v]);
                }
                hist[hp] = sum; hp = (hp + 1) & (histN - 1);
            }
            float y = 0;
            for (int t = 0; t < taps; ++t) y += fir[t] * hist[(hp - 1 - t) & (histN - 1)];
            y = out2.process (out1.process (y * 1.1f));                // summing amplifier: shelf, then 19 kHz low-pass

            // two 27k / 220p stages of the delay board, both in the dry path
            dry1 += dryA * (y - dry1); dry2 += dryA * (dry1 - dry2); y = dry2;

            dlSpeedS += 0.002 * (dlSpeed - dlSpeedS);
            const float d = dl.process (y, dlLen, dlSpeedS, fbk) * wet;
            volS += 0.002f * (volume - volS);
            L[i] = (y - d) * volS;                                        // polarity as measured
            R[i] = (y + d) * volS;
        }
    }

private:
    struct Key { int n, v; };
    double fs = 48000, fsOs = 96000; int os = 2;
    Voice v[nv];
    double inc1[nv] {}, inc2[nv] {};
    std::vector<Key> held, stack, arpList, arpKeys, arpSeq;
    int joyX = 64, joyOsc = 0, joyVcf = 0, at = 0, expr = 127;
    bool damper = false, portaOn = true;
    int lastVoice = nv - 1;
    int mgLevel = 0x8000, mgDir = 0, mgWait = 0, mgSqCnt = 1;
    int dlPh = 0; bool dlFlip = false; double dlSpeed = 1, dlSpeedS = 1;
    float volS = 0.8f, cutK = 1, ampK = 1;
    double frameAcc = 0; int frame = 0;
    double arpAcc = 1, arpHost = 0, arpLast = -1; bool arpSync = false; int arpPos = 0, arpNote = -1;
    uint32_t rng = 1, phaseRng = 0x9e3779b9u;
    double randomPhase() { phaseRng ^= phaseRng << 13; phaseRng ^= phaseRng >> 17; phaseRng ^= phaseRng << 5; return phaseRng / 4294967296.0; }
    static constexpr int taps = 63, histN = 64;
    float fir[taps] {}, hist[histN] {}; int hp = 0;
    Biquad out1, out2; float dry1 = 0, dry2 = 0, dryA = 1;
    Delay dl;

    static float attenGain (int i) { return i <= 0 ? 0.f : std::pow (10.f, tab::attenDb[i] / 20.f); }
    // Delay time against clock control value, measured (0..165) and extrapolated above
    static double delayRatio (int dac)
    {
        static constexpr double x[] = { 0, 32, 64, 120, 165, 250 }, y[] = { 1.0622, 0.9268, 0.7868, 0.5649, 0.405, 0.22 };
        int i = 0; while (i < 4 && dac > x[i + 1]) ++i;
        return y[i] + (dac - x[i]) * (y[i + 1] - y[i]) / (x[i + 1] - x[i]);
    }
    static float noiseLevel (int x)
    { int a = x * 4; if (a >= 0x58) a = (a - 0x58) * 4 + 0x5c; return std::min (a, 236) / 236.f; }     // the hardware adds 0x13 to overcome a transistor threshold

    // 24 control steps per octave (from the keyboard tracking arithmetic); calibration: cutoff 32 = 523 Hz, 44 = 2093 Hz.
    float cutoffG (float cv) const
    {
        const float fc = std::min ((float) fsOs * 0.45f, 18793.0f * std::exp2 ((cv - 256.0f) / 24.0f));
        const float x = (float) kPi * std::max (8.0f, fc) / (float) fsOs;
        return x < 0.35f ? x * (1 + x * x * (0.33333f + 0.13333f * x * x)) : std::tan (std::min (x, 1.45f));
    }

    float read (int wave, int reg, double ph) const
    {
        const int o = octaveTable (reg);
        const float* t = rom->table (wave, o);
        const double x = ph * WaveRom::len[(size_t) o]; const int i = (int) x;
        return t[i] + (float) (x - i) * (t[i + 1] - t[i]);
    }

    // ---- key assigner -------------------------------------------------------------------------
    static int keyPitch (int note)
    { while (note < 24) note += 12; while (note > 108) note -= 12; return (note - 24) * 64; }

    void trigger (Voice& x, int vel, bool eg)
    {
        const int vi = tab::velIdx[std::min (127, vel) >> 2];
        x.velVca = tab::vcaVel[p[AVel]][vi];
        const int ci = (((36 * p[FVel]) & 255) * (vi + 1) >> 8) + tab::vcfVelBase[p[FVel]];
        x.velVcf = ci >= 15 ? 15 : ci;
        x.bend = tab::abInt[p[AbInt]] * 256;
        if (eg) { x.vcf.trigger(); x.vca.trigger(); }
    }

    void startVoice (int i, int note, int vel)
    {
        auto& x = v[i];
        x.id = note; x.target = keyPitch (note);
        if (! (portaOn && p[PortaTime] > 0)) x.pitch = x.target;
        trigger (x, vel, true);
        updatePitch (i); updateEnv (x);
        lastVoice = i;
    }

    void start (int note, int vel)
    {
        const int mode = p[AssignMode];
        if (mode >= 2)                                  // unison: last-note priority, 8 note memory
        {
            stack.erase (std::remove_if (stack.begin(), stack.end(), [&] (const Key& k) { return k.n == note; }), stack.end());
            stack.push_back ({ note, vel }); if (stack.size() > 8) stack.erase (stack.begin());
            unison (mode == 2 || stack.size() == 1);
            return;
        }
        int pick = -1;
        if (mode == 0) { for (int k = 1; k <= nv && pick < 0; ++k) { const int i = (lastVoice + k) % nv; if (v[i].id < 0) pick = i; } }
        else           { for (int i = 0; i < nv && pick < 0; ++i) if (v[i].id < 0) pick = i; }
        if (pick < 0) pick = (lastVoice + 1) % nv;
        startVoice (pick, note, vel);
    }

    void unison (bool retrigger)
    {
        const auto k = stack.back();
        for (int i = 0; i < nv; ++i)
        {
            auto& x = v[i]; const bool eg = retrigger || x.id < 0;
            x.id = k.n; x.target = keyPitch (k.n);
            if (! (portaOn && p[PortaTime] > 0)) x.pitch = x.target;
            if (eg) trigger (x, k.v, true); else x.bend = tab::abInt[p[AbInt]] * 256;
            updatePitch (i); if (eg) updateEnv (x);
        }
    }

    void stop (int note)
    {
        if (p[AssignMode] >= 2)
        {
            const bool top = ! stack.empty() && stack.back().n == note;
            stack.erase (std::remove_if (stack.begin(), stack.end(), [&] (const Key& k) { return k.n == note; }), stack.end());
            if (stack.empty()) releaseIf ([] (Voice& x) { return x.id >= 0; });
            else if (top) unison (p[AssignMode] == 2);
            return;
        }
        releaseIf ([note] (Voice& x) { return x.id == note; });
    }

    template <class F> void releaseIf (F f)
    { for (auto& x : v) if (f (x)) { x.id = -1; if (! damper) { x.vcf.release(); x.vca.release(); } } }

    // ---- arpeggiator ----------------------------------------------------------------------------
    void arpAdd (int n, int vel)
    {
        for (auto& k : arpList) if (k.n == n) return;
        if (arpList.size() >= 64) return;
        arpList.push_back ({ n, vel });
    }
    void stopArpNote() { if (arpNote >= 0) { const int n = arpNote; arpNote = -1; stop (n); } }

    void arpStep()
    {
        auto& keys = arpKeys; auto& seq = arpSeq;                       // reserved, no allocation here
        keys.assign (arpList.begin(), arpList.end()); seq.clear();
        if (! arp.assign) std::sort (keys.begin(), keys.end(), [] (const Key& a, const Key& b) { return a.n < b.n; });
        const int octs = arp.octaves == 0 ? 1 : arp.octaves == 1 ? 2 : 9;
        for (int o = 0; o < octs; ++o) for (auto& k : keys) if (k.n + 12 * o < 109) seq.push_back ({ k.n + 12 * o, k.v });
        if (seq.empty()) return;
        const int n = (int) seq.size();
        const int len = arp.assign || n < 3 ? n : 2 * n - 2;             // up/down without repeated ends
        int i = arpPos % len; arpPos = i + 1;
        if (i >= n) i = len - i;
        const int prev = arpNote;
        if (prev >= 0) stop (prev);
        arpNote = seq[(size_t) i].n;
        start (arpNote, seq[(size_t) i].v);
    }

    // ---- control processor ------------------------------------------------------------------------
    static int quant (int x) { x &= 0x7c; return x + (x >> 5); }      // joystick resolution of the hardware
    int joyBend() const { return (joyX - 64) * p[BendOsc]; }

    void updatePitch (int i)
    {
        auto& x = v[i];
        static constexpr int spread[nv] = { -3, -2, -1, 0, 1, 2, 3, 0 };     // unison detune, 1/64 semitone
        const int base = 353 + tune + joyBend() + (p[AssignMode] >= 2 ? spread[i] : 0);
        const int b = x.bend >> 5;
        const int sgn = p[AbMode] == 0 ? -1 : 1;                        // UP starts below the note and rises
        auto oct = [] (int o) { return o == 0 ? 0 : o == 1 ? 768 : 1536; };
        const int q1 = x.pitch + base + oct (p[Osc1Oct]) + ((p[AbSelect] & 1) ? sgn * b : 0);
        const int q2 = x.pitch + base + oct (p[Osc2Oct]) + tab::interval[p[Osc2Interval]] + tab::detune[p[Osc2Detune]]
                       + ((p[AbSelect] & 2) ? sgn * b : 0);
        x.reg1 = pitchTable().reg (q1);
        x.reg2 = pitchTable().reg (q2) + (p[Osc2Detune] ? 1 : 0);
        const double m = regToHz (1) * oscMod / fsOs;
        inc1[i] = std::min (0.499, x.reg1 * m); inc2[i] = std::min (0.499, x.reg2 * m);
    }

    void updateEnv (Voice& x)
    {
        x.vcf.tick ({ p[FA], p[FD], p[FB], p[FSl], p[FS], p[FR] });
        x.vca.tick ({ p[AA], p[AD], p[AB], p[ASl], p[AS], p[AR] });

        // VCA: volume and after touch scale the envelope, the result clips at 8 bit
        const int vol = (((at * p[AtVca]) >> 1) + 64) * expr * 2 >> 8;
        const int a = std::min (255, (x.vca.level >> 8) * vol * 4 >> 8);
        x.ampCv = a / 255.0f * (float) x.velVca / 15.0f;

        const int depth = p[EgInt] ? p[EgInt] * 8 + 7 : 0;
        const float eg = (float) ((x.vcf.level >> 8) * depth >> 8) * (float) x.velVcf / 15.0f;   // 4-bit reference of the DAC
        int kt = 0;
        if (p[KbdTrack] == 1) kt = (x.pitch * 2 >> 8) - 18;
        if (p[KbdTrack] == 2) kt = (x.pitch * 4 >> 8) - 36;
        if (p[KbdTrack] == 3) kt = (x.pitch * 8 >> 8) - 72;
        const int cv = std::max (0, std::min (255, cutBase + kt));
        const int vi = (int) (&x - v);
        x.ampCv *= std::exp2 (analog * 0.25f * tol[vi].amp);                     // up to 1.5 dB
        x.cutCv = (float) cv + analog * (6.0f * tol[vi].cut + 2.0f * x.drift)   // up to 3 semitones plus drift
                  + (p[EgPolarity] ? -eg : eg);                         // same scale as the cutoff DAC value
    }

    // ANALOG: fixed tolerances per voice (the same in every instance, so projects recall identically).
    // Values run from -1 to 1 and average zero, so the overall tone keeps its balance.
    struct Tol { float cut, amp, time, res; };
    static constexpr Tol tol[nv] = {
        {  0.35f, -0.50f,  0.60f, -0.30f }, { -0.80f,  0.25f, -0.35f,  0.75f }, {  1.00f, -0.15f, -0.90f,  0.10f }, { -0.25f,  0.90f,  0.20f, -0.85f },
        {  0.60f, -1.00f,  0.95f,  0.50f }, { -1.00f,  0.45f, -0.55f, -0.45f }, {  0.15f,  0.65f,  0.40f,  1.00f }, { -0.05f, -0.60f, -0.35f, -0.75f } };

    int cutBase = 255; double oscMod = 1;

    void stepMg()
    {
        const int w = p[MgWave], f = p[MgFreq];
        if (mgWait > 0) { if (--mgWait == 0) { mgLevel = 0x8000; mgDir = 0; } }
        else if (w == 3) { if (--mgSqCnt <= 0) { mgLevel = mgLevel >= 0x8000 ? 0 : 0xffff; mgSqCnt = tab::mgSq[f]; } }
        else if (w == 1) { mgLevel -= tab::mgFreq[f] * 64; if (mgLevel < 0) mgLevel = 0xffff; }
        else if (w == 2) { mgLevel += tab::mgFreq[f] * 64; if (mgLevel > 0xffff) mgLevel = 0; }
        else if (mgDir)  { mgLevel += tab::mgFreq[f] * 128; if (mgLevel > 0xffff) { mgLevel = 0xffff; mgDir = 0; } }
        else             { mgLevel -= tab::mgFreq[f] * 128; if (mgLevel < 0) { mgLevel = 0; mgDir = 1; } }
    }

    void controlFrame()
    {
        ++frame;
        stepMg();
        const int m = mgLevel >> 8;
        const bool mgOn = mgWait == 0;

        // OSC modulation: joystick, after touch and programmed depth share a 7-bit sum
        const int j4 = quant (joyOsc), v4 = quant (joyVcf);
        const int atO = p[AtOsc] == 0 ? 0 : p[AtOsc] == 1 ? at >> 2 : p[AtOsc] == 2 ? at >> 1 : at;
        const int dO = std::min (127, atO + j4 + (mgOn ? p[MgOsc] * 4 : 0));
        const int modO = ((m * 2 * dO >> 8) - dO) >> 1;                 // -64..63
        oscMod = std::exp2 (modO / 64.0 * (1.12 / 12.0));

        const int atV = p[AtVcf] == 0 ? 0 : p[AtVcf] == 1 ? at >> 3 : p[AtVcf] == 2 ? at >> 2 : at >> 1;
        const int dV = std::min (127, v4 + (mgOn ? p[MgVcf] * 4 : 0));
        cutBase = (p[Cutoff] + 1) * 4 + (p[BendVcf] ? joyX * 2 - 128 : 0) + atV + (m * dV >> 8) - (dV >> 1);

        // delay clock
        dlPh += tab::mgFreq[p[DlModFreq]] * 32; if (dlPh > 0xffff) { dlPh &= 0xffff; dlFlip = ! dlFlip; }
        const int tri = dlFlip ? dlPh >> 8 : 255 - (dlPh >> 8);
        const int dac = 120 - 8 * p[DlFactor] + (tri * p[DlModInt] * 4 >> 8);
        dlSpeed = 1.0 / delayRatio (dac);

        for (int i = 0; i < nv; ++i)
        {
            auto& x = v[i];
            if (((frame + i) & 1) == 0)                                  // pitch jobs run every second frame
            {
                if (x.pitch != x.target)
                {
                    if (portaOn && p[PortaTime] > 0)
                    { const int s = tab::porta[p[PortaTime]]; x.pitch = x.pitch < x.target ? std::min (x.target, x.pitch + s) : std::max (x.target, x.pitch - s); }
                    else x.pitch = x.target;
                }
                if (x.bend > 0) x.bend = std::max (0, x.bend - ((tab::abInt[p[AbInt]] * tab::abTime[p[AbTime]] >> 1) + 1));
            }
            updatePitch (i);
            if (analog <= 0) { x.envAcc = 0; x.drift = 0; updateEnv (x); continue; }
            // slow wander of the filter, and envelopes that run up to 15 % faster or slower
            if ((frame + 31 * i) % 200 == 0) x.driftTo = (float) (randomPhase() * 2 - 1);
            x.drift += 0.004f * (x.driftTo - x.drift);
            x.envAcc += 1.0 + 0.15 * analog * tol[i].time;
            while (x.envAcc >= 1) { x.envAcc -= 1; updateEnv (x); }
        }
    }
};

} // namespace dw
