// The light around a note must fade smoothly: no bright or dark line where its pieces meet, however short the note is.
#include "Effects.h"
#include <cstdio>
using namespace juce;
int main()
{
    ScopedJuceInitialiser_GUI gui;
    int bad = 0;
    for (float scale : { 1.0f, 1.25f, 1.5f, 2.0f })
    {
        NoteGlow glow;
        int lines = 0, looked = 0;
        for (float height = 2; height <= 70; height += 0.75f)
            for (float y : { 60.0f, 60.3f, 60.5f, 60.8f })
            {
                Image image (Image::ARGB, (int) (120 * scale), (int) (200 * scale), true, SoftwareImageType());
                {
                    Graphics g (image);
                    g.fillAll (Colours::black);
                    g.addTransform (AffineTransform::scale (scale));
                    glow.drawLight (g, { 50, y, 20, height }, Colours::white);
                }
                const Image::BitmapData data (image, Image::BitmapData::readOnly);
                auto at = [&] (int row) { return (int) data.getPixelColour ((int) (44 * scale), row).getGreen(); };     // beside the note
                bool line = false;
                for (int row = 1; row + 1 < image.getHeight(); ++row)
                    line = line || at (row) > jmax (at (row - 1), at (row + 1)) + 4 || at (row) < jmin (at (row - 1), at (row + 1)) - 4;
                lines += line; ++looked;
            }
        bad += lines > 0;
        std::printf ("%s  no line in the light at %.0f%%: %d of %d notes have one\n", lines ? "FAIL" : "PASS", scale * 100, lines, looked);
    }
    std::printf ("%d failed\n", bad); return bad;
}
