// SysEx and state checks on the real processor.
#include "../src/Processor.h"
using namespace juce;
static int fails = 0;
static void check (bool ok, const char* n) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", n); fails += ! ok; }
static std::vector<uint8> dump (int seed) { std::vector<uint8> b { 0xf0, 0x42, 0x32, 0x03, 0x40 }; for (int i = 0; i < dw::NumParams; ++i) b.push_back ((uint8) ((seed * 7 + i * 5) % (dw::info (i).max + 1))); b.push_back (0xf7); return b; }
static bool same (const DwProcessor::Program& pr, int seed) { auto& v = pr.v; auto d = dump (seed); for (int i = 0; i < dw::NumParams; ++i) if (i != dw::ParamMemory && v[(size_t) i] != d[(size_t) i + 5]) return false; return true; }
static bool current (DwProcessor& p, int seed) { auto d = dump (seed); for (int i = 0; i < dw::NumParams; ++i) if (i != dw::ParamMemory && p.value (i) != d[(size_t) i + 5]) return false; return true; }
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; DwProcessor p; p.prepareToPlay (48000, 512); AudioBuffer<float> a (2, 512);
    auto pump = [] { MessageManager::getInstance()->runDispatchLoopUntil (60); };
    auto send = [&] (std::vector<uint8> b) { MidiBuffer m; m.addEvent (MidiMessage (b.data(), (int) b.size()), 0); p.processBlock (a, m); return m; };

    TemporaryFile one (".syx"), bank (".syx"), junk (".syx"), ex (".syx");
    auto d = dump (3); one.getFile().replaceWithData (d.data(), d.size());
    check (p.importSyx (one.getFile()) && current (p, 3), "Datei mit einem Programm");
    MemoryBlock mb; for (int i = 0; i < 64; ++i) { auto x = dump (i); mb.append (x.data(), x.size()); const uint8 w[] { 0xf0, 0x42, 0x32, 0x03, 0x11, (uint8) i, 0xf7 }; mb.append (w, 7); }
    bank.getFile().replaceWithData (mb.getData(), mb.getSize());
    bool ok = p.importSyx (bank.getFile()); for (int i = 0; i < 64; ++i) ok &= same (p.programs[(size_t) i], i) ; check (ok, "Datei mit 64 Programmen");
    junk.getFile().replaceWithText ("nothing here"); check (! p.importSyx (junk.getFile()), "fremde Datei wird abgelehnt");
    check (p.exportSyx (ex.getFile()) && p.importSyx (ex.getFile()) && current (p, 0), "Export und Import");

    send (dump (9)); pump(); check (current (p, 9), "Dump ueber MIDI (40H)");
    send ({ 0xf0, 0x42, 0x30, 0x03, 0x41, dw::Cutoff, 17, 0xf7 }); pump(); check (p.value (dw::Cutoff) == 17, "Parameter ueber MIDI (41H)");
    auto r = send ({ 0xf0, 0x42, 0x30, 0x03, 0x10, 0xf7 }); check (r.getNumEvents() == 1 && (*r.begin()).numBytes == 57, "Dump-Anforderung (10H) wird beantwortet");
    for (int i = 0; i < 64; ++i) { send (dump (63 - i)); send ({ 0xf0, 0x42, 0x30, 0x03, 0x11, (uint8) i, 0xf7 }); } pump(); pump();
    ok = true; for (int i = 0; i < 64; ++i) ok &= same (p.programs[(size_t) i], 63 - i); check (ok, "Bank ueber MIDI mit Schreibbefehl (11H)");

    {   // random sounds
        DwProcessor q; q.selectProgram (2); const auto before = [&] { std::vector<int> v; for (int i = 0; i < dw::NumParams; ++i) v.push_back (q.value (i)); return v; }; const auto v0 = before();
        q.locks = 1 << 2 | 1 << 6; q.randomise (0); const auto v1 = before(); bool kept = true, moved = false;
        for (int i = 0; i < dw::NumParams; ++i) { const int s = dw::info (i).number / 10; if (s == 3 || s == 7) kept &= v1[(size_t) i] == v0[(size_t) i]; else moved |= v1[(size_t) i] != v0[(size_t) i]; }
        check (kept && moved && q.editName.isNotEmpty(), "Zufall laesst gesperrte Gruppen stehen");
        q.vary (0.3f); check (before() != v1, "Variation aendert den Klang"); q.goBack(); check (before() == v1, "Zurueck nach Variation"); q.goBack(); check (before() == v0 && ! q.canGoBack() && q.editName.isEmpty(), "Zurueck zum Ausgangsklang");
        q.locks = 0; int quiet = 0, hot = 0; q.prepareToPlay (44100, 512);
        for (int n = 0; n < 160; ++n)
        {
            if (n % 8 == 7) q.vary (1.0f); else q.randomise (1 + n % (dw::NumTypes - 1));
            AudioBuffer<float> x (2, 512); double best = 0, sum = 0; float pk = 0; const int note = q.value (dw::Osc1Oct) ? 60 : 48; { MidiBuffer m; m.addEvent (MidiMessage::allNotesOff (1), 0); m.addEvent (MidiMessage::noteOn (1, note, (uint8) 100), 1); q.processBlock (x, m); }
            for (int k = 1; k <= 110; ++k) { MidiBuffer m; q.processBlock (x, m); sum += std::pow (x.getRMSLevel (0, 0, 512), 2); pk = jmax (pk, x.getMagnitude (0, 512)); if (k % 22 == 0) { best = jmax (best, sum / 22); sum = 0; } }
            { MidiBuffer m; m.addEvent (MidiMessage::noteOff (1, note), 0); q.processBlock (x, m); for (int k = 0; k < 200 && q.voicesOn > 0; ++k) { MidiBuffer e; q.processBlock (x, e); } }
            quiet += best < 1e-4; hot += pk > 1.0f;
        }
        std::printf ("      von 160 Zufallsklaengen unter -40 dB: %d, ueber Vollaussteuerung: %d\n", quiet, hot); check (quiet == 0 && hot == 0, "Zufallsklaenge hoerbar und nicht uebersteuert");
        q.programmerOpen = true; q.randomise (1); MemoryBlock s; q.getStateInformation (s); DwProcessor z; z.setStateInformation (s.getData(), (int) s.getSize()); check (z.programmerOpen && z.editName == q.editName, "Aufgeklappt und Klangname im Projekt");
    }

    MemoryBlock st; p.getStateInformation (st); DwProcessor q; q.setStateInformation (st.getData(), (int) st.getSize());
    ok = q.program.load() == p.program.load(); for (int i = 0; i < 64; ++i) ok &= same (q.programs[(size_t) i], 63 - i); for (int i = 0; i < dw::NumParams; ++i) ok &= q.value (i) == p.value (i); check (ok, "Projekt speichern und laden");
    for (int f = 1; f < argc; ++f)                                   // optional: real bank files
    {
        const File file (File::getCurrentWorkingDirectory().getChildFile (argv[f])); MemoryBlock raw; file.loadFileAsData (raw);
        auto* d2 = static_cast<const uint8*> (raw.getData()); bool good = p.importSyx (file); int k = 0;
        for (size_t i = 0; i + 57 <= raw.getSize() && k < 64; ++i)
            if (d2[i] == 0xf0 && d2[i + 4] == 0x40) { for (int q2 = 0; q2 < dw::NumParams; ++q2) good &= p.programs[(size_t) k].v[(size_t) q2] == jlimit (0, dw::info (q2).max, (int) d2[i + 5 + (size_t) q2]); ++k; }
        std::printf ("%s  %s: %d Programme\n", good && k == 64 ? "ok  " : "FAIL", file.getFileName().toRawUTF8(), k); fails += ! (good && k == 64);
    }
    return fails != 0;
}
