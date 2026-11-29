#pragma once
// Control genérico: crea knob, combo o switch según el tipo de parámetro.

#include "Theme.h"
#include "../Params.h"

namespace synthinking
{
class ParamControl : public juce::Component
{
public:
    ParamControl (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId)
    {
        spec = findSpec (paramId);
        jassert (spec != nullptr);

        label.setText (spec->name.toUpperCase(), juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (theme::mono (10.0f, true));
        label.setColour (juce::Label::textColourId, theme::dim.brighter (0.3f));
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        switch (spec->kind)
        {
            case ParamSpec::Kind::choice:
                combo.addItemList (spec->choices, 1);
                addAndMakeVisible (combo);
                comboAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, paramId, combo);
                combo.setTooltip (spec->description);
                break;
            case ParamSpec::Kind::boolean:
                addAndMakeVisible (toggle);
                toggleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, paramId, toggle);
                toggle.setTooltip (spec->description);
                break;
            case ParamSpec::Kind::floating:
            case ParamSpec::Kind::integer:
                slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
                slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 15);
                slider.setColour (juce::Slider::textBoxTextColourId, theme::cyan);
                slider.setTooltip (spec->description);
                addAndMakeVisible (slider);
                sliderAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
                slider.setDoubleClickReturnValue (true, spec->def);
                break;
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (14));
        if (spec->kind == ParamSpec::Kind::choice)
            combo.setBounds (r.withSizeKeepingCentre (juce::jmin (r.getWidth() - 4, 96), 24));
        else if (spec->kind == ParamSpec::Kind::boolean)
            toggle.setBounds (r.withSizeKeepingCentre (r.getWidth(), 28));
        else
            slider.setBounds (r);
    }

private:
    const ParamSpec* spec = nullptr;
    juce::Label label;
    juce::Slider slider;
    juce::ComboBox combo;
    juce::ToggleButton toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleAtt;
};

/** Página de secciones: filas de paneles HUD con rejilla de 2 líneas de controles. */
class SectionPage : public juce::Component
{
public:
    struct Section
    {
        juce::String title;
        juce::StringArray ids;
        juce::Colour accent = theme::cyan;
    };

    SectionPage (juce::AudioProcessorValueTreeState& apvts, std::vector<std::vector<Section>> rowsIn)
        : rows (std::move (rowsIn))
    {
        for (auto& row : rows)
            for (auto& s : row)
                for (auto& id : s.ids)
                    addAndMakeVisible (controls.emplace_back (std::make_unique<ParamControl> (apvts, id)).get());
    }

    void paint (juce::Graphics& g) override
    {
        for (auto& [rect, sec] : panels)
            theme::drawHudPanel (g, rect.toFloat(), sec->title, sec->accent);
    }

    void resized() override
    {
        panels.clear();
        auto area = getLocalBounds();
        const int gap = 10;
        const int rowH = (area.getHeight() - gap * ((int) rows.size() - 1)) / (int) rows.size();
        size_t ctl = 0;

        for (auto& row : rows)
        {
            auto rowArea = area.removeFromTop (rowH);
            area.removeFromTop (gap);

            int totalCols = 0;
            for (auto& s : row) totalCols += (s.ids.size() + 1) / 2;
            const int padPerSection = 20;
            const int colW = (rowArea.getWidth() - gap * ((int) row.size() - 1) - padPerSection * (int) row.size()) / juce::jmax (1, totalCols);

            for (auto& s : row)
            {
                const int cols = (s.ids.size() + 1) / 2;
                auto panel = rowArea.removeFromLeft (cols * colW + padPerSection);
                rowArea.removeFromLeft (gap);
                panels.emplace_back (panel, &s);

                auto inner = panel.reduced (10, 0).withTrimmedTop (30).withTrimmedBottom (8);
                const int lineH = inner.getHeight() / 2;
                for (int k = 0; k < s.ids.size(); ++k)
                {
                    const int line = k / cols, col = k % cols;
                    controls[ctl++]->setBounds (inner.getX() + col * colW, inner.getY() + line * lineH, colW, lineH - 4);
                }
            }
        }
    }

private:
    std::vector<std::vector<Section>> rows;
    std::vector<std::unique_ptr<ParamControl>> controls;
    std::vector<std::pair<juce::Rectangle<int>, Section*>> panels;
};
} // namespace synthinking
