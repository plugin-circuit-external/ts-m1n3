/*
  ==============================================================================

  A rotary slider drawn from a film strip: square frames, one below the other

  ==============================================================================
*/

#include "myLookAndFeel.h"

void myLookAndFeel::drawRotarySlider(Graphics& g, int x, int y, int width, int height, float /*sliderPos*/,
    float /*rotaryStartAngle*/, float /*rotaryEndAngle*/, Slider& slider)
{
    const int frameSize = filmStrip.getWidth();
    const int lastFrame = filmStrip.getHeight() / frameSize - 1;
    const double position = (slider.getValue() - slider.getMinimum()) / slider.getRange().getLength();
    const int frame = (int) std::ceil(position * lastFrame);

    // The largest square with an even side that fits, in the middle
    const float half = jmin(width, height) * 0.5f;
    const int side = 2 * (int) half;
    const int left = (int) (x + width * 0.5f - half - 1.0f);
    const int top = (int) (y + height * 0.5f - half);

    g.drawImage(filmStrip, left, top, side, side, 0, frame * frameSize, frameSize, frameSize);
}
