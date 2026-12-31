// Offline checks:  test [folder with ROM images] [output folder for WAV files]
#include "../src/Engine.h"
#include "../src/Presets.h"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
using namespace dw;
static int fails = 0;
static void check (bool ok, const char* n, double got, double want) { std::printf ("%s  %-44s %10.4f  (soll %.4f)\n", ok ? "ok  " : "FAIL", n, got, want); fails += ! ok; }
static void wav (const std::string& f, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    std::ofstream o (f, std::ios::binary); auto w = [&] (uint32_t v, int n) { o.write ((char*) &v, n); };
    uint32_t n = (uint32_t) l.size() * 4; o << "RIFF"; w (36 + n, 4); o << "WAVEfmt "; w (16, 4); w (1, 2); w (2, 2); w ((uint32_t) sr, 4); w ((uint32_t) sr * 4, 4); w (4, 2); w (16, 2); o << "data"; w (n, 4);
    for (size_t i = 0; i < l.size(); ++i) { w ((uint32_t) (int) (std::max (-1.f, std::min (1.f, l[i])) * 32767), 2); w ((uint32_t) (int) (std::max (-1.f, std::min (1.f, r[i])) * 32767), 2); }
}
int main (int c, char** a)
{
    auto rom = std::make_shared<WaveRom>(); int nrom = 0;
    if (c > 1) for (auto& e : std::filesystem::directory_iterator (a[1]))
    {
        std::ifstream f (e.path(), std::ios::binary); std::vector<char> b ((std::istreambuf_iterator<char> (f)), {});
        int s = WaveRom::identify ((uint8_t*) b.data(), b.size()); if (s >= 0) { rom->load (s, (uint8_t*) b.data()); ++nrom; }
    }
    std::printf ("ROMs erkannt: %d\n", nrom);
    const int sr = 48000; std::vector<float> L, R;
    auto run = [&] (Engine& e, double s) { size_t o = L.size(), n = (size_t) (s * sr); L.resize (o + n); R.resize (o + n); for (size_t i = 0; i < n; i += 64) e.process (&L[o + i], &R[o + i], (int) std::min<size_t> (64, n - i)); };

    { // pitch A4 = 440 Hz at 8'
        for (int nt : { 33, 57, 69, 81, 96 })
        {
            int reg = pitchTable().reg ((nt - 24) * 64 + 353 + 31 + 768); double want = 440 * std::pow (2, (nt - 69) / 12.0);
            double cents = 1200 * std::log2 (regToHz (reg) / want); check (std::abs (cents) < 12, "Tonhoehe Abweichung in Cent", cents, 0);
        }
        Engine e; e.rom = rom; e.p[Osc1Wave] = 15; e.prepare (sr); e.noteOn (69, 100); L.clear(); R.clear(); run (e, 1.2);
        int z = 0; for (int i = sr / 5; i < sr / 5 + sr; ++i) z += L[i - 1] < 0 && L[i] >= 0; check (std::abs (z - 440) <= 2, "gerenderte Frequenz A4", z, 440);
    }
    { // envelope timing
        Env v; v.trigger(); int n = 0; Env::Set q { 31, 0, 31, 0, 31, 0 }; while (v.state == 1) { v.tick (q); ++n; } check (n == 1681, "Attack 31 in Frames", n, 1681); std::printf ("      = %.2f s\n", n * kFrameSec);
        v.trigger(); q = { 0, 16, 10, 16, 20, 16 }; int seen = 0; for (n = 0; n < 9000 && v.state != 5; ++n) { v.tick (q); seen |= 1 << v.state; } check (seen & 8, "Slope aufwaerts bei Break < Sustain", seen, 0); check (v.level >> 8 == 160, "Sustainpegel", v.level >> 8, 160);
        v.release(); for (n = 0; v.state && n < 99999; ++n) v.tick (q); check (v.state == 0, "Release endet", n * kFrameSec, 0);
    }
    for (auto [cut, want] : { std::pair<int, double> { 32, 523.25 }, { 44, 2093.0 } })          // factory calibration
    {
        Engine e; e.rom = rom; e.p[Osc1Level] = 0; e.p[NoiseLevel] = 2; e.p[Resonance] = 31; e.p[Cutoff] = cut; e.p[KbdTrack] = 0; e.p[AVel] = 0; e.prepare (sr); e.noteOn (60, 100);
        L.clear(); R.clear(); run (e, .3); e.p[NoiseLevel] = 0; run (e, 2.2); int z = 0; float pk = 0; for (size_t i = L.size() - (size_t) sr; i < L.size(); ++i) { z += L[i - 1] < 0 && L[i] >= 0; pk = std::max (pk, L[i]); }
        check (std::abs (z / want - 1) < .015, "Eigenschwingung Hz", z, want);
        Engine o; o.rom = rom; o.p[Osc1Wave] = 15; o.p[Cutoff] = 63; o.p[KbdTrack] = 0; o.p[AVel] = 0; o.prepare (sr); o.noteOn (cut == 32 ? 72 : 96, 100); L.clear(); R.clear(); run (o, 1); float ps = 0; for (size_t i = L.size() / 2; i < L.size(); ++i) ps = std::max (ps, L[i]);
        check (std::abs (pk / ps - .9 / .7) < .2, "Pegel Eigenschwingung zu Oszillator", pk / ps, .9 / .7);
    }
    { // ANALOG: audible spread when up, balanced on average
        auto render = [&] (float amount) { Engine e; e.rom = rom; loadPreset (9, e.p); e.analog = amount; e.prepare (sr); L.clear(); R.clear(); e.noteOn (48, 100); run (e, 1.5); return L; };
        auto level = [] (const std::vector<float>& x) { double s = 0; for (float y : x) s += y * y; return 10 * std::log10 (s / (double) x.size()); };
        auto a0 = render (0), a1 = render (0), b = render (1); check (a0 == a1, "ANALOG 0 reproduzierbar", 0, 0);
        std::vector<float> d (a0.size()); for (size_t i = 0; i < d.size(); ++i) d[i] = b[i] - a0[i];
        check (level (d) - level (a0) > -20, "ANALOG 100 hoerbar, Differenz dB", level (d) - level (a0), 0); check (std::abs (level (b) - level (a0)) < 2.5, "ANALOG aendert Lautstaerke kaum, dB", level (b) - level (a0), 0);
    }
    { // assigner
        Engine e; e.rom = rom; e.prepare (sr); e.p[AssignMode] = 1; L.clear(); R.clear();
        e.noteOn (60, 90); run (e, .01); e.noteOff (60); e.noteOn (62, 90); check (e.voice (0).id == 62, "Poly 2 nimmt Stimme 1 wieder", e.voice (0).id, 62);
        e.reset(); e.p[AssignMode] = 0; e.noteOn (60, 90); e.noteOff (60); e.noteOn (62, 90); check (e.voice (1).id == 62, "Poly 1 rotiert", e.voice (1).id, 62);
        for (int i = 0; i < 10; ++i) e.noteOn (40 + i, 90);
        int on = 0; for (int i = 0; i < 8; ++i) on += e.voice (i).id >= 0; check (on == 8, "8 Stimmen, Stehlen", on, 8);
        e.reset(); e.p[AssignMode] = 3; e.noteOn (50, 90); check (e.voice (0).reg1 < e.voice (6).reg1, "Unison verstimmt", e.voice (0).reg1, e.voice (6).reg1); e.noteOn (55, 90); check (e.voice (7).id == 55, "Unison letzte Note", e.voice (7).id, 55); e.noteOff (55); check (e.voice (7).id == 50, "Unison zurueck", e.voice (7).id, 50);
        e.allNotesOff(); e.reset(); e.p[AssignMode] = 0; ArpSettings ar; ar.on = true; ar.stepsPerSec = 10; e.setArp (ar); e.noteOn (60, 90); e.noteOn (64, 90); e.noteOn (67, 90);
        std::string s; int last = -1; for (int i = 0; i < 400; ++i) { run (e, .0025); for (int k = 0; k < 8; ++k) if (int id = e.voice (k).id; id >= 0 && id != last) { last = id; s += std::to_string (id) + " "; } } std::printf ("      Arpeggio: %s\n", s.c_str()); check (s.rfind ("60 64 67 64 60", 0) == 0, "Arpeggio auf/ab", 0, 0);
        e.noteOff (60); e.noteOff (64); e.noteOff (67); int left = 0; for (int i = 0; i < 8; ++i) left += e.voice (i).id >= 0; check (left == 0, "Arpeggio ohne Haenger", left, 0);
    }
    { // delay time
        for (int f : { 0, 15 }) { Delay d; d.prepare (sr); int at = 0; float pk = 0; for (int i = 0; i < sr; ++i) { float y = d.process (i == 0 ? 1.f : 0.f, .256, 1 + (120 - 8 * f) / 120.0, 0); if (std::abs (y) > pk) { pk = std::abs (y); at = i; } } double ms = at * 1000.0 / sr, w = f ? 256 : 128; check (std::abs (ms - w) < 1.5, "Delayzeit ms", ms, w); }
    }
    { // fuzz
        std::srand (1); bool bad = false; float pk = 0;
        for (int k = 0; k < 400; ++k) { Engine e; e.rom = rom; const int s = (k % 4 == 0) ? 192000 : 44100; for (int i = 0; i < NumParams; ++i) e.p[i] = std::rand() % (info (i).max + 1); e.waveBank = k & 1; e.analog = (float) (k % 3) / 2; e.prepare (s); float l[256], r[256];
            for (int b = 0; b < 60; ++b) { if (b % 5 == 0) e.noteOn (std::rand() % 128, 1 + std::rand() % 127); if (b % 7 == 0) e.noteOff (std::rand() % 128); e.setBend ((std::rand() % 200 - 100) / 100.f); e.setAfterTouch (std::rand() % 128); e.p[std::rand() % 13] = 0; e.process (l, r, 256); for (float x : l) { bad |= ! std::isfinite (x); pk = std::max (pk, std::abs (x)); } } }
        check (! bad, "Zufallstest ohne NaN, Spitze", pk, 0);
    }
    { // presets
        double worst = 0; int silent = 0; float hi = 0;
        for (int i = 0; i < numPresets; ++i)
        {
            Engine e; e.rom = rom; loadPreset (i, e.p); e.prepare (sr); L.clear(); R.clear(); auto t = std::chrono::steady_clock::now();
            if (e.p[AssignMode] >= 2 || i / 8 == 1) { for (int n : { 36, 36, 43, 48 }) { e.noteOn (n, 105); run (e, .4); e.noteOff (n); run (e, .1); } }
            else { for (int n : { 48, 60, 64, 67, 71 }) e.noteOn (n, 100); run (e, 2.2); for (int n : { 48, 60, 64, 67, 71 }) e.noteOff (n); }
            run (e, 1.5); worst = std::max (worst, std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / (L.size() / (double) sr));
            float pk = 0; double rms = 0; for (float x : L) { pk = std::max (pk, std::abs (x)); rms += x * x; } hi = std::max (hi, pk); silent += pk < .02f;
            std::printf ("      %d%d %-14s Spitze %.2f RMS %.3f\n", i / 8 + 1, i % 8 + 1, presetName (i), pk, std::sqrt (rms / L.size()));
            if (c > 2) wav (std::string (a[2]) + "/" + std::to_string (i / 8 + 1) + std::to_string (i % 8 + 1) + ".wav", L, R, sr);
        }
        check (silent == 0, "stumme Programme", silent, 0); check (hi < 1.0, "hoechste Spitze", hi, 1); check (worst < 0.5, "CPU-Anteil eines Kerns", worst, 0);
    }
    std::printf (fails ? "%d FEHLER\n" : "Alle Pruefungen bestanden\n", fails); return fails != 0;
}
