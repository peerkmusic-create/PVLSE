// Windows note-editor commands. The global dispatcher calls this only in note focus.
double Piano::insertBeat(const te::MidiClip& clip) const {
    if (clip.isLooping() && loopEndCursorClip==clip.itemID && loopEndCursorMarker
        && std::abs(app.marker-*loopEndCursorMarker)<1.e-8)
        return (clip.getLoopStartBeats()+clip.getLoopLengthBeats()).inBeats();
    return sourceBeatAt(clip, TP(app.seconds(app.marker)));
}

void Piano::moveInsertMarker(te::MidiClip& clip, double beat) {
    const double first = clip.isLooping() ? clip.getLoopStartBeats().inBeats() : clip.getContentBeatAtTime(clip.getPosition().getStart()).inBeats();
    const double last = clip.isLooping() ? first + clip.getLoopLengthBeats().inBeats() : clip.getContentBeatAtTime(clip.getPosition().getEnd()).inBeats();
    beat = jlimit(first, last, beat);
    app.marker = app.beats(timeAtSourceBeat(clip, beat, TP(app.seconds(app.marker))));
    loopEndCursorMarker.reset();
    if (clip.isLooping() && std::abs(beat-last)<1.e-8) {
        loopEndCursorClip=clip.itemID; loopEndCursorMarker=app.marker;
    }
    if (beat < viewStart) viewStart = jmax(0., beat);
    if (beat > viewStart + viewBeats) viewStart = jmax(0., beat - viewBeats * .9);
    repaint();
}

void Piano::selectByArrow(bool forward, bool samePitch, bool extend) {
    auto& clip = *app.midiClip();
    auto& seq = clip.getSequence();
    auto* anchor = selection.isEmpty() ? nullptr : seq.getNoteFor(selection.getLast());
    auto notes = seq.getNotes();
    if (notes.isEmpty()) return;
    std::stable_sort(notes.begin(), notes.end(), [](const auto* a, const auto* b) {
        if (a->getStartBeat() == b->getStartBeat()) return a->getNoteNumber() < b->getNoteNumber();
        return a->getStartBeat() < b->getStartBeat();
    });
    te::MidiNote* target = nullptr;
    if (anchor) {
        for (int i = notes.indexOf(anchor) + (forward ? 1 : -1); isPositiveAndBelow(i, notes.size()); i += forward ? 1 : -1) {
            if (!samePitch || notes[i]->getNoteNumber() == anchor->getNoteNumber()) { target = notes[i]; break; }
        }
    } else {
        const double cursor = insertBeat(clip);
        double distance = std::numeric_limits<double>::max();
        for (auto* n : notes) {
            const double gap = std::abs(n->getStartBeat().inBeats() - cursor);
            if (gap < distance) { target = n; distance = gap; }
        }
    }
    if (!target) return;
    if (!extend) selection.clear();
    selection.addIfNotAlreadyThere(target->state);
    rangeAnchor.reset(); timeRangeFocused = false;
    moveInsertMarker(clip, target->getStartBeat().inBeats());
    if (!setting("pvlseFold") && !setting("pvlseScaleOnly")) {
        const int pitch = target->getNoteNumber();
        if (pitch < baseNote || pitch >= baseNote + rows) baseNote = jlimit(0,128-rows,pitch-rows/2);
    }
    auditionSelection(clip);
    repaint();
}

void Piano::chopNotes(int direction, bool powersOfTwo) {
    auto* clip=app.midiClip();
    if (!clip || !app.clipsEditable() || selection.isEmpty()) return;
    auto& seq=clip->getSequence();
    const double grid=app.noteGrid.quantum(pixels());
    if (!direction) {
        chopSources.clear(); chopPieces.clear(); chopCounts.clear();
        for (auto state:selection) if (auto* note=seq.getNoteFor(state)) {
            chopSources.add(state.createCopy()); chopPieces.add(state);
            const double start=note->getStartBeat().inBeats(), end=note->getEndBeat().inBeats();
            chopCounts.add(jlimit(1,32769,int(std::min(32769.,std::ceil(end/grid-1.e-8)-std::floor(start/grid+1.e-8)))));
        }
    }
    if (chopSources.isEmpty()) return;
    Array<int> counts=chopCounts;
    int64_t total=0;
    for (int i=0;i<counts.size();++i) {
        const int before=counts[i];
        if (direction) counts.set(i, jmax(1,powersOfTwo ? (direction>0 ? before*2 : before/2) : before+direction));
        const double length=double(chopSources[i][te::IDs::l]);
        if (direction) counts.set(i, jmin(counts[i],jmax(1,int(std::min(32769.,std::floor(length/GridSettings::minimum))))));
        total+=counts[i];
    }
    if (total>32768) { app.setStatus(String::fromUTF8("La selección supera 32 768 fragmentos. Amplía la rejilla para dividirla.")); return; }
    if (direction && counts==chopCounts) return;
    auto& undo=app.edit->getUndoManager();
    for (auto state:chopPieces) if (auto* n=seq.getNoteFor(state)) seq.removeNote(*n,&undo);
    active=nullptr; selection.clear(); chopPieces.clear(); chopCounts=counts;
    for (int i=0;i<chopSources.size();++i) {
        const te::MidiNote original(chopSources[i]);
        const double start=original.getStartBeat().inBeats(), length=original.getLengthBeats().inBeats();
        const double firstGrid=std::floor(start/grid+1.e-8)*grid;
        double from=0;
        for(int part=1;part<=counts[i];++part){
            double to=part==counts[i] ? length : direction ? length*part/counts[i] : firstGrid+part*grid-start;
            if(to>from) {
                auto* n=seq.addNote(te::MidiNote(pianoNoteEdits::slice(original,from,to)),&undo);
                selection.add(n->state); chopPieces.add(n->state);
            }
            from=to;
        }
    }
    pauseFollowForEdit(); repaint(); app.timeline.repaint();
}

