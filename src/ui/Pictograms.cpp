#include "Pictograms.h"

namespace afax
{

namespace
{
    /** Draws on a 48 x 48 grid. */
    struct Pen
    {
        juce::Graphics& g;
        juce::AffineTransform t;

        void colour (juce::Colour c) { g.setColour (c); }
        void fill (const juce::Path& p) { g.fillPath (p, t); }
        void stroke (const juce::Path& p, float w = 3.0f, bool roundEnds = false)
        {
            g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::mitered, roundEnds ? juce::PathStrokeType::rounded : juce::PathStrokeType::butt), t);
        }
        void rect (float x, float y, float w, float h, float corner = 0.0f)
        {
            juce::Path p;
            if (corner > 0.0f) p.addRoundedRectangle (x, y, w, h, corner); else p.addRectangle (x, y, w, h);
            fill (p);
        }
        void disc (float cx, float cy, float r) { juce::Path p; p.addEllipse (cx - r, cy - r, 2.0f * r, 2.0f * r); fill (p); }
        void ring (float cx, float cy, float r, float w = 3.0f) { juce::Path p; p.addEllipse (cx - r, cy - r, 2.0f * r, 2.0f * r); stroke (p, w); }
        void poly (std::initializer_list<juce::Point<float>> pts) { fill (path (pts, true)); }
        void line (std::initializer_list<juce::Point<float>> pts, float w = 3.0f, bool roundEnds = false) { stroke (path (pts, false), w, roundEnds); }
        /** Angles in turns, clockwise from the top. */
        void arc (float cx, float cy, float r, float from, float to, float w = 3.0f)
        {
            juce::Path p;
            p.addCentredArc (cx, cy, r, r, 0.0f, from * juce::MathConstants<float>::twoPi, to * juce::MathConstants<float>::twoPi, true);
            stroke (p, w);
        }
        static juce::Path path (std::initializer_list<juce::Point<float>> pts, bool closed)
        {
            juce::Path p;
            bool first = true;
            for (auto pt : pts)
            {
                if (first) p.startNewSubPath (pt); else p.lineTo (pt);
                first = false;
            }
            if (closed)
                p.closeSubPath();
            return p;
        }
    };
} // namespace

