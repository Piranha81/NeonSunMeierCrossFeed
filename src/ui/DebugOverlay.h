#pragma once

// =============================================================================
// DebugOverlay  (optional, debug-only UI layout helper)
//
// A tiny, self-contained helper used *only* when the project is built with the
// CROSSFEED_DEBUG_OVERLAY macro defined (CMake option CROSSFEED_DEBUG_OVERLAY,
// OFF by default; only enabled for the Debug Standalone target).  It has ZERO
// effect on Release / VST3 builds and never touches the audio thread.
//
// Usage from the editor (kept inside one #ifdef CROSSFEED_DEBUG_OVERLAY block):
//     DebugOverlay::paintOverlay(g, *this, mousePos_);
//
// The editor forwards mouseMove() positions to a stored juce::Point<float>; the
// overlay then prints editor size, mouse coordinates and the bounds of every
// child component, which is enough for rapid layout/padding iteration.
// =============================================================================

#include <juce_gui_basics/juce_gui_basics.h>

namespace DebugOverlay
{
    inline void paintOverlay(juce::Graphics& g,
                             juce::Component& host,
                             juce::Point<float> mousePos)
    {
        const auto local = juce::Point<int>(juce::roundToInt(mousePos.getX()),
                                            juce::roundToInt(mousePos.getY()));

        // --- HUD text line ---------------------------------------------------
        juce::StringArray lines;
        lines.add(juce::String("size: ") + host.getWidth() + " x " + host.getHeight());
        lines.add(juce::String("mouse: ") + local.getX() + ", " + local.getY()
                  + (host.contains(local) ? "" : "  (outside)"));
        lines.add(juce::String("dpr: ") + juce::String(host.getApproximateScaleFactorForComponent(&host), 2));
        lines.add(juce::String("children: ") + String(host.getNumChildComponents()));

        const juce::Font font(juce::FontOptions(11.0f));
        const int lineH = 13;
        const int margin = 6;
        int w = 0;
        for (auto& s : lines)
            w = juce::jmax(w, (int) std::ceil(juce::GlyphArrangement::getStringWidth(font, s)));
        w += margin * 2;
        const int h = lineH * lines.size() + margin * 2;

        const auto r = juce::Rectangle<int>(host.getWidth() - w - 6, 6, w, h);
        g.setColour(juce::Colour(0x80000000));
        g.fillRoundedRectangle(r.toFloat(), 4.0f);
        g.setColour(juce::Colour(0xFFE0E0E0));
        g.setFont(font);
        for (int i = 0; i < lines.size(); ++i)
            g.drawText(lines[i], r.withTrimmedTop(margin + i * lineH).reduced(margin, 0),
                       juce::Justification::left);

        // --- Child component bounds -----------------------------------------
        for (int i = 0; i < host.getNumChildComponents(); ++i)
        {
            auto* c = host.getChildComponent(i);

            const auto b = c->getBounds();
            g.setColour(juce::Colour(0x664A90D9));       // accent, translucent
            g.drawRect(b, 1);

            g.setColour(juce::Colours::white.withAlpha(0.85f));
            g.setFont(juce::Font(juce::FontOptions(9.5f)));
            juce::String clip = c->getComponentID();
            if (clip.isEmpty())
                clip = c->getName();
            if (clip.isEmpty())
                clip = juce::String(i);
            clip += "|" + juce::String(b.getWidth()) + "x" + juce::String(b.getHeight());
            g.drawText(clip, b.getTopLeft().withY(b.getBottom() - 11), juce::Justification::left);
        }

        // --- Mouse crosshair ----------------------------------------------
        if (host.contains(local))
        {
            g.setColour(juce::Colour(0x88FFFFFF));
            g.drawHorizontalLine(local.getY(), 0.0f, (float) host.getWidth());
            g.drawVerticalLine(local.getX(), 0.0f, (float) host.getHeight());
        }
    }
} // namespace DebugOverlay
