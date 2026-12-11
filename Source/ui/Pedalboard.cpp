#include "Pedalboard.h"

namespace volta::ui
{
using APVTS = juce::AudioProcessorValueTreeState;

//==============================================================================
void BoardItem::mouseDown (const juce::MouseEvent& e) { board.startDrag (*this, e); }
void BoardItem::mouseDrag (const juce::MouseEvent& e) { board.dragTo (*this, e); }
void BoardItem::mouseUp   (const juce::MouseEvent&)   { board.endDrag (*this); }

static void drawScrew (juce::Graphics& g, juce::Point<float> c)
{
    juce::ColourGradient grad (juce::Colour (0xfff0f0f0), c.x - 1.5f, c.y - 1.5f, juce::Colour (0xff6f6f6f), c.x + 3, c.y + 3, true);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - 3, c.y - 3, 6, 6);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.drawLine (c.x - 2, c.y, c.x + 2, c.y, 0.8f);
}

static void drawLed (juce::Graphics& g, juce::Point<float> c, bool on, juce::Colour onColour)
{
    if (on)
    {
        juce::ColourGradient glow (onColour.withAlpha (0.75f), c.x, c.y, juce::Colours::transparentBlack, c.x + 12, c.y, true);
        g.setGradientFill (glow);
        g.fillEllipse (c.x - 12, c.y - 12, 24, 24);
    }
    g.setColour (on ? onColour : onColour.darker (2.2f));
    g.fillEllipse (c.x - 5, c.y - 5, 10, 10);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.6f : 0.15f));
    g.fillEllipse (c.x - 2.5f, c.y - 3.5f, 3, 3);
}

//==============================================================================
void Footswitch::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const auto c = r.getCentre();

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (r.translated (0, 2.5f));

    // Dado esagonale
    juce::Path hex;
    const float R = r.getWidth() * 0.5f;
    for (int i = 0; i < 6; ++i)
    {
        const float a = juce::MathConstants<float>::pi / 3.0f * (float) i;
        const juce::Point<float> p (c.x + R * std::cos (a), c.y + R * std::sin (a));
        i == 0 ? hex.startNewSubPath (p) : hex.lineTo (p);
    }
    hex.closeSubPath();
    juce::ColourGradient nut (juce::Colour (0xffdcdcdc), c.x - R, c.y - R, juce::Colour (0xff6a6a6a), c.x + R, c.y + R, false);
    g.setGradientFill (nut);
    g.fillPath (hex);

    // Bottone
    auto cap = r.reduced (R * 0.2f).translated (0, down ? 1.5f : 0.0f);
    juce::ColourGradient capGrad (juce::Colour (0xfff6f6f6), cap.getX() + cap.getWidth() * 0.35f, cap.getY() + cap.getHeight() * 0.3f,
                                  juce::Colour (0xff5a5a5a), cap.getRight(), cap.getBottom(), true);
    g.setGradientFill (capGrad);
    g.fillEllipse (cap);
    g.setColour (juce::Colours::black.withAlpha (over ? 0.35f : 0.25f));
    g.drawEllipse (cap, 1.0f);
}

//==============================================================================
PedalComponent::PedalComponent (Pedalboard& b, VoltaProcessor& p, int index)
    : BoardItem (b, index), info (pedals()[(size_t) index])
{
    for (auto& k : info.knobs)
    {
        auto s = std::make_unique<juce::Slider> (k.label);
        styleKnob (*s, KnobStyle::pedal, juce::Colour (info.ink));
        s->setDoubleClickReturnValue (true, k.def);
        knobAttachments.push_back (std::make_unique<APVTS::SliderAttachment> (p.apvts, pid (info.id, k.id), *s));
        addAndMakeVisible (*s);
        knobs.push_back (std::move (s));
    }
    footswitch.setTitle (juce::String ("Accendi/spegni ") + info.name);
    switchAttachment = std::make_unique<APVTS::ButtonAttachment> (p.apvts, pid (info.id, "on"), footswitch);
    addAndMakeVisible (footswitch);
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTitle (info.name);
}

void PedalComponent::resized()
{
    auto r = getLocalBounds().reduced (10, 10);
    auto row = r.removeFromTop (68);
    const int n = (int) knobs.size();
    const int w = juce::jmin (44, row.getWidth() / n);
    row = row.withSizeKeepingCentre (w * n, row.getHeight());
    for (auto& k : knobs)
        k->setBounds (row.removeFromLeft (w));
    footswitch.setBounds (getLocalBounds().removeFromBottom (68).withSizeKeepingCentre (54, 54).translated (0, -4));
}

