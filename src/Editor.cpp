#include "Processor.h"
using namespace juce;

namespace
{
constexpr int W = 1240, HClosed = 712, HOpen = 844;   // without and with the fader panel
const Colour cBody (0xff22272d), cWell (0xff181c21), cLine (0xff3b444e), cText (0xffe4e0d4), cDim (0xff98a0a6),
             cBlue (0xff4f86b8), cLed (0xffff4b33), cLedOff (0xff4a2521), cKey (0xff343c45), cKeyDn (0xff29303a);

Font font (float h, bool bold = false) { return Font (FontOptions (h, bold ? Font::bold : Font::plain)); }

void text (Graphics& g, const String& s, Rectangle<int> r, float h, Colour c, Justification j = Justification::centred, bool bold = false)
{ g.setColour (c); g.setFont (font (h, bold)); g.drawFittedText (s, r, j, 1, 0.75f); }

void digit (Graphics& g, Rectangle<float> r, int d)            // -1 blank, -2 dash
{
    static const int seg[10] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
    const int m = d >= 0 ? seg[d % 10] : d == -2 ? 0x40 : 0;
    const float t = r.getWidth() * 0.17f, x0 = r.getX(), x1 = r.getRight(), y0 = r.getY(), y1 = r.getCentreY(), y2 = r.getBottom(), q = t * 0.6f;
    auto h = [&] (float y, bool on) { Path p; p.addLineSegment ({ x0 + q, y, x1 - q, y }, t); g.setColour (on ? cLed : Colour (0xff2b1513)); g.fillPath (p); };
    auto v = [&] (float x, float a, float b, bool on) { Path p; p.addLineSegment ({ x, a + q, x, b - q }, t); g.setColour (on ? cLed : Colour (0xff2b1513)); g.fillPath (p); };
    h (y0, m & 1); v (x1, y0, y1, m & 2); v (x1, y1, y2, m & 4); h (y2, m & 8); v (x0, y1, y2, m & 16); v (x0, y0, y1, m & 32); h (y1, m & 64);
}

struct Btn : Component, SettableTooltipClient
{
    String label, sub; bool led = false, on = false; std::function<void()> click;
    Btn (String l, bool hasLed) : label (std::move (l)), led (hasLed) { setTitle (label); setMouseCursor (MouseCursor::PointingHandCursor); }
    void set (bool o, const String& s = {}) { if (o != on || s != sub) { on = o; sub = s; repaint(); } }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (isMouseButtonDown() ? cKeyDn : cKey); g.fillRoundedRectangle (r, 3);
        g.setColour (isMouseOver() ? cDim : cLine); g.drawRoundedRectangle (r, 3, 1);
        auto t = getLocalBounds().reduced (4, 2);
        if (led) { auto l = t.removeFromTop (9).withSizeKeepingCentre (16, 5).toFloat(); g.setColour (on ? cLed : cLedOff); g.fillRect (l); }
        if (sub.isNotEmpty()) { text (g, sub, t.removeFromBottom (t.getHeight() / 2), 13.0f, cText, Justification::centred, true); text (g, label, t, 11.0f, cDim); }
        else text (g, label, t, label.length() == 1 ? 18.0f : 12.0f, cText, Justification::centred, true);
    }
    void mouseDown (const MouseEvent&) override { repaint(); }
    void mouseUp (const MouseEvent& e) override { repaint(); if (getLocalBounds().contains (e.getPosition()) && click) click(); }
    void mouseEnter (const MouseEvent&) override { repaint(); }
    void mouseExit (const MouseEvent&) override { repaint(); }
};

struct Fader : Component, SettableTooltipClient                      // vertical slide control
{
    String label; std::function<float()> get; std::function<void (float)> set; std::function<void (bool)> gesture; std::function<void()> reset; float shown = -1;
    explicit Fader (String l) : label (std::move (l)) { setTitle (label); }
    Rectangle<int> track() const { return getLocalBounds().withTrimmedBottom (18).reduced (0, 9); }
    void poll() { const float v = get(); if (std::abs (v - shown) > 1e-4f) { shown = v; repaint(); } }
    void paint (Graphics& g) override
    {
        auto t = track(); const int cx = getWidth() / 2;
        for (int i = 0; i <= 10; ++i) { const int y = t.getBottom() - t.getHeight() * i / 10; g.setColour (i % 5 ? cLine : cDim); g.fillRect (cx - (i % 5 ? 11 : 15), y, i % 5 ? 22 : 30, 1); }
        g.setColour (Colours::black); g.fillRoundedRectangle ((float) cx - 3, (float) t.getY() - 4, 6, (float) t.getHeight() + 8, 3);
        const int y = t.getBottom() - roundToInt ((float) t.getHeight() * jlimit (0.f, 1.f, get()));
        Rectangle<float> k ((float) cx - 13, (float) y - 9, 26, 18);
        g.setColour (Colour (0xff4a545f)); g.fillRoundedRectangle (k, 2); g.setColour (Colours::black); g.drawRoundedRectangle (k, 2, 1);
        g.setColour (cText); g.fillRect (k.withSizeKeepingCentre (26, 2));
        text (g, label, getLocalBounds().removeFromBottom (16), 11.5f, cText, Justification::centred, true);
    }
    void move (const MouseEvent& e) { auto t = track(); set (jlimit (0.f, 1.f, (float) (t.getBottom() - e.y) / (float) t.getHeight())); poll(); repaint(); }
    void mouseDown (const MouseEvent& e) override { if (gesture) gesture (true); move (e); }
    void mouseDrag (const MouseEvent& e) override { move (e); }
    void mouseUp (const MouseEvent&) override { if (gesture) gesture (false); }
    void mouseDoubleClick (const MouseEvent&) override { if (reset) reset(); }
};

