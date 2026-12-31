#include "Processor.h"
using namespace juce;

AudioProcessorValueTreeState::ParameterLayout DwProcessor::layout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    for (int i = 0; i < dw::NumParams; ++i)
    {
        if (i == dw::ParamMemory) continue;
        auto& f = dw::info (i);
        auto id = i == dw::AssignMode ? String ("assign") : "p" + String (f.number);
        l.add (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, (f.number ? String (f.number) + " " : String()) + f.name, 0, f.max, f.def,
               AudioParameterIntAttributes().withStringFromValueFunction ([i] (int v, int) { return String::fromUTF8 (dw::valueText (i, v).c_str()); })));
    }
    auto ch = [&] (const char* id, const char* n, StringArray c, int d) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, n, c, d)); };
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume", NormalisableRange<float> (0, 1), 0.8f));
    l.add (std::make_unique<AudioParameterInt>   (ParameterID { "tune", 1 }, "Tune", 0, 63, 31));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "analog", 1 }, "Analog", NormalisableRange<float> (0, 1), 0.0f,
           AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100)) + " %"; })));
    ch ("bank", "Wave Bank", { "Standard", "Expansion" }, 0);
    ch ("arpOn", "Arpeggiator", { "Off", "On" }, 0);
    ch ("arpLatch", "Arpeggiator Latch", { "Off", "On" }, 0);
    ch ("arpMode", "Arpeggiator Mode", { "Up/Down", "Assignable" }, 0);
    ch ("arpOct", "Arpeggiator Octave", { "1", "2", "Full" }, 0);
    ch ("arpClock", "Arpeggiator Clock", { "Internal", "Host 1/8", "Host 1/16", "Host 1/32" }, 0);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "arpSpeed", 1 }, "Arpeggiator Speed", NormalisableRange<float> (0.7f, 33, 0.01f, 0.4f), 7.0f));
    return l;
}

DwProcessor::DwProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DW8000", layout())
{
    for (int i = 0; i < dw::NumParams; ++i)
        if (i != dw::ParamMemory)
            synth[(size_t) i] = dynamic_cast<AudioParameterInt*> (apvts.getParameter (i == dw::AssignMode ? String ("assign") : "p" + String (dw::info (i).number)));
    auto raw = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pVol = raw ("volume"); pTune = raw ("tune"); pBank = raw ("bank"); pAnalog = raw ("analog"); aOn = raw ("arpOn"); aLatch = raw ("arpLatch");
    aAssign = raw ("arpMode"); aOct = raw ("arpOct"); aSpeed = raw ("arpSpeed"); aClock = raw ("arpClock");

    for (int i = 0; i < 64; ++i) { programs[(size_t) i].name = dw::presetName (i); dw::loadPreset (i, programs[(size_t) i].v.data()); }
    for (int i = 0; i < dw::NumParams; ++i) setValue (i, programs[0].v[(size_t) i]);
    scanRoms();
}

void DwProcessor::prepareToPlay (double sr, int)
{
    const SpinLock::ScopedLockType sl (romLock);
    engine.rom = rom; engine.setPhaseSeed ((uint32_t) Random::getSystemRandom().nextInt()); engine.prepare (sr); uiMidi.reset (sr);
}

// ---- programmes ------------------------------------------------------------------------------
void DwProcessor::setValue (int i, int v)
{
    if (auto* q = synth[(size_t) i]) { v = jlimit (0, dw::info (i).max, v); if (q->get() != v) q->setValueNotifyingHost (q->convertTo0to1 ((float) v)); }
}
void DwProcessor::selectProgram (int n)
{
    program = jlimit (0, 63, n); editName = {};
    auto pr = programs[(size_t) program.load()];
    for (int i = 0; i < dw::NumParams; ++i) setValue (i, pr.v[(size_t) i]);
}
void DwProcessor::writeProgram (int n, const String& name)
{
    auto& pr = programs[(size_t) n]; pr.name = name;
    for (int i = 0; i < dw::NumParams; ++i) if (synth[(size_t) i]) pr.v[(size_t) i] = value (i);
    program = n; editName = {}; updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}
