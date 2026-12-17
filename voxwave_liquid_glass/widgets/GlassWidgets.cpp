namespace voxwave
{
namespace
{
    constexpr int knobOverlap = 4;   // the arc starts 4 px inside the slider bounds

    juce::String rangeText (double v)
    {
        const auto rounded = juce::roundToInt (v);
        return rounded > 0 ? "+" + juce::String (rounded) : juce::String (rounded);
    }
}

//==============================================================================
GlassKnob::GlassKnob (const juce::String& title, juce::AudioProcessorValueTreeState& state,
                      const juce::String& parameterID, std::optional<double> litWhen)
    : titleText (title.toUpperCase()), litValue (litWhen)
{
    slider.setTitle (title);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, parameterID, slider);

    if (auto* p = state.getParameter (parameterID))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));

    init();
}

GlassKnob::GlassKnob (const juce::String& title)
    : titleText (title.toUpperCase())
{
    slider.setTitle (title);
    slider.setRange (0.0, 1.0);
    init();
}

void GlassKnob::init()
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (220);
    slider.getProperties().set ("vwGlass", true);
    slider.addMouseListener (this, false);
    addAndMakeVisible (slider);

    displayPosition = slider.valueToProportionOfLength (slider.getValue());
    slider.getProperties().set ("vwDisplayPos", displayPosition);
    slider.onValueChange = [this] { valueChanged(); };
    slider.onDragStart = [this] { animator.setPressed (true); repaintTitleIfCompact(); if (onDragStart) onDragStart(); };
    slider.onDragEnd = [this] { animator.setPressed (false); repaintTitleIfCompact(); if (onDragEnd) onDragEnd(); };
    valueChanged();
}

GlassKnob::~GlassKnob()
{
    slider.removeMouseListener (this);
}

void GlassKnob::valueChanged()
{
    if (litValue.has_value())
    {
        const bool lit = juce::approximatelyEqual (slider.getValue(), *litValue);
        animator.setActive (lit);
        if (lit) slider.getProperties().set ("vwLit", true);
        else     slider.getProperties().remove ("vwLit");
    }
    startTimerHz (60);
    slider.repaint();
    if (slider.isMouseButtonDown())
        repaintTitleIfCompact();

    if (onValueChange)
        onValueChange();
}

void GlassKnob::setLarge (bool large)
{
    if (large) slider.getProperties().set ("vwLarge", true);
    else       slider.getProperties().remove ("vwLarge");
    updateSurface();
    slider.repaint();
}

void GlassKnob::place (juce::Point<int> topCentre, int knobSize)
{
    setBounds (topCentre.x - knobSize / 2, topCentre.y, knobSize, titleHeight - knobOverlap + knobSize);
}

void GlassKnob::resized()
{
    const int size = juce::jmin (getWidth(), getHeight() - (titleHeight - knobOverlap));
    slider.setBounds ((getWidth() - size) / 2, titleHeight - knobOverlap, size, size);
    updateSurface();
}

void GlassKnob::updateSurface()
{
    const auto k = VoxWaveLookAndFeel::knobGeometry (slider.getBounds().toFloat(), slider.getProperties().contains ("vwLarge"));
    surface.setArea (k.body());
}

bool GlassKnob::isCompact() const
{
    return ! VoxWaveLookAndFeel::knobShowsValue (slider.getBounds().toFloat(), slider.getProperties().contains ("vwLarge"));
}

void GlassKnob::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const bool showValue = isCompact() && slider.isMouseOverOrDragging();
    const auto text = showValue ? slider.getTextFromValue (slider.getValue()).upToFirstOccurrenceOf ("(", false, false).trim()
                                : titleText;

    // Wide letter spacing where it fits, tighter in narrow slots, then scale down.
    const float width = (float) getWidth() + 2.0f;
    auto font = VoxWaveLookAndFeel::font (10.0f, true, showValue ? 0.5f : 2.0f);
    for (const float spacing : { 1.0f, 0.0f })
        if (juce::GlyphArrangement::getStringWidth (font, text) > width)
            font = VoxWaveLookAndFeel::font (10.0f, true, spacing);

    g.setColour (showValue ? t.accent : t.textSecondary);
    g.setFont (font);
    g.drawFittedText (text, juce::Rectangle<int> (-1, 0, getWidth() + 2, titleHeight), juce::Justification::centredTop, 1, 0.75f);
}

bool GlassKnob::hitTest (int x, int y)
{
    return slider.getBounds().getCentre().getDistanceFrom ({ x, y }) <= slider.getWidth() / 2;
}

void GlassKnob::timerCallback()
{
    const auto target = slider.valueToProportionOfLength (slider.getValue());
    displayPosition += 0.35 * (target - displayPosition);
    if (std::abs (target - displayPosition) < 0.001)
    {
        displayPosition = target;
        stopTimer();
    }
    slider.getProperties().set ("vwDisplayPos", displayPosition);
    slider.repaint();
}