struct Cell : Component, SettableTooltipClient                        // one line of the parameter index
{
    DwProcessor& p; int i; bool sel = false; int shown = -1, start = 0; float acc = 0; std::function<void (int)> select;
    Cell (DwProcessor& pr, int idx) : p (pr), i (idx) { setTitle (dw::info (i).name); setMouseCursor (MouseCursor::UpDownResizeCursor); setTooltip (String (dw::info (i).name) + ": drag or use the wheel, double-click returns to the stored value"); }
    void poll (bool s) { const int v = p.value (i); if (v != shown || s != sel) { shown = v; sel = s; repaint(); } }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds(); auto& f = dw::info (i); const int v = p.value (i);
        g.setColour (sel ? Colour (0xff2f3f4e) : isMouseOver() ? Colour (0xff262d34) : cWell); g.fillRect (r.reduced (0, 1));
        if (sel) { g.setColour (cLed); g.fillRect (r.getX(), r.getY() + 1, 3, r.getHeight() - 2); }
        auto t = r.reduced (7, 0);
        text (g, String (f.number), t.removeFromLeft (19), 12.0f, cBlue.brighter (0.4f), Justification::centredLeft, true);
        text (g, String::fromUTF8 (dw::valueText (i, v).c_str()), t.removeFromRight (45), 12.5f, cText, Justification::centredRight, true);
        text (g, f.label, t, 11.5f, cText.withAlpha (0.86f), Justification::centredLeft);
        g.setColour (cLine); g.fillRect (r.getX() + 7, r.getBottom() - 4, r.getWidth() - 14, 2);
        g.setColour (cBlue); g.fillRect ((float) r.getX() + 7, (float) r.getBottom() - 4, (float) (r.getWidth() - 14) * (float) v / (float) f.max, 2.0f);
    }
    void mouseDown (const MouseEvent&) override { select (i); start = p.value (i); p.synth[(size_t) i]->beginChangeGesture(); }
    void mouseDrag (const MouseEvent& e) override { const float per = dw::info (i).max > 31 ? 3.0f : dw::info (i).max > 7 ? 5.0f : 14.0f; p.setValue (i, start + roundToInt ((float) -e.getDistanceFromDragStartY() / per)); }
    void mouseUp (const MouseEvent&) override { p.synth[(size_t) i]->endChangeGesture(); }
    void mouseDoubleClick (const MouseEvent&) override { p.setValue (i, p.programs[(size_t) p.program.load()].v[(size_t) i]); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override
    { acc += w.deltaY * (w.isReversed ? -1.f : 1.f) * 8; if (const int s = (int) acc; s != 0) { acc -= (float) s; select (i); p.setValue (i, p.value (i) + s); } }
    void mouseEnter (const MouseEvent&) override { repaint(); }
    void mouseExit (const MouseEvent&) override { repaint(); }
};

