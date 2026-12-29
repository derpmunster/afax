#include "Shapes.h"
#include "effects/Portsari.h"

namespace afax
{

namespace
{
    juce::Path svg (const char* d) { return juce::Drawable::parseSVGPath (d); }

    /** A nightclub's door from the street. It stands open as far as the gate does, and the bouncer lets people in
        or holds up a hand. */
    void drawDoor (juce::Graphics& g, juce::Rectangle<float> o, const Inks& inks, const Reading& r)
    {
        const juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (o.toNearestInt());
        const float s = o.getHeight() / 164.0f, left = o.getCentreX() - 82.0f * s;
        auto place = juce::AffineTransform::scale (s).translated (left, o.getY());
        float shift = 0.0f;
        auto at = [&] (float x, float y) { return juce::Point<float> (left + (x + shift) * s, o.getY() + y * s); };
        auto box = [&] (float x, float y, float w, float h) { return juce::Rectangle<float> (at (x, y), at (x + w, y + h)); };
        auto rect = [&] (float x, float y, float w, float h, juce::Colour c) { g.setColour (c); g.fillRect (box (x, y, w, h)); };
        auto disc = [&] (float x, float y, float radius, juce::Colour c) { g.setColour (c); g.fillEllipse (instrument::circle (at (x, y), radius * s)); };
        auto fill = [&] (const char* d, juce::Colour c) { g.setColour (c); g.fillPath (svg (d), place); };
        auto stroke = [&] (const char* d, juce::Colour c, float w) { g.setColour (c); g.strokePath (svg (d), juce::PathStrokeType (w * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), place); };

        const float opening = r.on ? r.as<Portsari>().getOpening() : 0.0f;
        const juce::Colour black (0xff121015), polo (0xff1d1a22), fold (0xff3b3644), glove (0xff6d6779), cuff (0xffa39db0), skin (0xffe2ab8a), street (0xff2a262d),
                           brick (inks.third), mortar (brick.darker (0.35f)), light (0xffffd98a), leaf (0xff254a52), leafEdge (0xff3b6b74);

        // The wall and the street.
        rect (0.0f, 0.0f, 164.0f, 150.0f, brick);
        for (int row = 0; row < 15; ++row)
        {
            rect (0.0f, 10.0f * (float) row + 9.2f, 164.0f, 0.8f, mortar);
            for (float x = (row & 1) != 0 ? 10.0f : 21.0f; x < 164.0f; x += 22.0f)
                rect (x, 10.0f * (float) row, 0.8f, 9.2f, mortar);
        }
        rect (0.0f, 150.0f, 164.0f, 14.0f, street);

        // The sign, lit while the place is open.
        rect (50.0f, 5.0f, 66.0f, 21.0f, black);
        g.setColour (r.on ? inks.signal : inks.quiet);
        g.setFont (type::semibold (19.0f * s));
        g.drawText ("DISKO", box (50.0f, 5.0f, 66.0f, 21.0f), juce::Justification::centred, false);

        // Through the door: the light, and people who dance. What falls on the street gets wider with it.
        rect (52.0f, 32.0f, 62.0f, 118.0f, black);
        const float angle = 1.35f * opening, reach = 54.0f * std::cos (angle), lean = 7.0f * std::sin (angle);
        if (r.on)
        {
            rect (56.0f, 36.0f, 54.0f, 114.0f, light);
            fill ("M88 150 L88 104 Q88 92 97 92 Q106 92 106 104 L106 150Z M97 90 A8 8 0 1 0 96.9 90Z", juce::Colour (0xffb4705c));
            fill ("M70 150 L71 112 Q72 102 80 102 Q88 102 89 112 L90 150Z M80 100 A7.5 7.5 0 1 0 79.9 100Z M86 106 L97 86 L100.5 88 L90 111Z", juce::Colour (0xff8c4a4e));
            if (opening > 0.01f)
            {
                g.setColour (street.interpolatedWith (light, 0.55f));
                g.fillPath (instrument::polygon ({ at (56.0f + reach, 150.0f), at (110.0f, 150.0f), at (110.0f + 16.0f * opening, 164.0f), at (56.0f + reach - 4.0f * opening, 164.0f) }));
            }
        }
        else
            rect (56.0f, 36.0f, 54.0f, 114.0f, juce::Colour (0xff25212a));

        // The door itself, hinged on the left.
        auto onLeaf = [&] (float across, float y) // 0 at the hinge to 1; what swings towards the street gets taller
        {
            const float grow = lean * across;
            return at (56.0f + reach * across, y - grow + (y - 36.0f) / 114.0f * 2.0f * grow);
        };
        auto panel = [&] (float x0, float y0, float x1, float y1, juce::Colour c)
        {
            g.setColour (c);
            g.fillPath (instrument::polygon ({ onLeaf (x0, y0), onLeaf (x1, y0), onLeaf (x1, y1), onLeaf (x0, y1) }));
        };
        panel (0.0f, 36.0f, 1.0f, 150.0f, leaf);
        panel (0.94f, 36.0f, 1.0f, 150.0f, leafEdge);
        panel (0.16f, 98.0f, 0.84f, 138.0f, leafEdge);
        panel (0.2f, 100.5f, 0.8f, 135.5f, leaf);
        juce::Path window; // a porthole
        for (int k = 0; k < 24; ++k)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) k / 24.0f;
            const auto pt = onLeaf (0.5f + 0.24f * std::cos (a), 64.0f + 13.0f * std::sin (a));
            if (k == 0) window.startNewSubPath (pt); else window.lineTo (pt);
        }
        window.closeSubPath();
        g.setColour (r.on ? light : black);
        g.fillPath (window);
        g.setColour (inks.second);
        g.strokePath (window, juce::PathStrokeType (2.4f * s));
        panel (0.82f, 84.0f, 0.9f, 94.0f, inks.second);