//==============================================================================
GlassSlider::GlassSlider (const juce::String& name, juce::AudioProcessorValueTreeState& apvts,
                          const juce::String& paramId, Style style, bool showRangeLabels)
    : titleText (name.toUpperCase()), rangeLabels (showRangeLabels), attachment (apvts, paramId, slider)
{
    slider.setSliderStyle (juce::Slider::LinearVertical);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setSliderSnapsToMousePosition (false);
    slider.setMouseDragSensitivity (320);
    slider.setTitle (name);
    slider.getProperties().set ("vwGlassSlider", true);
    slider.getProperties().set ("vwGlass", true);

    if (style == Style::bipolar)
    {
        slider.getProperties().set ("vwBipolar", true);
        slider.snapToCentre = true;
    }

    if (auto* parameter = apvts.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));

    topLabel = rangeText (slider.getMaximum());
    bottomLabel = style == Style::bipolar ? rangeText (slider.getMinimum()) : juce::String ("-inf");
    addAndMakeVisible (slider);

    displayPosition = slider.valueToProportionOfLength (slider.getValue());
    slider.getProperties().set ("vwDisplayPos", displayPosition);
    slider.onValueChange = [this] { valueChanged(); };
}

GlassSlider::~GlassSlider() = default;

void GlassSlider::valueChanged()
{
    startTimerHz (60);
    repaint (valueArea);
}

void GlassSlider::resized()
{
    auto r = getLocalBounds();
    titleArea = r.removeFromTop (titleHeight);
    valueArea = r.removeFromBottom (valueHeight);
    if (rangeLabels)
    {
        topLabelArea = r.removeFromTop (rangeLabelHeight);
        bottomLabelArea = r.removeFromBottom (rangeLabelHeight);
    }
    slider.setBounds (r.reduced (0, 2));
    updateSurfaces();
}

void GlassSlider::updateSurfaces()
{
    const auto sb = slider.getBounds().toFloat();
    const float thumbR = VoxWaveLookAndFeel::sliderThumbRadius;
    // The LookAndFeel lays the track out between the thumb-radius insets
    const float top = sb.getY() + thumbR + 1.0f, bottom = sb.getBottom() - thumbR - 1.0f;
    const float cx = sb.getCentreX();
    const float w = VoxWaveLookAndFeel::sliderTrackWidth + 4.0f;
    track.setArea ({ cx - w * 0.5f, top - w * 0.5f, w, bottom - top + w });

    const float y = bottom - (float) displayPosition * (bottom - top);
    thumb.setArea (juce::Rectangle<float> (thumbR * 2.0f, thumbR * 2.0f).withCentre ({ cx, y }));
}

void GlassSlider::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = VoxWaveLookAndFeel::theme (*this);

    g.setColour (t.textSecondary);
    g.setFont (VoxWaveLookAndFeel::font (titleFontSize, true, titleFontSize >= 10.0f ? 2.0f : 1.0f));
    g.drawFittedText (titleText, titleArea.withWidth (titleArea.getWidth() + 2), Justification::centredTop, 1, 0.8f);

    if (rangeLabels)
    {
        g.setColour (t.textInactive.interpolatedWith (t.textSecondary, 0.5f));
        g.setFont (VoxWaveLookAndFeel::font (9.0f));
        g.drawText (topLabel, topLabelArea, Justification::centred);
        g.drawText (bottomLabel, bottomLabelArea, Justification::centred);
    }

    auto value = slider.getTextFromValue (slider.getValue()).upToFirstOccurrenceOf (" dB", false, false);
    g.setColour (slider.isMouseOverOrDragging() ? t.accent : t.textPrimary);
    g.setFont (VoxWaveLookAndFeel::font (11.0f, true));
    g.drawFittedText (value, valueArea, Justification::centred, 1, 0.8f);
}

void GlassSlider::timerCallback()
{
    const auto target = slider.valueToProportionOfLength (slider.getValue());
    displayPosition += 0.35 * (target - displayPosition);
    if (std::abs (target - displayPosition) < 0.001)
    {
        displayPosition = target;
        stopTimer();
    }
    slider.getProperties().set ("vwDisplayPos", displayPosition);
    updateSurfaces();
    slider.repaint();
}

//==============================================================================
GlassButton::GlassButton (const juce::String& text, float cornerRadius)
    : juce::TextButton (text), surface (*this, GlassStyle::button())
{
    getProperties().set ("vwGlass", true);
    setCornerRadius (cornerRadius);
}

GlassButton::~GlassButton() = default;