void PedalComponent::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const juce::Colour base (info.colour);

    // Ombra e scatola metallica verniciata
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r.translated (0, 6), 10.0f);
    juce::ColourGradient body (base.brighter (0.25f), r.getX(), r.getY(), base.darker (0.3f), r.getX(), r.getBottom(), false);
    g.setGradientFill (body);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 8, r.getRight() - 8);
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.drawRoundedRectangle (r, 10.0f, 1.0f);

    // Jack laterali e viti
    g.setColour (juce::Colour (0xff0a0a0a));
    g.fillRoundedRectangle (0.0f, (float) Pedalboard::jackY - 7, 5.0f, 14.0f, 2.0f);
    g.fillRoundedRectangle ((float) getWidth() - 5, (float) Pedalboard::jackY - 7, 5.0f, 14.0f, 2.0f);
    drawScrew (g, { r.getX() + 7, r.getY() + 7 });
    drawScrew (g, { r.getRight() - 7, r.getY() + 7 });
    drawScrew (g, { r.getX() + 7, r.getBottom() - 7 });
    drawScrew (g, { r.getRight() - 7, r.getBottom() - 7 });

    // Nome e tipo
    const juce::Colour ink (info.ink);
    g.setColour (ink);
    g.setFont (condensed (26.0f));
    g.drawText (juce::String (info.name).toUpperCase(), juce::Rectangle<float> (r.getX(), 82, r.getWidth(), 28), juce::Justification::centred);
    g.setFont (font (11.0f, true));
    g.drawFittedText (info.sub, juce::Rectangle<int> ((int) r.getX() + 6, 110, (int) r.getWidth() - 12, 16), juce::Justification::centred, 1);

    drawLed (g, { r.getCentreX(), 138.0f }, footswitch.getToggleState(), juce::Colour (0xffff3b30));
}

//==============================================================================
AmpBlock::AmpBlock (Pedalboard& b, VoltaProcessor& p) : BoardItem (b, Amp), proc (p)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTitle ("Ampli e cabinet");
}

void AmpBlock::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const int ampIndex = (int) proc.apvts.getRawParameterValue (ids::ampSelect)->load();
    const int cabIndex = (int) proc.apvts.getRawParameterValue (ids::cabSelect)->load();
    const bool on = proc.apvts.getRawParameterValue (ids::ampOn)->load() > 0.5f;
    const auto& amp = amps()[(size_t) ampIndex];

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r.translated (0, 6), 10.0f);
    juce::ColourGradient body (juce::Colour (0xff2d2f35), r.getX(), r.getY(), juce::Colour (0xff16171b), r.getX(), r.getBottom(), false);
    g.setGradientFill (body);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (juce::Colour (0xff3a3d44));
    g.drawRoundedRectangle (r, 10.0f, 1.0f);

    g.setColour (juce::Colour (0xff0a0a0a));
    g.fillRoundedRectangle (0.0f, (float) Pedalboard::jackY - 7, 5.0f, 14.0f, 2.0f);
    g.fillRoundedRectangle ((float) getWidth() - 5, (float) Pedalboard::jackY - 7, 5.0f, 14.0f, 2.0f);

    auto col = r.reduced (8, 12);
    g.setColour (colours::muted);
    g.setFont (condensed (11.5f));
    g.drawText ("AMPLI + CAB", col.removeFromTop (16), juce::Justification::centred);
    col.removeFromTop (8);

    // Mini ampli
    auto icon = col.removeFromTop (58).withSizeKeepingCentre (74, 58);
    g.setColour (juce::Colour (0xff111111));
    g.fillRoundedRectangle (icon, 6.0f);
    auto iconIn = icon.reduced (5);
    g.setColour (juce::Colour (amp.panel));
    g.fillRoundedRectangle (iconIn.removeFromTop (11), 2.0f);
    iconIn.removeFromTop (4);
    g.setColour (ampIndex == 0 ? juce::Colour (0xffaaa8a2) : juce::Colour (0xff26241f));
    g.fillRoundedRectangle (iconIn, 2.0f);

    col.removeFromTop (8);
    g.setColour (colours::text);
    g.setFont (condensed (18.0f));
    g.drawFittedText (juce::String (amp.name).toUpperCase(), col.removeFromTop (40).toNearestInt(), juce::Justification::centred, 2);
    g.setColour (colours::muted);
    g.setFont (font (11.0f));
    g.drawFittedText (cabs()[(size_t) cabIndex].name, col.removeFromTop (28).toNearestInt(), juce::Justification::centredTop, 2);

    auto bottom = r.removeFromBottom (44);
    drawLed (g, { bottom.getCentreX(), bottom.getY() + 6 }, on, juce::Colour (0xffff9f1a));
    g.setColour (juce::Colour (0xffc9ccd3));
    g.setFont (condensed (12.0f));
    g.drawText (on ? "ON" : "OFF", bottom.withTrimmedTop (16), juce::Justification::centredTop);
}

