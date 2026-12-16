/*  Liquid Glass demo / visual test.

    LiquidGlassDemo                 opens an interactive window
    LiquidGlassDemo --capture DIR   renders dark + light mode through OpenGL, writes
                                    DIR/glass-dark.png and DIR/glass-light.png and
                                    prints the average render time, then quits */

#include <JuceHeader.h>
#include <sys/resource.h>

using namespace voxwave;

//==============================================================================
class DummyProcessor final : public juce::AudioProcessor
{
public:
    DummyProcessor()
        : apvts (*this, nullptr, "DEMO", {
              std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "drive", 1 }, "Drive", 0.0f, 100.0f, 62.0f),
              std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix", 0.0f, 100.0f, 35.0f),
              std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "width", 1 }, "Width", 0.0f, 200.0f, 120.0f),
              std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "low", 1 }, "Low", -12.0f, 12.0f, 3.5f),
              std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "high", 1 }, "High", -12.0f, 12.0f, -2.0f),
              std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "volume", 1 }, "Volume", -60.0f, 6.0f, -4.0f),
              std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "ratio", 1 }, "Ratio", juce::StringArray { "2:1", "4:1", "10:1" }, 1),
              std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "clip", 1 }, "Clip", true) })
    {}

    const juce::String getName() const override { return "Demo"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    juce::AudioProcessorValueTreeState apvts;
};

//==============================================================================
class DemoView final : public juce::Component
{
public:
    explicit DemoView (DummyProcessor& p)
        : drive ("Drive", p.apvts, "drive"), mix ("Mix", p.apvts, "mix"), width ("Width", p.apvts, "width"),
          clipKnob ("Clip", p.apvts, "mix", 35.0),
          low ("Low", p.apvts, "low", GlassSlider::Style::bipolar, true),
          high ("High", p.apvts, "high", GlassSlider::Style::bipolar, true),
          volume ("Volume", p.apvts, "volume", GlassSlider::Style::fromBottom),
          ratio (p.apvts, "ratio"), clipAttachment (p.apvts, "clip", clip)
    {
        setOpaque (false);
        drive.setLarge (true);
        clip.setClickingTogglesState (true);
        presetBar.presetBox.addItemList ({ "Clean", "Punchy Drums", "Wide Master", "Glue Bus" }, 1);
        presetBar.presetBox.setSelectedItemIndex (0, juce::dontSendNotification);
        themeButton.onClick = [this] { setLight (! light); };

        for (auto* c : std::initializer_list<juce::Component*> { &logo, &presetBar, &panelA, &panelB, &panelC, &drive, &mix, &width,
                                                               &clipKnob, &low, &high, &volume, &ratio, &clip, &themeButton })
            addAndMakeVisible (c);

        setLookAndFeel (&lookAndFeel);
        if (! juce::JUCEApplication::getCommandLineParameters().contains ("--nogl"))
            glass.attachTo (*this);
        applyTheme();
        setSize (860, 520);
    }

    ~DemoView() override
    {
        glass.detach();
        setLookAndFeel (nullptr);
    }

    void setLight (bool l)
    {
        light = l;
        applyTheme();
    }

    void applyTheme()
    {
        const auto t = light ? VoxWaveTheme::light() : VoxWaveTheme::dark();
        lookAndFeel.setTheme (t);
        glass.setTheme (t, 0.5f);
        themeButton.setBlend (light ? 1.0f : 0.0f);
        sendLookAndFeelChange();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (! glass.isRendering())
            glass.paintFallback (g);
    }

    void resized() override
    {
        // 8 px grid
        logo.setBounds (getWidth() / 2 - 112, 16, 224, 56);
        presetBar.setBounds (24, 28, 320, 36);
        themeButton.setBounds (getWidth() - 56, 32, 32, 28);

        panelA.setBounds (24, 96, 264, 392);
        panelB.setBounds (304, 96, 264, 392);
        panelC.setBounds (584, 96, 252, 392);

        drive.place ({ panelA.getBounds().getCentreX(), 144 }, 136);
        mix.place ({ panelA.getX() + 72, 320 }, 72);
        clipKnob.place ({ panelA.getRight() - 72, 320 }, 72);

        low.setBounds (panelB.getX() + 40, 136, 56, 320);
        high.setBounds (panelB.getX() + 104, 136, 56, 320);
        width.place ({ panelB.getRight() - 56, 144 }, 72);

        volume.setBounds (panelC.getX() + 24, 136, 56, 320);
        ratio.setBounds (panelC.getX() + 96, 144, 136, 32);
        clip.setBounds (panelC.getX() + 96, 200, 64, 32);
    }

