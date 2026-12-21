#pragma once

#include <cmath>

#include <juce_gui_basics/juce_gui_basics.h>

// The look of the plugin: a dark glass surface over a deep blue-black ground,
// cool "ion" cyan and violet for what is live, amber for what is lit on the
// instrument (LEDs, SHIFT functions).
// The colours are initialised when the plugin loads, in no defined order relative to other
// files: use them when drawing, never to initialise a file-level constant elsewhere.
namespace theme {
inline const juce::Colour ground0(0xff04060c), ground1(0xff0b1020);
inline const juce::Colour accent(0xff4fd8ff), accent2(0xff9d7bff), amber(0xffffc15e), shift(0xffff9248);
inline const juce::Colour text(0xffe3e8f4), label(0xff9fa9c0), dim(0xff5d687f), faint(0xff2a3246);
inline const juce::Colour keyTop(0xff30384c), keyBottom(0xff1b2131);

// Fills the area with a soft light that fades to nothing at `radius`.
inline void glow(juce::Graphics& g, juce::Point<float> centre, float radius, juce::Colour colour, float alpha) {
    g.setGradientFill(juce::ColourGradient(colour.withAlpha(alpha), centre.x, centre.y, colour.withAlpha(0.0f), centre.x + radius, centre.y, true));
    g.fillEllipse(juce::Rectangle<float>(radius * 2, radius * 2).withCentre(centre));
}

// A pane of dark glass: a faint lit top, a hairline edge that is brighter at the top.
inline void glassPane(juce::Graphics& g, juce::Rectangle<float> r, float radius, float strength = 1.0f) {
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.065f * strength), 0, r.getY(),
                                           juce::Colours::white.withAlpha(0.018f * strength), 0, r.getBottom(), false));
    g.fillRoundedRectangle(r, radius);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.16f * strength), 0, r.getY(),
                                           juce::Colours::white.withAlpha(0.04f * strength), 0, r.getBottom(), false));
    g.drawRoundedRectangle(r.reduced(0.5f), radius, 1.0f);
}

// A round control cap: a dark body lit from the top left, a rim, a hint of shine.
inline void cap(juce::Graphics& g, juce::Point<float> c, float radius) {
    const juce::Rectangle<float> r = juce::Rectangle<float>(radius * 2, radius * 2).withCentre(c);
    g.setColour(juce::Colours::black.withAlpha(0.55f));  // the shadow it casts
    g.fillEllipse(r.translated(0, radius * 0.12f).expanded(radius * 0.05f));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff454e66), c.x - radius * 0.6f, c.y - radius * 0.8f, juce::Colour(0xff0f1320),
                                           c.x + radius * 0.5f, c.y + radius, false));
    g.fillEllipse(r);
    g.setColour(juce::Colours::white.withAlpha(0.14f));
    g.drawEllipse(r.reduced(0.7f), 1.0f);
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.drawEllipse(r.expanded(0.6f), 1.2f);
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.10f), c.x, r.getY(), juce::Colours::white.withAlpha(0.0f), c.x,
                                           c.y, false));
    g.fillEllipse(r.reduced(radius * 0.18f).withHeight(radius * 0.9f));
}

// An arc of a ring from `from` to `to` (radians, 0 at the top, clockwise).
inline juce::Path arc(juce::Point<float> c, float radius, float from, float to) {
    juce::Path p;
    p.addCentredArc(c.x, c.y, radius, radius, 0.0f, from, to, true);
    return p;
}
}  // namespace theme

class NextGenLookAndFeel : public juce::LookAndFeel_V4 {
public:
    NextGenLookAndFeel() {
        setColour(juce::TextButton::buttonColourId, theme::keyBottom);
        setColour(juce::TextButton::buttonOnColourId, theme::accent.withAlpha(0.35f));
        setColour(juce::TextButton::textColourOffId, theme::text);
        setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        setColour(juce::ComboBox::backgroundColourId, theme::keyBottom);
        setColour(juce::ComboBox::textColourId, theme::text);
        setColour(juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha(0.10f));
        setColour(juce::ComboBox::arrowColourId, theme::label);
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff10152a));
        setColour(juce::PopupMenu::textColourId, theme::text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, theme::accent.withAlpha(0.25f));
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::Label::textColourId, theme::label);
        setColour(juce::ScrollBar::thumbColourId, juce::Colours::white.withAlpha(0.22f));
        setColour(juce::TooltipWindow::backgroundColourId, juce::Colour(0xff10152a));
        setColour(juce::TooltipWindow::textColourId, theme::text);
        setColour(juce::TooltipWindow::outlineColourId, juce::Colours::white.withAlpha(0.15f));
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour&, bool highlighted, bool down) override {
        const auto r = button.getLocalBounds().toFloat().reduced(0.5f);
        const bool on = button.getToggleState();
        constexpr float kRadius = 7.0f;
        if (on) {
            theme::glow(g, r.getCentre(), r.getWidth() * 0.7f, theme::accent, 0.10f);
            g.setGradientFill(juce::ColourGradient(theme::accent.withAlpha(0.50f), 0, r.getY(), theme::accent2.withAlpha(0.34f), 0, r.getBottom(), false));
        } else {
            const float lift = down ? -0.05f : highlighted ? 0.06f : 0.0f;
            g.setGradientFill(juce::ColourGradient(theme::keyTop.brighter(lift), 0, r.getY(), theme::keyBottom.brighter(lift), 0, r.getBottom(), false));
        }
        g.fillRoundedRectangle(r, kRadius);
        g.setColour(on ? theme::accent.withAlpha(0.75f) : juce::Colours::white.withAlpha(highlighted ? 0.20f : 0.11f));
        g.drawRoundedRectangle(r, kRadius, 1.0f);
    }

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override {
        return juce::Font(juce::FontOptions(juce::jmin(13.5f, static_cast<float>(buttonHeight) * 0.5f), juce::Font::bold));
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override {
        const auto r = juce::Rectangle<float>(0, 0, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
        g.setGradientFill(juce::ColourGradient(theme::keyTop, 0, r.getY(), theme::keyBottom, 0, r.getBottom(), false));
        g.fillRoundedRectangle(r, 7.0f);
        g.setColour(juce::Colours::white.withAlpha(box.isMouseOver() ? 0.20f : 0.11f));
        g.drawRoundedRectangle(r, 7.0f, 1.0f);
        juce::Path arrow;
        const float cx = static_cast<float>(width) - 14.0f, cy = static_cast<float>(height) * 0.5f;
        arrow.addTriangle(cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
        g.setColour(theme::label);
        g.fillPath(arrow);
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::Font(juce::FontOptions(13.0f)); }

    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override {
        g.fillAll(juce::Colour(0xff10152a));
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        g.drawRect(0, 0, width, height, 1);
    }

    void drawScrollbar(juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height, bool vertical, int thumbStart, int thumbSize,
                       bool over, bool down) override {
        juce::ignoreUnused(x, y);
        const auto thumb = vertical ? juce::Rectangle<float>(static_cast<float>(width) - 7.0f, static_cast<float>(thumbStart), 5.0f, static_cast<float>(thumbSize))
                                    : juce::Rectangle<float>(static_cast<float>(thumbStart), static_cast<float>(height) - 7.0f, static_cast<float>(thumbSize), 5.0f);
        g.setColour(juce::Colours::white.withAlpha(down ? 0.40f : over ? 0.30f : 0.18f));
        g.fillRoundedRectangle(thumb, 2.5f);
    }

    int getDefaultScrollbarWidth() override { return 10; }
};