bool DwProcessor::edited() const
{
    auto& pr = programs[(size_t) program.load()];
    for (int i = 0; i < dw::NumParams; ++i) if (synth[(size_t) i] && pr.v[(size_t) i] != value (i)) return true;
    return false;
}

// ---- random sounds ----------------------------------------------------------------------------
DwProcessor::Values DwProcessor::current() const { Values v {}; for (int i = 0; i < dw::NumParams; ++i) v[(size_t) i] = synth[(size_t) i] ? value (i) : 15; return v; }
void DwProcessor::apply (const Values& v) { for (int i = 0; i < dw::NumParams; ++i) setValue (i, v[(size_t) i]); }

// Plays one note on a separate engine, returns the loudest quarter second in dB.
double DwProcessor::loudness (const Values& v) const
{
    auto e = std::make_unique<dw::Engine>(); e->rom = rom; std::copy (v.begin(), v.end(), e->p); e->waveBank = (int) pBank->load(); e->prepare (44100); e->noteOn (v[dw::Osc1Oct] == 0 ? 48 : 60, 100);
    float l[256], r[256]; double best = 0;
    for (int w = 0; w < 5; ++w) { double s = 0; for (int i = 0; i < 43; ++i) { e->process (l, r, 256); for (float x : l) s += x * x; } best = jmax (best, s / (43 * 256)); }
    return 10 * std::log10 (best + 1e-12);
}
template <typename F> void DwProcessor::propose (F&& make, const String& name)
{
    const auto now = current(); Values best = now; double bestMiss = 1e9;
    for (int k = 0; k < 8 && bestMiss > 0; ++k)
    {
        Values v = now; make (v);
        for (int i = 0; i < dw::NumParams; ++i) if (const int s = dw::info (i).number / 10; s > 0 && (locks >> (s - 1) & 1)) v[(size_t) i] = now[(size_t) i];
        const double db = loudness (v), miss = jmax (0.0, -31.0 - db, db + 11.0);
        if (v != now && miss < bestMiss) { bestMiss = miss; best = v; }
    }
    if (best == now) return;
    if (history.size() >= 50) history.erase (history.begin());
    history.push_back ({ now, editName }); apply (best); editName = name;
}
void DwProcessor::randomise (int type)
{
    static const char* word[] = { "Amber", "Silver", "Velvet", "Hollow", "Neon", "Frost", "Copper", "Dusty", "Lunar", "Broken", "Golden", "Misty", "Iron", "Paper", "Violet", "Electric", "Distant", "Marble", "Smoky", "Crystal" };
    if (type <= 0 || type >= dw::NumTypes) type = 1 + Random::getSystemRandom().nextInt (dw::NumTypes - 1);
    const String t (dw::typeName (type));
    propose ([&] (Values& v) { maker.generate (type, v.data()); }, String (word[Random::getSystemRandom().nextInt (numElementsInArray (word))]) + " " + t.substring (0, 1) + t.substring (1).toLowerCase());
}
void DwProcessor::vary (float amount)
{
    auto n = editName.isNotEmpty() ? editName : programs[(size_t) program.load()].name; if (! n.endsWith (" Var")) n = n.substring (0, 20) + " Var";
    propose ([&] (Values& v) { maker.vary (v.data(), amount); }, n);
}
void DwProcessor::goBack() { if (history.empty()) return; auto h = history.back(); history.pop_back(); apply (h.v); editName = h.name; }

