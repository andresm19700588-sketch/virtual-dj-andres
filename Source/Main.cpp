#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "Mix.h"
using namespace juce;

static Image logo() { return ImageCache::getFromMemory(BinaryData::logo_png, BinaryData::logo_pngSize); }

// Reproductor + ecualizador de 3 bandas
struct Deck : AudioSource {
    AudioTransportSource transport;
    ResamplingAudioSource speed { &transport, false, 2 };
    std::unique_ptr<AudioFormatReaderSource> source;
    IIRFilter eq[3][2];
    double rate = 44100;

    void setEq(int band, float db) {
        auto g = Decibels::decibelsToGain(db);
        auto c = band == 0 ? IIRCoefficients::makeLowShelf(rate, 250, 0.707, g)
               : band == 1 ? IIRCoefficients::makePeakFilter(rate, 1000, 0.707, g)
                           : IIRCoefficients::makeHighShelf(rate, 4000, 0.707, g);
        for (auto& f : eq[band]) f.setCoefficients(c);
    }
    void prepareToPlay(int n, double sr) override { rate = sr; speed.prepareToPlay(n, sr); }
    void releaseResources() override { speed.releaseResources(); }
    void getNextAudioBlock(const AudioSourceChannelInfo& i) override {
        speed.getNextAudioBlock(i);
        for (int ch = 0; ch < jmin(2, i.buffer->getNumChannels()); ++ch)
            for (auto& band : eq) band[ch].processSamples(i.buffer->getWritePointer(ch, i.startSample), i.numSamples);
    }
};

struct DeckView : Component, Timer {
    Deck& deck; AudioFormatManager& formats; TimeSliceThread& io;
    Colour colour; String name;
    AudioThumbnailCache cache { 4 };
    AudioThumbnail wave;
    TextButton load { "Cargar" }, play { "Play / Pause" }, cue { "Cue" };
    Slider tempo, volume, eq[3];
    Label title;
    std::unique_ptr<FileChooser> chooser;
    double cuePoint = 0, angle = 0;
    Rectangle<int> waveArea, jogArea;

    DeckView(Deck& d, AudioFormatManager& f, TimeSliceThread& t, String n, Colour c)
        : deck(d), formats(f), io(t), colour(c), name(n), wave(512, f, cache) {
        for (auto* b : { &load, &play, &cue }) { addAndMakeVisible(b); b->setColour(TextButton::buttonColourId, c.darker(1.5f)); }
        auto knob = [this](Slider& s, double lo, double hi, double v, String suffix, Slider::SliderStyle st) {
            addAndMakeVisible(s); s.setSliderStyle(st); s.setRange(lo, hi, 0.01); s.setValue(v);
            s.setDoubleClickReturnValue(true, v); s.setTextValueSuffix(suffix);
            s.setTextBoxStyle(Slider::TextBoxBelow, false, 70, 16);
            s.setColour(Slider::thumbColourId, colour); s.setColour(Slider::rotarySliderFillColourId, colour);
        };
        knob(tempo, -8, 8, 0, " %", Slider::LinearVertical);
        knob(volume, 0, 1, 0.8, "", Slider::LinearVertical);
        const char* bands[] = { " Low", " Mid", " High" };
        for (int i = 0; i < 3; ++i) {
            knob(eq[i], -24, 6, 0, bands[i], Slider::RotaryHorizontalVerticalDrag);
            eq[i].onValueChange = [this, i] { deck.setEq(i, (float) eq[i].getValue()); };
        }
        tempo.onValueChange = [this] { deck.speed.setResamplingRatio(1.0 + tempo.getValue() / 100.0); };
        addAndMakeVisible(title); title.setText(name + ": sin pista", dontSendNotification);
        load.onClick = [this] { choose(); };
        play.onClick = [this] { auto& t = deck.transport; t.isPlaying() ? t.stop() : t.start(); };
        cue.onClick = [this] {   // parado: marca el punto; sonando: vuelve a él
            auto& t = deck.transport;
            if (t.isPlaying()) { t.stop(); t.setPosition(cuePoint); } else cuePoint = t.getCurrentPosition();
        };
        startTimerHz(30);
    }
    ~DeckView() override { deck.transport.setSource(nullptr); }

