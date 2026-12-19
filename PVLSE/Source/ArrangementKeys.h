#pragma once

// Included after the editor and Main definitions. Logical focus is necessary
// because the Arrangement and channel headers share one native component.
namespace arrangementKeys {

inline bool belongsTo(Component* child, const Component& area) {
    return child && (child == &area || area.isParentOf(child));
}

inline void showDetail(Main& app, bool clip, bool toggle) {
    if(toggle && app.visibleDetailHeight()>0 && app.detailMidi==clip)app.showDetail=false;
    else app.reopenDetail();
    app.detailMidi = clip;
    app.loopFocused = false;
    app.resized();
    if (!app.showDetail) {
        app.focus = Main::arrangement;
        app.timeline.grabKeyboardFocus();
    } else if (!clip) {
        app.focus = Main::device;
        app.pluginStrip.setWantsKeyboardFocus(true);
        app.pluginStrip.grabKeyboardFocus();
    } else if (app.audioClip()) {
        app.focus = Main::arrangement;
        app.clipEditor.setWantsKeyboardFocus(true);
        app.clipEditor.grabKeyboardFocus();
    } else {
        app.focus = Main::notes;
        app.piano.grabKeyboardFocus();
    }
}

inline void focusSearchResults(Browser& browser) {
    for (int row = 0; row < browser.tree.getNumRowsInTree(); ++row) {
        auto* item = dynamic_cast<Browser::Node*>(browser.tree.getItemOnRow(row));
        if (item && item->item) {
            item->setSelected(true, true);
            browser.tree.scrollToKeepItemVisible(item);
            browser.tree.grabKeyboardFocus();
            return;
        }
    }
}

inline bool browserItemKey(Main& app, Component* source, const KeyPress& key) {
    const auto mods = key.getModifiers().withoutMouseButtons();
    const bool enter = key.isKeyCode(KeyPress::returnKey);
    const bool preview = (enter && mods == ModifierKeys::shiftModifier) ||
                         (key.isKeyCode(KeyPress::rightKey) && !mods.isAnyModifierKeyDown());
    if (!preview && !(enter && !mods.isAnyModifierKeyDown())) return false;
    if (auto* tree = &app.browser.tree; belongsTo(source, *tree)) {
        auto* node = dynamic_cast<Browser::Node*>(tree->getSelectedItem(0));
        if (!preview || !node || !node->item || node->item->type != "file:audio") return false;
        app.previewFile(node->item->asset);
        return true;
    }
    if (auto* panel = app.rightLibrary.get(); panel && belongsTo(source, panel->tree)) {
        const auto paths = panel->selectedFiles();
        if (paths.isEmpty()) return false;
        const File file(paths[0]);
        if (preview) {
            if (Discovery::kindFor(file) != "audio") return false;
            app.previewFile(file);
        } else panel->fileDoubleClicked(file);
        return true;
    }
    return false;
}

inline bool viewKey(Main& app, const KeyPress& key) {
    auto mods = key.getModifiers().withoutMouseButtons();
    const auto code = key.getKeyCode();
    if (mods.isCtrlDown() && !mods.isAltDown()) {
        const bool plus = key.getTextCharacter() == '+' || code == '+' || code == KeyPress::numberPadAdd;
        const bool minus = key.getTextCharacter() == '-' || code == '-' || code == KeyPress::numberPadSubtract;
        if (plus || minus) {
            auto& desktop = Desktop::getInstance();
            const float current = desktop.getGlobalScaleFactor();
            desktop.setGlobalScaleFactor(jlimit(0.5f, 2.f, current + (plus ? 0.1f : -0.1f)));
            return true;
        }
    }
    if (mods == ModifierKeys::altModifier) {
        switch (code) {
            case '0':
                app.play.setWantsKeyboardFocus(true);
                app.play.grabKeyboardFocus();
                return true;
            case '2':
                app.focus = Main::arrangement;
                app.timeline.grabKeyboardFocus();
                return true;
            case '3': case '4':
                showDetail(app, code == '3', false);
                return true;
            case '5':
                app.showBrowser = true;
                app.resized();
                app.browser.tree.grabKeyboardFocus();
                return true;
        }
    }
    if (mods == (ModifierKeys::ctrlModifier | ModifierKeys::altModifier)) {
        if (code == '3' || code == '4') {
            showDetail(app, code == '3', true);
            return true;
        }
        switch (CharacterFunctions::toLowerCase(code)) {
            case 'o': app.showOverview = !app.showOverview; break;
            case 'r': {
                const double scroll = app.verticalPosition();
                app.showReturns = !app.showReturns;
                app.scrollVertical(scroll);
                break;
            }
            case 'i': app.showIO = !app.showIO; break;
            case 's':
                app.showSends = !app.showSends;
                if (!app.showSends && app.timeline.controlDrag == 3) {
                    app.timeline.controlDrag = 0;
                    app.timeline.sendTarget = nullptr;
                }
                break;
            default: return false;
        }
        app.resized();
        app.saveUI();
        return true;
    }
    if ((code == KeyPress::F12Key && !mods.isAnyModifierKeyDown()) ||
        (code == KeyPress::tabKey && mods == ModifierKeys::shiftModifier)) {
        showDetail(app, !app.detailMidi, false);
        return true;
    }
    return false;
}

inline bool trackKey(Main& app, const KeyPress& key) {
    const auto mods = key.getModifiers().withoutMouseButtons();
    const bool all = (CharacterFunctions::toLowerCase(key.getKeyCode()) == 'u') && mods == ModifierKeys::altModifier;
    if (!all && app.focus != Main::tracks) return false;
    const auto tracks = all ? app.tracksList() : app.selectedTrackObjects();
    if (tracks.isEmpty()) return false;
    const auto code = key.getKeyCode();
    const bool larger = key.getTextCharacter() == '+' || code == '+' || code == KeyPress::numberPadAdd;
    const bool smaller = key.getTextCharacter() == '-' || code == '-' || code == KeyPress::numberPadSubtract;
    if ((smaller || larger) && mods.isAltDown() && !mods.isCtrlDown()) {
        app.transaction();
        for (auto* track : tracks) {
            const int index = app.tracksList().indexOf(track);
            app.setTrackBaseHeight(index, app.trackBaseHeight(index) + (larger ? 16 : -16));
        }
        app.resized();
        return true;
    }
    const bool left = code == KeyPress::leftKey;
    const bool right = code == KeyPress::rightKey;
    const bool toggle = (CharacterFunctions::toLowerCase(key.getKeyCode()) == 'u') && (!mods.isAnyModifierKeyDown() || (app.computerMidi && mods == ModifierKeys::shiftModifier));
    if (!all && !toggle && !(!mods.isAnyModifierKeyDown() && (left || right || smaller)) && !(larger && !mods.isCtrlDown() && !mods.isAltDown())) return false;
    if (app.computerMidi && !mods.isAnyModifierKeyDown() && (CharacterFunctions::toLowerCase(key.getKeyCode()) == 'u')) return false;
    if (all) {
        const int current = app.trackIndex;
        if (isPositiveAndBelow(current, tracks.size())) app.foldRows(current, true);
        return true;
    }
    app.transaction();
    bool handled = false;
    for (auto* track : tracks) {
        if (bool(track->state["pvlseGroupBus"])) {
            const bool folded = toggle ? !bool(track->state["pvlseCollapsed"]) : (left || smaller);
            track->state.setProperty("pvlseCollapsed", folded, &app.edit->getUndoManager());
        } else {
            if (larger || smaller) continue; // +/- on ordinary tracks zoom time.
            const bool fold = toggle ? !app.rowFolded(*track) : left;
            track->state.setProperty("pvlseRowFolded", fold, &app.edit->getUndoManager());
        }
        handled = true;
    }
    if (handled) app.resized();
    return handled;
}

inline bool fadeKey(Main& app, bool clear) {
    if (app.focus != Main::arrangement || app.selected.isEmpty()) return false;
    if (!app.clipsEditable()) return true;
    if (!clear && app.selected.size() == 2 && app.crossfadeSelection()) return true;
    if (!clear && !app.selectionIsRange) return false;
    const auto from = TP(app.seconds(app.selA));
    const auto to = TP(app.seconds(app.selB));
    app.transaction();
    bool changed = false;
    for (auto clip : app.selected) {
        auto* wave = dynamic_cast<te::WaveAudioClip*>(clip.get());
        if (!wave) continue;
        const auto bounds = wave->getPosition();
        const bool fadeIn = from <= bounds.getStart() && to > bounds.getStart() && to < bounds.getEnd();
        const bool fadeOut = from > bounds.getStart() && from < bounds.getEnd() && to >= bounds.getEnd();
        if (!clear && !fadeIn && !fadeOut) continue;
        wave->setAutoCrossfade(false);
        if (clear || fadeIn) wave->setFadeIn(clear ? TD(0) : to - bounds.getStart());
        if (clear || fadeOut) wave->setFadeOut(clear ? TD(0) : bounds.getEnd() - from);
        changed = true;
    }
    if (changed) app.refreshEditing();
    return changed;
}

inline bool letterCommand(const KeyPress& key, bool keyboard) {
    const auto mods = key.getModifiers().withoutMouseButtons();
    return !mods.isAnyModifierKeyDown() || (keyboard && mods == ModifierKeys::shiftModifier);
}

}
