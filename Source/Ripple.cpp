#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>
#include "Presets.h"
#include "Wave.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace ripple
{
using State = juce::AudioProcessorValueTreeState;
constexpr auto spreadId = "spread";
constexpr auto rateId = "rate";
constexpr auto decayId = "decay";
constexpr auto bypassId = "bypass";

State::ParameterLayout makeLayout()
{
    State::ParameterLayout layout;
    const auto add = [&layout](const char* id, const char* name, float initial)
    {
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> { 0, 100, 0.1f },
            initial, juce::AudioParameterFloatAttributes().withLabel("%")));
    };
    add(spreadId, "Spread", presets[0].spread);
    add(rateId, "Rate", presets[0].rate);
    add(decayId, "Decay", presets[0].decay);
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { bypassId, 1 }, "Bypass", false));
    return layout;
}

class Processor final : public juce::AudioProcessor
{
public:
    Processor() : AudioProcessor(BusesProperties()
                    .withInput("Input", juce::AudioChannelSet::stereo(), true)
                    .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}

    const juce::String getName() const override { return "RIPPLE"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.45; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Factory"; }
    void changeProgramName(int, const juce::String&) override {}
    juce::AudioProcessorParameter* getBypassParameter() const override
    {
        return state.getParameter(bypassId);
    }

    bool isBusesLayoutSupported(const BusesLayout& layout) const override
    {
        const auto output = layout.getMainOutputChannelSet();
        return layout.getMainInputChannelSet() == output
            && (output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo());
    }

    void prepareToPlay(double sampleRate, int) override
    {
        sampleRateHz = sampleRate;
        wave.prepare(sampleRate);
        resetSmoother(spacing, Wave::interval(rate->load() * 0.01f), 0.120);
        resetSmoother(spreadSmooth, spread->load() * 0.01f, 0.025);
        resetSmoother(decaySmooth, decay->load() * 0.01f, 0.040);
        resetSmoother(active, bypass->load() < 0.5f ? 1.0f : 0.0f, 0.012);
        prepared = true;
    }

    void releaseResources() override { prepared = false; }

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        process(buffer, false);
    }

    void processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        process(buffer, true);
    }

    void getStateInformation(juce::MemoryBlock& bytes) override
    {
        if (const auto xml = state.copyState().createXml())
            copyXmlToBinary(*xml, bytes);
    }

    void setStateInformation(const void* bytes, int size) override
    {
        if (auto xml = getXmlFromBinary(bytes, size))
            if (xml->hasTagName(state.state.getType().toString()))
                state.replaceState(juce::ValueTree::fromXml(*xml));
    }

    void loadPreset(std::size_t index)
    {
        if (index >= presets.size())
            return;
        const auto& preset = presets[index];
        setValue(spreadId, preset.spread);
        setValue(rateId, preset.rate);
        setValue(decayId, preset.decay);
    }

    int matchingPreset() const noexcept
    {
        const auto d = spread->load(), p = rate->load(), m = decay->load();
        for (std::size_t i = 0; i < presets.size(); ++i)
        {
            const auto& preset = presets[i];
            if (std::abs(preset.spread - d) < 0.04f && std::abs(preset.rate - p) < 0.04f
                && std::abs(preset.decay - m) < 0.04f)
                return static_cast<int>(i);
        }
        return -1;
    }

    State state { *this, nullptr, "RIPPLE_STATE", makeLayout() };

private:
    using Smoother = juce::SmoothedValue<float>;

    void resetSmoother(Smoother& value, float initial, double duration)
    {
        value.reset(sampleRateHz, duration);
        value.setCurrentAndTargetValue(initial);
    }

    void setValue(const char* id, float value)
    {
        auto& param = *state.getParameter(id);
        const auto normalized = param.convertTo0to1(value);
        if (param.getValue() != normalized)
        {
            param.beginChangeGesture();
            param.setValueNotifyingHost(normalized);
            param.endChangeGesture();
        }
    }

    void process(juce::AudioBuffer<float>& buffer, bool hostBypassed) noexcept
    {
        juce::ScopedNoDenormals noDenormals;
        const int channels = juce::jmin(2, getTotalNumInputChannels(), buffer.getNumChannels());
        for (int c = channels; c < buffer.getNumChannels(); ++c)
            buffer.clear(c, 0, buffer.getNumSamples());
        if (channels == 0 || !prepared)
            return;

        const auto rateValue = rate->load() * 0.01f;
        if (rateValue != lastRate)
        {
            spacing.setTargetValue(Wave::interval(rateValue));
            lastRate = rateValue;
        }
        spreadSmooth.setTargetValue(spread->load() * 0.01f);
        decaySmooth.setTargetValue(decay->load() * 0.01f);
        active.setTargetValue(!hostBypassed && bypass->load() < 0.5f ? 1.0f : 0.0f);

        auto* const* audio = buffer.getArrayOfWritePointers();
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            wave.process(audio, channels, i, spreadSmooth.getNextValue(), spacing.getNextValue(),
                         decaySmooth.getNextValue(), active.getNextValue());
    }

    const std::atomic<float>* spread = state.getRawParameterValue(spreadId);
    const std::atomic<float>* rate = state.getRawParameterValue(rateId);
    const std::atomic<float>* decay = state.getRawParameterValue(decayId);
    const std::atomic<float>* bypass = state.getRawParameterValue(bypassId);
    double sampleRateHz = 48000.0;
    float lastRate = -1.0f;
    bool prepared = false;
    Wave wave;
    Smoother spacing, spreadSmooth, decaySmooth, active;
};