//==============================================================================
Pedalboard::Pedalboard (VoltaProcessor& p) : proc (p)
{
    for (int i = 0; i < numPedals; ++i)
        addAndMakeVisible (items.add (new PedalComponent (*this, p, i)));
    addAndMakeVisible (items.add (new AmpBlock (*this, p)));
    order = proc.getOrder();
}

BoardItem* Pedalboard::itemFor (int slot)
{
    for (auto* it : items)
        if (it->slot == slot) return it;
    return nullptr;
}

juce::Rectangle<int> Pedalboard::surface() const { return getLocalBounds().reduced (16, 14); }

std::vector<juce::Rectangle<int>> Pedalboard::slotBounds (const VoltaProcessor::Order& o) const
{
    int total = 0;
    for (auto s : o) total += (s == Amp ? ampW : pedalW);
    total += cableW * (int) (o.size() - 1);

    auto surf = surface();
    int x = surf.getCentreX() - total / 2;
    const int y = surf.getY() + 12 + tagH;
    std::vector<juce::Rectangle<int>> out;
    for (auto s : o)
    {
        const int w = s == Amp ? ampW : pedalW;
        out.emplace_back (x, y, w, pedalH);
        x += w + cableW;
    }
    return out;
}

void Pedalboard::layout (bool animate)
{
    const auto bounds = slotBounds (order);
    auto& animator = juce::Desktop::getInstance().getAnimator();
    for (size_t i = 0; i < order.size(); ++i)
    {
        auto* it = itemFor (order[i]);
        if (it == nullptr || it == dragging) continue;
        if (animate && it->getBounds() != bounds[i] && ! it->getBounds().isEmpty())
            animator.animateComponent (it, bounds[i], 1.0f, 160, false, 0.3, 0.3);
        else
            it->setBounds (bounds[i]);
    }
    repaint();
}

void Pedalboard::resized() { layout (false); }

void Pedalboard::refresh()
{
    if (dragging == nullptr && proc.getOrder() != order)
    {
        order = proc.getOrder();
        layout (true);
    }
    for (auto* it : items) it->repaint();
}

void Pedalboard::startDrag (BoardItem& item, const juce::MouseEvent& e)
{
    dragging = &item;
    grabOffset = e.getEventRelativeTo (this).getPosition() - item.getPosition();
    item.toFront (false);
}

void Pedalboard::dragTo (BoardItem& item, const juce::MouseEvent& e)
{
    if (dragging != &item) return;
    auto pos = e.getEventRelativeTo (this).getPosition() - grabOffset;
    pos.y = juce::jlimit (surface().getY() - 10, surface().getBottom() - item.getHeight() + 10, pos.y);
    item.setTopLeftPosition (pos);

    // Dove andrebbe il pedale se lo lasciassi qui? Contiamo quanti elementi stanno alla sua sinistra.
    VoltaProcessor::Order others {};
    int n = 0;
    for (auto s : order)
        if (s != item.slot) others[(size_t) n++] = s;

    const float centre = (float) item.getBounds().getCentreX();
    int index = 0;
    for (int i = 0; i < n; ++i)
        if (auto* other = itemFor (others[(size_t) i]); other != nullptr && (float) other->getBounds().getCentreX() < centre)
            index = i + 1;

    if (index != dropIndex)
    {
        dropIndex = index;
        VoltaProcessor::Order preview {};
        int k = 0;
        for (int i = 0; i < n; ++i)
        {
            if (i == index) preview[(size_t) k++] = item.slot;
            preview[(size_t) k++] = others[(size_t) i];
        }
        if (index == n) preview[(size_t) k++] = item.slot;
        order = preview;
        layout (true);
    }
}

void Pedalboard::endDrag (BoardItem& item)
{
    if (dragging != &item) return;
    dragging = nullptr;
    dropIndex = -1;
    proc.setOrder (order);   // il suono segue subito il nuovo ordine
    layout (true);
}

static void drawJack (juce::Graphics& g, juce::Point<float> c, const juce::String& label)
{
    g.setColour (colours::panel2);
    g.fillRoundedRectangle (c.x - 14, c.y - 30, 28, 16, 3.0f);
    g.setColour (colours::text);
    g.setFont (condensed (11.0f));
    g.drawText (label, juce::Rectangle<float> (c.x - 14, c.y - 30, 28, 16), juce::Justification::centred);
    juce::ColourGradient ring (juce::Colour (0xffb9b9b9), c.x - 4, c.y - 4, juce::Colour (0xff5a5a5a), c.x + 6, c.y + 6, true);
    g.setGradientFill (ring);
    g.fillEllipse (c.x - 8, c.y - 8, 16, 16);
    g.setColour (juce::Colour (0xff050505));
    g.fillEllipse (c.x - 4, c.y - 4, 8, 8);
}