struct ParamFader : Component, SettableTooltipClient                  // fader panel: one slide control per parameter
{
    DwProcessor& p; int i; bool sel = false, drag = false; int shown = -1, stored = -1; float acc = 0; std::function<void (int)> select;
    ParamFader (DwProcessor& pr, int idx) : p (pr), i (idx)
    { setTitle (dw::info (i).name); setMouseCursor (MouseCursor::PointingHandCursor); setTooltip ("Double-click: stored value (blue mark)"); }
    int store() const { return p.programs[(size_t) p.program.load()].v[(size_t) i]; }
    void poll (bool s) { const int v = p.value (i), o = store(); if (v != shown || s != sel || o != stored) { shown = v; stored = o; sel = s; repaint(); } }
    Rectangle<int> track() const { return { 0, 38, getWidth(), getHeight() - 38 - 27 }; }
    int yOf (int v) const { auto t = track(); return t.getBottom() - roundToInt ((float) t.getHeight() * (float) v / (float) dw::info (i).max); }
    void paint (Graphics& g) override
    {
        auto& f = dw::info (i); const int v = p.value (i), cx = getWidth() / 2; auto t = track();
        if (sel || isMouseOver()) { g.setColour (sel ? Colour (0xff2f3f4e) : Colour (0xff262d34)); g.fillRect (getLocalBounds().reduced (1, 0)); }
        String l (f.label); for (auto [a, b] : { std::pair<const char*, const char*> { "WAVEFORM", "WAVE FORM" }, { "RESONANCE", "RESO" }, { "FREQUENCY", "FREQ" }, { "FEEDBACK", "FEED BACK" }, { "PORTAMENTO", "PORTA MENTO" }, { "INTENSITY", "INT" }, { "POLARITY", "POL" }, { "VELOCITY", "VELO" } }) l = l.replace (a, b);
        const auto a = l.upToFirstOccurrenceOf (" ", false, false), b = l.fromFirstOccurrenceOf (" ", false, false);
        const auto c = cText.withAlpha (0.9f); if (b.isEmpty()) text (g, a, { 2, 2, getWidth() - 4, 26 }, 10.5f, c); else { text (g, a, { 0, 2, getWidth(), 13 }, 10.5f, c); text (g, b, { 0, 15, getWidth(), 13 }, 10.5f, c); }
        const int steps = f.max <= 15 ? f.max : 10;
        for (int k = 0; k <= steps; ++k) { const int y = t.getBottom() - t.getHeight() * k / steps; const bool big = f.max <= 7 || k % 5 == 0; g.setColour (big ? cDim.withAlpha (0.7f) : cLine); g.fillRect (cx - (big ? 13 : 9), y, big ? 26 : 18, 1); }
        g.setColour (Colours::black); g.fillRoundedRectangle ((float) cx - 2.5f, (float) t.getY() - 4, 5, (float) t.getHeight() + 8, 2.5f);
        const int y = yOf (v);
        g.setColour (cBlue); g.fillRect (cx - 1, y, 2, t.getBottom() - y);
        if (store() != v) { g.setColour (cBlue.brighter (0.5f)); g.fillRect (cx - 18, yOf (store()) - 1, 36, 3); }
        Rectangle<float> k ((float) cx - 12, (float) y - 7, 24, 14);
        g.setColour (Colour (0xff4a545f)); g.fillRoundedRectangle (k, 2); g.setColour (Colours::black); g.drawRoundedRectangle (k, 2, 1); g.setColour (sel ? cLed : cText); g.fillRect (k.withSizeKeepingCentre (24, 2));
        text (g, String::fromUTF8 (dw::valueText (i, v).c_str()), { 1, getHeight() - 17, getWidth() - 2, 15 }, 12.0f, cText, Justification::centred, true);
    }
    void move (const MouseEvent& e) { auto t = track(); p.setValue (i, roundToInt ((float) (t.getBottom() - e.y) / (float) t.getHeight() * (float) dw::info (i).max)); poll (sel); }
    void mouseDown (const MouseEvent& e) override { select (i); drag = e.y > 28 && e.y < getHeight() - 18; p.synth[(size_t) i]->beginChangeGesture(); if (drag && e.getNumberOfClicks() == 1) move (e); }
    void mouseDrag (const MouseEvent& e) override { if (drag && e.mouseWasDraggedSinceMouseDown()) move (e); }
    void mouseUp (const MouseEvent&) override { p.synth[(size_t) i]->endChangeGesture(); }
    void mouseDoubleClick (const MouseEvent&) override { p.setValue (i, store()); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override
    { acc += w.deltaY * (w.isReversed ? -1.f : 1.f) * 8; if (const int s = (int) acc; s != 0) { acc -= (float) s; select (i); p.setValue (i, p.value (i) + s); } }
    void mouseEnter (const MouseEvent&) override { repaint(); }
    void mouseExit (const MouseEvent&) override { repaint(); }
};

struct Head : Component, SettableTooltipClient                        // section title of the fader panel, click = lock against RANDOM
{
    DwProcessor& p; int n; String label;
    Head (DwProcessor& pr, int section, String l) : p (pr), n (section), label (std::move (l)) { setTitle (label + " lock"); setMouseCursor (MouseCursor::PointingHandCursor); setTooltip ("Click to lock: RANDOM and VARIATION then leave this section alone"); }
    void paint (Graphics& g) override
    {
        const bool on = p.locks >> n & 1; auto r = getLocalBounds(); g.setColour (on ? Colour (0xff8a5a14) : cBlue.darker (isMouseOver() ? 0.2f : 0.35f)); g.fillRect (r);
        text (g, label, getWidth() < 200 ? r.withTrimmedRight (46) : r, 12.0f, Colours::white, Justification::centred, true);
        text (g, on ? "LOCKED" : "LOCK", r.removeFromRight (50).withTrimmedRight (6), 10.0f, Colours::white.withAlpha (on ? 1.0f : isMouseOver() ? 0.9f : 0.5f), Justification::centredRight, on);
    }
    void mouseDown (const MouseEvent&) override { p.locks ^= 1 << n; repaint(); }
    void mouseEnter (const MouseEvent&) override { repaint(); }
    void mouseExit (const MouseEvent&) override { repaint(); }
};

struct Amount : Component, SettableTooltipClient                      // horizontal slide control for VARIATION
{
    DwProcessor& p; explicit Amount (DwProcessor& pr) : p (pr) { setTitle ("Variation amount"); setTooltip ("How far VARIATION moves away from the current sound"); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().reduced (12, 0); text (g, "AMOUNT  " + String (roundToInt (p.varyAmount * 100)) + " %", r.removeFromTop (14), 11.0f, cDim);
        const float y = (float) r.getCentreY() + 1, x = (float) r.getX() + (float) r.getWidth() * p.varyAmount;
        g.setColour (Colours::black); g.fillRoundedRectangle ((float) r.getX() - 3, y - 2.5f, (float) r.getWidth() + 6, 5, 2.5f); g.setColour (cBlue); g.fillRect ((float) r.getX(), y - 1, x - (float) r.getX(), 2.0f);
        Rectangle<float> k (x - 6, y - 9, 12, 18); g.setColour (Colour (0xff4a545f)); g.fillRoundedRectangle (k, 2); g.setColour (Colours::black); g.drawRoundedRectangle (k, 2, 1); g.setColour (cText); g.fillRect (k.withSizeKeepingCentre (2, 18));
    }
    void mouseDown (const MouseEvent& e) override { mouseDrag (e); }
    void mouseDrag (const MouseEvent& e) override { p.varyAmount = jlimit (0.05f, 1.0f, (float) (e.x - 12) / (float) (getWidth() - 24)); repaint(); }
};

struct Fold : Component, SettableTooltipClient                        // opens and closes the fader panel
{
    DwProcessor& p; std::function<void()> click; explicit Fold (DwProcessor& pr) : p (pr) { setTitle ("Programmer"); setMouseCursor (MouseCursor::PointingHandCursor); setTooltip ("Show or hide one fader for every parameter"); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f); g.setColour (cBlue.darker (isMouseOver() ? 0.2f : 0.35f)); g.fillRoundedRectangle (r, 3);
        Path t; const float x = r.getX() + 18, y = r.getCentreY(), s = p.programmerOpen ? -5.f : 5.f; t.addTriangle (x - 7, y - s, x + 7, y - s, x, y + s); g.setColour (Colours::white); g.fillPath (t);
        text (g, p.programmerOpen ? "CLOSE PROGRAMMER" : "OPEN PROGRAMMER", getLocalBounds().withTrimmedLeft (32).withTrimmedRight (6), 13.5f, Colours::white, Justification::centred, true);
    }
    void mouseUp (const MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && click) click(); }
    void mouseEnter (const MouseEvent&) override { repaint(); }
    void mouseExit (const MouseEvent&) override { repaint(); }
};

