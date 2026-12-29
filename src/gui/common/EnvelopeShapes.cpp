#include "EnvelopeShapes.h"

#include "LookAndFeel.h"

namespace MoTool {

using Shape = uZX::EnvelopeShapeEnum;

static const PathStrokeType shapeStroke{1.5f, PathStrokeType::curved, PathStrokeType::rounded};

Path getEnvelopeShapePath(Shape::Enum shape, Rectangle<float> area, int cycles) {
    const bool rises = shape == Shape::Triangle || shape == Shape::Saw || shape == Shape::Attack
                       || shape == Shape::AttackToSilence;
    const float from = rises ? area.getBottom() : area.getY(), to = rises ? area.getY() : area.getBottom();
    const float width = area.getWidth() / (float) cycles;
    Path path;
    path.startNewSubPath(area.getX(), from);
    if (shape == Shape::Triangle || shape == Shape::TriangleDown || shape == Shape::Saw || shape == Shape::SawDown) {
        for (int i = 0; i < cycles; ++i) {
            const float x = area.getX() + (float) i * width;
            path.lineTo(x + (uZX::isTriangle(shape) ? 0.5f : 1.0f) * width, to);
            path.lineTo(x + width, from);
        }
        return path;
    }
    // One ramp, then it stays there, or goes back to where it began and stays there
    path.lineTo(area.getX() + width, to);
    const bool goesBack = shape == Shape::AttackToSilence || shape == Shape::DecayToFull;
    if (goesBack)
        path.lineTo(area.getX() + width, from);
    path.lineTo(area.getRight(), goesBack ? from : to);
    return path;
}

void drawEnvelopeShape(Graphics& g, Shape::Enum shape, Rectangle<float> area, Colour colour, int cycles) {
    g.setColour(colour);
    g.strokePath(getEnvelopeShapePath(shape, area, cycles), shapeStroke);
}

//==============================================================================
EnvelopeShapeBox::EnvelopeShapeBox() {
    setWantsKeyboardFocus(false);  // the keys stay with playback and the commands (docs/ux.md)
    setColour(textColourId, Colours::transparentBlack);  // paint() has the text's place
}

void EnvelopeShapeBox::addIcons() {
    for (PopupMenu::MenuItemIterator items(*getRootMenu()); items.next();) {
        auto icon = std::make_unique<DrawablePath>();
        icon->setPath(getEnvelopeShapePath((Shape::Enum) (items.getItem().itemID - 1), {16.0f, 8.0f}));
        icon->setFill(Colours::transparentBlack);
        icon->setStrokeFill(Colors::Theme::textPrimary);
        icon->setStrokeType(shapeStroke);
        items.getItem().image = std::move(icon);
    }
}

void EnvelopeShapeBox::paint(Graphics& g) {
    ComboBox::paint(g);
    const auto area = getLocalBounds().toFloat();
    if (getSelectedId() > 0) {
        drawEnvelopeShape(g, (Shape::Enum) (getSelectedId() - 1),
                          area.withTrimmedLeft(7.0f).withWidth(24.0f).withSizeKeepingCentre(24.0f, 8.0f),
                          Colors::Theme::textPrimary);
        return;
    }
    // What sets it in its place
    g.setColour(Colors::Theme::moved);
    g.setFont(Fonts::ui(Fonts::body));
    g.drawText(getText(), area, Justification::centred, false);
}

String EnvelopeShapeBox::getTooltip() {
    return getSelectedId() > 0 ? getText() + "\n" + ComboBox::getTooltip() : ComboBox::getTooltip();
}

}  // namespace MoTool
