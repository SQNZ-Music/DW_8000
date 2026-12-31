#pragma once
// The 51 programme parameters in SysEx order, with the panel numbers of the hardware.
#include <string>
#include <cstdio>

namespace dw {

enum P {
    Osc1Oct, Osc1Wave, Osc1Level, AbSelect, AbMode, AbTime, AbInt,
    Osc2Oct, Osc2Wave, Osc2Level, Osc2Interval, Osc2Detune, NoiseLevel,
    AssignMode, ParamMemory,
    Cutoff, Resonance, KbdTrack, EgPolarity, EgInt,
    FA, FD, FB, FSl, FS, FR, FVel,
    AA, AD, AB, ASl, AS, AR, AVel,
    MgWave, MgFreq, MgDelay, MgOsc, MgVcf,
    BendOsc, BendVcf,
    DlTime, DlFactor, DlFeedback, DlModFreq, DlModInt, DlLevel,
    PortaTime, AtOsc, AtVcf, AtVca,
    NumParams
};

struct Info { int number; int max; int def; const char* name; const char* label; };

inline const Info& info (int i)
{
    static const Info t[NumParams] = {
        {11, 2, 1,"OSC1 Octave","OCTAVE"}, {12,15, 0,"OSC1 Waveform","WAVEFORM"}, {13,31,31,"OSC1 Level","LEVEL"},
        {14, 3, 0,"Auto Bend Select","A.BEND SEL"}, {15, 1, 0,"Auto Bend Mode","A.BEND MODE"},
        {16,31, 0,"Auto Bend Time","A.BEND TIME"}, {17,31, 0,"Auto Bend Intensity","A.BEND INT"},
        {21, 2, 1,"OSC2 Octave","OCTAVE"}, {22,15, 0,"OSC2 Waveform","WAVEFORM"}, {23,31, 0,"OSC2 Level","LEVEL"},
        {24, 4, 0,"OSC2 Interval","INTERVAL"}, {25, 6, 2,"OSC2 Detune","DETUNE"}, {26,31, 0,"Noise Level","NOISE LEVEL"},
        { 0, 3, 0,"Key Assign Mode","KEY ASSIGN"}, { 0,63,15,"Parameter Number Memory",""},
        {31,63,63,"VCF Cutoff","CUTOFF"}, {32,31, 0,"VCF Resonance","RESONANCE"}, {33, 3, 1,"VCF Keyboard Track","KBD TRACK"},
        {34, 1, 0,"VCF EG Polarity","EG POLARITY"}, {35,31, 0,"VCF EG Intensity","EG INTENSITY"},
        {41,31, 0,"VCF EG Attack","ATTACK"}, {42,31,16,"VCF EG Decay","DECAY"}, {43,31,16,"VCF EG Break Point","BREAK POINT"},
        {44,31,16,"VCF EG Slope","SLOPE"}, {45,31,16,"VCF EG Sustain","SUSTAIN"}, {46,31,12,"VCF EG Release","RELEASE"},
        {47, 7, 0,"VCF Velocity Sensitivity","VELOCITY"},
        {51,31, 0,"VCA EG Attack","ATTACK"}, {52,31,16,"VCA EG Decay","DECAY"}, {53,31,31,"VCA EG Break Point","BREAK POINT"},
        {54,31,16,"VCA EG Slope","SLOPE"}, {55,31,31,"VCA EG Sustain","SUSTAIN"}, {56,31,12,"VCA EG Release","RELEASE"},
        {57, 7, 3,"VCA Velocity Sensitivity","VELOCITY"},
        {61, 3, 0,"MG Waveform","WAVEFORM"}, {62,31,18,"MG Frequency","FREQUENCY"}, {63,31, 0,"MG Delay","DELAY"},
        {64,31, 0,"MG to OSC","OSC"}, {65,31, 0,"MG to VCF","VCF"},
        {66,12, 2,"Bend OSC","BEND OSC"}, {67, 1, 0,"Bend VCF","BEND VCF"},
        {71, 7, 3,"Delay Time","TIME"}, {72,15, 8,"Delay Factor","FACTOR"}, {73,15, 0,"Delay Feedback","FEEDBACK"},
        {74,31, 8,"Delay Mod Frequency","MOD FREQ"}, {75,31, 0,"Delay Mod Intensity","MOD INT"}, {76,15, 0,"Delay Effect Level","EFF LEVEL"},
        {77,31, 0,"Portamento Time","PORTAMENTO"},
        {81, 3, 0,"After Touch OSC MG","OSC MG"}, {82, 3, 0,"After Touch VCF","VCF"}, {83, 3, 0,"After Touch VCA","VCA"},
    };
    return t[i];
}

inline std::string valueText (int i, int v)
{
    static const char* oct[]  = {"16'","8'","4'","4'"};
    static const char* sel[]  = {"OFF","OSC1","OSC2","BOTH"};
    static const char* iv[]   = {"UNISON","MIN 3RD","MAJ 3RD","4TH","5TH"};
    static const char* kt[]   = {"0","1/4","1/2","1"};
    static const char* mg[]   = {"TRI","SAW DN","SAW UP","SQUARE"};
    static const char* as[]   = {"POLY 1","POLY 2","UNISON 1","UNISON 2"};
    static const char* tm[]   = {"4ms","8ms","16ms","32ms","64ms","128ms","256ms","512ms"};
    char b[24];
    switch (i)
    {
        case Osc1Oct: case Osc2Oct: return oct[v & 3];
        case Osc1Wave: case Osc2Wave: std::snprintf (b, sizeof b, "%d", v + 1); return b;
        case AbSelect:     return sel[v & 3];
        case AbMode:       return v ? "DOWN" : "UP";
        case Osc2Interval: return iv[v % 5];
        case KbdTrack:     return kt[v & 3];
        case EgPolarity:   return v ? "INV" : "NORM";
        case MgWave:       return mg[v & 3];
        case AssignMode:   return as[v & 3];
        case BendVcf:      return v ? "ON" : "OFF";
        case DlTime:       return tm[v & 7];
        default: std::snprintf (b, sizeof b, "%d", v); return b;
    }
}

// What the two-digit value display shows (the hardware counts some switches from 1).
inline int displayValue (int i, int v)
{
    switch (i)
    {
        case Osc1Oct: case Osc2Oct: return v == 0 ? 16 : v == 1 ? 8 : 4;
        case Osc1Wave: case Osc2Wave: case AbMode: case EgPolarity: return v + 1;
        case Osc2Interval: return v < 2 ? 1 + 2 * v : v + 1;
        default: return v;
    }
}

} // namespace dw
