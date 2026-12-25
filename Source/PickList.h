// A list you can filter by typing. Used by Load piano and Song library.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <utility>

struct PickItem
{
    juce::String id, name, note;        // note is the small text on the right
    juce::String group {};              // items with the same group, one after another, get a heading
    int stars = -1;                     // of 3, or -1 to show none
};

// Three stars in a row, the earned ones filled.
inline void drawStars (juce::Graphics& g, juce::Rectangle<float> area, int earned, juce::Colour empty)
{
    const float step = area.getWidth() / 3, size = juce::jmin (step, area.getHeight()) * 0.46f;
    for (int i = 0; i < 3; ++i)
    {
        juce::Path star;
        star.addStar ({ area.getX() + step * ((float) i + 0.5f), area.getCentreY() + size * 0.05f }, 5, size * 0.45f, size);
        g.setColour (i < earned ? juce::Colour (0xffffc94d) : empty);
        if (i < earned) g.fillPath (star);
        else g.strokePath (star, juce::PathStrokeType (juce::jmax (1.0f, size * 0.09f)));
    }
}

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
        filter.onReturnKey  = [this] { choose (juce::jmax (firstItem(), list.getSelectedRow())); };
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

    // Adds a Rename button, also in the menu of a right click and as F2, for the items that can be renamed.
    void allowRename (std::function<bool (const juce::String& id)> can, std::function<void (const juce::String& id, const juce::String& name)> action)
    {
        canRename = std::move (can);
        onRename = std::move (action);
        rename = &addButton ("Rename", [this] { renameRow (list.getSelectedRow()); });
        rename->setEnabled (false);
    }

    void select (const juce::String& id)
    {
        for (int i = 0; i < (int) shown.size(); ++i) if (isItem (i) && shown[(size_t) i].id == id) return list.selectRow (i);
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k != juce::KeyPress::F2Key || rename == nullptr) return false;
        renameRow (list.getSelectedRow());
        return true;
    }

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
    static constexpr int starWidth = 60;

    int getNumRows() override { return (int) shown.size(); }

    bool isItem (int row) const { return juce::isPositiveAndBelow (row, (int) shown.size()) && shown[(size_t) row].id.isNotEmpty(); }
    int firstItem() const
    {
        for (int i = 0; i < (int) shown.size(); ++i) if (isItem (i)) return i;
        return 0;
    }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (! juce::isPositiveAndBelow (row, (int) shown.size())) return;
        const auto& item = shown[(size_t) row];
        if (! isItem (row))             // a heading
        {
            g.setColour (findColour (juce::ToggleButton::tickColourId));
            g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
            g.drawText (item.name, 8, 0, w - 170, h, juce::Justification::centredLeft);
            g.setFont (juce::FontOptions (13.0f));
            g.drawText (item.note, w - 150, 0, 142, h, juce::Justification::centredRight);
            g.fillRect (8, h - 2, w - 16, 1);
            return;
        }
        if (selected) g.fillAll (findColour (juce::TextButton::buttonOnColourId));
        g.setFont (juce::FontOptions (15.0f));
        g.setColour (selected ? juce::Colours::white : findColour (juce::ListBox::textColourId));
        if (item.stars >= 0)
        {
            drawStars (g, juce::Rectangle<int> (w - starWidth - 8, 0, starWidth, h).toFloat(), item.stars, findColour (juce::ListBox::textColourId).withAlpha (0.35f));
            w -= starWidth + 8;
            g.setColour (selected ? juce::Colours::white : findColour (juce::ListBox::textColourId));
        }
        const int indent = item.group.isEmpty() ? 8 : 18;
        g.drawText (item.name, indent, 0, w - 152 - indent, h, juce::Justification::centredLeft);
        g.setColour (findColour (juce::ListBox::textColourId).withAlpha (0.6f));
        g.drawText (item.note, w - 150, 0, 142, h, juce::Justification::centredRight);
    }

    juce::String getNameForRow (int row) override
    {
        return juce::isPositiveAndBelow (row, (int) shown.size()) ? shown[(size_t) row].name : juce::String();
    }

    bool renames (int row) const { return rename != nullptr && isItem (row) && canRename (shown[(size_t) row].id); }

    void renameRow (int row)
    {
        if (! renames (row)) return;
        const auto item = shown[(size_t) row];      // a copy, as above
        onRename (item.id, item.name);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu() || ! renames (row)) return;
        juce::PopupMenu menu;
        menu.addItem ("Rename", [safe = juce::Component::SafePointer<PickList> (this), row] { if (safe != nullptr) safe->renameRow (row); });
        menu.showMenuAsync (juce::PopupMenu::Options());
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { choose (row); }
    void returnKeyPressed (int row) override { choose (row); }
    void selectedRowsChanged (int) override
    {
        const int row = list.getSelectedRow(), from = std::exchange (lastRow, row);
        load.setEnabled (isItem (row));
        if (rename != nullptr) rename->setEnabled (renames (row));
        if (row < 0 || isItem (row)) return;
        // the arrow keys skip headings
        const int next = row < from && row > 0 ? row - 1 : row + 1;
        if (isItem (next)) list.selectRow (next);
    }

    void choose (int row)
    {
        if (! isItem (row) || onChoose == nullptr) return;
        const auto id = shown[(size_t) row].id;     // a copy, in case choosing changes the list
        onChoose (id);
    }

    void update()
    {
        shown.clear();
        int count = 0, heading = -1, earned = 0, possible = 0;
        const auto finishHeading = [&] { if (heading >= 0 && possible > 0) shown[(size_t) heading].note = juce::String (earned) + " of " + juce::String (possible) + " stars"; };
        juce::String group;
        for (auto& p : all)
        {
            if (! (p.name + " " + p.note + " " + p.group).containsIgnoreCase (filter.getText().trim())) continue;
            if (p.group != group && p.group.isNotEmpty())
            {
                finishHeading();
                heading = (int) shown.size();
                earned = possible = 0;
                shown.push_back ({ {}, p.group, {} });
            }
            group = p.group;
            if (p.stars >= 0) { earned += p.stars; possible += 3; }
            shown.push_back (p);
            ++count;
        }
        finishHeading();
        lastRow = -1;
        list.updateContent();
        list.deselectAllRows();
        list.repaint();
        load.setEnabled (false);
        if (rename != nullptr) rename->setEnabled (false);
        status.setText (juce::String (count) + " " + countNoun + (count == 1 ? "" : "s"), juce::dontSendNotification);
    }

    juce::String countNoun;
    std::vector<PickItem> all, shown;       // shown has the headings too, which have no id
    int lastRow = -1;
    std::function<bool (const juce::String&)> canRename;
    std::function<void (const juce::String&, const juce::String&)> onRename;
    juce::TextButton* rename = nullptr;     // in extra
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
    std::function<void()> onHidden;
    void visibilityChanged() override { DocumentWindow::visibilityChanged(); if (! isVisible() && onHidden) onHidden(); }
    void closeButtonPressed() override { setVisible (false); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k != juce::KeyPress::escapeKey) return DocumentWindow::keyPressed (k);
        setVisible (false);
        return true;
    }
    PickList& list;
};
