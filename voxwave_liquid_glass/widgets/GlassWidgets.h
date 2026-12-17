#pragma once

namespace voxwave
{
//==============================================================================
/** Animates the hover / pressed / active state of a GlassSurface (150 ms fades). */
class GlassAnimator final : private juce::Timer
{
public:
    explicit GlassAnimator (GlassSurface& s) : surface (s) {}
    ~GlassAnimator() override { stopTimer(); }

    void setHover (bool b)    { hover.setTarget (b ? 1.0f : 0.0f); startTimerHz (60); }
    void setPressed (bool b)  { pressed.setTarget (b ? 1.0f : 0.0f); startTimerHz (60); }
    void setActive (bool b)   { active.setTarget (b ? 1.0f : 0.0f); startTimerHz (60); }
    void jumpActive (bool b)  { active.jumpTo (b ? 1.0f : 0.0f); push(); }

private:
    void timerCallback() override
    {
        const bool h = hover.tick(), p = pressed.tick(), a = active.tick();
        const bool moving = h || p || a;
        push();
        if (! moving)
            stopTimer();
    }

    void push()
    {
        GlassState s = surface.getState();
        s.hover = hover.eased();
        s.pressed = pressed.eased();
        s.active = active.eased();
        surface.setState (s);
    }

    GlassSurface& surface;
    LinearAnimation hover { 150.0 }, pressed { 90.0 }, active { 150.0 };
};

//==============================================================================
/** Rotary knob attached to a parameter: title above, spherical Liquid Glass
    body, accent value arc around it and the value text centred in the glass. */
class GlassKnob final : public juce::Component, private juce::Timer
{
public:
    /** If `litValue` is given, the glass turns accent-coloured while the parameter holds that value. */
    GlassKnob (const juce::String& title, juce::AudioProcessorValueTreeState&,
               const juce::String& parameterID, std::optional<double> litValue = {});

    /** A knob without a parameter attachment: set the range and the text
        function on getSlider() and listen to onValueChange. */
    explicit GlassKnob (const juce::String& title);
    ~GlassKnob() override;

    void setTitleText (const juce::String& t) { titleText = t.toUpperCase(); repaint(); }

    /** Called after the knob's own handling (attached knobs too). */
    std::function<void()> onValueChange, onDragStart, onDragEnd;

    /** Title at the top of the slot, square knob of `knobSize` right below it. */
    void place (juce::Point<int> topCentre, int knobSize);
    void resized() override;
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseEnter (const juce::MouseEvent&) override  { animator.setHover (true);  repaintTitleIfCompact(); }
    void mouseExit (const juce::MouseEvent&) override   { animator.setHover (false); repaintTitleIfCompact(); }

    void setLarge (bool large);
    void setTooltip (const juce::String& text) { slider.setTooltip (text); }
    juce::Slider& getSlider() noexcept { return slider; }

    static constexpr int titleHeight = 14;

private:
    void timerCallback() override;
    void valueChanged();
    void updateSurface();
    /** Small knobs have no room for the value inside: it replaces the title while hovered or dragged. */
    bool isCompact() const;
    void repaintTitleIfCompact()  { if (isCompact()) repaint (0, 0, getWidth(), titleHeight); }

    void init();

    juce::String titleText;
    const std::optional<double> litValue;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    double displayPosition = 0.0;
    GlassSurface surface { *this, GlassStyle::knob() };
    GlassAnimator animator { surface };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlassKnob)
};

//==============================================================================
/** Vertical fader: cylindrical glass track, small glass thumb, accent bar
    from the centre (bipolar) or from the bottom. Title above, value below. */
class GlassSlider final : public juce::Component, private juce::Timer
{
public:
    enum class Style { bipolar, fromBottom };

    GlassSlider (const juce::String& name, juce::AudioProcessorValueTreeState&, const juce::String& paramId,
                 Style style = Style::bipolar, bool showRangeLabels = false);
    ~GlassSlider() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void setTitleFontSize (float px) { titleFontSize = px; repaint(); }
    void setTooltip (const juce::String& text) { slider.setTooltip (text); }

    static constexpr int titleHeight = 14, rangeLabelHeight = 12, valueHeight = 16;

private:
    class SnappingSlider final : public juce::Slider
    {
    public:
        bool snapToCentre = false;
    private:
        double snapValue (double attempted, DragMode) override
        {
            const auto range = getMaximum() - getMinimum();
            const auto centre = getMinimum() + range * 0.5;
            return snapToCentre && std::abs (attempted - centre) < range * 0.025 ? centre : attempted;
        }
    };