juce::Image imageFrom(const void* data, int bytes)
{
    return juce::ImageCache::getFromMemory(data, bytes);
}

class GlassLook final : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                          float position, float start, float end, juce::Slider& slider) override
    {
        const auto size = static_cast<float>(juce::jmin(w, h)) - 6.0f;
        const auto rect = juce::Rectangle<float>(size, size)
            .withCentre(juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                        static_cast<float>(w), static_cast<float>(h)).getCentre());
        const auto centre = rect.getCentre();
        const bool main = slider.getName() == "Spread";
        g.drawImage(main ? socket : smallSocket, rect, juce::RectanglePlacement::stretchToFit);
        const float angle = start + (end - start) * position;
        {
            const juce::Graphics::ScopedSaveState save(g);
            g.addTransform(juce::AffineTransform::rotation(angle, centre.x, centre.y));
            g.drawImage(main ? knob : smallKnob, rect.reduced(size * 0.125f));
            const auto mark = juce::Rectangle<float>(size * 0.024f, size * 0.125f)
                .withCentre({centre.x, centre.y - size * 0.28f});
            g.setColour(juce::Colour(0xff07313d));
            g.fillRoundedRectangle(mark.expanded(2.0f), 4.0f);
            g.setColour(juce::Colour(0xffe6ffff));
            g.fillRoundedRectangle(mark, 3.0f);
        }
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&,
                              bool hover, bool down) override
    {
        g.drawImage(button, b.getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
        if (hover || b.hasKeyboardFocus(false) || b.getToggleState())
        {
            g.setColour(juce::Colours::white.withAlpha(down ? 0.30f : 0.15f));
            g.fillRoundedRectangle(b.getLocalBounds().toFloat().reduced(3.0f), 13.0f);
        }
    }

private:
    const juce::Image socket = imageFrom(BinaryData::socket_png, BinaryData::socket_pngSize);
    const juce::Image knob = imageFrom(BinaryData::knob_png, BinaryData::knob_pngSize);
    const juce::Image smallKnob = imageFrom(BinaryData::smallknob_png, BinaryData::smallknob_pngSize);
    const juce::Image smallSocket = imageFrom(BinaryData::smallsocket_png, BinaryData::smallsocket_pngSize);
    const juce::Image button = imageFrom(BinaryData::button_png, BinaryData::button_pngSize);
};

class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor(Processor& processor)
        : AudioProcessorEditor(processor), owner(processor)
    {
        setLookAndFeel(&glass);
        setup(spread, "Spread", "Moves successive echoes outward from the centre", presets[0].spread);
        setup(rate, "Rate", "Controls wave spacing from 360 to 30 milliseconds", presets[0].rate);
        setup(decay, "Decay", "Controls the level of successive echoes", presets[0].decay);
        for (auto* b : { &presetButton, &bypass })
        {
            b->setColour(juce::TextButton::textColourOffId, juce::Colours::white);
            b->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
            b->setWantsKeyboardFocus(true);
            addAndMakeVisible(b);
        }
        presetButton.setTitle("Factory presets");
        presetButton.setTooltip("Open the factory preset menu");
        presetButton.onClick = [this] { showPresets(); };
        bypass.setClickingTogglesState(true);
        bypass.setTitle("Bypass");
        bypass.setTooltip("Toggle effect bypass");
        bypass.onStateChange = [this] { refreshBypass(); };

        riseAttachment = std::make_unique<State::SliderAttachment>(owner.state, spreadId, spread);
        clarityAttachment = std::make_unique<State::SliderAttachment>(owner.state, rateId, rate);
        widthAttachment = std::make_unique<State::SliderAttachment>(owner.state, decayId, decay);
        bypassAttachment = std::make_unique<State::ButtonAttachment>(owner.state, bypassId, bypass);

        setResizable(true, true);
        setResizeLimits(580, 362, 1248, 780);
        if (auto* constrainer = getConstrainer())
            constrainer->setFixedAspectRatio(1.6);
        setSize(768, 480);
        refreshBypass();
        timerCallback();
        startTimerHz(12);
    }

    ~Editor() override
    {
        stopTimer();
        setLookAndFeel(nullptr);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff142e35));
        auto area = getLocalBounds().toFloat();
        g.drawImage(panel, area, juce::RectanglePlacement::stretchToFit);
        g.setColour(juce::Colour(0x1b020a16));
        g.fillRoundedRectangle(area.reduced(12.0f), 19.0f);
        g.setColour(ink);
        g.setFont(juce::FontOptions(static_cast<float>(getHeight()) * 0.031f, juce::Font::bold).withKerningFactor(0.12f));
        g.drawFittedText("D.A PRODUCTION", box(32, 22, 355, 26), juce::Justification::centredLeft, 1);
        g.setFont(juce::FontOptions(static_cast<float>(getHeight()) * 0.095f, juce::Font::bold).withKerningFactor(0.04f));
        g.drawFittedText("RIPPLE", box(28, 49, 374, 65), juce::Justification::centredLeft, 1);
        g.setColour(ink);
        g.setFont(juce::FontOptions(static_cast<float>(getHeight()) * 0.034f, juce::Font::bold).withKerningFactor(0.07f));
        g.drawFittedText("SPREAD", box(249, 397, 270, 31), juce::Justification::centred, 1);
        g.setColour(juce::Colour(0xffefffff));
        g.drawFittedText("RATE", box(80, 340, 125, 29), juce::Justification::centred, 1);
        g.drawFittedText("DECAY", box(563, 340, 125, 29), juce::Justification::centred, 1);
    }

    void resized() override
    {
        spread.setBounds(box(243, 111, 282, 283));
        rate.setBounds(box(77, 188, 132, 149));
        decay.setBounds(box(559, 188, 132, 149));
        presetButton.setBounds(box(491, 45, 217, 46));
        bypass.setBounds(box(598, 431, 112, 33));
    }