void DwProcessor::getStateInformation (MemoryBlock& mb)
{
    auto xml = std::make_unique<XmlElement> ("DW8000State");
    xml->setAttribute ("program", program.load()); xml->setAttribute ("editName", editName); xml->setAttribute ("programmer", programmerOpen);
    if (auto s = apvts.copyState().createXml()) xml->addChildElement (s.release());
    for (int i = 0; i < 64; ++i)
    {
        auto* e = xml->createNewChildElement ("P"); e->setAttribute ("n", i); e->setAttribute ("name", programs[(size_t) i].name);
        StringArray a; for (auto v : programs[(size_t) i].v) a.add (String (v));
        e->setAttribute ("v", a.joinIntoString (" "));
    }
    copyXmlToBinary (*xml, mb);
}
void DwProcessor::setStateInformation (const void* d, int n)
{
    auto xml = getXmlFromBinary (d, n);
    if (! xml || ! xml->hasTagName ("DW8000State")) return;
    program = jlimit (0, 63, xml->getIntAttribute ("program")); editName = xml->getStringAttribute ("editName").substring (0, 24); programmerOpen = xml->getBoolAttribute ("programmer"); history.clear();
    for (auto* e : xml->getChildWithTagNameIterator ("P"))
    {
        const int i = e->getIntAttribute ("n", -1); auto a = StringArray::fromTokens (e->getStringAttribute ("v"), " ", "");
        if (! isPositiveAndBelow (i, 64) || a.size() != dw::NumParams) continue;
        programs[(size_t) i].name = e->getStringAttribute ("name").substring (0, 24);
        for (int k = 0; k < dw::NumParams; ++k) programs[(size_t) i].v[(size_t) k] = jlimit (0, dw::info (k).max, a[k].getIntValue());
    }
    if (auto* s = xml->getChildByName (apvts.state.getType())) apvts.replaceState (ValueTree::fromXml (*s));
}

// ---- system exclusive: F0 42 3n 03 <function> ... F7 --------------------------------------------
MidiMessage DwProcessor::dumpMessage (int channel) const
{
    uint8 b[4 + dw::NumParams] { 0x42, (uint8) (0x30 | channel), 0x03, 0x40 };
    for (int i = 0; i < dw::NumParams; ++i) b[4 + i] = (uint8) (i == dw::ParamMemory ? 15 : value (i));
    return MidiMessage::createSysExMessage (b, (int) sizeof b);
}
bool DwProcessor::exportSyx (const File& f) const { auto m = dumpMessage (0); return f.replaceWithData (m.getRawData(), (size_t) m.getRawDataSize()); }

bool DwProcessor::importSyx (const File& f)
{
    MemoryBlock mb; if (f.getSize() > 1 << 20 || ! f.loadFileAsData (mb)) return false;
    auto* d = static_cast<const uint8*> (mb.getData()); const int n = (int) mb.getSize();
    int found = 0; const int need = 5 + dw::NumParams;                // F0 42 3n 03 40 + data
    std::vector<std::array<int, dw::NumParams>> in;
    for (int i = 0; i + need <= n; ++i)
        if (d[i] == 0xf0 && d[i + 1] == 0x42 && (d[i + 2] & 0xf0) == 0x30 && d[i + 3] == 0x03 && d[i + 4] == 0x40)
        {
            std::array<int, dw::NumParams> v {}; bool ok = true;
            for (int k = 0; k < dw::NumParams; ++k) { const int x = d[i + 5 + k]; ok &= x < 128; v[(size_t) k] = jlimit (0, dw::info (k).max, x); }
            if (ok) { in.push_back (v); ++found; i += need - 1; }
        }
    if (found == 0) return false;
    if (found == 1) { for (int k = 0; k < dw::NumParams; ++k) setValue (k, in[0][(size_t) k]); return true; }
    for (int i = 0; i < jmin (64, found); ++i) programs[(size_t) i] = { f.getFileNameWithoutExtension().substring (0, 14) + " " + String (i / 8 + 1) + String (i % 8 + 1), in[(size_t) i] };
    selectProgram (0);
    return true;
}

