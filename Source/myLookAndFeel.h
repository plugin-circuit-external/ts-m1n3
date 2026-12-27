/*
  ==============================================================================

  A rotary slider drawn from a film strip: square frames, one below the other

  ==============================================================================
*/

#pragma once
#include "../JuceLibraryCode/JuceHeader.h"


//==============================================================================
class myLookAndFeel : public LookAndFeel_V4
{
public:
    /** The strip to draw from. */
    void setLookAndFeel(Image inputImage) { filmStrip = inputImage; }

    void drawRotarySlider(Graphics& g, int x, int y, int width, int height, float sliderPos,
        float rotaryStartAngle, float rotaryEndAngle, Slider& slider) override;

private:
    Image filmStrip;
};
