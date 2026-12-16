// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "ShortcutPreferences.h"
#include "ScreenReaderAnnouncer.h"
#include <functional>

namespace biscot::shortcuts
{
// Read-only capture field. Override the native text handler as well as
// listening for keys, so a native TextEditor cannot swallow Ctrl/Alt chords.
class CaptureField final : public juce::TextEditor
{
public:
    std::function<bool (const juce::KeyPress&)> onKey;
    bool keyPressed (const juce::KeyPress& key) override
    { return onKey ? onKey (key) : true; }
};
// A hosted JUCE ListBox may receive the key in its own handler before
// component listeners. Route navigation explicitly at both entry points.
class CommandList final : public juce::ListBox
{
public:
    std::function<bool (const juce::KeyPress&)> onKey;
    bool keyPressed (const juce::KeyPress& key) override
    {
        if (onKey && onKey (key)) return true;
        return juce::ListBox::keyPressed (key);
    }
};
class EditorPanel final : public juce::Component, private juce::ListBoxModel, private juce::KeyListener
{
public:
    EditorPanel()
    {
        setTitle ("Edit Shortcuts");
        setFocusContainerType (FocusContainerType::keyboardFocusContainer);
        heading.setText ("Edit Shortcuts - General", juce::dontSendNotification);
        instructions.setText ("Left/Right: General / Tracker / SID Player. Enter: change. Delete: disable. Alt+S: search.", juce::dontSendNotification);
        list.setModel (this);
        list.setWantsKeyboardFocus (true);
        list.onKey = [this] (const juce::KeyPress& key) { return keyPressed (key, &list); };
        list.setTitle ("Commands and assigned shortcuts"); // replaced by the selected row on open
        list.setMultipleSelectionEnabled (false);
        list.setRowHeight (28);
        capture.setTitle ("Press new shortcut");
        capture.onKey = [this] (const juce::KeyPress& key) { return keyPressed (key, &capture); };
        capture.setReadOnly (true);
        capture.setPopupMenuEnabled (false);
        capture.setText ("Press new shortcut. Escape cancels.", false);
        changeButton.onClick = [this] { beginCapture(); };
        disableButton.onClick = [this] { disableSelected(); };
        resetButton.onClick = [this] { resetSelected(); };
        resetAllButton.onClick = [this] { pending.reset(); refresh(); report ("All shortcuts reset. Press OK to save or Cancel to discard."); };
        okButton.onClick = [this] { if (onSave && onSave (pending)) { if (onClose) onClose(); } else report ("Could not save shortcuts"); };
        cancelButton.onClick = [this] { if (onClose) onClose(); };
        for (auto* component : std::array<juce::Component*, 10> { &heading, &instructions, &list, &capture,
                  &changeButton, &disableButton, &resetButton, &resetAllButton, &okButton, &cancelButton })
        {
            addAndMakeVisible (*component);
            component->addKeyListener (this);
        }
        heading.setAccessible (false);
        instructions.setAccessible (false);
        addAndMakeVisible (status);
        status.setTitle ("Shortcut editor status");
        capture.setVisible (false);
    }
    ~EditorPanel() override { list.setModel (nullptr); }
    std::function<bool (const Settings&)> onSave;
    std::function<void()> onClose;
    void open (const Settings& settings)
    {
        pending = settings;
        capturing = false;
        capture.setVisible (false);
        status.setText ("", juce::dontSendNotification);
#if defined(BISCOT_PORTABLE_PLAYER)
        activeGroup = 2; instructions.setText("Enter: change. Delete: disable. Alt+S: search.",juce::dontSendNotification);
#else
        activeGroup = 0;
#endif
        rememberedRows.fill(0); updateHeading();
        list.updateContent();
        list.selectRow (0);
        updateCurrentRowAccessibility();
        setVisible (true);
        toFront (false);
        focus (list);
        // Refresh after the overlay has become visible and the host has
        // processed the focus change, as for the main preset browser.
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<EditorPanel> (this)]
        {
            if (safe == nullptr || ! safe->isShowing() || safe->capturing) return;
            auto* current = juce::Component::getCurrentlyFocusedComponent();
            if (current == nullptr || ! safe->isParentOf (current))
                focus (safe->list);
            if (safe->list.hasKeyboardFocus (true))
                safe->announceSelectedRow();
        });
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour::fromRGB (0x40, 0x31, 0x8d));
        g.setColour (juce::Colour::fromRGB (0x88, 0x7e, 0xcb));
        g.drawRect (getLocalBounds(), 2);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (14);
        heading.setBounds (r.removeFromTop (32));
        instructions.setBounds (r.removeFromTop (34));
        auto bottom = r.removeFromBottom (38);
        const auto buttonWidth = bottom.getWidth() / 6;
        for (auto* button : std::array<juce::TextButton*, 6> { &changeButton, &disableButton, &resetButton, &resetAllButton, &okButton, &cancelButton })
            button->setBounds (bottom.removeFromLeft (buttonWidth).reduced (3));
        status.setBounds (r.removeFromBottom (52));
        capture.setBounds (r.removeFromBottom (36).reduced (2));
        list.setBounds (r);
    }