const char* const heads[8] = { "OSC 1 / AUTO BEND", "OSC 2 / NOISE", "VCF", "VCF EG", "VCA EG", "MG / BEND", "DIGITAL DELAY", "AFTER TOUCH" };

struct Waves : Component, SettableTooltipClient                        // 16 wave pictures; click = OSC1, right click = OSC2
{
    DwProcessor& p; int key = -1; std::function<int()> bank;
    explicit Waves (DwProcessor& pr) : p (pr) { setTooltip ("Click: OSC1 waveform. Right-click or Shift-click: OSC2 waveform."); setMouseCursor (MouseCursor::PointingHandCursor); }
    void poll() { const int k = p.value (dw::Osc1Wave) + 16 * p.value (dw::Osc2Wave) + 256 * bank() + 512 * p.romGeneration.load(); if (k != key) { key = k; repaint(); } }
    Rectangle<int> cell (int i) const { const int x = getWidth() * i / 16; return { x, 0, getWidth() * (i + 1) / 16 - x - 3, getHeight() }; }
    void paint (Graphics& g) override
    {
        auto rom = p.waves();
        for (int i = 0; i < 16; ++i)
        {
            auto r = cell (i); const bool a = p.value (dw::Osc1Wave) == i, b = p.value (dw::Osc2Wave) == i;
            g.setColour (a || b ? Colour (0xff2f3f4e) : cWell); g.fillRect (r);
            auto n = r.removeFromLeft (17); text (g, String (i + 1), n.removeFromTop (16), 11.5f, cText, Justification::centred, true);
            if (a) { g.setColour (cLed); g.fillRect (n.getX() + 6, n.getY() + 4, 5, 9); }
            if (b) { g.setColour (cBlue.brighter (0.4f)); g.fillRect (n.getX() + 6, n.getY() + 17, 5, 9); }
            auto w = r.reduced (3, 6).toFloat(); const float* t = rom->table (i + 16 * bank(), 0); Path q;
            for (int k = 0; k <= 96; ++k) { const float x = w.getX() + w.getWidth() * (float) k / 96, y = w.getCentreY() - w.getHeight() * 0.5f * t[k * 2047 / 96]; if (k) q.lineTo (x, y); else q.startNewSubPath (x, y); }
            g.setColour (cText.withAlpha (0.9f)); g.strokePath (q, PathStrokeType (1.2f));
        }
    }
    void mouseDown (const MouseEvent& e) override
    { for (int i = 0; i < 16; ++i) if (cell (i).contains (e.getPosition())) p.setValue (e.mods.isPopupMenu() || e.mods.isShiftDown() ? dw::Osc2Wave : dw::Osc1Wave, i); }
};

struct Stick : Component                                               // spring-loaded joystick
{
    DwProcessor& p; Point<float> v; explicit Stick (DwProcessor& pr) : p (pr) { setTitle ("Joystick"); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().withSizeKeepingCentre (92, 92).toFloat();
        g.setColour (cWell); g.fillEllipse (r); g.setColour (cLine); g.drawEllipse (r, 1.5f);
        g.drawLine (r.getCentreX(), r.getY() + 6, r.getCentreX(), r.getBottom() - 6); g.drawLine (r.getX() + 6, r.getCentreY(), r.getRight() - 6, r.getCentreY());
        auto c = r.getCentre() + v * 30.0f;
        g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (Rectangle<float> (34, 34).withCentre (c + Point<float> (2, 3)));
        g.setColour (Colour (0xff4a545f)); g.fillEllipse (Rectangle<float> (32, 32).withCentre (c)); g.setColour (cDim); g.drawEllipse (Rectangle<float> (32, 32).withCentre (c), 1);
        text (g, "OSC MG", getLocalBounds().removeFromTop (13), 10.5f, cDim); text (g, "VCF MG", getLocalBounds().removeFromBottom (13), 10.5f, cDim);
    }
    void send()
    {
        auto now = Time::getMillisecondCounterHiRes() * 0.001; auto add = [&] (MidiMessage m) { m.setTimeStamp (now); p.uiMidi.addMessageToQueue (m); };
        add (MidiMessage::pitchWheel (1, jlimit (0, 16383, 8192 + roundToInt (v.x * 8191)))); add (MidiMessage::controllerEvent (1, 1, roundToInt (jmax (0.f, -v.y) * 127))); add (MidiMessage::controllerEvent (1, 2, roundToInt (jmax (0.f, v.y) * 127)));
        repaint();
    }
    void mouseDrag (const MouseEvent& e) override { v = { jlimit (-1.f, 1.f, (float) e.getDistanceFromDragStartX() / 40.f), jlimit (-1.f, 1.f, (float) e.getDistanceFromDragStartY() / 40.f) }; send(); }
    void mouseUp (const MouseEvent&) override { v = {}; send(); }
};

