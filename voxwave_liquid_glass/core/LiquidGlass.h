#pragma once

namespace voxwave
{
class GlassSurface;

//==============================================================================
/**
    Shader-based Liquid Glass for one plugin editor.

    Attach it to the editor. It creates an OpenGL context on that component and
    renders, every time the editor repaints:

      1. a procedural background (gradient, soft colour fields, fine dot grid)
         into a texture - only when the theme or size changes,
      2. the panel layer: every panel-layer GlassSurface refracts the background
         (texture again, only when panels move or the theme changes),
      3. the control layer: knobs, faders, buttons refract background + panels.

    JUCE then paints the components (text, arcs, meters) on top. Components
    that want glass own a GlassSurface; they no longer paint a glass body
    themselves.

    If OpenGL isn't available, paintFallback() draws a flat approximation; the
    root component should call it from paint() while isRendering() is false.
*/
class LiquidGlass final : private juce::OpenGLRenderer, private juce::Timer, private juce::AsyncUpdater
{
public:
    LiquidGlass();
    ~LiquidGlass() override;

    void attachTo (juce::Component& root);
    void detach();

    /** Theme colours (background, tint, accent) and the user's glass amount
        (0 = frosted, 0.5 = default, 1 = clear). */
    void setTheme (const VoxWaveTheme& theme, float glassAmount);

    /** Fine dot grid in the background (0 = none). Makes the refraction visible. */
    void setBackgroundGrid (float opacity);

    /** True while the OpenGL pipeline is running (shaders compiled). */
    bool isRendering() const noexcept { return rendering.load(); }

    /** Software approximation of the glass layer, for when OpenGL isn't running. */
    void paintFallback (juce::Graphics&);

    /** Reads back the next rendered glass layer (without the JUCE-painted
        components). The callback runs on the message thread. For tests. */
    void captureNextFrame (std::function<void (juce::Image)> callback);

    /** Average GPU-side render time of the last frames, in ms (CPU time spent
        issuing commands and waiting for read-backs). */
    double getAverageFrameMs() const noexcept { return frameMs.load(); }

    static LiquidGlass* findFor (const juce::Component&);

    /** Called by GlassSurface when its shape, area or state changed. */
    static void surfacesChanged();

private:
    struct Item
    {
        juce::Rectangle<float> logical;   // in root coordinates
        GlassStyle style;
        GlassState state;
        bool operator== (const Item& o) const noexcept;
    };

    void newOpenGLContextCreated() override;
    void renderOpenGL() override;
    void openGLContextClosing() override;
    void timerCallback() override       { rebuild (false); }
    void handleAsyncUpdate() override   { rebuild (true); }

    void rebuild (bool force);
    std::vector<Item> collectItems() const;
    void paintClassic (juce::Graphics&, const VoxWaveTheme&);
    void requestRepaint();

    struct GL;
    std::unique_ptr<GL> gl;   // GL-thread resources

    juce::OpenGLContext context;
    juce::Component* root = nullptr;

    juce::SpinLock lock;      // guards the fields below
    std::vector<Item> items;
    VoxWaveTheme theme = VoxWaveTheme::dark();
    float glassAmount = 0.5f, grid = 0.035f;
    bool backgroundDirty = true, panelsDirty = true;
    std::function<void (juce::Image)> capture;

    std::vector<Item> shownItems;   // message thread copy, to detect changes
    std::atomic<bool> rendering { false };
    std::atomic<double> frameMs { 0.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LiquidGlass)
};

//==============================================================================
/**
    A glass element owned by a component. By default it covers the owner's
    bounds; setArea() narrows it (e.g. just the knob body). The surface is
    rendered by the LiquidGlass of the editor the owner lives in.
*/
class GlassSurface final
{
public:
    explicit GlassSurface (juce::Component& owner, GlassStyle style = {});
    ~GlassSurface();

    void setStyle (const GlassStyle&);
    const GlassStyle& getStyle() const noexcept { return style; }

    /** Area in the owner's coordinates. Empty = the owner's local bounds. */
    void setArea (juce::Rectangle<float>);
    juce::Rectangle<float> getArea() const;

    void setState (const GlassState&);
    const GlassState& getState() const noexcept { return state; }

    void setEnabled (bool shouldShow);
    bool isEnabled() const noexcept { return enabled; }

    juce::Component& getOwner() const noexcept { return owner; }

    static const std::vector<GlassSurface*>& all();

private:
    juce::Component& owner;
    GlassStyle style;
    GlassState state;
    juce::Rectangle<float> area;
    bool enabled = true;

    JUCE_DECLARE_NON_COPYABLE (GlassSurface)
};
}