void GlassButton::setCornerRadius (float r)
{
    auto s = surface.getStyle();
    s.cornerRadius = r;
    s.bevel = juce::jmin (s.bevel, r + 2.0f);
    surface.setStyle (s);
}

void GlassButton::resized()
{
    juce::TextButton::resized();
    surface.setArea (getLocalBounds().toFloat().reduced (0.5f));
}

void GlassButton::buttonStateChanged()
{
    animator.setHover (isOver());
    animator.setPressed (isDown());
    animator.setActive (getToggleState());
}

void GlassButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    animator.setActive (getToggleState());
    juce::TextButton::paintButton (g, over, down);
}

//==============================================================================
GlassPanel::GlassPanel (const juce::String& t, GlassStyle style) : title (t.toUpperCase()), surface (*this, style)
{
    setInterceptsMouseClicks (false, true);
}

GlassPanel::~GlassPanel() = default;

void GlassPanel::paint (juce::Graphics& g)
{
    if (title.isEmpty())
        return;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    g.setColour (t.textSecondary);
    g.setFont (VoxWaveLookAndFeel::font (10.0f, true, 2.0f));
    auto r = getLocalBounds().removeFromTop (titleHeight).withTrimmedTop (4);
    if (titleCentred)
        g.drawText (title, r.withWidth (r.getWidth() + 2), juce::Justification::centred);
    else
        g.drawText (title, r.withTrimmedLeft (16), juce::Justification::centredLeft);
}

//==============================================================================
GlassDropdown::GlassDropdown (const juce::String& name)
    : juce::ComboBox (name), surface (*this, GlassStyle::button())
{
    getProperties().set ("vwGlass", true);
}

GlassDropdown::~GlassDropdown() = default;

void GlassDropdown::resized()
{
    juce::ComboBox::resized();
    surface.setArea (getLocalBounds().toFloat().reduced (0.5f));
}

//==============================================================================
GlassPresetBar::GlassPresetBar() : surface (*this, [] {
    auto s = GlassStyle::panel();
    s.cornerRadius = 14.0f;
    s.bevel = 10.0f;
    s.refraction = 7.0f;
    s.shadowRadius = 10.0f;
    return s; }())
{
    presetBox.setJustificationType (juce::Justification::centred);
    presetBox.setTitle ("Preset");
    previousButton.setTitle ("Previous preset");
    nextButton.setTitle ("Next preset");
    previousButton.onClick = [this] { if (onStep) onStep (-1); };
    nextButton.onClick = [this] { if (onStep) onStep (1); };
    saveButton.onClick = [this] { if (onSave) onSave(); };
    loadButton.onClick = [this] { if (onLoad) onLoad(); };

    for (auto* c : std::initializer_list<juce::Component*> { &previousButton, &presetBox, &nextButton, &saveButton, &loadButton })
        addAndMakeVisible (c);
}

GlassPresetBar::~GlassPresetBar() = default;

void GlassPresetBar::setLoadVisible (bool v)
{
    loadButton.setVisible (v);
    resized();
}

void GlassPresetBar::resized()
{
    auto r = getLocalBounds().reduced (6, 5);
    surface.setArea (getLocalBounds().toFloat());
    const int h = r.getHeight();
    const int gap = 4;

    if (loadButton.isVisible())
    {
        loadButton.setBounds (r.removeFromRight (52));
        r.removeFromRight (gap);
    }
    saveButton.setBounds (r.removeFromRight (52));
    r.removeFromRight (gap * 2);
    previousButton.setBounds (r.removeFromLeft (h));
    r.removeFromLeft (gap);
    nextButton.setBounds (r.removeFromRight (h));
    r.removeFromRight (gap);
    presetBox.setBounds (r);
}

//==============================================================================
SegmentedSwitch::SegmentedSwitch (juce::AudioProcessorValueTreeState& state, const juce::String& paramId)
    : trackSurface (*this, [] { auto s = GlassStyle::button(); s.shadow = 0.2f; return s; }()),
      pillSurface (*this, [] { auto s = GlassStyle::button(); s.refraction = 4.0f; return s; }())
{
    auto* param = state.getParameter (paramId);
    auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param);
    jassert (choice != nullptr);
    const auto names = choice != nullptr ? choice->choices : juce::StringArray();

    for (int i = 0; i < names.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (names[i].toUpperCase()));
        b->setClickingTogglesState (false);
        b->setTitle (param->getName (64) + " " + names[i]);
        b->getProperties().set ("vwSegment", true);
        b->addMouseListener (this, false);
        b->onClick = [this, i] { if (attachment != nullptr) attachment->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
        hover.add (new LinearAnimation (150.0));
    }

    GlassState active;
    active.active = 1.0f;
    pillSurface.setState (active);

    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { setSelected (juce::roundToInt (v)); });
    attachment->sendInitialUpdate();
    pillFrom = pillTo = (float) selected;
    pillAnim.jumpTo (1.0f);
}