struct Panel : Component, FileDragAndDropTarget, private Timer
{
    DwProcessor& p;
    Fader vol { "VOLUME" }, tune { "TUNE" }, analog { "ANALOG" }, speed { "SPEED" }, edit { "EDIT" };
    Btn aOn { "ON", true }, aLatch { "LATCH", true }, aOct { "OCTAVE", false }, aMode { "MODE", false }, aClk { "CLOCK", false };
    Btn up { "+", false }, dn { "-", false }, prog { "PROGRAM", true }, par { "PARAMETER", true }, hold { "BANK HOLD", true }, write { "WRITE", true };
    Btn bank { "WAVES", false }, roms { "LOAD WAVE ROMS", true }, imp { "IMPORT SYX", false }, exp { "EXPORT SYX", false };
    Btn type { "SOUND TYPE", false }, rnd { "RANDOM", false }, var { "VARIATION", false }, back { "BACK", false };
    OwnedArray<Btn> assign, num; OwnedArray<Cell> cells; OwnedArray<ParamFader> faders; OwnedArray<Head> locks; Amount amount; Fold fold; std::function<void()> resizeWindow; Waves waves; Stick stick; MidiKeyboardComponent keys;
    TooltipWindow tips { this, 1500 };
    int sel = dw::Cutoff, first = -1, disp = -1; bool shownOpen = false, parMode = false, bankHold = false, writing = false; String note, shownName; int noteT = 0;
    std::unique_ptr<FileChooser> chooser;

