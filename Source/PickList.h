// A list you can filter by typing. Used by Load piano and Song library.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

struct PickItem { juce::String id, name, note; };     // note is the small text on the right

// Double-click, press Enter or use the button to choose.
class PickList : public juce::Component, private juce::ListBoxModel
{
public:
    std::function<void (const juce::String& id)> onChoose;

    PickList (const juce::String& hint, const juce::String& noun, const juce::String& action) : countNoun (noun), load (action)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &filter, &list, &status, &load }) addAndMakeVisible (c);
        filter.setTextToShowWhenEmpty (hint, juce::Colours::grey);
        filter.onTextChange = [this] { update(); };
        filter.onReturnKey  = [this] { choose (juce::jmax (0, list.getSelectedRow())); };
        list.setModel (this);
        list.setRowHeight (26);
        load.onClick = [this] { choose (list.getSelectedRow()); };
        setSize (520, 520);
    }

    juce::TextButton& addButton (const juce::String& text, std::function<void()> action)
    {
        auto* b = extra.add (new juce::TextButton (text));
        b->onClick = std::move (action);
        addAndMakeVisible (b);
        resized();
        return *b;
    }

    void setItems (std::vector<PickItem> items) { all = std::move (items); update(); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10);
        filter.setBounds (area.removeFromTop (28));
        area.removeFromTop (8);
        auto bottom = area.removeFromBottom (30);
        load.setBounds (bottom.removeFromRight (80));
        for (int i = extra.size(); --i >= 0;)
        {
            bottom.removeFromRight (6);
            extra[i]->setBounds (bottom.removeFromRight (100));
        }
        status.setBounds (bottom);
        area.removeFromBottom (8);
        list.setBounds (area);
    }

    void paint (juce::Graphics& g) override { g.fillAll (findColour (juce::ResizableWindow::backgroundColourId)); }

private:
    int getNumRows() override { return (int) shown.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (! juce::isPositiveAndBelow (row, (int) shown.size())) return;
        const auto& item = shown[(size_t) row];
        if (selected) g.fillAll (findColour (juce::TextButton::buttonOnColourId));
        g.setFont (juce::FontOptions (15.0f));
        g.setColour (selected ? juce::Colours::white : findColour (juce::ListBox::textColourId));
        g.drawText (item.name, 8, 0, w - 160, h, juce::Justification::centredLeft);
        g.setColour (findColour (juce::ListBox::textColourId).withAlpha (0.6f));
        g.drawText (item.note, w - 150, 0, 142, h, juce::Justification::centredRight);
    }

    juce::String getNameForRow (int row) override
    {
        return juce::isPositiveAndBelow (row, (int) shown.size()) ? shown[(size_t) row].name : juce::String();
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { choose (row); }
    void returnKeyPressed (int row) override { choose (row); }
    void selectedRowsChanged (int) override { load.setEnabled (list.getSelectedRow() >= 0); }

    void choose (int row)
    {
        if (! juce::isPositiveAndBelow (row, (int) shown.size()) || onChoose == nullptr) return;
        const auto id = shown[(size_t) row].id;     // a copy, in case choosing changes the list
        onChoose (id);
    }

    void update()
    {
        shown.clear();
        for (auto& p : all) if ((p.name + " " + p.note).containsIgnoreCase (filter.getText().trim())) shown.push_back (p);
        list.updateContent();
        list.deselectAllRows();
        list.repaint();
        load.setEnabled (false);
        status.setText (juce::String (shown.size()) + " " + countNoun + (shown.size() == 1 ? "" : "s"), juce::dontSendNotification);
    }

    juce::String countNoun;
    std::vector<PickItem> all, shown;
    juce::TextEditor filter;
    juce::ListBox list;
    juce::Label status;
    juce::TextButton load;
    juce::OwnedArray<juce::TextButton> extra;
};

// Holds a PickList. Closing or Escape hides it.
struct PickWindow : juce::DocumentWindow
{
    PickWindow (const juce::String& title, std::unique_ptr<PickList> l)
        : DocumentWindow (title, juce::Colours::darkgrey, closeButton), list (*l)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (l.release(), true);
        setResizable (true, false);
        centreWithSize (getWidth(), getHeight());
    }
    void open() { setVisible (true); toFront (true); }
    void closeButtonPressed() override { setVisible (false); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k != juce::KeyPress::escapeKey) return DocumentWindow::keyPressed (k);
        setVisible (false);
        return true;
    }
    PickList& list;
};