bool Piano::handleNoteKey(const KeyPress& key) {
    auto* clip = app.midiClip();
    if (!clip) return false;
    auto& seq = clip->getSequence();
    const auto mods = key.getModifiers();
    const bool ctrl = mods.isCtrlDown(), shift = mods.isShiftDown(), alt = mods.isAltDown();
    const int code = key.getKeyCode();
    const auto ch = CharacterFunctions::toLowerCase((juce_wchar)code);
    const bool horizontal = code == KeyPress::leftKey || code == KeyPress::rightKey;
    const bool vertical = code == KeyPress::upKey || code == KeyPress::downKey;
    const bool forward = code == KeyPress::rightKey || code == KeyPress::upKey;
    if (!chopSources.isEmpty()) {
        if (ctrl && !alt && vertical && rangeClipID==clip->itemID && selection==chopPieces) {
            chopNotes(forward ? 1 : -1,shift); return true;
        }
        chopSources.clear();
    }
    if (rangeClipID != clip->itemID) { rangeAnchor.reset(); timeRangeFocused = false; rangeClipID = clip->itemID; }
    auto clearRange = [&] { rangeAnchor.reset(); timeRangeFocused = false; };
    if (!alt && (code == KeyPress::pageUpKey || code == KeyPress::pageDownKey)) {
        const int direction = code == KeyPress::pageUpKey ? 1 : -1;
        if (ctrl && !shift) viewStart = jmax(0.,viewStart-direction*viewBeats);
        else if (!ctrl) baseNote = jlimit(0,128-rows,baseNote+direction*(shift?1:12));
        else return false;
        updatePitches(); repaint(); return true;
    }
    if (!ctrl && !shift && !alt && ch == 'k' && !app.computerMidi) {
        setSetting("pvlseHideScaleHighlight",!setting("pvlseHideScaleHighlight")); return true;
    }
    if (!selection.isEmpty() && !ctrl && !shift && !alt) {
        const int digit = code >= '0' && code <= '9' ? code - '0' :
                          code >= KeyPress::numberPad0 && code <= KeyPress::numberPad9 ? code-KeyPress::numberPad0 : -1;
        if (digit >= 0 && (digit != 0 || velocityLaneFocused || velocityDigits.isNotEmpty() || code == KeyPress::numberPad0)) {
            if (velocityDigits.length() == 3) velocityDigits.clear();
            velocityDigits += String(digit); repaint(); return true;
        }
        if (velocityDigits.isNotEmpty()) {
            if (code == KeyPress::escapeKey) { velocityDigits.clear(); repaint(); return true; }
            if (code == KeyPress::backspaceKey) {velocityDigits=velocityDigits.dropLastCharacters(1); repaint(); return true;}
            if (code == KeyPress::returnKey && app.clipsEditable()) {
                app.transaction();
                for(auto state:selection)if(auto* n=seq.getNoteFor(state)) {
                    if (velocityLaneFocused) setLaneValue(*n, velocityDigits.getIntValue(), &app.edit->getUndoManager());
                    else n->setVelocity(jlimit(0,127,velocityDigits.getIntValue()),&app.edit->getUndoManager());
                }
                pointerVelocity = -1;
                velocityDigits.clear(); repaint(); app.timeline.repaint(); return true;
            }
        }
    }
    velocityDigits.clear();
    if (!ctrl && !shift && !alt && code == KeyPress::escapeKey) {
        selection.clear(); active = nullptr; clearRange(); velocityLaneFocused = false; repaint(); return true;
    }
    if (!ctrl && !shift && !alt && (code == KeyPress::homeKey || code == KeyPress::endKey)) {
        selection.clear(); clearRange(); velocityLaneFocused = false;
        const auto target = code == KeyPress::homeKey ? clip->getPosition().getStart() : clip->getPosition().getEnd();
        app.marker = app.beats(target);
        moveInsertMarker(*clip, sourceBeatAt(*clip,target));
        app.marker = app.beats(target);
        return true;
    }
    if (!ctrl && !shift && !alt && code == KeyPress::returnKey && rangeAnchor) {
        timeRangeFocused = !timeRangeFocused; repaint(); return true;
    }
    if (ctrl && !alt && ch == 'a') {
        Array<ValueTree> result;
        for (auto* n : seq.getNotes()) if (!shift || !selection.contains(n->state)) result.add(n->state);
        selection.swapWith(result); clearRange(); repaint(); return true;
    }
    if (!ctrl && !alt && !shift && ch == '0') {
        if (selection.isEmpty() || !app.clipsEditable()) return true;
        bool mute = false;
        for (auto state : selection) if (auto* n = seq.getNoteFor(state)) mute |= !n->isMute();
        app.transaction();
        for (auto state : selection) if (auto* n = seq.getNoteFor(state)) n->setMute(mute, &app.edit->getUndoManager());
        repaint(); app.timeline.repaint(); return true;
    }
    if (ctrl && alt && !shift && ch == 'j') {
        if (selection.isEmpty() || !app.clipsEditable()) return true;
        double first = std::numeric_limits<double>::max(), last = 0;
        for (auto state : selection) if (auto* n = seq.getNoteFor(state)) {
            first = jmin(first,n->getStartBeat().inBeats()); last = jmax(last,n->getEndBeat().inBeats());
        }
        if (timeRangeFocused && rangeAnchor) { first = jmin(*rangeAnchor, insertBeat(*clip)); last = jmax(*rangeAnchor, insertBeat(*clip)); }
        if (last > first) {
            app.transaction();
            for (auto state : selection) if (auto* n = seq.getNoteFor(state)) n->setStartAndLength(BP(first),BD(last-first),&app.edit->getUndoManager());
        }
        repaint(); app.timeline.repaint(); return true;
    }
    if (ctrl && !alt && !shift && ch == 'e' && (selection.isEmpty() || timeRangeFocused)) {
        if (!app.clipsEditable()) return true;
        auto cursor = insertBeat(*clip);
        double cuts[]{cursor, cursor};
        if (timeRangeFocused && rangeAnchor) { cuts[0] = jmin(cursor, *rangeAnchor); cuts[1] = jmax(cursor,*rangeAnchor); }
        auto& undo = app.edit->getUndoManager(); app.transaction();
        for (double cut : cuts) {
            const auto existing = seq.getNotes();
            for (auto* n : existing) {
                double first = n->getStartBeat().inBeats(), end = n->getEndBeat().inBeats();
                if (cut-first < GridSettings::minimum || end-cut < GridSettings::minimum) continue;
                auto left = pianoNoteEdits::slice(*n, 0, cut-first);
                seq.addNote(te::MidiNote(pianoNoteEdits::slice(*n, cut-first, end-first)), &undo);
                n->state.copyPropertiesAndChildrenFrom(left, &undo);
            }
        }
        repaint(); app.timeline.repaint(); return true;
    }
    if (!horizontal && !vertical) return false;
    const bool chanceMarker = chanceLane && velocityLaneFocused && !selection.isEmpty();
    if (vertical && chanceMarker && !ctrl && !alt) {
        if (!app.clipsEditable()) return true;
        app.transaction();
        for (auto state : selection)
            if (auto* n = seq.getNoteFor(state))
                setLaneValue(*n, laneValue(*n) + (forward ? 1 : -1) * (shift ? 1 : 10), &app.edit->getUndoManager());
        pointerVelocity = -1;
        repaint(); app.timeline.repaint();
        return true;
    }
    if (ctrl && vertical && !selection.isEmpty()) {
        if (!app.clipsEditable()) return true;
        auto& undo = app.edit->getUndoManager();
        app.transaction();
        const int direction = forward ? 1 : -1;
        for (auto state : selection) if (auto* n = seq.getNoteFor(state)) {
            if (alt || chanceMarker) {
                int chance = state.getProperty("pvlseNoteChance", 100);
                state.setProperty("pvlseNoteChance", jlimit(0, 100, chance + direction*(shift ? 1 : 10)), &undo);
            } else if (shift && !velocityLaneFocused) {
                int deviation = state.getProperty("pvlseVelocityDeviation", 0);
                state.setProperty("pvlseVelocityDeviation", jlimit(-127,127,deviation + direction), &undo);
            } else n->setVelocity(jlimit(0,127,n->getVelocity() + direction*(shift ? 1 : 10)), &undo);
        }
        auto last = selection.getLast();
        if (auto* n = seq.getNoteFor(last)) {
            pointerVelocity = -1;
            if (alt || chanceMarker) app.setStatus("Probabilidad " + last.getProperty("pvlseNoteChance", 100).toString() + "%");
            else if (shift && !velocityLaneFocused) app.setStatus(String::fromUTF8("Desviación de velocidad ") + last.getProperty("pvlseVelocityDeviation", 0).toString());
            else app.setStatus("Velocidad " + String(n->getVelocity()));
        }
        repaint(); app.timeline.repaint(); return true;
    }
    if (ctrl && alt) return false;
    if (alt && vertical) { selectByArrow(forward,false,shift); return true; }
    if (ctrl && vertical && !velocityLaneFocused) { selectByArrow(forward,false,shift); return true; }
    if (ctrl && horizontal && !selection.isEmpty() && !timeRangeFocused) { selectByArrow(forward,true,shift); return true; }
    const bool snapped = app.noteGrid.snap && !alt;
    const double grid = app.noteGrid.quantum(pixels());
    const double increment = (forward ? 1. : -1.) * (snapped ? grid : 1. / pixels());
    if (horizontal && (selection.isEmpty() || timeRangeFocused)) {
        const double cursor = insertBeat(*clip);
        double next = cursor + increment;
        if (ctrl || (alt && shift)) {
            next = clip->isLooping() ? clip->getLoopStartBeats().inBeats() + (forward ? clip->getLoopLengthBeats().inBeats() : 0.)
                                     : clip->getContentBeatAtTime(forward ? clip->getPosition().getEnd() : clip->getPosition().getStart()).inBeats();
            for (auto* n : seq.getNotes()) for (double b : {n->getStartBeat().inBeats(),n->getEndBeat().inBeats()})
                if ((forward && b > cursor+1.e-8 && b < next) || (!forward && b < cursor-1.e-8 && b > next)) next = b;
        } else if (snapped) next = (forward ? std::floor(cursor/grid+1.e-8)+1 : std::ceil(cursor/grid-1.e-8)-1)*grid;
        if (shift && !rangeAnchor) rangeAnchor = cursor;
        if (!shift && timeRangeFocused && rangeAnchor) next = forward ? jmax(cursor,*rangeAnchor) : jmin(cursor,*rangeAnchor);
        moveInsertMarker(*clip,next); selection.clear();
        if (shift) {
            timeRangeFocused = true;
            auto from = jmin(*rangeAnchor,insertBeat(*clip)), to = jmax(*rangeAnchor,insertBeat(*clip));
            for (auto* n : seq.getNotes()) if (n->getStartBeat().inBeats() >= from && n->getEndBeat().inBeats() <= to) selection.add(n->state);
        } else clearRange();
        return true;
    }
    if (selection.isEmpty() || !app.clipsEditable()) return true;
    clearRange(); pauseFollowForEdit(); auto& undo = app.edit->getUndoManager(); app.transaction();
    int pitchStep = (forward ? 1 : -1) * (shift ? 12 : 1);
    double move = increment;
    if (horizontal && snapped) {
        double anchor = std::numeric_limits<double>::max();
        for (auto state : selection) if (auto* n = seq.getNoteFor(state))
            anchor = jmin(anchor, (shift ? n->getEndBeat() : n->getStartBeat()).inBeats());
        if (anchor < std::numeric_limits<double>::max())
            move = (forward ? std::floor(anchor/grid+1.e-8)+1 : std::ceil(anchor/grid-1.e-8)-1)*grid - anchor;
    }
    for (auto state : selection) if (auto* n = seq.getNoteFor(state)) {
        pitchStep = jlimit(-n->getNoteNumber(),127-n->getNoteNumber(),pitchStep);
        move = jmax(move,shift ? GridSettings::minimum-n->getLengthBeats().inBeats() : -n->getStartBeat().inBeats());
    }
    for (auto state : selection) if (auto* n = seq.getNoteFor(state)) {
        if (horizontal && shift) n->setStartAndLength(n->getStartBeat(),BD(n->getLengthBeats().inBeats()+move),&undo);
        else if (horizontal) n->setStartAndLength(BP(n->getStartBeat().inBeats()+move),n->getLengthBeats(),&undo);
        else {
            int pitch = n->getNoteNumber()+pitchStep;
            if (!shift && (setting("pvlseScaleOnly") || setting("pvlseSnapScale"))) {
                while (pitch > 0 && pitch < 127 && !music_tables::inScale(pitch,scaleKey(),scaleType())) pitch += forward ? 1 : -1;
                if (!music_tables::inScale(pitch,scaleKey(),scaleType())) pitch = n->getNoteNumber();
            }
            n->setNoteNumber(pitch,&undo);
        }
    }
    finishOverlaps(*clip);
    if (vertical) { updatePitches(); auditionSelection(*clip); }
    repaint(); app.timeline.repaint(); return true;
}