    void choose() {
        chooser = std::make_unique<FileChooser>("Cargar en " + name, File(), "*.mp3;*.wav;*.flac;*.aif;*.aiff");
        chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this](const FileChooser& fc) {
            auto file = fc.getResult();
            if (file == File()) return;
            auto* reader = formats.createReaderFor(file);
            if (reader == nullptr) { title.setText("No se pudo leer " + file.getFileName(), dontSendNotification); return; }
            deck.transport.stop();
            deck.transport.setSource(nullptr);
            deck.source = std::make_unique<AudioFormatReaderSource>(reader, true);
            deck.transport.setSource(deck.source.get(), 32768, &io, reader->sampleRate);
            wave.setSource(new FileInputSource(file));
            cuePoint = 0;
            title.setText(name + ": " + file.getFileNameWithoutExtension(), dontSendNotification);
        });
    }
    void timerCallback() override { if (deck.transport.isPlaying()) angle += 0.116 * (1 + tempo.getValue() / 100); repaint(); }

    void paint(Graphics& g) override {
        g.setColour(colour); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(2), 8, 2);
        double len = deck.transport.getLengthInSeconds(), pos = deck.transport.getCurrentPosition();
        if (len > 0) {
            wave.drawChannels(g, waveArea, 0, len, 1.0f);
            g.setColour(Colours::white);
            g.fillRect(waveArea.getX() + int(waveArea.getWidth() * pos / len), waveArea.getY(), 2, waveArea.getHeight());
            g.drawText(String(pos, 1) + " / " + String(len, 1) + " s", waveArea, Justification::topRight);
        }
        auto j = jogArea.toFloat();
        float s = jmin(j.getWidth(), j.getHeight());
        j = j.withSizeKeepingCentre(s, s);
        g.setGradientFill(ColourGradient(Colour(0xff3a404c), j.getX(), j.getY(), Colour(0xff050608), j.getRight(), j.getBottom(), false));
        g.fillEllipse(j);
        g.setColour(colour); g.drawEllipse(j.reduced(6), 4);
        Graphics::ScopedSaveState save(g);
        g.addTransform(AffineTransform::rotation((float) angle, j.getCentreX(), j.getCentreY()));
        g.drawImage(logo(), j.reduced(s * 0.24f), RectanglePlacement::centred);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(10);
        title.setBounds(r.removeFromTop(24));
        waveArea = r.removeFromTop(70);
        auto buttons = r.removeFromBottom(36);
        for (auto* b : { &load, &cue, &play }) b->setBounds(buttons.removeFromLeft(getWidth() / 3 - 7).reduced(3));
        auto eqRow = r.removeFromBottom(90);
        for (int i = 0; i < 3; ++i) eq[i].setBounds(eqRow.removeFromLeft(eqRow.getWidth() / (3 - i)));
        volume.setBounds(r.removeFromRight(60));
        tempo.setBounds(r.removeFromRight(60));
        jogArea = r.reduced(8);
    }
};

struct MainView : Component, Timer {
    AudioDeviceManager devices; AudioFormatManager formats; TimeSliceThread io { "lectura" };
    Deck deckA, deckB; MixerAudioSource mixer; AudioSourcePlayer player;
    std::unique_ptr<DeckView> a, b;
    Slider cross, master;
    TextButton setup { "Audio" }, about { "Acerca de" };
    int splash = 60;   // 2 s

