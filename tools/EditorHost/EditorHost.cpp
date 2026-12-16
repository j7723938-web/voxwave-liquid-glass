/*
    Minimal plugin editor host, for testing Liquid Glass in real plugins.

    EditorHost <plugin.vst3|.component> [--seconds N] [--bench] [--width W]

    Loads the plugin, opens its editor in a window and quits after N seconds
    (default 4). With VOXWAVE_GLASS_CAPTURE=/path/out.png set in the
    environment, the plugin's LiquidGlass writes a composited frame.

    --bench   repaints the editor at 60 Hz and prints the process CPU load
              (one core = 100 %) over the run, plus achieved repaint rate.
    --width   resizes the editor to this width before measuring.
*/

#include <JuceHeader.h>

#if JUCE_MAC || JUCE_LINUX
 #include <sys/resource.h>
#endif

namespace
{
double cpuSeconds()
{
   #if JUCE_MAC || JUCE_LINUX
    rusage u {};
    getrusage (RUSAGE_SELF, &u);
    return (double) u.ru_utime.tv_sec + (double) u.ru_utime.tv_usec * 1e-6
         + (double) u.ru_stime.tv_sec + (double) u.ru_stime.tv_usec * 1e-6;
   #else
    FILETIME c, e, k, user;
    GetProcessTimes (GetCurrentProcess(), &c, &e, &k, &user);
    auto toSec = [] (FILETIME f) { return (double) (((uint64_t) f.dwHighDateTime << 32) | f.dwLowDateTime) * 1e-7; };
    return toSec (k) + toSec (user);
   #endif
}

struct CountingTicker final : juce::Timer
{
    explicit CountingTicker (juce::Component& c) : comp (c) { startTimerHz (60); }
    void timerCallback() override { comp.repaint(); ++ticks; }
    juce::Component& comp;
    int ticks = 0;
};
}

class EditorHostApp final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "EditorHost"; }
    const juce::String getApplicationVersion() override { return "1.0"; }

    void initialise (const juce::String& commandLine) override
    {
        auto args = juce::StringArray::fromTokens (commandLine, true);
        args.removeEmptyStrings();

        if (args.isEmpty())
        {
            std::printf ("usage: EditorHost <plugin> [--seconds N] [--bench] [--width W]\n");
            setApplicationReturnValue (2);
            quit();
            return;
        }

        const juce::String pluginPath = args[0].unquoted();
        const auto secIndex = args.indexOf ("--seconds");
        seconds = secIndex >= 0 ? args[secIndex + 1].getDoubleValue() : 4.0;
        bench = args.contains ("--bench");
        const auto widthIndex = args.indexOf ("--width");
        const int width = widthIndex >= 0 ? args[widthIndex + 1].getIntValue() : 0;

        formats.addFormat (std::make_unique<juce::VST3PluginFormat>());
       #if JUCE_MAC
        formats.addFormat (std::make_unique<juce::AudioUnitPluginFormat>());
       #endif

        juce::OwnedArray<juce::PluginDescription> found;
        for (auto* format : formats.getFormats())
            if (format->fileMightContainThisPluginType (pluginPath))
                format->findAllTypesForFile (found, pluginPath);

        if (found.isEmpty())
        {
            std::printf ("no plugin found in %s\n", pluginPath.toRawUTF8());
            setApplicationReturnValue (1);
            quit();
            return;
        }

        juce::String error;
        plugin = formats.createPluginInstance (*found[0], 48000.0, 512, error);

        if (plugin == nullptr)
        {
            std::printf ("could not load plugin: %s\n", error.toRawUTF8());
            setApplicationReturnValue (1);
            quit();
            return;
        }

        plugin->prepareToPlay (48000.0, 512);
        editor.reset (plugin->createEditorAndMakeActive());

        if (editor == nullptr)
        {
            std::printf ("plugin has no editor\n");
            setApplicationReturnValue (1);
            quit();
            return;
        }

        if (width > 0)
            editor->setSize (width, juce::roundToInt ((double) width * editor->getHeight() / juce::jmax (1, editor->getWidth())));

        window = std::make_unique<juce::DocumentWindow> (found[0]->name, juce::Colours::black, juce::DocumentWindow::closeButton);
        window->setUsingNativeTitleBar (true);
        window->setContentNonOwned (editor.get(), true);
        window->centreWithSize (window->getWidth(), window->getHeight());
        window->setVisible (true);

        std::printf ("editor %dx%d\n", editor->getWidth(), editor->getHeight());

        if (bench)
        {
            // Let the GL context come up before measuring
            juce::Timer::callAfterDelay (1500, [this]
            {
                benchStart = juce::Time::getMillisecondCounterHiRes();
                benchCpu = cpuSeconds();
                ticker = std::make_unique<CountingTicker> (*editor);
            });
        }

        juce::Timer::callAfterDelay ((int) (seconds * 1000.0) + (bench ? 1500 : 0), [this]
        {
            if (ticker != nullptr)
            {
                const double wall = (juce::Time::getMillisecondCounterHiRes() - benchStart) / 1000.0;
                std::printf ("bench: %.1f repaints/s requested, process CPU %.1f %% of one core over %.1f s\n",
                             ticker->ticks / wall, 100.0 * (cpuSeconds() - benchCpu) / wall, wall);
                ticker.reset();
            }
            quit();
        });
    }

    void shutdown() override
    {
        ticker.reset();
        if (window != nullptr)
            window->clearContentComponent();
        window.reset();
        if (plugin != nullptr)
            plugin->editorBeingDeleted (editor.get());
        editor.reset();
        if (plugin != nullptr)
            plugin->releaseResources();
        plugin.reset();
    }

private:
    juce::AudioPluginFormatManager formats;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    std::unique_ptr<juce::DocumentWindow> window;
    std::unique_ptr<CountingTicker> ticker;
    double seconds = 4.0, benchStart = 0.0, benchCpu = 0.0;
    bool bench = false;
};

START_JUCE_APPLICATION (EditorHostApp)