void DwProcessor::push (int kind, int a, int b)
{
    const auto s = fifo.write (1);
    if (s.blockSize1 > 0) cmds[(size_t) s.startIndex1] = { kind, a, b };
    else if (s.blockSize2 > 0) cmds[(size_t) s.startIndex2] = { kind, a, b };
}
void DwProcessor::handleAsyncUpdate()
{
    while (fifo.getNumReady() > 0)
    {
        Cmd c {}; { const auto s = fifo.read (1); c = cmds[(size_t) (s.blockSize1 > 0 ? s.startIndex1 : s.startIndex2)]; }
        if (c.kind == 0) setValue (c.a, c.b);
        else if (c.kind == 1) selectProgram (c.a);
        else writeProgram (c.a, "SysEx " + String (c.a / 8 + 1) + String (c.a % 8 + 1));
    }
}

void DwProcessor::handleMidi (const MidiMessage& m, MidiBuffer& out, int pos)
{
    if (m.isNoteOn())             engine.noteOn (m.getNoteNumber(), m.getVelocity());
    else if (m.isNoteOff())       engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())    engine.setBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure()) engine.setAfterTouch (m.getChannelPressureValue());
    else if (m.isProgramChange()) { push (1, m.getProgramChangeNumber() & 63, 0); triggerAsyncUpdate(); }
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    else if (m.isController())
    {
        const int v = m.getControllerValue();
        switch (m.getControllerNumber())
        {
            case 1:  engine.setOscMod (v); break;
            case 2:  engine.setVcfMod (v); break;
            case 7:  engine.setExpression (v); break;
            case 64: engine.setDamper (v >= 64); break;
            case 65: engine.setPortamento (v >= 64); break;
            default: break;
        }
    }
    else if (m.isSysEx())
    {
        auto* d = m.getSysExData(); const int n = m.getSysExDataSize();
        if (n < 4 || d[0] != 0x42 || (d[1] & 0xf0) != 0x30 || d[2] != 0x03) return;
        if (d[3] == 0x40 && n >= 4 + dw::NumParams) { for (int i = 0; i < dw::NumParams; ++i) push (0, i, d[4 + i]); triggerAsyncUpdate(); }
        else if (d[3] == 0x41 && n >= 6 && d[4] < dw::NumParams) { push (0, d[4], d[5]); triggerAsyncUpdate(); }
        else if (d[3] == 0x11 && n >= 5)                       // write request, answered with "write completed"
        {
            push (2, d[4] & 63, 0); triggerAsyncUpdate();
            const uint8 ok[] { 0x42, d[1], 0x03, 0x21 }; out.addEvent (MidiMessage::createSysExMessage (ok, 4), pos);
        }
        else if (d[3] == 0x10) out.addEvent (dumpMessage (d[1] & 15), pos);
    }
}