    explicit Panel (DwProcessor& pr) : p (pr), amount (pr), fold (pr), waves (pr), stick (pr), keys (pr.keyboard, MidiKeyboardComponent::horizontalKeyboard)
    {
        auto bind = [this] (Fader& f, const char* id)
        {
            auto* q = p.apvts.getParameter (id); addAndMakeVisible (f);
            f.get = [q] { return q->getValue(); }; f.set = [q] (float v) { q->setValueNotifyingHost (v); };
            f.gesture = [q] (bool b) { if (b) q->beginChangeGesture(); else q->endChangeGesture(); }; f.reset = [q] { q->setValueNotifyingHost (q->getDefaultValue()); };
        };
        bind (vol, "volume"); bind (tune, "tune"); bind (analog, "analog");
        analog.setTooltip ("0 = factory calibration. Higher: filter, level and envelopes differ from voice to voice."); bind (speed, "arpSpeed");
        addAndMakeVisible (edit);
        edit.get = [this] { return (float) p.value (sel) / (float) dw::info (sel).max; };
        edit.set = [this] (float v) { p.setValue (sel, roundToInt (v * (float) dw::info (sel).max)); };
        edit.gesture = [this] (bool b) { if (b) p.synth[(size_t) sel]->beginChangeGesture(); else p.synth[(size_t) sel]->endChangeGesture(); };

        for (auto [b, id] : { std::pair<Btn*, const char*> { &aOn, "arpOn" }, { &aLatch, "arpLatch" }, { &aOct, "arpOct" }, { &aMode, "arpMode" }, { &aClk, "arpClock" }, { &bank, "bank" } })
        {
            auto* q = dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter (id)); addAndMakeVisible (*b);
            b->click = [q] { q->setValueNotifyingHost (q->convertTo0to1 ((float) ((q->getIndex() + 1) % q->choices.size()))); };
        }
        for (int i = 0; i < 4; ++i) { auto* b = assign.add (new Btn (dw::valueText (dw::AssignMode, i), true)); addAndMakeVisible (b); b->click = [this, i] { p.setValue (dw::AssignMode, i); }; }
        for (int i = 0; i < 8; ++i) { auto* b = num.add (new Btn (String (i + 1), false)); addAndMakeVisible (b); b->click = [this, i] { number (i); }; }
        for (auto* b : { &up, &dn, &prog, &par, &hold, &write, &roms, &imp, &exp, &type, &rnd, &var, &back }) addAndMakeVisible (*b);
        up.click = [this] { step (1); }; dn.click = [this] { step (-1); };
        prog.click = [this] { parMode = false; first = -1; }; par.click = [this] { parMode = true; first = -1; writing = false; };
        hold.click = [this] { bankHold = ! bankHold; first = -1; };
        write.click = [this] { writing = ! writing; first = -1; parMode = false; if (writing) say ("Choose a program number to store to"); };
        roms.click = [this]
        {
            chooser = std::make_unique<FileChooser> ("Wave ROM images", File::getSpecialLocation (File::userHomeDirectory), "*");
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems | FileBrowserComponent::canSelectDirectories,
                                  [this] (const FileChooser& c) { if (! c.getResults().isEmpty()) take (c.getResults()); });
        };
        imp.click = [this]
        {
            chooser = std::make_unique<FileChooser> ("Import SysEx", File(), "*.syx");
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& c) { if (c.getResult() != File()) say (p.importSyx (c.getResult()) ? "SysEx imported" : "No DW-8000 program found in this file"); });
        };
        exp.click = [this]
        {
            chooser = std::make_unique<FileChooser> ("Export SysEx", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile (File::createLegalFileName (p.programs[(size_t) p.program.load()].name) + ".syx"), "*.syx");
            chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& c) { if (c.getResult() != File()) say (p.exportSyx (c.getResult().withFileExtension ("syx")) ? "SysEx exported" : "Could not write the file"); });
        };
        for (int i = 0; i < dw::NumParams; ++i) if (dw::info (i).number) { auto* c = cells.add (new Cell (p, i)); addAndMakeVisible (c); c->select = [this] (int k) { sel = k; parMode = true; writing = false; first = -1; }; }
        for (int i = 0; i < dw::NumParams; ++i) if (dw::info (i).number) { auto* f = faders.add (new ParamFader (p, i)); addChildComponent (f); f->select = [this] (int k) { sel = k; parMode = true; writing = false; first = -1; }; }
        for (int i = 0; i < 8; ++i) addChildComponent (locks.add (new Head (p, i, heads[i])));
        addAndMakeVisible (amount); addAndMakeVisible (fold);
        type.click = [this]
        {
            PopupMenu m; for (int i = 0; i < dw::NumTypes; ++i) m.addItem (i + 1, dw::typeName (i), true, p.randomType == i);
            Component::SafePointer<Panel> me (this); m.showMenuAsync (PopupMenu::Options().withTargetComponent (type).withParentComponent (this), [me] (int r) { if (r > 0 && me) me->p.randomType = r - 1; });
        };
        type.setTooltip ("Kind of sound that RANDOM creates"); rnd.setTooltip ("Create a new sound. Store it with WRITE if you like it."); var.setTooltip ("Change the current sound a little or a lot, see AMOUNT"); back.setTooltip ("Return to the sound before the last RANDOM or VARIATION");
        rnd.click = [this] { p.randomise (p.randomType); parMode = writing = false; first = -1; }; var.click = [this] { p.vary (p.varyAmount); parMode = writing = false; first = -1; };
        back.click = [this] { if (p.canGoBack()) p.goBack(); else say ("No earlier random sound"); };
        fold.click = [this] { p.programmerOpen = ! p.programmerOpen; };   // the timer follows, also when a project is loaded
        waves.bank = [this] { return (int) p.apvts.getRawParameterValue ("bank")->load(); };
        addAndMakeVisible (waves); addAndMakeVisible (stick); addAndMakeVisible (keys);
        keys.setAvailableRange (36, 96); keys.setOctaveForMiddleC (4); keys.setScrollButtonsVisible (false); keys.setWantsKeyboardFocus (true);
        keys.setColour (MidiKeyboardComponent::whiteNoteColourId, Colour (0xfff1eee4)); keys.setColour (MidiKeyboardComponent::blackNoteColourId, Colour (0xff15181b));
        keys.setColour (MidiKeyboardComponent::keyDownOverlayColourId, cBlue.withAlpha (0.55f)); keys.setColour (MidiKeyboardComponent::mouseOverKeyOverlayColourId, cBlue.withAlpha (0.2f)); keys.setColour (MidiKeyboardComponent::textLabelColourId, Colours::transparentBlack);

        auto at = [] (Component& c, int x, int y, int w, int h) { c.setBounds (x, y, w, h); };
        at (bank, 640, 9, 120, 32); at (roms, 768, 9, 180, 32); at (imp, 956, 9, 130, 32); at (exp, 1094, 9, 130, 32);
        at (vol, 18, 78, 44, 128); at (tune, 60, 78, 44, 128); at (analog, 102, 78, 45, 128);
        at (speed, 164, 78, 56, 128); at (aOn, 228, 82, 60, 36); at (aLatch, 292, 82, 60, 36); at (aOct, 228, 122, 124, 38); at (aMode, 228, 164, 60, 38); at (aClk, 292, 164, 60, 38);
        for (int i = 0; i < 4; ++i) at (*assign[i], 376 + (i & 1) * 78, 82 + (i / 2) * 61, 74, 56);
        at (edit, 548, 78, 56, 128);
        at (up, 612, 82, 40, 56); at (dn, 612, 143, 40, 56);
        at (prog, 916, 82, 74, 40); at (par, 993, 82, 84, 40); at (hold, 1080, 82, 78, 40); at (write, 1161, 82, 63, 40);
        for (int i = 0; i < 8; ++i) at (*num[i], 916 + i * 39, 130, 35, 69);
        at (waves, 16, 222, W - 29, 46);
        for (auto* c : cells) { const int n = dw::info (c->i).number; at (*c, 16 + (n / 10 - 1) * 152, 298 + (n % 10 - 1) * 28, 146, 28); }
        arrange(); startTimerHz (30); timerCallback();
    }

    static constexpr int rowH = 178;
    int keysY() const { return p.programmerOpen ? 284 : 512; }
    void arrange()
    {
        const bool o = shownOpen = p.programmerOpen; const int y = keysY(), b = y + 150;
        stick.setBounds (16, y, 120, 142); keys.setBounds (146, y, W - 162, 142); keys.setKeyWidth ((float) (W - 162) / 36.0f); keys.setLowestVisibleKey (36);
        fold.setBounds (16, b + 6, 210, 36); type.setBounds (640, b + 5, 110, 38); rnd.setBounds (756, b + 5, 130, 38); var.setBounds (892, b + 5, 110, 38); amount.setBounds (1006, b + 5, 134, 38); back.setBounds (1146, b + 5, 78, 38);
        for (auto* c : cells) c->setVisible (! o);
        for (int row = 0; row < 2; ++row)
        {
            int n = 0; for (auto* f : faders) n += (dw::info (f->i).number / 10 - 1) / 4 == row;
            const float w = (float) (W - 32 - 3 * 12) / (float) n; float x = 16; const int top = b + 52 + row * rowH;
            for (int s = row * 4; s < row * 4 + 4; ++s)
            {
                const float x0 = x; for (auto* f : faders) if (dw::info (f->i).number / 10 - 1 == s) { f->setBounds (roundToInt (x), top + 21, roundToInt (x + w) - roundToInt (x), rowH - 26); f->setVisible (o); x += w; }
                locks[s]->setBounds (roundToInt (x0), top, roundToInt (x) - roundToInt (x0), 20); locks[s]->setVisible (o); x += 12;
            }
        }
        setSize (W, o ? HOpen : HClosed); repaint();
    }

    void say (const String& s) { note = s; noteT = 120; repaint (display()); }
    static Rectangle<int> display() { return { 662, 60, 244, 146 }; }

    void take (const Array<File>& f)
    {
        const int n = p.importRoms (f); auto r = p.waves();
        say (n > 0 ? String (n) + " wave ROMs loaded" + (r->standardComplete() ? "" : ", standard set incomplete") : "No new wave ROM recognised");
    }
    bool isInterestedInFileDrag (const StringArray&) override { return true; }
    void filesDropped (const StringArray& s, int, int) override
    {
        Array<File> f; for (auto& x : s) f.add (File (x));
        if (f.size() == 1 && f[0].hasFileExtension ("syx")) say (p.importSyx (f[0]) ? "SysEx imported" : "No DW-8000 program found in this file"); else take (f);
    }

    void step (int d) { if (parMode) p.setValue (sel, p.value (sel) + d); else if (! writing) p.selectProgram ((p.program + 64 + d) & 63); }
    void number (int i)
    {
        if (! parMode && bankHold) { choose ((p.program & 56) | i); return; }
        if (parMode && bankHold) first = dw::info (sel).number / 10 - 1;
        if (first < 0) { first = i; return; }
        const int a = first; first = -1;
        if (! parMode) { choose (a * 8 + i); return; }
        for (int k = 0; k < dw::NumParams; ++k) if (dw::info (k).number == (a + 1) * 10 + i + 1) { sel = k; return; }
        say ("Parameter " + String (a + 1) + String (i + 1) + " does not exist");
    }
    void choose (int n)
    {
        if (! writing) { p.selectProgram (n); return; }
        writing = false;
        auto* w = new AlertWindow ("Store program " + String (n / 8 + 1) + String (n % 8 + 1), "This replaces \"" + p.programs[(size_t) n].name + "\".", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("n", p.editName.isNotEmpty() ? p.editName : p.programs[(size_t) p.program.load()].name); w->addButton ("Store", 1, KeyPress (KeyPress::returnKey)); w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        Component::SafePointer<Panel> me (this);
        w->enterModalState (true, ModalCallbackFunction::create ([me, w, n] (int r) { if (r == 1 && me) { me->p.writeProgram (n, w->getTextEditorContents ("n").substring (0, 24)); me->say ("Program stored"); } }), true);
    }

    void timerCallback() override
    {
        auto idx = [this] (const char* id) { return dynamic_cast<AudioParameterChoice*> (p.apvts.getParameter (id)); };
        for (auto* f : { &vol, &tune, &analog, &speed, &edit }) f->poll();
        aOn.set (idx ("arpOn")->getIndex()); aLatch.set (idx ("arpLatch")->getIndex());
        aOct.set (false, idx ("arpOct")->getCurrentChoiceName().toUpperCase()); aMode.set (false, idx ("arpMode")->getIndex() ? "ASSIGN" : "UP/DN");
        aClk.set (false, idx ("arpClock")->getIndex() ? idx ("arpClock")->getCurrentChoiceName().fromFirstOccurrenceOf (" ", false, false) : "INT"); bank.set (false, idx ("bank")->getIndex() ? "EXPANSION" : "STANDARD");
        for (int i = 0; i < 4; ++i) assign[i]->set (p.value (dw::AssignMode) == i);
        prog.set (! parMode); par.set (parMode); hold.set (bankHold); write.set (writing && (Time::getMillisecondCounter() / 250 & 1)); roms.set (p.waves()->standardComplete());
        if (p.programmerOpen != shownOpen) { arrange(); if (resizeWindow) resizeWindow(); }
        type.set (false, dw::typeName (p.randomType));
        if (p.programmerOpen) for (auto* f : faders) f->poll (f->i == sel); else for (auto* c : cells) c->poll (c->i == sel);
        if (p.editName != shownName) { shownName = p.editName; repaint (display()); }
        waves.poll();
        if (noteT > 0 && --noteT == 0) repaint (display());
        const int d = p.program + 64 * sel + 8192 * p.value (sel) + (first + 1) * 1048576 + (p.edited() ? 1 << 26 : 0) + (parMode ? 1 << 27 : 0);
        if (d != disp) { disp = d; repaint (display()); }
    }

    void section (Graphics& g, int x, int w, const String& t) const
    { g.setColour (cWell); g.fillRect (x, 60, w, 146 + 6); g.setColour (cBlue); g.fillRect (x, 60, w, 2); text (g, t, { x + 6, 63, w - 12, 15 }, 11.5f, cText, Justification::centred, true); }

    void paint (Graphics& g) override
    {
        g.setColour (cBody); g.fillAll();
        g.setColour (Colour (0xff14171b)); g.fillRect (0, 0, W, 50);
        text (g, "DW8000", { 18, 6, 180, 38 }, 32.0f, cText, Justification::centredLeft, true);
        text (g, "8-VOICE DIGITAL WAVE SYNTHESIZER", { 162, 15, 330, 24 }, 13.5f, cDim, Justification::centredLeft);
        section (g, 16, 132, "MASTER"); section (g, 156, 204, "ARPEGGIATOR"); section (g, 368, 164, "KEY ASSIGN"); section (g, 540, 118, "VALUE"); section (g, 908, 316, "PROGRAM / PARAMETER SELECT");

        auto d = display(); g.setColour (Colour (0xff0b0607)); g.fillRect (d.withHeight (152)); g.setColour (cLine); g.drawRect (d.withHeight (152));
        const int pn = p.program; const char* cap[] = { "PROGRAM", "PARAMETER", "VALUE" }; const int val = dw::displayValue (sel, p.value (sel));
        int v[3][2] = { { pn / 8 + 1, pn % 8 + 1 }, { dw::info (sel).number / 10, dw::info (sel).number % 10 }, { val / 10, val % 10 } };
        if (first >= 0) { auto& w = v[parMode ? 1 : 0]; w[0] = first + 1; w[1] = -2; }
        for (int k = 0; k < 3; ++k)
        {
            const int x = d.getX() + 12 + k * 78; text (g, cap[k], { x - 4, d.getY() + 7, 72, 14 }, 11.0f, cDim);
            for (int j = 0; j < 2; ++j) digit (g, Rectangle<float> ((float) x + 6 + (float) j * 30, (float) d.getY() + 32, 20, 42), v[k][j]);
        }
        text (g, (p.editName.isNotEmpty() ? p.editName : p.programs[(size_t) pn].name) + (p.edited() ? " *" : ""), { d.getX() + 10, d.getY() + 88, d.getWidth() - 20, 24 }, 19.0f, cLed.brighter (0.35f), Justification::centredLeft, true);
        text (g, noteT > 0 ? note : String (dw::info (sel).name) + "  " + String::fromUTF8 (dw::valueText (sel, p.value (sel)).c_str()), { d.getX() + 10, d.getY() + 116, d.getWidth() - 20, 22 }, 14.0f, noteT > 0 ? Colour (0xfff2c14e) : cText, Justification::centredLeft);

        if (p.programmerOpen) for (auto* l : locks) { g.setColour (cWell); g.fillRect (l->getX(), l->getBottom(), l->getWidth(), rowH - 25); }
        else for (int i = 0; i < 8; ++i)
        {
            Rectangle<int> r (16 + i * 152, 276, 146, 20); g.setColour (cBlue.darker (0.35f)); g.fillRect (r); text (g, heads[i], r, 12.0f, Colours::white, Justification::centred, true);
            g.setColour (cWell); g.fillRect (16 + i * 152, 298, 146, 7 * 28);
        }
        g.setColour (Colour (0xff101316)); g.fillRect (0, keysY() - 8, W, 158);
    }
};

struct Editor : AudioProcessorEditor
{
    Panel panel; int wide = 0;                                         // width before the window had to shrink to fit the screen
    explicit Editor (DwProcessor& p) : AudioProcessorEditor (p), panel (p)
    { addAndMakeVisible (panel); setResizable (true, true); panel.resizeWindow = [this] { fit (wide > 0 ? wide : getWidth()); }; fit (W); }

    void fit (int w)
    {
        const int h = panel.getHeight(); int use = w;
        if (auto* d = Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds())) use = jlimit (W / 2, W * 2, jmin (w, (roundToInt (d->userBounds.getHeight()) - 110) * W / h));   // room for title bar and host tool bar
        wide = use < w ? w : 0;
        getConstrainer()->setFixedAspectRatio ((double) W / h); setResizeLimits (W / 2, h / 2, W * 2, h * 2); setSize (use, roundToInt ((double) use * h / W));
    }
    void resized() override { panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) W)); }
    void paint (Graphics& g) override { g.fillAll (cBody); }
};
} // namespace

AudioProcessorEditor* DwProcessor::createEditor() { return new Editor (*this); }