void drawPictogram (juce::Graphics& g, juce::Rectangle<float> area, EffectId id, juce::Colour ink, juce::Colour accent, juce::Colour ground)
{
    const float s = juce::jmin (area.getWidth(), area.getHeight()) / 48.0f;
    Pen p { g, juce::AffineTransform::scale (s).translated (area.getCentreX() - 24.0f * s, area.getCentreY() - 24.0f * s) };
    p.colour (ink);

    switch (id)
    {
        case EffectId::iikuu: // a brain wearing glasses
        {
            juce::Path b;
            for (auto [x, y, r] : { std::tuple { 13.0f, 21.0f, 9.0f }, { 19.0f, 12.0f, 9.0f }, { 29.0f, 12.0f, 9.0f }, { 35.0f, 21.0f, 9.0f }, { 14.0f, 31.0f, 8.0f }, { 34.0f, 31.0f, 8.0f }, { 24.0f, 24.0f, 12.0f } })
                b.addEllipse (x - r, y - r, 2.0f * r, 2.0f * r);
            p.fill (b);
            p.rect (20.0f, 34.0f, 8.0f, 11.0f);
            p.colour (ground);
            p.line ({ { 24.0f, 4.0f }, { 24.0f, 15.0f } }, 2.0f);
            p.arc (14.5f, 11.5f, 4.5f, 0.15f, 0.55f, 2.0f);
            p.arc (33.5f, 11.5f, 4.5f, 0.45f, 0.85f, 2.0f);
            p.disc (15.0f, 25.0f, 7.5f);
            p.disc (33.0f, 25.0f, 7.5f);
            p.colour (accent);
            p.ring (15.0f, 25.0f, 7.0f);
            p.ring (33.0f, 25.0f, 7.0f);
            p.line ({ { 21.5f, 24.0f }, { 26.5f, 24.0f } });
            break;
        }
        case EffectId::moltibandi: // a wheelie bin with sorting arrows
        {
            p.poly ({ { 9.0f, 14.0f }, { 39.0f, 14.0f }, { 36.0f, 41.0f }, { 12.0f, 41.0f } });
            p.rect (6.0f, 7.0f, 36.0f, 5.0f);
            p.rect (18.0f, 3.0f, 12.0f, 4.0f);
            p.disc (16.0f, 42.5f, 4.0f);
            p.disc (32.0f, 42.5f, 4.0f);
            p.colour (ground);
            for (int k = 0; k < 3; ++k)
            {
                const auto turn = juce::AffineTransform::rotation (juce::MathConstants<float>::twoPi * (float) k / 3.0f, 24.0f, 28.0f);
                juce::Path a;
                a.addCentredArc (24.0f, 28.0f, 8.0f, 8.0f, 0.0f, 0.2f, 1.6f, true);
                a.applyTransform (turn);
                p.stroke (a, 2.8f);
                juce::Path head;
                head.addTriangle (28.2f, 28.2f, 35.8f, 28.2f, 32.0f, 33.6f);
                head.applyTransform (turn);
                p.fill (head);
            }
            break;
        }
        case EffectId::masteri: // the Finnish student cap: white crown, black band and peak, gold lyre
        {
            juce::Path crown;
            crown.startNewSubPath (8.0f, 28.0f);
            crown.cubicTo (0.0f, 14.0f, 10.0f, 7.0f, 24.0f, 7.0f);
            crown.cubicTo (38.0f, 7.0f, 48.0f, 14.0f, 40.0f, 28.0f);
            crown.closeSubPath();
            p.colour (juce::Colour (0xfff7f4ec));
            p.fill (crown);
            p.colour (juce::Colour (0xff0b0d0c));
            p.rect (8.0f, 24.0f, 32.0f, 10.0f);
            juce::Path peak;
            peak.startNewSubPath (8.0f, 34.0f);
            peak.lineTo (40.0f, 34.0f);
            peak.quadraticTo (39.0f, 44.0f, 24.0f, 44.0f);
            peak.quadraticTo (9.0f, 44.0f, 8.0f, 34.0f);
            p.fill (peak);
            p.colour (accent);
            p.rect (8.0f, 33.0f, 32.0f, 1.8f);
            juce::Path lyre;
            lyre.startNewSubPath (20.0f, 18.5f);
            lyre.cubicTo (18.0f, 27.0f, 21.0f, 30.0f, 24.0f, 30.0f);
            lyre.cubicTo (27.0f, 30.0f, 30.0f, 27.0f, 28.0f, 18.5f);
            p.stroke (lyre, 2.0f);
            p.line ({ { 19.5f, 21.0f }, { 28.5f, 21.0f } }, 1.6f);
            p.line ({ { 24.0f, 21.0f }, { 24.0f, 30.0f } }, 1.4f);
            break;
        }
        case EffectId::presoori: // a workshop compressor on its wheels
        {
            p.rect (4.0f, 21.0f, 40.0f, 17.0f, 8.5f);
            p.disc (13.0f, 41.0f, 4.5f);
            p.rect (34.0f, 38.0f, 3.5f, 7.0f);
            p.rect (22.0f, 9.0f, 15.0f, 10.0f);
            p.rect (25.0f, 18.0f, 9.0f, 4.0f);
            p.line ({ { 22.0f, 14.0f }, { 15.0f, 14.0f }, { 15.0f, 21.0f } }, 2.5f);
            p.colour (ground);
            for (float x : { 25.0f, 28.5f, 32.0f })
                p.rect (x, 11.0f, 1.8f, 6.0f);
            p.colour (accent);
            p.disc (15.0f, 29.5f, 6.0f);
            p.colour (ground);
            p.line ({ { 15.0f, 29.5f }, { 18.0f, 26.0f } }, 2.0f);
            break;
        }
        case EffectId::diilei: // a submarine and its ping
        {
            juce::Path hull;
            hull.addRoundedRectangle (4.0f, 23.0f, 32.0f, 14.0f, 7.0f);
            p.fill (hull);
            p.poly ({ { 7.0f, 27.0f }, { 1.0f, 21.0f }, { 1.0f, 39.0f }, { 7.0f, 33.0f } });
            p.rect (15.0f, 16.0f, 11.0f, 8.0f);
            p.line ({ { 20.0f, 17.0f }, { 20.0f, 9.0f }, { 26.0f, 9.0f } });
            p.colour (ground);
            for (float x : { 13.0f, 20.5f, 28.0f })
                p.disc (x, 30.0f, 2.2f);
            p.colour (accent);
            p.arc (33.0f, 30.0f, 8.5f, 0.13f, 0.37f);
            p.arc (33.0f, 30.0f, 14.0f, 0.13f, 0.37f);
            break;
        }
        case EffectId::riiverbi: // a stone well with its roof and bucket
        {
            p.poly ({ { 24.0f, 2.0f }, { 45.0f, 15.0f }, { 3.0f, 15.0f } });
            p.rect (9.0f, 15.0f, 3.5f, 15.0f);
            p.rect (35.5f, 15.0f, 3.5f, 15.0f);
            p.rect (5.0f, 30.0f, 38.0f, 15.0f);
            p.colour (ground);
            p.rect (5.0f, 36.7f, 38.0f, 1.6f);
            for (auto [x, y] : { std::pair { 17.0f, 30.0f }, { 31.0f, 30.0f }, { 11.0f, 38.0f }, { 24.0f, 38.0f }, { 36.0f, 38.0f } })
                p.rect (x, y, 1.6f, 7.0f);
            p.colour (accent);
            p.line ({ { 24.0f, 15.0f }, { 24.0f, 19.0f } }, 2.0f);
            p.poly ({ { 18.5f, 19.0f }, { 29.5f, 19.0f }, { 28.0f, 28.0f }, { 20.0f, 28.0f } });
            break;
        }
        case EffectId::flainsari: // a propeller cap
        {
            juce::Path dome;
            dome.startNewSubPath (6.0f, 36.0f);
            dome.cubicTo (6.0f, 8.0f, 42.0f, 8.0f, 42.0f, 36.0f);
            dome.closeSubPath();
            p.fill (dome);
            p.rect (2.0f, 37.5f, 44.0f, 5.0f, 2.5f);
            p.rect (22.5f, 8.0f, 3.0f, 8.0f);
            p.colour (accent);
            juce::Path panel;
            panel.startNewSubPath (17.0f, 36.0f);
            panel.cubicTo (17.0f, 24.0f, 20.0f, 16.0f, 24.0f, 15.0f);
            panel.cubicTo (28.0f, 16.0f, 31.0f, 24.0f, 31.0f, 36.0f);
            panel.closeSubPath();
            p.fill (panel);
            juce::Path blades;
            blades.addEllipse (7.0f, 4.5f, 17.0f, 6.0f);
            blades.addEllipse (24.0f, 4.5f, 17.0f, 6.0f);
            p.fill (blades);
            break;
        }
        case EffectId::feisseri: // a tin ray gun
        {
            juce::Path body;
            body.startNewSubPath (4.0f, 17.0f);
            body.cubicTo (6.0f, 9.0f, 22.0f, 9.0f, 29.0f, 16.0f);
            body.lineTo (29.0f, 20.0f);
            body.cubicTo (22.0f, 27.0f, 6.0f, 27.0f, 4.0f, 19.0f);
            body.closeSubPath();
            p.fill (body);
            p.poly ({ { 9.0f, 24.0f }, { 18.0f, 25.0f }, { 14.5f, 42.0f }, { 5.0f, 42.0f } });
            p.arc (20.0f, 27.0f, 5.0f, 0.2f, 0.55f, 2.5f);
            p.rect (29.0f, 16.5f, 8.0f, 3.0f);
            p.rect (30.0f, 11.0f, 2.8f, 14.0f);
            p.rect (34.6f, 13.0f, 2.8f, 10.0f);
            p.colour (accent);
            p.disc (41.5f, 18.0f, 4.0f);
            p.poly ({ { 8.0f, 12.5f }, { 3.0f, 5.0f }, { 14.0f, 10.0f } });
            p.disc (15.0f, 18.0f, 3.2f);
            break;
        }
        case EffectId::dissari: // an electric guitar
        {
            auto tilt = juce::AffineTransform::rotation (0.75f, 24.0f, 24.0f);
            auto fillT = [&] (juce::Path q) { q.applyTransform (tilt); p.fill (q); };
            juce::Path body;
            body.startNewSubPath (24.0f, 28.0f);
            body.cubicTo (19.0f, 30.0f, 18.0f, 23.0f, 14.0f, 25.0f);
            body.cubicTo (10.0f, 27.0f, 15.0f, 33.0f, 13.0f, 38.0f);
            body.cubicTo (11.0f, 46.0f, 18.0f, 49.0f, 24.0f, 49.0f);
            body.cubicTo (30.0f, 49.0f, 37.0f, 46.0f, 35.0f, 38.0f);
            body.cubicTo (33.0f, 33.0f, 38.0f, 27.0f, 34.0f, 25.0f);
            body.cubicTo (30.0f, 23.0f, 29.0f, 30.0f, 24.0f, 28.0f);
            body.closeSubPath();
            p.colour (accent);
            fillT (body);
            p.colour (ink);
            juce::Path neck;
            neck.addRectangle (22.2f, 3.0f, 3.6f, 32.0f);
            neck.addQuadrilateral (21.0f, 5.0f, 21.0f, -4.0f, 28.5f, -7.0f, 27.0f, 5.0f);
            fillT (neck);
            juce::Path pickups;
            pickups.addRectangle (19.5f, 35.5f, 9.0f, 2.6f);
            pickups.addRectangle (19.5f, 41.5f, 9.0f, 2.6f);
            fillT (pickups);
            break;
        }
        case EffectId::bittikrassari: // the ball breaker meeting a wall
        {
            p.line ({ { 6.0f, 3.0f }, { 17.0f, 22.0f } }, 2.5f);
            p.disc (20.0f, 28.0f, 11.0f);
            p.rect (2.0f, 1.0f, 12.0f, 4.0f);
            p.colour (accent);
            for (auto [x, y, w] : { std::tuple { 34.0f, 7.0f, 12.0f }, { 39.0f, 14.0f, 7.0f }, { 41.0f, 28.0f, 5.0f }, { 36.0f, 35.0f, 10.0f }, { 31.0f, 42.0f, 15.0f } })
                p.rect (x, y, w, 5.4f);
            p.rect (40.0f, 21.0f, 6.0f, 5.4f);
            juce::Path chip;
            chip.addRectangle (30.0f, 17.0f, 5.0f, 3.6f);
            chip.applyTransform (juce::AffineTransform::rotation (0.5f, 32.0f, 19.0f));
            p.fill (chip);
            break;
        }
        case EffectId::nakkimuki: // the cup of little hot dogs
        {
            for (auto [x, top, lean] : { std::tuple { 13.0f, 7.0f, -0.16f }, { 35.0f, 8.0f, 0.16f }, { 24.0f, 2.0f, 0.0f } })
            {
                const auto t = juce::AffineTransform::rotation (lean, x, 30.0f);
                juce::Path nakki, shine;
                nakki.addRoundedRectangle (x - 5.0f, top, 10.0f, 30.0f, 5.0f);
                shine.addRoundedRectangle (x - 2.6f, top + 4.0f, 1.9f, 10.0f, 0.95f);
                nakki.applyTransform (t);
                shine.applyTransform (t);
                p.colour (juce::Colour (0xffe9976a));
                p.fill (nakki);
                p.colour (juce::Colour (0xfffbd9bd));
                p.fill (shine);
            }
            p.colour (ink);
            p.poly ({ { 4.0f, 22.0f }, { 44.0f, 22.0f }, { 38.5f, 46.0f }, { 9.5f, 46.0f } });
            p.colour (ground);
            p.poly ({ { 11.6f, 26.0f }, { 18.0f, 26.0f }, { 19.6f, 46.0f }, { 15.0f, 46.0f } });
            p.poly ({ { 30.0f, 26.0f }, { 36.4f, 26.0f }, { 33.0f, 46.0f }, { 28.4f, 46.0f } });
            break;
        }
        case EffectId::limitteri: // an adding machine and its paper tape
        {
            p.rect (14.0f, 2.0f, 20.0f, 15.0f);
            p.rect (6.0f, 17.0f, 36.0f, 28.0f, 2.0f);
            p.colour (ground);
            p.rect (17.0f, 6.0f, 9.0f, 1.8f);
            p.rect (17.0f, 10.0f, 13.0f, 1.8f);
            for (int row = 0; row < 3; ++row)
                for (int k = 0; k < 3; ++k)
                    p.rect (11.0f + 7.0f * (float) k, 22.0f + 7.0f * (float) row, 4.6f, 4.6f);
            p.colour (accent);
            p.rect (32.0f, 22.0f, 5.5f, 18.6f);
            break;
        }
        case EffectId::diiassari: // a finger to the lips
        {
            juce::Path lips;
            lips.startNewSubPath (1.0f, 18.0f);
            lips.cubicTo (9.0f, 11.0f, 14.0f, 5.0f, 19.0f, 5.0f);
            lips.cubicTo (21.5f, 5.0f, 23.0f, 7.0f, 24.0f, 7.0f);
            lips.cubicTo (25.0f, 7.0f, 26.5f, 5.0f, 29.0f, 5.0f);
            lips.cubicTo (34.0f, 5.0f, 39.0f, 11.0f, 47.0f, 18.0f);
            lips.cubicTo (40.0f, 27.0f, 32.0f, 31.0f, 24.0f, 31.0f);
            lips.cubicTo (16.0f, 31.0f, 8.0f, 27.0f, 1.0f, 18.0f);
            lips.closeSubPath();
            p.colour (juce::Colour (0xffe8574a));
            p.fill (lips);
            p.colour (ground);
            p.line ({ { 5.0f, 18.0f }, { 43.0f, 18.0f } }, 1.8f);
            p.rect (15.5f, 8.0f, 17.0f, 42.0f, 8.5f);
            p.colour (ink);
            p.rect (17.5f, 10.0f, 13.0f, 37.0f, 6.5f);
            p.colour (ground);
            p.rect (20.5f, 12.5f, 7.0f, 8.0f, 3.0f);
            break;
        }
        case EffectId::chorus: // a copy machine with copies coming out
        {
            p.rect (6.0f, 7.0f, 27.0f, 5.0f);
            p.rect (3.0f, 13.5f, 33.0f, 11.0f);
            p.rect (6.0f, 26.0f, 27.0f, 19.0f);
            p.colour (ground);
            p.rect (6.0f, 17.0f, 12.0f, 4.0f);
            p.rect (10.0f, 34.0f, 19.0f, 1.8f);
            p.rect (10.0f, 39.5f, 19.0f, 1.8f);
            p.colour (accent);
            p.rect (28.5f, 17.0f, 4.0f, 4.0f);
            p.rect (35.0f, 27.0f, 11.0f, 2.8f);
            p.rect (35.0f, 31.6f, 11.0f, 2.8f);
            p.rect (35.0f, 36.2f, 11.0f, 2.8f);
            break;
        }
        case EffectId::loyly: // a sauna ladle and the steam it makes
        {
            juce::Path bowl;
            bowl.startNewSubPath (5.0f, 29.0f);
            bowl.lineTo (27.0f, 29.0f);
            bowl.cubicTo (27.0f, 40.0f, 22.0f, 43.0f, 16.0f, 43.0f);
            bowl.cubicTo (10.0f, 43.0f, 5.0f, 40.0f, 5.0f, 29.0f);
            p.fill (bowl);
            p.line ({ { 25.0f, 33.0f }, { 45.0f, 13.0f } }, 4.0f, true);
            p.colour (accent);
            for (float x : { 9.5f, 16.0f, 22.5f })
            {
                juce::Path steam;
                steam.startNewSubPath (x, 24.0f);
                steam.cubicTo (x - 5.0f, 17.0f, x + 5.0f, 13.0f, x, 5.0f);
                p.stroke (steam, 2.8f, true);
            }
            break;
        }
        case EffectId::suodatin: // an oil filter
        {
            p.rect (8.0f, 9.0f, 32.0f, 31.0f, 3.0f);
            p.rect (14.0f, 3.0f, 20.0f, 4.5f);
            p.rect (11.0f, 41.5f, 26.0f, 3.5f);
            p.colour (ground);
            for (float x : { 13.0f, 19.0f, 25.0f, 31.0f })
                p.rect (x, 11.5f, 2.0f, 5.5f);
            p.colour (accent);
            p.rect (8.0f, 20.0f, 32.0f, 13.0f);
            p.colour (ink);
            juce::Path drop;
            drop.startNewSubPath (24.0f, 21.0f);
            drop.cubicTo (28.0f, 26.0f, 28.5f, 27.0f, 28.5f, 28.0f);
            drop.cubicTo (28.5f, 33.0f, 19.5f, 33.0f, 19.5f, 28.0f);
            drop.cubicTo (19.5f, 27.0f, 20.0f, 26.0f, 24.0f, 21.0f);
            p.fill (drop);
            break;
        }
        case EffectId::peikko: // a troll's head
        {
            p.poly ({ { 11.0f, 21.5f }, { 0.0f, 14.8f }, { 10.0f, 29.0f } });
            p.poly ({ { 37.0f, 21.5f }, { 48.0f, 14.8f }, { 38.0f, 29.0f } });
            juce::Path head;
            head.startNewSubPath (8.3f, 23.8f);
            for (auto [x, y] : { std::pair { 6.6f, 11.5f }, { 12.8f, 13.7f }, { 13.9f, 4.2f }, { 20.1f, 10.4f }, { 24.6f, 1.4f }, { 28.5f, 10.4f },
                                 { 34.6f, 4.8f }, { 35.2f, 13.7f }, { 41.4f, 11.5f }, { 39.7f, 31.6f } })
                head.lineTo (x, y);
            head.quadraticTo (32.4f, 43.0f, 24.0f, 43.0f);
            head.quadraticTo (15.6f, 43.0f, 8.3f, 31.6f);
            head.closeSubPath();
            p.fill (head);
            p.colour (accent);
            p.disc (17.4f, 24.0f, 3.2f);
            p.disc (30.6f, 24.0f, 3.2f);
            p.colour (ground);
            p.rect (20.0f, 26.0f, 8.0f, 10.0f, 4.0f);
            break;
        }
        case EffectId::takakontti: // a car from behind with its boot open and a subwoofer in it
        {
            p.poly ({ { 9.0f, 3.0f }, { 39.0f, 3.0f }, { 36.0f, 13.0f }, { 12.0f, 13.0f } });
            p.rect (3.0f, 16.0f, 42.0f, 22.0f, 3.0f);
            p.rect (6.0f, 37.0f, 8.0f, 8.0f, 1.5f);
            p.rect (34.0f, 37.0f, 8.0f, 8.0f, 1.5f);
            p.colour (accent);
            p.rect (5.5f, 21.0f, 5.0f, 8.0f);
            p.rect (37.5f, 21.0f, 5.0f, 8.0f);
            p.colour (ground);
            p.disc (24.0f, 26.5f, 10.5f);
            p.colour (accent);
            p.ring (24.0f, 26.5f, 7.0f, 2.4f);
            p.disc (24.0f, 26.5f, 2.8f);
            break;
        }
        case EffectId::viritys: // a moped with a raised handlebar
        {
            p.ring (10.5f, 35.0f, 7.5f, 3.2f);
            p.ring (37.5f, 35.0f, 7.5f, 3.2f);
            p.line ({ { 37.5f, 35.0f }, { 31.0f, 10.0f }, { 24.0f, 6.0f } }, 3.0f, true);
            p.line ({ { 10.5f, 35.0f }, { 23.0f, 34.0f } }, 3.0f, true);
            p.poly ({ { 4.0f, 17.0f }, { 21.0f, 19.0f }, { 20.0f, 24.0f }, { 5.0f, 23.0f } });
            p.colour (accent);
            p.poly ({ { 19.0f, 17.5f }, { 31.5f, 14.0f }, { 34.0f, 22.0f }, { 23.0f, 25.0f } });
            p.poly ({ { 16.0f, 27.0f }, { 28.0f, 27.0f }, { 26.0f, 37.0f }, { 18.0f, 37.0f } });
            p.disc (38.0f, 13.0f, 4.2f);
            break;
        }
        case EffectId::tuiske: // a windsock straight out in the snow
        {
            p.rect (6.0f, 5.0f, 4.0f, 40.0f, 1.0f);
            p.poly ({ { 10.0f, 7.0f }, { 20.0f, 9.0f }, { 20.0f, 23.0f }, { 10.0f, 25.0f } });
            p.poly ({ { 29.0f, 10.8f }, { 37.0f, 12.4f }, { 37.0f, 19.6f }, { 29.0f, 21.2f } });
            p.line ({ { 17.0f, 32.0f }, { 33.0f, 32.0f } }, 3.0f, true);
            p.line ({ { 24.0f, 40.0f }, { 44.0f, 40.0f } }, 3.0f, true);
            p.line ({ { 39.0f, 32.0f }, { 43.0f, 32.0f } }, 3.0f, true);
            p.colour (accent);
            p.poly ({ { 20.0f, 9.0f }, { 29.0f, 10.8f }, { 29.0f, 21.2f }, { 20.0f, 23.0f } });
            p.poly ({ { 37.0f, 12.4f }, { 44.0f, 13.8f }, { 44.0f, 18.2f }, { 37.0f, 19.6f } });
            break;
        }
        case EffectId::portsari: // a bouncer with folded arms
        {
            p.disc (24.0f, 10.5f, 7.8f);
            juce::Path coat;
            coat.startNewSubPath (2.5f, 45.0f);
            coat.lineTo (4.5f, 27.0f);
            coat.quadraticTo (6.0f, 20.0f, 14.0f, 19.5f);
            coat.lineTo (34.0f, 19.5f);
            coat.quadraticTo (42.0f, 20.0f, 43.5f, 27.0f);
            coat.lineTo (45.5f, 45.0f);
            coat.closeSubPath();
            p.fill (coat);
            p.colour (accent);
            p.rect (28.0f, 23.0f, 7.5f, 5.0f); // the tag
            p.colour (ground);
            p.line ({ { 9.0f, 38.0f }, { 28.0f, 32.0f } }, 2.4f, true);
            p.line ({ { 39.0f, 38.0f }, { 20.0f, 32.0f } }, 2.4f, true);
            p.rect (17.0f, 8.0f, 14.0f, 3.6f, 1.6f);
            break;
        }
        case EffectId::hanuri: // an accordion, pulled open
        {
            p.rect (3.0f, 9.0f, 9.0f, 30.0f, 2.0f);
            p.rect (32.0f, 7.0f, 13.0f, 34.0f, 2.0f);
            for (float x : { 13.4f, 19.6f, 25.8f })
            {
                p.poly ({ { x, 12.0f }, { x + 2.6f, 9.5f }, { x + 2.6f, 38.5f }, { x, 36.0f } });
                p.poly ({ { x + 2.6f, 9.5f }, { x + 5.2f, 12.0f }, { x + 5.2f, 36.0f }, { x + 2.6f, 38.5f } });
            }
            p.colour (accent);
            for (float y : { 13.5f, 20.5f, 27.5f, 34.5f })
                for (float x : { 35.8f, 41.2f })
                    p.disc (x, y, 1.9f);
            break;
        }
        case EffectId::majakka: // a lighthouse with its beam
        {
            p.colour (accent);
            p.poly ({ { 20.0f, 12.0f }, { 2.0f, 5.0f }, { 2.0f, 19.0f } });
            p.poly ({ { 28.0f, 12.0f }, { 46.0f, 5.0f }, { 46.0f, 19.0f } });
            p.colour (ink);
            p.poly ({ { 17.0f, 7.5f }, { 24.0f, 1.5f }, { 31.0f, 7.5f } });
            p.rect (20.0f, 7.5f, 8.0f, 9.0f);
            p.rect (15.5f, 16.5f, 17.0f, 3.0f);
            p.poly ({ { 18.0f, 21.5f }, { 30.0f, 21.5f }, { 30.8f, 28.0f }, { 17.2f, 28.0f } });
            p.poly ({ { 16.7f, 32.0f }, { 31.3f, 32.0f }, { 32.2f, 39.0f }, { 15.8f, 39.0f } });
            p.rect (8.0f, 42.0f, 32.0f, 4.0f);
            break;
        }
        case EffectId::hella: // a stove with a pot on it
        {
            p.rect (6.0f, 20.0f, 36.0f, 26.0f, 2.0f);
            p.rect (22.0f, 6.0f, 15.0f, 12.0f, 1.5f);
            p.line ({ { 22.0f, 9.0f }, { 13.0f, 9.0f } }, 3.0f, true);
            p.colour (ground);
            for (float x : { 13.0f, 20.5f, 28.0f, 35.5f })
                p.disc (x, 25.5f, 2.0f);
            p.rect (11.0f, 31.0f, 26.0f, 11.0f, 1.5f);
            p.colour (accent);
            p.rect (13.5f, 33.5f, 21.0f, 6.0f, 1.0f);
            break;
        }
        case EffectId::count:
            break;
    }
}

} // namespace afax