SegmentedSwitch::~SegmentedSwitch()
{
    stopTimer();
    for (auto* b : buttons)
        b->removeMouseListener (this);
}

juce::Rectangle<float> SegmentedSwitch::segmentBounds (int index) const
{
    const float pad = 3.0f;
    const int count = juce::jmax (1, buttons.size());
    const float w = ((float) getWidth() - pad * 2.0f) / (float) count;
    return { pad + (float) index * w, pad, w, (float) getHeight() - pad * 2.0f };
}

float SegmentedSwitch::pillPosition() const noexcept
{
    return pillFrom + pillAnim.eased() * (pillTo - pillFrom);
}

void SegmentedSwitch::updatePill()
{
    const int count = buttons.size();
    if (count == 0)
        return;
    const float pos = pillPosition();
    const auto a = segmentBounds (juce::jlimit (0, count - 1, (int) std::floor (pos)));
    const auto b = segmentBounds (juce::jlimit (0, count - 1, (int) std::ceil (pos)));
    const float frac = pos - std::floor (pos);
    pillSurface.setArea (a.withX (a.getX() + frac * (b.getX() - a.getX())));
}

void SegmentedSwitch::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const float pos = pillPosition();

    for (int i = 0; i < buttons.size(); ++i)
    {
        const auto r = segmentBounds (i);
        if (hover[i]->getValue() > 0.01f)
        {
            g.setColour (t.glassHighlight.withMultipliedAlpha (hover[i]->getValue()));
            g.fillRoundedRectangle (r.reduced (1.0f), 6.0f);
        }
        const float onAmount = jlimit (0.0f, 1.0f, 1.0f - std::abs (pos - (float) i));
        const auto off = t.textSecondary.interpolatedWith (t.textPrimary, hover[i]->getValue());
        g.setColour (off.interpolatedWith (t.textOnAccent, onAmount));
        g.setFont (VoxWaveLookAndFeel::font (11.0f, true, 1.0f));
        g.drawFittedText (buttons[i]->getButtonText(), r.toNearestInt().reduced (4, 0), Justification::centred, 1);
    }
}

void SegmentedSwitch::resized()
{
    trackSurface.setArea (getLocalBounds().toFloat());
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setBounds (segmentBounds (i).toNearestInt());
    updatePill();
}

void SegmentedSwitch::updateHover (juce::Component* c, bool over)
{
    for (int i = 0; i < buttons.size(); ++i)
        if (buttons[i] == c)
            hover[i]->setTarget (over && i != selected ? 1.0f : 0.0f);
    startTimerHz (60);
}

void SegmentedSwitch::setSelected (int index)
{
    selected = index;
    for (int i = 0; i < buttons.size(); ++i)
    {
        buttons[i]->setToggleState (i == index, juce::dontSendNotification);
        if (i == index)
            hover[i]->setTarget (0.0f);
    }

    if (isShowing())
    {
        pillFrom = pillPosition();
        pillTo = (float) selected;
        pillAnim.jumpTo (0.0f);
        pillAnim.setTarget (1.0f);
        startTimerHz (60);
    }
    else
    {
        pillFrom = pillTo = (float) selected;
        pillAnim.jumpTo (1.0f);
    }
    updatePill();
    repaint();
}

void SegmentedSwitch::timerCallback()
{
    bool moving = pillAnim.tick();
    for (auto* h : hover)
        moving |= h->tick();
    updatePill();
    repaint();
    if (! moving)
        stopTimer();
}

//==============================================================================
GlassLogo::GlassLogo (const juce::String& productName)
    : name (productName.toUpperCase()), surface (*this, [] {
        auto s = GlassStyle::panel();
        s.cornerRadius = 14.0f;
        s.bevel = 12.0f;
        s.tint = 0.04f;
        s.shadow = 0.18f;
        s.rimGlow = 0.16f;
        return s; }())
{
    setInterceptsMouseClicks (false, false);
}

GlassLogo::~GlassLogo() = default;

void GlassLogo::resized()
{
    surface.setArea (getLocalBounds().toFloat());
}

void GlassLogo::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    auto r = getLocalBounds().toFloat();
    const float h = r.getHeight();

    g.setFont (VoxWaveLookAndFeel::font (h * 0.2f, true, h * 0.07f));
    g.setColour (t.accent);
    g.drawText ("VOXWAVE", r.removeFromTop (h * 0.42f).withTrimmedTop (h * 0.12f).translated (h * 0.035f, 0.0f), Justification::centredBottom);

    g.setFont (VoxWaveLookAndFeel::font (h * 0.38f, true, h * 0.02f));
    g.setColour (t.textPrimary);
    g.drawText (name, r.withTrimmedBottom (h * 0.08f), Justification::centred);
}
}
