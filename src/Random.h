#pragma once
// Random programmes. Each type draws from ranges that suit it, so the result is playable rather than noise.
#include "Params.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>

namespace dw {

enum SoundType { AnyType, Bass, Lead, Pad, Keys, Pluck, Brass, Effect, NumTypes };
inline const char* typeName (int t) { static const char* n[] = { "ANY", "BASS", "LEAD", "PAD", "KEYS", "PLUCK", "BRASS", "EFFECT" }; return n[t % NumTypes]; }

// parameters that name a choice rather than an amount
inline bool isChoice (int i)
{
    switch (i)
    {
        case Osc1Oct: case Osc1Wave: case AbSelect: case AbMode: case Osc2Oct: case Osc2Wave: case Osc2Interval: case AssignMode: case ParamMemory:
        case KbdTrack: case EgPolarity: case MgWave: case BendOsc: case BendVcf: case DlTime: return true;
        default: return false;
    }
}

class SoundMaker
{
public:
    explicit SoundMaker (uint32_t seed = std::random_device{}()) : g (seed) {}

    // Fills p with a new programme and returns the type that was used.
    int generate (int type, int* p)
    {
        if (type <= AnyType || type >= NumTypes) type = r (Bass, Effect);
        for (int i = 0; i < NumParams; ++i) p[i] = info (i).def;
        auto env = [&] (int a, int alo, int ahi, int dlo, int dhi, int blo, int bhi, int slo, int shi, int suslo, int sushi, int rlo, int rhi)
        { p[a] = r (alo, ahi); p[a + 1] = r (dlo, dhi); p[a + 2] = r (blo, bhi); p[a + 3] = r (slo, shi); p[a + 4] = r (suslo, sushi); p[a + 5] = r (rlo, rhi); };
        auto delay = [&] (int tlo, int thi, int fbhi, int lhi) { p[DlTime] = r (tlo, thi); p[DlFactor] = r (3, 15); p[DlFeedback] = r (0, fbhi); p[DlModFreq] = r (4, 14); p[DlModInt] = r (0, 14); p[DlLevel] = r (0, lhi); };

        p[Osc1Wave] = r (0, 15); p[Osc2Wave] = r (0, 15); p[Osc1Level] = r (25, 31); p[Osc2Level] = chance (.85) ? r (14, 28) : 0; p[Osc2Detune] = r (1, 4);
        p[MgWave] = 0; p[MgFreq] = r (16, 23); p[BendOsc] = 2; p[AtOsc] = r (0, 1); p[AtVcf] = r (0, 1);
        switch (type)
        {
            case Bass:
                p[Osc1Oct] = chance (.75) ? 0 : 1; p[Osc2Oct] = chance (.6) ? 0 : 1; p[Cutoff] = r (8, 26); p[Resonance] = chance (.3) ? r (14, 24) : r (0, 12); p[KbdTrack] = r (1, 2); p[EgInt] = r (8, 22);
                env (FA, 0, 0, 11, 17, 6, 16, 6, 18, 2, 14, 4, 9); p[FVel] = r (2, 7); env (AA, 0, 0, 14, 18, 20, 31, 14, 22, 12, 31, 4, 8); p[AVel] = r (2, 5);
                p[AssignMode] = chance (.3) ? 2 : 1; delay (0, 2, 3, 6); break;
            case Lead:
                p[Osc1Oct] = 1; p[Osc2Oct] = r (0, 2); if (chance (.2)) p[Osc2Interval] = r (3, 4); p[Cutoff] = r (22, 42); p[Resonance] = chance (.3) ? r (14, 22) : r (0, 12); p[KbdTrack] = 2; p[EgInt] = r (4, 16);
                env (FA, 0, 8, 14, 19, 14, 22, 14, 20, 12, 22, 7, 12); p[FVel] = r (2, 5); env (AA, 0, 5, 14, 18, 26, 31, 14, 20, 26, 31, 7, 11); p[AVel] = r (1, 4);
                p[AssignMode] = r (1, 3); p[PortaTime] = chance (.6) ? r (3, 12) : 0; p[MgDelay] = r (8, 18); p[MgOsc] = r (1, 3); p[AtOsc] = r (1, 3); delay (4, 6, 8, 10); 
                if (chance (.3)) { p[AbSelect] = r (1, 3); p[AbMode] = r (0, 1); p[AbTime] = r (4, 14); p[AbInt] = r (1, 3); } break;
            case Pad:
                p[Osc1Oct] = r (0, 1); p[Osc2Oct] = r (0, 2); if (chance (.15)) p[Osc2Interval] = 4; p[Osc2Detune] = r (3, 6); p[NoiseLevel] = chance (.25) ? r (1, 6) : 0; p[Cutoff] = r (20, 40); p[Resonance] = r (0, 15); p[KbdTrack] = r (1, 2); p[EgInt] = r (3, 14);
                env (FA, 12, 22, 18, 24, 18, 26, 18, 24, 16, 24, 16, 22); p[FVel] = r (0, 2); env (AA, 12, 19, 16, 20, 28, 31, 16, 20, 26, 31, 17, 22); p[AVel] = r (0, 2);
                p[MgFreq] = r (6, 20); p[MgDelay] = r (0, 12); p[MgOsc] = r (0, 2); p[MgVcf] = chance (.4) ? r (1, 6) : 0; p[AtVcf] = r (0, 2); delay (3, 6, 8, 12); p[DlLevel] = r (6, 12); break;
            case Keys:
                p[Osc1Oct] = 1; p[Osc2Oct] = r (1, 2); p[Cutoff] = r (24, 44); p[Resonance] = r (0, 10); p[KbdTrack] = r (2, 3); p[EgInt] = r (5, 16);
                env (FA, 0, 0, 16, 21, 8, 16, 18, 24, 0, 8, 10, 15); p[FVel] = r (4, 7); env (AA, 0, 0, 17, 21, 16, 24, 21, 25, 0, 8, 10, 15); p[AVel] = r (4, 7); delay (3, 4, 2, 9); break;
            case Pluck:
                p[Osc1Oct] = 1; p[Osc2Oct] = r (1, 2); if (chance (.15)) p[Osc2Interval] = r (1, 4); p[Cutoff] = r (16, 38); p[Resonance] = r (0, 18); p[KbdTrack] = r (2, 3); p[EgInt] = r (10, 22);
                env (FA, 0, 0, 11, 17, 5, 12, 14, 20, 0, 3, 9, 14); p[FVel] = r (3, 6); env (AA, 0, 0, 14, 18, 14, 22, 18, 23, 0, 0, 10, 16); p[AVel] = r (3, 6); delay (4, 7, 10, 12); break;
            case Brass:
                p[Osc1Oct] = r (0, 1); p[Osc2Oct] = 1; p[Osc2Detune] = r (2, 5); p[Cutoff] = r (12, 24); p[Resonance] = r (0, 9); p[KbdTrack] = 2; p[EgInt] = r (13, 22);
                env (FA, 6, 12, 15, 19, 18, 24, 16, 20, 16, 22, 8, 14); p[FVel] = r (3, 6); env (AA, 3, 9, 14, 18, 28, 31, 14, 18, 26, 31, 8, 13); p[AVel] = r (2, 4);
                p[MgDelay] = r (10, 18); p[MgOsc] = r (0, 2); p[AtVcf] = r (1, 2); if (chance (.3)) p[AssignMode] = 3; delay (3, 5, 4, 7); break;
            default:
                p[Osc1Oct] = r (0, 2); p[Osc2Oct] = r (0, 2); p[Osc2Interval] = r (0, 4); p[Osc2Detune] = r (0, 6); p[NoiseLevel] = chance (.5) ? r (5, 31) : 0; p[Cutoff] = r (12, 52); p[Resonance] = r (0, 28); p[KbdTrack] = r (0, 3); p[EgInt] = r (0, 24); p[EgPolarity] = chance (.2);
                env (FA, 0, 24, 14, 26, 8, 28, 14, 26, 6, 26, 12, 24); p[FVel] = r (0, 4); env (AA, 0, 17, 15, 24, 22, 31, 16, 24, 14, 31, 12, 24); p[AVel] = r (0, 3);
                if (chance (.6)) { p[AbSelect] = r (1, 3); p[AbMode] = r (0, 1); p[AbTime] = r (6, 28); p[AbInt] = r (2, 31); }
                p[MgWave] = r (0, 3); p[MgFreq] = r (2, 28); p[MgOsc] = chance (.5) ? r (1, 14) : 0; p[MgVcf] = chance (.6) ? r (3, 20) : 0; p[BendOsc] = r (2, 12); delay (3, 7, 12, 13); break;
        }
        audible (p);
        return type;
    }