    void timerCallback() override;
    void valueChanged();
    void updateSurfaces();

    const juce::String titleText;
    const bool rangeLabels;
    juce::String topLabel, bottomLabel;
    float titleFontSize = 10.0f;
    SnappingSlider slider;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    double displayPosition = 0.0;
    juce::Rectangle<int> titleArea, topLabelArea, bottomLabelArea, valueArea;
    GlassSurface track { *this, GlassStyle::sliderTrack() }, thumb { *this, GlassStyle::thumb() };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlassSlider)
};

//==============================================================================
/** Text button on flat Liquid Glass. Toggle buttons turn accent-tinted when on. */
class GlassButton : public juce::TextButton
{
public:
    explicit GlassButton (const juce::String& text = {}, float cornerRadius = 8.0f);
    ~GlassButton() override;

    void setCornerRadius (float r);
    GlassSurface& getSurface() noexcept { return surface; }

protected:
    void buttonStateChanged() override;
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void resized() override;

private:
    GlassSurface surface;
    GlassAnimator animator { surface };
};

//==============================================================================
/** Section container: flat glass with rounded corners and an optional title. */
class GlassPanel : public juce::Component
{
public:
    explicit GlassPanel (const juce::String& title = {}, GlassStyle style = GlassStyle::panel());
    ~GlassPanel() override;

    void setTitle (const juce::String& t) { title = t.toUpperCase(); repaint(); }
    const juce::String& getTitle() const noexcept { return title; }
    void setTitleCentred (bool c) { titleCentred = c; repaint(); }
    void setGlassStyle (const GlassStyle& s) { surface.setStyle (s); }
    GlassSurface& getSurface() noexcept { return surface; }

    void paint (juce::Graphics&) override;

    static constexpr int titleHeight = 30;

private:
    juce::String title;
    bool titleCentred = false;
    GlassSurface surface;
};

//==============================================================================
/** ComboBox on flat Liquid Glass. Its popup uses the glass-styled menu items. */
class GlassDropdown : public juce::ComboBox
{
public:
    explicit GlassDropdown (const juce::String& name = {});
    ~GlassDropdown() override;

    void resized() override;
    void mouseEnter (const juce::MouseEvent& e) override { juce::ComboBox::mouseEnter (e); animator.setHover (true); }
    void mouseExit (const juce::MouseEvent& e) override  { juce::ComboBox::mouseExit (e); animator.setHover (false); }

private:
    GlassSurface surface;
    GlassAnimator animator { surface };
};

//==============================================================================
/** The preset strip:  < [ preset name v ] >  SAVE  LOAD  on one glass bar. */
class GlassPresetBar : public juce::Component
{
public:
    GlassPresetBar();
    ~GlassPresetBar() override;

    void resized() override;

    GlassDropdown presetBox;
    GlassButton previousButton { "<" }, nextButton { ">" }, saveButton { "SAVE" }, loadButton { "LOAD" };

    std::function<void (int delta)> onStep;
    std::function<void()> onSave, onLoad;

    /** Optional: hide the LOAD button (e.g. when a browser replaces it). */
    void setLoadVisible (bool);

private:
    GlassSurface surface;
};

//==============================================================================
/** Segmented switch bound to a choice parameter; the active segment is an
    accent-tinted glass pill that glides to the new position. */
class SegmentedSwitch final : public juce::Component, private juce::Timer
{
public:
    SegmentedSwitch (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~SegmentedSwitch() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent& e) override { updateHover (e.eventComponent, true); }
    void mouseExit (const juce::MouseEvent& e) override  { updateHover (e.eventComponent, false); }

private:
    juce::Rectangle<float> segmentBounds (int index) const;
    float pillPosition() const noexcept;
    void updateHover (juce::Component*, bool over);
    void setSelected (int);
    void timerCallback() override;
    void updatePill();

    juce::OwnedArray<juce::TextButton> buttons;
    juce::OwnedArray<LinearAnimation> hover;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    int selected = 0;
    float pillFrom = 0.0f, pillTo = 0.0f;
    LinearAnimation pillAnim { 150.0, 1.0f };
    GlassSurface trackSurface, pillSurface;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SegmentedSwitch)
};

//==============================================================================
/** "VOXWAVE" + product name, centred, on a subtle glass plate. */
class GlassLogo final : public juce::Component
{
public:
    explicit GlassLogo (const juce::String& productName);
    ~GlassLogo() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::String name;
    GlassSurface surface;
};
}
