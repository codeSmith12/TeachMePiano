// The About window: the version, the license, and thanks. Opened from Settings.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

class AboutPanel : public juce::Component
{
public:
   #ifdef TEACHMEPIANO_VERSION                  // of a published version, from publish.yml
    static constexpr const char* version = TEACHMEPIANO_VERSION;
   #elif defined (JUCE_APPLICATION_VERSION_STRING)
    static constexpr const char* version = JUCE_APPLICATION_VERSION_STRING;
   #else
    static constexpr const char* version = "test";
   #endif

    // The page on itch.io, as name/project. Only published versions know it.
   #ifdef TEACHMEPIANO_ITCH_PAGE
    static constexpr const char* itchPage = TEACHMEPIANO_ITCH_PAGE;
   #else
    static constexpr const char* itchPage = "";
   #endif

    static juce::String address (const juce::String& page) { return "https://" + page.upToFirstOccurrenceOf ("/", false, false) + ".itch.io/" + page.fromFirstOccurrenceOf ("/", false, false); }

    explicit AboutPanel (const juce::String& page = itchPage)
    {
        // The app itself never goes online: this opens the page in the browser, to compare the version there with this one.
        if (page.isNotEmpty()) add (newest, address (page));
        add (source, "https://github.com/codeSmith12/TeachMePiano");
        add (license, "https://www.gnu.org/licenses/agpl-3.0.html");
        add (songs, "https://github.com/codeSmith12/TeachMePiano/blob/main/Songs/CREDITS.md");
        text.setMultiLine (true);
        text.setReadOnly (true);
        text.setCaretVisible (false);
        text.setFont (juce::FontOptions (15.5f));
        for (auto id : { juce::TextEditor::backgroundColourId, juce::TextEditor::outlineColourId, juce::TextEditor::focusedOutlineColourId, juce::TextEditor::shadowColourId })
            text.setColour (id, juce::Colours::transparentBlack);
        text.setColour (juce::TextEditor::textColourId, findColour (juce::Label::textColourId));
        text.setText (juce::String (
            "TeachMePiano is free software, under the GNU Affero General Public License, version 3. You may use, share and change it. "
            "It comes without any warranty.\n\n"
            "Piano sound: Salamander Grand Piano V3 by Alexander Holm, adapted, under the Creative Commons Attribution 3.0 license.\n\n"
            "Classical songs: typeset by volunteers of the Mutopia Project, who placed them in the public domain.\n\n"
            "Sheet music symbols: the Bravura font by Steinberg, under the SIL Open Font License 1.1.\n\n"
            "Made with JUCE. VST3 and ASIO are technologies of Steinberg. ASIO and VST are trademarks of Steinberg Media Technologies GmbH."), false);
        addAndMakeVisible (text);
        setSize (500, 400);
    }

    void resized() override
    {
        text.setBounds (20, 76, getWidth() - 40, getHeight() - 76 - 60);
        int x = 24;
        newest.setBounds (getWidth() - 24 - 176, 20, 176, 30);
        for (auto [b, w] : { std::pair<juce::TextButton*, int> { &source, 120 }, { &license, 100 }, { &songs, 130 } })
        {
            b->setBounds (x, getHeight() - 48, w, 30);
            x += w + 8;
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (findColour (juce::ResizableWindow::backgroundColourId));
        g.setColour (findColour (juce::Label::textColourId));
        g.setFont (juce::FontOptions (28.0f, juce::Font::bold));
        g.drawText ("TeachMePiano", 24, 16, getWidth() - 48, 34, juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (15.0f));
        g.drawText (juce::String ("Version ") + version, 24, 48, getWidth() - 48, 20, juce::Justification::centredLeft);
    }

private:
    void add (juce::TextButton& b, const juce::String& address)
    {
        addAndMakeVisible (b);
        b.setTooltip (address);
        b.onClick = [address] { juce::URL (address).launchInDefaultBrowser(); };
    }

    juce::TextButton source { "Source code" }, license { "License" }, songs { "Song credits" }, newest { "Check for new version" };
    juce::TextEditor text;
};