    // Moves the current values, amount 0..1.
    void vary (int* p, float amount)
    {
        amount = std::clamp (amount, 0.02f, 1.0f);
        std::normal_distribution<float> n (0, 1);
        for (int i = 0; i < NumParams; ++i)
        {
            if (i == ParamMemory || i == AssignMode) continue;
            const int max = info (i).max;
            if (isChoice (i)) { if (chance (0.35 * amount)) p[i] = r (0, max); continue; }
            if (! chance (0.3 + 0.6 * amount)) continue;
            int d = (int) std::lround (n (g) * amount * 0.3f * (float) max); if (d == 0) d = chance (.5) ? 1 : -1;
            p[i] = std::clamp (p[i] + d, 0, max);
        }
        audible (p);
    }

private:
    std::mt19937 g;
    int r (int lo, int hi) { return std::uniform_int_distribution<int> (lo, hi) (g); }
    bool chance (double c) { return std::uniform_real_distribution<double> (0, 1) (g) < c; }

    // keeps a programme from ending up silent
    static void audible (int* p)
    {
        if (std::max (p[Osc1Level], p[Osc2Level]) < 22) p[Osc1Level] = 26;
        p[AA] = std::min (p[AA], 20);
        if (std::max (p[AB], p[AS]) < 14) p[AB] = 18;
        if (p[AD] < 9) p[AD] = 9;
        if (p[Cutoff] < 8) p[Cutoff] = 8;
        if (p[EgPolarity] && p[Cutoff] < 40) p[Cutoff] = 40;
        if (! p[EgPolarity] && p[Cutoff] + p[EgInt] < 22) p[EgInt] = 22 - p[Cutoff];
    }
};

} // namespace dw