    MainView() {
        formats.registerBasicFormats(); io.startThread();
        a = std::make_unique<DeckView>(deckA, formats, io, "Deck A", Colour(0xff0aa8ff));
        b = std::make_unique<DeckView>(deckB, formats, io, "Deck B", Colour(0xffff2a3c));
        for (Component* c : std::initializer_list<Component*> { a.get(), b.get(), &cross, &master, &setup, &about }) addChildComponent(c);
        cross.setRange(0, 1); cross.setValue(0.5); master.setRange(0, 1); master.setValue(0.8);
        cross.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
        master.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
        for (auto* s : { &cross, &master, &a->volume, &b->volume }) s->onValueChange = [this] { gains(); };
        gains();
        setup.onClick = [this] {
            auto* s = new AudioDeviceSelectorComponent(devices, 0, 0, 2, 2, false, false, true, false);
            s->setSize(500, 400);
            DialogWindow::LaunchOptions o; o.content.setOwned(s); o.dialogTitle = "Configuración de audio"; o.launchAsync();
        };
        about.onClick = [] { AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon, "ANDRES evolutionz DJ PRO",
            String::fromUTF8("Versión 0.1\nMIX • CREATE • EVOLVE\nMarca: ANDRES evolutionz\nHecho con JUCE")); };
        mixer.addInputSource(&deckA, false); mixer.addInputSource(&deckB, false);
        player.setSource(&mixer);
        devices.initialiseWithDefaultDevices(0, 2);
        devices.addAudioCallback(&player);
        setSize(1280, 720); startTimerHz(30);
    }
    ~MainView() override { devices.removeAudioCallback(&player); player.setSource(nullptr); mixer.removeAllInputs(); a.reset(); b.reset(); }

    void gains() {
        float x = (float) cross.getValue(), m = (float) master.getValue();
        deckA.transport.setGain(m * mix::gainA(x) * (float) a->volume.getValue());
        deckB.transport.setGain(m * mix::gainB(x) * (float) b->volume.getValue());
    }
    void timerCallback() override {
        if (--splash > 0) return;
        for (auto* c : getChildren()) c->setVisible(true);
        stopTimer(); repaint();
    }
    void paint(Graphics& g) override {
        g.fillAll(Colour(0xff030509));
        auto r = getLocalBounds();
        if (splash > 0) {
            g.drawImage(logo(), r.reduced(getWidth() / 4, getHeight() / 3).toFloat(), RectanglePlacement::centred);
        } else {
            g.drawImage(logo(), Rectangle<float>(12, 6, 190, 56), RectanglePlacement::centred);
            auto mid = r.withSizeKeepingCentre(220, 240);
            g.drawImage(logo(), mid.removeFromTop(90).toFloat(), RectanglePlacement::centred);
            g.setColour(Colours::white);
            g.drawText("Master", master.getBounds().translated(0, -22), Justification::centred);
            g.drawText("A      Crossfader      B", cross.getBounds().translated(0, -22), Justification::centred);
        }
        g.setColour(Colours::white);
        g.drawText(String::fromUTF8("MIX • CREATE • EVOLVE"), splash > 0 ? r.removeFromBottom(getHeight() / 3) : r.removeFromTop(68), Justification::centred);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(8);
        auto top = r.removeFromTop(60);
        about.setBounds(top.removeFromRight(100).reduced(4, 14));
        setup.setBounds(top.removeFromRight(80).reduced(4, 14));
        int w = (r.getWidth() - 240) / 2;
        a->setBounds(r.removeFromLeft(w)); b->setBounds(r.removeFromRight(w));
        master.setBounds(r.getX() + 20, r.getCentreY() + 40, 200, 30);
        cross.setBounds(r.getX() + 20, r.getCentreY() + 120, 200, 40);
    }
};

struct Window : DocumentWindow {
    Window() : DocumentWindow("ANDRES evolutionz DJ PRO", Colours::black, allButtons) {
        setUsingNativeTitleBar(true); setContentOwned(new MainView(), true);
        setResizable(true, false); setResizeLimits(1100, 650, 4000, 2400);
        centreWithSize(getWidth(), getHeight()); setVisible(true);
    }
    void closeButtonPressed() override { JUCEApplication::getInstance()->systemRequestedQuit(); }
};
struct App : JUCEApplication {
    std::unique_ptr<Window> window;
    const String getApplicationName() override { return "ANDRES evolutionz DJ PRO"; }
    const String getApplicationVersion() override { return "0.1.0"; }
    void initialise(const String&) override { LookAndFeel::getDefaultLookAndFeel().setColour(Slider::backgroundColourId, Colour(0xff222833)); window = std::make_unique<Window>(); }
    void shutdown() override { window.reset(); }
};
START_JUCE_APPLICATION(App)