    LiquidGlass glass;

private:
    VoxWaveLookAndFeel lookAndFeel;
    GlassLogo logo { "Demo" };
    GlassPresetBar presetBar;
    GlassPanel panelA { "Loudness" }, panelB { "EQ" }, panelC { "Output" };
    GlassKnob drive, mix, width, clipKnob;
    GlassSlider low, high, volume;
    SegmentedSwitch ratio;
    GlassButton clip { "CLIP" };
    juce::AudioProcessorValueTreeState::ButtonAttachment clipAttachment;
    ThemeToggle themeButton;
    bool light = false;
};

//==============================================================================
class DemoWindow final : public juce::DocumentWindow
{
public:
    explicit DemoWindow (DummyProcessor& p) : juce::DocumentWindow ("Liquid Glass Demo", juce::Colours::black, allButtons)
    {
        setUsingNativeTitleBar (true);
        view = new DemoView (p);
        setContentOwned (view, true);
        setResizable (false, false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }

    DemoView* view = nullptr;
};

//==============================================================================
class DemoApp final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Liquid Glass Demo"; }
    const juce::String getApplicationVersion() override { return "2.0.0"; }

    void initialise (const juce::String& commandLine) override
    {
        window = std::make_unique<DemoWindow> (processor);
        const auto args = juce::StringArray::fromTokens (commandLine, true);
        if (args.contains ("--bench"))
        {
            // Repaint at 60 Hz for 5 s (like a busy plugin UI) and measure
            juce::Timer::callAfterDelay (1500, [this]
            {
                benchStart = juce::Time::getMillisecondCounterHiRes();
                benchCpu = cpuSeconds();
                benchTimer = std::make_unique<Ticker> (*window->view);
                juce::Timer::callAfterDelay (5000, [this]
                {
                    benchTimer.reset();
                    const double wall = (juce::Time::getMillisecondCounterHiRes() - benchStart) / 1000.0;
                    std::printf ("bench: render %.2f ms per frame (GL thread), process CPU %.1f %% of one core\n",
                                 window->view->glass.getAverageFrameMs(), 100.0 * (cpuSeconds() - benchCpu) / wall);
                    quit();
                });
            });
            return;
        }
        const int i = args.indexOf ("--capture");
        if (i >= 0)
        {
            captureDir = juce::File (args[i + 1].unquoted());
            captureDir.createDirectory();
            juce::Timer::callAfterDelay (1500, [this] { captureStep (false); });
        }
    }

    void shutdown() override { window.reset(); }

private:
    void captureStep (bool light)
    {
        auto* view = window->view;
        view->setLight (light);
        juce::Timer::callAfterDelay (800, [this, view, light]
        {
            if (! view->glass.isRendering())
            {
                std::printf ("OpenGL is not rendering - fallback only\n");
                writeComposite (juce::Image(), light);
                finishOrContinue (light);
                return;
            }

            view->glass.captureNextFrame ([this, light] (juce::Image glLayer) { writeComposite (glLayer, light); finishOrContinue (light); });
            view->repaint();
        });
    }

    void finishOrContinue (bool light)
    {
        if (! light)
            captureStep (true);
        else
        {
            std::printf ("average glass render time: %.2f ms\n", window->view->glass.getAverageFrameMs());
            quit();
        }
    }

    void writeComposite (const juce::Image& glLayer, bool light)
    {
        auto* view = window->view;
        const float scale = glLayer.isValid() ? (float) glLayer.getWidth() / (float) view->getWidth() : 2.0f;
        auto components = view->createComponentSnapshot (view->getLocalBounds(), true, scale);
        juce::Image out (juce::Image::ARGB, components.getWidth(), components.getHeight(), true);
        {
            juce::Graphics g (out);
            if (glLayer.isValid())
                g.drawImage (glLayer, out.getBounds().toFloat());
            g.drawImageAt (components, 0, 0);
        }
        const auto file = captureDir.getChildFile (light ? "glass-light.png" : "glass-dark.png");
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat().writeImageToStream (out, stream);
        std::printf ("wrote %s (%dx%d)\n", file.getFullPathName().toRawUTF8(), out.getWidth(), out.getHeight());
    }

    struct Ticker final : juce::Timer
    {
        explicit Ticker (juce::Component& c) : comp (c) { startTimerHz (60); }
        void timerCallback() override { comp.repaint(); }
        juce::Component& comp;
    };

    static double cpuSeconds()
    {
        rusage u {};
        getrusage (RUSAGE_SELF, &u);
        return (double) u.ru_utime.tv_sec + (double) u.ru_utime.tv_usec * 1e-6 + (double) u.ru_stime.tv_sec + (double) u.ru_stime.tv_usec * 1e-6;
    }

    std::unique_ptr<Ticker> benchTimer;
    double benchStart = 0, benchCpu = 0;
    DummyProcessor processor;
    std::unique_ptr<DemoWindow> window;
    juce::File captureDir;
};

START_JUCE_APPLICATION (DemoApp)