private:
    Settings pending;
    bool capturing = false, lookup = false;
    juce::Label heading, instructions, status;
    CommandList list;
    CaptureField capture;
    juce::TextButton changeButton {"Change"}, disableButton {"Disable selected"}, resetButton {"Reset selected"}, resetAllButton {"Reset all"}, okButton {"OK"}, cancelButton {"Cancel"};
    int activeGroup=0;
    std::array<int,3> rememberedRows{};
    static constexpr int groupCount =
#if defined(BISCOT_NATIVE_SID_PLAYER)
        3;
#else
        2;
#endif
    const char* groupName() const { return activeGroup==0?"General":activeGroup==1?"Tracker":"SID Player"; }
    void updateHeading() { heading.setText (juce::String("Edit Shortcuts - ")+groupName(), juce::dontSendNotification); }
    int definitionRow(int row) const {
        if(row<0)return -1;
        for(size_t i=0;i<definitions.size();++i) if(editorGroup(i)==activeGroup && row--==0)return int(i);
        return -1;
    }
    int localRow(int definition) const {
        int row=0;for(int i=0;i<definition;++i)if(editorGroup(size_t(i))==activeGroup)++row;return row;
    }
    int getNumRows() override { int count=0; for(size_t i=0;i<definitions.size();++i)if(editorGroup(i)==activeGroup)++count;return count; }
    void switchGroup(int group, int target=-1) {
#if defined(BISCOT_PORTABLE_PLAYER)
        if(group!=1&&group!=2)return;
#endif
        if(group<0||group>=groupCount)return;
        if(group==activeGroup&&target<0)return;
        rememberedRows[size_t(activeGroup)]=juce::jmax(0,list.getSelectedRow());
        activeGroup=group;updateHeading();
        const bool wasCapturing=capturing;capturing=true;
        list.deselectAllRows();list.updateContent();
        if(getNumRows()>0){const int row=juce::jlimit(0,getNumRows()-1,target<0?rememberedRows[size_t(group)]:target);list.selectRow(row);list.scrollToEnsureRowIsOnscreen(row);}
        capturing=wasCapturing;updateCurrentRowAccessibility();list.repaint();
    }
    juce::String getNameForRow (int row) override
    {
        if (! juce::isPositiveAndBelow (row, getNumRows())) return {};
        const int global=definitionRow(row);
        const auto& d = definitions[static_cast<size_t> (global)];
        return juce::String (d.name) + ", " + (d.original==disabledChord && pending.get(global)==disabledChord ? juce::String("Unassigned") : name (pending.get (global)));
    }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        g.fillAll (selected ? juce::Colour::fromRGB (0x88, 0x7e, 0xcb) : juce::Colour::fromRGB (0x40, 0x31, 0x8d));
        g.setColour (selected ? juce::Colours::black : juce::Colours::white);
        g.setFont (15.0f);
        g.drawFittedText (getNameForRow (row), 6, 0, w - 12, h, juce::Justification::centredLeft, 1);
    }
    // NVDA read-current-line queries the focused ListBox itself. Its accessible
    // name must reflect the selected row, even when no speech event is pending.
    void updateCurrentRowAccessibility()
    {
        const auto row = list.getSelectedRow();
        const auto title = juce::isPositiveAndBelow (row, getNumRows())
            ? getNameForRow (row) : juce::String ("Commands and assigned shortcuts");
        list.setTitle (title);
    }
    void selectedRowsChanged (int row) override
    {
        updateCurrentRowAccessibility();
        if (isShowing() && ! capturing && list.hasKeyboardFocus (true)
            && juce::isPositiveAndBelow (row, getNumRows()))
            report (getNameForRow (row));
    }
    void announceSelectedRow()
    {
        updateCurrentRowAccessibility();
        const auto row = list.getSelectedRow();
        if (juce::isPositiveAndBelow (row, getNumRows()))
            report (getNameForRow (row));
    }
    bool navigateList (Chord chord)
    {
        if (chord.mods != 0) return false;
        if(chord.code==K::leftKey||chord.code==K::rightKey){
            const int next=activeGroup+(chord.code==K::leftKey?-1:1);
            if(next>=0&&next<groupCount){switchGroup(next);report(juce::String(groupName())+". "+getNameForRow(list.getSelectedRow()));}
            return true;
        }
        const auto count = getNumRows();
        if (count <= 0) return false;
        const auto row = list.getSelectedRow();
        int target = row;
        if (chord.code == K::upKey) target = row - 1;
        else if (chord.code == K::downKey) target = row + 1;
        else if (chord.code == K::homeKey) target = 0;
        else if (chord.code == K::endKey) target = count - 1;
        else if (chord.code == K::pageUpKey) target = row - juce::jmax (1, list.getHeight() / list.getRowHeight());
        else if (chord.code == K::pageDownKey) target = row + juce::jmax (1, list.getHeight() / list.getRowHeight());
        else return false;
        target = juce::jlimit (0, count - 1, target);
        if (target != row)
        {
            list.selectRow (target);
            list.scrollToEnsureRowIsOnscreen (target);
        }
        return true; // Consume the navigation key even at silent boundaries.
    }
    void returnKeyPressed (int) override { beginCapture(); }
    void refresh() { list.updateContent(); updateCurrentRowAccessibility(); list.repaint(); }
    static void focus (juce::Component& target)
    {
        juce::AccessibilityHandler::clearCurrentlyFocusedHandler();
        target.grabKeyboardFocus();
        if (auto* handler = target.getAccessibilityHandler()) handler->grabFocus();
    }
    void report (const juce::String& text)
    {
        status.setText (text, juce::dontSendNotification);
        biscot::announceToActiveScreenReader (status, text);
    }
    void beginCapture (bool search = false)
    {
        if (! search && list.getSelectedRow() < 0) return;
        capturing = true;
        lookup = search;
        capture.setVisible (true);
        capture.setTitle (search ? "Search by shortcut" : "Press new shortcut");
        capture.setText (search ? "Press shortcut to find. Escape cancels." : "Press new shortcut. Escape cancels.", false);
        focus (capture);
    }
    void finishCapture()
    {
        capturing = false;
        capture.setVisible (false);
        focus (list);
    }
    void disableSelected()
    {
        const auto row = definitionRow(list.getSelectedRow());
        if (row < 0) return;
        const auto error = pending.change (row, disabledChord);
        refresh();
        report (error.isEmpty() ? juce::String (definitions[static_cast<size_t> (row)].name) + ", Disabled. Press OK to save." : error);
    }
    void resetSelected()
    {
        const auto row = definitionRow(list.getSelectedRow());
        if (row < 0) return;
        const auto error = pending.change (row, definitions[static_cast<size_t> (row)].original);
        refresh();
        report (error.isEmpty() ? "Default restored. Press OK to save." : error);
    }
    bool keyPressed (const juce::KeyPress& key, juce::Component* source) override
    {
        const auto chord = fromKey (key);
        if (capturing && (source == &capture || capture.isParentOf (source)))
        {
            if (chord.code == K::escapeKey && chord.mods == 0) { finishCapture(); announceSelectedRow(); return true; }
            if (chord.code == K::tabKey && (chord.mods == 0 || chord.mods == shift)) { finishCapture(); announceSelectedRow(); return true; }
            if (lookup)
            {
                const int selected=definitionRow(list.getSelectedRow());
                int found=selected>=0?pending.assigned(chord,commandScope(size_t(selected))):-1;
                if(found<0)for(int scope:{synthScope,patternScope,songScope,sidScope}){found=pending.assigned(chord,scope);if(found>=0)break;}
                if(found<0){report("No command assigned to "+name(chord));return true;}
                const int group=editorGroup(size_t(found));
#if defined(BISCOT_PORTABLE_PLAYER)
                if(group!=1&&group!=2){report("No player or tracker command assigned to "+name(chord));return true;}
#endif
                if(group!=activeGroup)switchGroup(group);
                const int row=localRow(found);
                list.selectRow (row);
                list.scrollToEnsureRowIsOnscreen(row);
                finishCapture();
                report(juce::String(groupName())+". "+getNameForRow(row));
                return true;
            }
            const int row = definitionRow(list.getSelectedRow());
            const auto error = pending.change (row, chord);
            if (error.isNotEmpty()) { report (error); return true; }
            refresh();
            finishCapture();
            report ("Assigned " + name (chord) + ". Press OK to save.");
            return true;
        }
        if (chord == Chord {'S', alt}) { beginCapture (true); return true; }
        if (chord.code == K::escapeKey && chord.mods == 0) { if (onClose) onClose(); return true; }
        if (chord.code == K::tabKey && (chord.mods == 0 || chord.mods == shift))
        {
            std::array<juce::Component*, 7> stops { &list, &changeButton, &disableButton, &resetButton, &resetAllButton, &okButton, &cancelButton };
            int current = 0;
            for (int i = 0; i < static_cast<int> (stops.size()); ++i)
                if (stops[static_cast<size_t> (i)] == source || stops[static_cast<size_t> (i)]->isParentOf (source)) current = i;
            const auto next = (current + (chord.mods == shift ? 6 : 1)) % 7;
            focus (*stops[static_cast<size_t> (next)]);
            if (next == 0) announceSelectedRow();
            return true;
        }
        if ((source == &list || list.isParentOf (source)) && navigateList (chord)) return true;
        if ((source == &list || list.isParentOf (source)) && chord.code == K::deleteKey && chord.mods == 0) { disableSelected(); return true; }
        if ((source == &list || list.isParentOf (source)) && chord.code == K::returnKey && chord.mods == 0) { beginCapture(); return true; }
        if (auto* button = dynamic_cast<juce::Button*> (source))
            if (chord.code == K::returnKey && chord.mods == 0) { button->triggerClick(); return true; }
        if ((source == &list || list.isParentOf (source)) && chord.code == K::spaceKey) return true;
        return chord.mods != 0; // Do not leak shortcut gestures to the host while editing.
    }
};
}
