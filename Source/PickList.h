// A list you can filter by typing. Used by Load piano and Song library.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <utility>

struct PickItem
{
    juce::String id, name, note;        // note is the small text on the right
    juce::String group {};              // items with the same group, one after another, get a heading
    int stars = -1;                     // of 3, or -1 to show none
    bool favorite = false;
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

inline void drawHeart (juce::Graphics& g, juce::Point<float> middle, float size, bool filled, juce::Colour empty)
{
    juce::Path heart;
    heart.startNewSubPath (0.0f, 0.9f);
    heart.cubicTo (-0.5f, 0.45f, -1.0f, 0.1f, -1.0f, -0.35f);
    heart.cubicTo (-1.0f, -0.95f, -0.25f, -1.0f, 0.0f, -0.45f);
    heart.cubicTo (0.25f, -1.0f, 1.0f, -0.95f, 1.0f, -0.35f);
    heart.cubicTo (1.0f, 0.1f, 0.5f, 0.45f, 0.0f, 0.9f);
    heart.closeSubPath();
    heart.applyTransform (juce::AffineTransform::scale (size * 0.5f).translated (middle));
    g.setColour (filled ? juce::Colour (0xffff5c7a) : empty);
    if (filled) g.fillPath (heart);
    else g.strokePath (heart, juce::PathStrokeType (1.2f));
}

// Double-click, press Enter or use the button to choose.
class PickList : public juce::Component, private juce::ListBoxModel
{
public:
    std::function<void (const juce::String& id)> onChoose;
    std::function<juce::String (const juce::String& id)> remarkFor;     // a few words of warning beside an item; asked only for the rows on the screen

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

    // A choice beside the filter, as numbers with a word after them.
    void addChoice (const juce::String& label, const juce::String& unit, const std::vector<int>& numbers, std::function<void (int)> action)
    {
        choiceLabel.setText (label, juce::dontSendNotification);
        choiceLabel.setJustificationType (juce::Justification::centredRight);
        for (int n : numbers) choice.addItem (juce::String (n) + " " + unit, n);
        choice.setTitle (label);
        choice.onChange = [this, action] { action (choice.getSelectedId()); };
        addAndMakeVisible (choiceLabel);
        addAndMakeVisible (choice);
        resized();
    }

    void showChoice (int number)
    {
        choice.setSelectedId (number, juce::dontSendNotification);
        list.repaint();
    }

    void setItems (std::vector<PickItem> items) { all = std::move (items); update(); }
    const std::vector<PickItem>& items() const { return all; }

    // Adds a Rename button, also in the menu of a right click and as F2, for the items that can be renamed.
    void allowRename (std::function<bool (const juce::String& id)> can, std::function<void (const juce::String& id, const juce::String& name)> action)
    {
        canRename = std::move (can);
        onRename = std::move (action);
        rename = &addButton ("Rename", [this] { renameRow (list.getSelectedRow()); });
        rename->setEnabled (false);
    }

    // A heart before each name, also in the menu of a right click. The action has to call setItems.
    void allowFavorites (std::function<void (const juce::String& id, bool favorite)> action) { onFavorite = std::move (action); }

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
        auto top = area.removeFromTop (28);
        if (choice.isVisible() && choice.getNumItems() > 0)
        {
            choice.setBounds (top.removeFromRight (100));
            choiceLabel.setBounds (top.removeFromRight (100));
            top.removeFromRight (6);
        }
        filter.setBounds (top);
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
    static constexpr int starWidth = 60, heartWidth = 34;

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
        if (onFavorite)
        {
            drawHeart (g, { heartWidth * 0.5f + 1, h * 0.5f }, 13.0f, item.favorite, findColour (juce::ListBox::textColourId).withAlpha (0.35f));
            g.setColour (selected ? juce::Colours::white : findColour (juce::ListBox::textColourId));
        }
        const int indent = onFavorite ? heartWidth : item.group.isEmpty() ? 8 : 18;
        const auto remark = remarkFor ? remarkFor (item.id) : juce::String();
        const int remarkRight = item.note.isEmpty() ? w - 8 : w - 158;
        g.drawText (item.name, indent, 0, (remark.isEmpty() ? w - 152 : remarkRight - 136) - indent, h, juce::Justification::centredLeft);
        if (remark.isNotEmpty())
        {
            g.setColour (selected ? juce::Colours::white : juce::Colour (0xffe0a458));
            g.setFont (juce::FontOptions (14.0f));
            g.drawText (remark, remarkRight - 130, 0, 130, h, juce::Justification::centredRight);
            g.setFont (juce::FontOptions (15.0f));
        }
        g.setColour (findColour (juce::ListBox::textColourId).withAlpha (0.6f));
        g.drawText (item.note, w - 150, 0, 142, h, juce::Justification::centredRight);
    }

    juce::String getNameForRow (int row) override
    {
        if (! juce::isPositiveAndBelow (row, (int) shown.size())) return {};
        const auto& item = shown[(size_t) row];
        const auto remark = remarkFor && isItem (row) ? remarkFor (item.id) : juce::String();
        return item.name + (item.favorite ? ", favorite" : "") + (remark.isEmpty() ? juce::String() : ", " + remark);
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
        const juce::Component::SafePointer<PickList> safe (this);
        if (! e.mods.isPopupMenu())
        {
            // later, as the list is still busy with the click; the second click of a double click would be on the next song
            if (onHeart (row, e) && e.getNumberOfClicks() < 2)
                juce::MessageManager::callAsync ([safe, id = shown[(size_t) row].id] { if (safe != nullptr) safe->switchFavorite (id); });
            return;
        }
        if (! isItem (row) || (! onFavorite && ! renames (row))) return;
        juce::PopupMenu menu;
        const auto& item = shown[(size_t) row];
        if (onFavorite) menu.addItem (item.favorite ? "Remove from favorites" : "Add to favorites", [safe, id = item.id] { if (safe != nullptr) safe->switchFavorite (id); });
        if (renames (row)) menu.addItem ("Rename", [safe, row] { if (safe != nullptr) safe->renameRow (row); });
        menu.showMenuAsync (juce::PopupMenu::Options());
    }

    bool onHeart (int row, const juce::MouseEvent& e) const { return onFavorite && isItem (row) && e.x < heartWidth; }

    // The song moves to its new place, and the list stays where it was scrolled to.
    void switchFavorite (const juce::String& id)
    {
        for (auto& p : all)
        {
            if (p.id != id) continue;
            onFavorite (juce::String (id), ! p.favorite);       // changes all
            break;
        }
        for (int i = 0; i < (int) shown.size(); ++i) if (isItem (i) && shown[(size_t) i].id == id) return list.selectRow (i, true);
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent& e) override { if (! onHeart (row, e)) choose (row); }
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
    std::function<void (const juce::String&, bool)> onFavorite;
    juce::TextButton* rename = nullptr;     // in extra
    juce::TextEditor filter;
    juce::ListBox list;
    juce::Label status, choiceLabel;
    juce::ComboBox choice;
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
