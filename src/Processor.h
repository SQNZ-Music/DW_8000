#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Presets.h"
#include "Random.h"

class DwProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    struct Program { juce::String name; std::array<int, dw::NumParams> v {}; };

    DwProcessor();
    ~DwProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "DW8000"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // message thread
    int  value (int i) const          { return synth[(size_t) i] ? synth[(size_t) i]->get() : 0; }
    void setValue (int i, int v);
    void selectProgram (int n);
    void writeProgram (int n, const juce::String& name);
    bool edited() const;
    void randomise (int type);                               // dw::SoundType; locked sections keep their values
    void vary (float amount);
    bool canGoBack() const { return ! history.empty(); }
    void goBack();                                           // to the sound before the last RANDOM or VARIATION
    int  importRoms (const juce::Array<juce::File>&);        // returns how many new ROM images were recognised
    bool importSyx (const juce::File&);
    bool exportSyx (const juce::File&) const;
    std::shared_ptr<const dw::WaveRom> waves() const { return rom; }
    static juce::File romFolder();

    juce::AudioProcessorValueTreeState apvts;
    std::array<juce::AudioParameterInt*, dw::NumParams> synth {};
    std::array<Program, 64> programs;
    std::atomic<int> program { 0 };
    juce::String editName;                                   // name proposed for a random sound, empty otherwise
    int locks = 0;                                           // bit n: section n (first digit of the parameter number, minus 1) is locked
    bool programmerOpen = false;
    int randomType = 0; float varyAmount = 0.3f;
    std::atomic<int> romGeneration { 0 }, voicesOn { 0 };
    juce::MidiKeyboardState keyboard;
    juce::MidiMessageCollector uiMidi;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void handleAsyncUpdate() override;
    void handleMidi (const juce::MidiMessage&, juce::MidiBuffer& out, int pos);
    void scanRoms();
    int  addRomFiles (const juce::Array<juce::File>&, dw::WaveRom&, bool copy);
    void swapRom (std::shared_ptr<dw::WaveRom>);
    juce::MidiMessage dumpMessage (int channel) const;
    void push (int kind, int a, int b);
    using Values = std::array<int, dw::NumParams>;
    Values current() const;
    void apply (const Values&);
    double loudness (const Values&) const;
    template <typename F> void propose (F&& make, const juce::String& name);
    struct Snapshot { Values v; juce::String name; };
    std::vector<Snapshot> history;
    dw::SoundMaker maker;

    dw::Engine engine;
    juce::SpinLock romLock;
    std::shared_ptr<const dw::WaveRom> rom;
    int lastAssign = 0;

    struct Cmd { int kind, a, b; };                           // 0 parameter, 1 programme change, 2 write programme
    juce::AbstractFifo fifo { 8192 }; std::array<Cmd, 8192> cmds;
    std::atomic<float>*pVol, *pTune, *pAnalog, *pBank, *aOn, *aLatch, *aAssign, *aOct, *aSpeed, *aClock;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DwProcessor)
};