static void drawCable (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b)
{
    juce::Path p;
    p.startNewSubPath (a);
    const float sag = 46.0f;
    p.cubicTo (a.x + 10, a.y + sag, b.x - 10, b.y + sag, b.x, b.y);
    g.setColour (juce::Colour (0xff0a0a0a));
    g.strokePath (p, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xff3b3b3b));
    g.strokePath (p, juce::PathStrokeType (1.2f), juce::AffineTransform::translation (0, -1.2f));
    // Spinotti
    g.setColour (juce::Colour (0xffc9c9c9));
    g.fillRoundedRectangle (a.x - 1, a.y - 4, 6, 8, 1.5f);
    g.fillRoundedRectangle (b.x - 5, b.y - 4, 6, 8, 1.5f);
}

void Pedalboard::paint (juce::Graphics& g)
{
    auto frame = getLocalBounds().toFloat();

    // Telaio in alluminio anodizzato
    juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 30, { 0, 16 }).drawForRectangle (g, getLocalBounds().reduced (8));
    juce::ColourGradient fg (juce::Colour (0xff4a4d54), 0, frame.getY(), juce::Colour (0xff0e0f12), 0, frame.getBottom(), false);
    fg.addColour (0.08, juce::Colour (0xff24262b));
    fg.addColour (0.92, juce::Colour (0xff1b1d21));
    g.setGradientFill (fg);
    g.fillRoundedRectangle (frame, 16.0f);
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.drawHorizontalLine (1, 14.0f, frame.getRight() - 14.0f);

    // Barre con le fessure (dove si attaccano i pedali col velcro)
    auto surf = surface().toFloat();
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip; clip.addRoundedRectangle (surf, 8.0f);
        g.reduceClipRegion (clip);
        g.setColour (juce::Colour (0xff08090a));
        g.fillRect (surf);
        for (float y = surf.getY(); y < surf.getBottom(); y += 50.0f)
        {
            juce::ColourGradient slat (juce::Colour (0xff3a3d43), 0, y, juce::Colour (0xff25272c), 0, y + 38, false);
            g.setGradientFill (slat);
            g.fillRect (surf.getX(), y, surf.getWidth(), 38.0f);
            g.setColour (juce::Colour (0xff4f525a));
            g.drawHorizontalLine ((int) y, surf.getX(), surf.getRight());
        }
        juce::ColourGradient inner (juce::Colours::black.withAlpha (0.5f), 0, surf.getY(), juce::Colours::transparentBlack, 0, surf.getY() + 14, false);
        g.setGradientFill (inner);
        g.fillRect (surf);
    }

    // Etichette PRE / POST / AMPLI e cavi nell'ordine attuale
    const auto bounds = slotBounds (order);
    bool afterAmp = false;
    for (size_t i = 0; i < order.size(); ++i)
    {
        const auto b = bounds[i].toFloat();
        const bool isAmp = order[i] == Amp;
        if (isAmp) afterAmp = true;
        const juce::String tag = isAmp ? "AMPLI" : (afterAmp ? "POST" : "PRE");
        const auto tagBg = isAmp ? colours::accent : (afterAmp ? juce::Colour (0xff152832) : colours::accentBg);
        const auto tagFg = isAmp ? juce::Colour (0xff1a1408) : (afterAmp ? juce::Colour (0xff7cc7e8) : colours::accent);
        auto chip = juce::Rectangle<float> (54, 18).withCentre ({ b.getCentreX(), b.getY() - tagH * 0.5f - 2 });
        g.setColour (tagBg);
        g.fillRoundedRectangle (chip, 5.0f);
        g.setColour (tagFg);
        g.setFont (condensed (11.0f));
        g.drawText (tag, chip, juce::Justification::centred);

        if (i + 1 < order.size())
            drawCable (g, { b.getRight(), b.getY() + jackY }, { bounds[i + 1].toFloat().getX(), b.getY() + jackY });
    }

    const auto first = bounds.front().toFloat(), last = bounds.back().toFloat();
    const juce::Point<float> inJack (surf.getX() + 26, first.getY() + jackY), outJack (surf.getRight() - 26, first.getY() + jackY);
    drawJack (g, inJack, "IN");
    drawJack (g, outJack, "OUT");
    drawCable (g, inJack.translated (6, 0), { first.getX(), first.getY() + jackY });
    drawCable (g, { last.getRight(), last.getY() + jackY }, outJack.translated (-6, 0));
}

void Pedalboard::paintOverChildren (juce::Graphics&) {}
} // namespace volta::ui