        // The cloakroom's price, and the rope.
        rect (6.0f, 58.0f, 40.0f, 22.0f, juce::Colour (0xffefe6d6));
        g.setColour (black);
        g.setFont (type::semibold (9.0f * s));
        g.drawText ("NARIKKA", box (6.0f, 59.0f, 40.0f, 11.0f), juce::Justification::centred, false);
        g.drawText (juce::String::fromUTF8 ("3 \xe2\x82\xac"), box (6.0f, 69.0f, 40.0f, 10.0f), juce::Justification::centred, false);
        stroke ("M10 114 Q27 134 44 114", juce::Colour (0xffc22f45), 4.0f);
        for (float x : { 10.0f, 44.0f })
        {
            rect (x - 1.8f, 110.0f, 3.6f, 44.0f, inks.second);
            rect (x - 6.5f, 153.0f, 13.0f, 3.5f, inks.second);
            disc (x, 108.5f, 4.0f, inks.second);
        }

        if (! r.on)
            return; // the bouncer has the night off

        // The bouncer.
        shift = -3.0f;
        place = place.translated (shift * s, 0.0f);
        fill ("M125.4 112 L125.6 154 L139 154 L140.2 123 L141.8 123 L143 154 L156.4 154 L156.6 112Z", black);
        fill ("M121 158 Q121 152 128 152 L139.5 152 L139.5 158Z M161 158 Q161 152 154 152 L142.5 152 L142.5 158Z", black);
        fill ("M118 80 L118 77 Q118 65 131 63 L151 63 Q164 65 164 77 L164 80 Q158.5 97 156.8 115.5 Q141 119 125.2 115.5 Q123.5 97 118 80Z", polo);
        fill ("M134.5 54 L147.5 54 L147.5 63 Q141 68 134.5 63Z", skin.darker (0.18f));
        fill ("M133 60.5 L141 66.5 L137 71 L130.5 63.5Z M149 60.5 L141 66.5 L145 71 L151.5 63.5Z", fold); // the collar
        disc (128.9f, 45.0f, 2.8f, skin);
        disc (153.1f, 45.0f, 2.8f, skin);
        rect (141.5f, 72.0f, 11.5f, 8.5f, juce::Colour (0xffffd800)); // the tag that the job requires, on the left breast
        g.setColour (black);
        g.setFont (type::semibold (8.6f * s));
        g.drawText ("JV", box (141.5f, 72.0f, 11.5f, 8.5f), juce::Justification::centred, false);
        fill ("M129.5 40 Q129.5 28 141 28 Q152.5 28 152.5 40 L152 50 Q150.5 60 141 60 Q131.5 60 130 50Z", skin);
        fill ("M130.5 41 L151.5 41 L150.5 46.5 Q147 48.5 142.5 45.5 L139.5 45.5 Q135 48.5 131.5 46.5Z", black); // sunglasses at night
        stroke ("M154 46 Q157 52 153.5 57 Q152 60 153 64", juce::Colour (0xffefe6d6), 1.0f); // the earpiece
        if (opening > 0.5f)
        {
            stroke ("M137 53.6 Q141 56.6 145 53.6", black, 1.3f);
            stroke ("M116 84 Q110 90 106 94", skin, 7.0f); // this way, please
            stroke ("M124 76 L116 84", polo, 10.5f);
            disc (103.0f, 96.5f, 4.6f, skin);
            stroke ("M159.5 94 L160 114", skin, 7.0f);
            stroke ("M158.5 76 L159.5 93", polo, 10.5f);
            disc (160.0f, 118.0f, 4.6f, skin);
        }
        else
        {
            stroke ("M137.5 54.4 L144.5 54.4", black, 1.3f);
            stroke ("M159.5 94 L160 112", skin, 7.0f);
            stroke ("M158.5 76 L159.5 93", polo, 10.5f);
            stroke ("M157.2 110.5 L163 110.3", cuff, 2.4f);
            disc (160.0f, 116.5f, 5.0f, glove);
            // Stop: the palm of a glove, held out at whoever is next.
            stroke ("M115 89 L109.5 84", skin, 8.0f);
            stroke ("M124 77 L115.5 87.5", polo, 11.0f);
            stroke ("M102.2 63 L101.2 54.5 M106.3 62 L106 51.5 M110.4 62 L110.9 52.5 M114.3 64 L115.6 56.5", glove, 3.7f);
            stroke ("M114.5 74 L119.8 67.5", glove, 4.0f);
            fill ("M100.3 62 L116.2 62 L116 75 Q115 81 111.5 82 L105.5 82 Q101.5 81 100.6 75Z", glove);
            fill ("M102.5 66 L113.8 66 L113.4 74 Q108 79 103 74Z", cuff);
            stroke ("M104.5 82.6 L112.5 82.6", cuff, 2.8f);
        }
    }
} // namespace

/** Portsari: the bouncer at the door of a nightclub. */
const Look doorLook {
    "Nobody in line",
    "Bouncer's night off (bypassed)",

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks)
    {
        drawPlainPlate (g, a, inks);
        // A velvet rope in its brass rings.
        const auto edge = shapes::headerEdge (a, 5.0f);
        g.setColour (juce::Colour (0xffa8283c));
        g.fillRect (edge);
        g.setColour (inks.second);
        for (float x = edge.getX() + 24.0f; x < edge.getRight(); x += 71.0f)
            g.fillRect (x - 5.0f, edge.getY(), 10.0f, edge.getHeight());
    },

    [] (juce::Graphics& g, const Look::Areas& a, const Inks& inks, const Reading& r) { drawDoor (g, a.object, inks, r); },
    false, true
};

} // namespace afax