private:
    juce::Rectangle<int> box(int x, int y, int w, int h) const
    {
        const auto sx = static_cast<float>(getWidth()) / 768.0f;
        const auto sy = static_cast<float>(getHeight()) / 480.0f;
        return { juce::roundToInt(x * sx), juce::roundToInt(y * sy),
                 juce::roundToInt(w * sx), juce::roundToInt(h * sy) };
    }

    void setup(juce::Slider& slider, const char* label, const char* help, double initial)
    {
        slider.setName(label);
        slider.setTitle(label);
        slider.setTooltip(help);
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                                       juce::MathConstants<float>::pi * 2.75f, true);
        slider.setMouseDragSensitivity(190);
        slider.setRange(0.0, 100.0, 0.1);
        slider.setNumDecimalPlacesToDisplay(1);
        slider.setTextValueSuffix(" %");
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 24);
        slider.setColour(juce::Slider::textBoxTextColourId, ink);
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff081a2d));
        slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff608db5));
        slider.setDoubleClickReturnValue(true, initial);
        slider.setWantsKeyboardFocus(true);
        addAndMakeVisible(slider);
    }

    void showPresets()
    {
        juce::PopupMenu menu;
        const auto current = owner.matchingPreset();
        for (std::size_t group = 0; group < categories.size(); ++group)
        {
            juce::PopupMenu entries;
            for (std::size_t i = group * 10; i < group * 10 + 10; ++i)
                entries.addItem(static_cast<int>(i + 1), presets[i].name, true, current == static_cast<int>(i));
            menu.addSubMenu(categories[group], entries);
        }
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presetButton),
            [safe = juce::Component::SafePointer<Editor>(this)](int id)
            {
                if (safe != nullptr && id > 0 && id <= static_cast<int>(presets.size()))
                {
                    safe->owner.loadPreset(static_cast<std::size_t>(id - 1));
                    safe->timerCallback();
                }
            });
    }

    void refreshBypass()
    {
        const auto label = bypass.getToggleState() ? "BYPASSED" : "ACTIVE";
        if (bypass.getButtonText() != label)
            bypass.setButtonText(label);
    }

    void timerCallback() override
    {
        const auto current = owner.matchingPreset();
        if (current != shownPreset)
        {
            shownPreset = current;
            const auto text = current < 0 ? juce::String("Custom")
                                         : juce::String(presets[static_cast<std::size_t>(current)].name);
            presetButton.setButtonText(text + "  " + juce::String::charToString(0x25be));
        }
    }

    Processor& owner;
    GlassLook glass;
    const juce::Colour ink { 0xffeaf8ff };
    const juce::Image panel = imageFrom(BinaryData::panel_png, BinaryData::panel_pngSize);
    juce::Slider spread, rate, decay;
    juce::TextButton presetButton, bypass;
    juce::TooltipWindow tooltips { this, 700 };
    std::unique_ptr<State::SliderAttachment> riseAttachment, clarityAttachment, widthAttachment;
    std::unique_ptr<State::ButtonAttachment> bypassAttachment;
    int shownPreset = -2;
};

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
} // namespace ripple

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ripple::Processor();
}