void DwProcessor::processBlock (AudioBuffer<float>& buf, MidiBuffer& midi)
{
    ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    keyboard.processNextMidiBuffer (midi, 0, n, true);
    { MidiBuffer ui; uiMidi.removeNextBlockOfMessages (ui, n); midi.addEvents (ui, 0, n, 0); }

    const SpinLock::ScopedTryLockType sl (romLock);
    if (! sl.isLocked() || buf.getNumChannels() < 2) { buf.clear(); midi.clear(); return; }

    for (int i = 0; i < dw::NumParams; ++i) if (synth[(size_t) i]) engine.p[i] = synth[(size_t) i]->get();
    if (engine.p[dw::AssignMode] != lastAssign) { lastAssign = engine.p[dw::AssignMode]; engine.assignModeChanged(); }
    engine.volume = pVol->load(); engine.analog = pAnalog->load(); engine.tune = (int) pTune->load(); engine.waveBank = (int) pBank->load();

    dw::ArpSettings a; a.on = *aOn > 0.5f; a.latch = *aLatch > 0.5f; a.assign = *aAssign > 0.5f; a.octaves = (int) aOct->load(); a.stepsPerSec = aSpeed->load();
    double host = -1;
    if (const int c = (int) aClock->load(); c > 0)
    {
        const double perQuarter = c == 1 ? 2 : c == 2 ? 4 : 8; double bpm = 120;
        if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition(); q && pos->getIsPlaying()) host = jmax (0.0, *q * perQuarter);
        }
        a.stepsPerSec = bpm / 60.0 * perQuarter;
    }
    engine.setArp (a); engine.setArpHostPosition (host);

    auto* L = buf.getWritePointer (0); auto* R = buf.getWritePointer (1);
    MidiBuffer out; int at = 0;
    for (const auto md : midi)
    {
        const int pos = jlimit (at, n, md.samplePosition);
        if (pos > at) { engine.process (L + at, R + at, pos - at); at = pos; if (host >= 0) engine.setArpHostPosition (host + at * a.stepsPerSec / getSampleRate()); }
        handleMidi (md.getMessage(), out, jmin (pos, jmax (0, n - 1)));
    }
    if (at < n) engine.process (L + at, R + at, n - at);
    for (int c = 2; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    midi.swapWith (out);
    voicesOn = engine.activeVoices();
}

// ---- wave ROMs --------------------------------------------------------------------------------
File DwProcessor::romFolder()
{
    auto d = File::getSpecialLocation (File::userApplicationDataDirectory);
   #if JUCE_MAC
    d = d.getChildFile ("Application Support");
   #endif
    return d.getChildFile ("DW8000").getChildFile ("ROMs");
}
void DwProcessor::swapRom (std::shared_ptr<dw::WaveRom> r)
{
    std::shared_ptr<const dw::WaveRom> old = rom, old2;               // freed outside the lock
    { const SpinLock::ScopedLockType sl (romLock); rom = r; old2 = engine.rom; engine.rom = rom; }
    ++romGeneration;
}
int DwProcessor::addRomFiles (const Array<File>& files, dw::WaveRom& r, bool copy)
{
    static const char* chip[] = { "HN613256P-T70", "HN613256P-T71", "HN613256P-CB4", "HN613256P-CB5", "EXP-1", "EXP-3", "EXP-2", "EXP-4" };
    int n = 0;
    for (auto& f : files)
    {
        if (f.getSize() != dw::WaveRom::romSize) continue;
        MemoryBlock mb; if (! f.loadFileAsData (mb)) continue;
        auto* d = static_cast<const uint8_t*> (mb.getData());
        const int s = dw::WaveRom::identify (d, mb.getSize());
        if (s < 0) continue;
        if (! r.loaded[(size_t) s]) { r.load (s, d); ++n; }
        if (copy) { romFolder().createDirectory(); auto t = romFolder().getChildFile (String (chip[s]) + ".bin"); if (t != f) t.replaceWithData (d, mb.getSize()); }
    }
    return n;
}
void DwProcessor::scanRoms()
{
    auto r = std::make_shared<dw::WaveRom>();
    Array<File> dirs { romFolder(), File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("DW8000 ROMs") };
    auto exe = File::getSpecialLocation (File::currentExecutableFile);
    dirs.add (exe.getParentDirectory().getSiblingFile ("Resources").getChildFile ("ROMs"));
    dirs.add (exe.getSiblingFile ("ROMs"));
    for (auto& d : dirs) if (d.isDirectory()) addRomFiles (d.findChildFiles (File::findFiles, false), *r, false);
    swapRom (r);
}
int DwProcessor::importRoms (const Array<File>& in)
{
    Array<File> files;
    for (auto& f : in) if (f.isDirectory()) files.addArray (f.findChildFiles (File::findFiles, false)); else files.add (f);
    auto r = std::make_shared<dw::WaveRom> (*rom);
    const int n = addRomFiles (files, *r, true);
    if (n > 0) swapRom (r);
    return n;
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DwProcessor(); }
