static int noteEdge(Rectangle<float> bounds, float x) {
    // Leave the middle of even a narrow note available for moving it.
    const auto handle = jmin(5.f, bounds.getWidth() * .24f);
    if (x < bounds.getX() + handle) return -1;
    if (x >= bounds.getRight() - handle) return 1;
    return 0;
}

double Piano::pointerBeat(float x, bool invert) const {
    double raw = jmax(0., viewStart + (x - 56.) / pixels());
    auto q = app.noteGrid.quantum(pixels());
    return app.noteGrid.snap != invert ? std::floor(raw / q + 1.e-9) * q : raw;
}

int Piano::pointerPitch(float y) const {
    int p = pitchAt(y);
    return setting("pvlseSnapScale") ? music_tables::snapToScale(p, scaleKey(), scaleType()) : p;
}

double Piano::gesturePosition(double initial, double delta, bool invert) {
    auto target = initial + delta;
    if (app.noteGrid.snap == invert) return target;
    auto q = app.noteGrid.quantum(pixels());
    if (!snapEngaged) {
        const double cell = initial / q;
        if (std::abs(cell - std::round(cell)) < 1.e-7 ||
            target <= std::floor(cell) * q || target >= std::ceil(cell) * q)
            snapEngaged = true;
    }
    return snapEngaged ? std::round(target / q) * q : target;
}

te::MidiNote* Piano::hit(Point<float> point) {
    auto* clip = app.midiClip();
    if (!clip || point.x < 56 || point.y < 50 || point.y >= velocityTop()) return nullptr;
    auto notes = clip->getSequence().getNotes();
    for (int i = notes.size(); --i >= 0;) {
        if (pitchRow(notes[i]->getNoteNumber()) >= 0 && noteBounds(*this, *notes[i]).contains(point))
            return notes[i];
    }
    return nullptr;
}

void Piano::mouseMove(const MouseEvent& e) {
    if(!app.flLayout)repaint(0,51,56,jmax(0,velocityTop()-51));
    if(!app.flLayout&&e.y>=39&&e.y<50&&selection.isEmpty()&&!timeRangeFocused)if(auto* cl=app.midiClip();cl&&cl->isLooping()){
        auto r=clipViewRange(*cl);double x=56+(r.getStart()-viewStart)*pixels(),end=x+r.getLength()*pixels();
        if(e.x>=x-7&&e.x<=end+7){setMouseCursor(std::abs(e.x-x)<=7||std::abs(e.x-end)<=7?MouseCursor::LeftRightResizeCursor:MouseCursor::DraggingHandCursor);return;}
    }
    if(!app.flLayout&&app.livePiano->tab){setMouseCursor(MouseCursor::CrosshairCursor);return;}
    if (auto* clip = app.midiClip()) {
        auto handle = stretchAt(*clip, e.position);
        int next = handle == StretchHandle::interior ? e.x : -1;
        if (next != stretchHover) { stretchHover = next; repaint(55,40,getWidth()-55,10); }
        if (handle != StretchHandle::none) { setMouseCursor(MouseCursor::LeftRightResizeCursor); return; }
    }
    auto* note = hit(e.position);
    bool edge = note && !app.draw && noteEdge(noteBounds(*this, *note), e.position.x) != 0;
    setMouseCursor(edge ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
}

void Piano::beginNoteDrag(te::MidiClip& clip, te::MidiNote& note, int edge) {
    dragOrigins.clear();
    for (const auto& state : selection)
        if (auto* item = clip.getSequence().getNoteFor(state))
            dragOrigins.push_back({state, item->getStartBeat().inBeats(), item->getLengthBeats().inBeats(),
                                   item->getNoteNumber(), item->getVelocity()});
    gestureNote = note.state;
    active = &note;
    startBeat = note.getStartBeat().inBeats();
    length = note.getLengthBeats().inBeats();
    pitch = note.getNoteNumber();
    startVelocity = note.getVelocity();
    resizeNote = edge;
}

void Piano::duplicateDragNotes(te::MidiClip& clip) {
    auto& seq = clip.getSequence();
    auto* undo = &app.edit->getUndoManager();
    Array<ValueTree> copies;
    for (auto& origin : dragOrigins) {
        auto* original = seq.getNoteFor(origin.state);
        if (!original) continue;
        auto* copy = seq.addNote(*original, undo);
        original->setStartAndLength(BP(origin.beat), BD(origin.duration), undo);
        original->setNoteNumber(origin.pitch, undo);
        if (origin.state == gestureNote) {
            active = copy;
            gestureNote = copy->state;
        }
        origin.state = copy->state;
        copies.add(copy->state);
    }
    selection.swapWith(copies);
    copiedDrag = true;
}

// The destination wins over an existing note of the same pitch, at mouse-up only.
// Dragging over a note on the way somewhere else must never modify it.
void Piano::finishOverlaps(te::MidiClip& clip) {
    auto& seq = clip.getSequence();
    auto* undo = &app.edit->getUndoManager();
    if (selection.isEmpty()) return;
    std::array<std::vector<std::pair<double,double>>,128> ranges;
    std::vector<te::MidiNote*> remaining;
    for (auto* note : seq.getNotes()) {
        if (!selection.contains(note->state)) { remaining.push_back(note); continue; }
        auto& lane = ranges[note->getNoteNumber()];
        const double start = note->getStartBeat().inBeats(), end = note->getEndBeat().inBeats();
        if (!lane.empty() && lane.back().second >= start - 1.e-8)
            lane.back().second = jmax(lane.back().second, end);
        else lane.emplace_back(start, end);
    }
    for (auto* note : remaining) {
        const double start = note->getStartBeat().inBeats(), end = note->getEndBeat().inBeats();
        const auto& lane = ranges[note->getNoteNumber()];
        const auto range = std::lower_bound(lane.begin(), lane.end(), start,
            [](const auto& interval, double beat) {return interval.second <= beat + 1.e-8;});
        if (range == lane.end() || range->first >= end - 1.e-8) continue;
        if (start >= range->first - 1.e-8) seq.removeNote(*note, undo);
        else note->setStartAndLength(BP(start), BD(range->first - start), undo);
    }
}

void Piano::drawNotesTo(te::MidiClip& clip, Point<float> point, bool lockPitch, bool first) {
    auto& seq = clip.getSequence();
    auto* undo = &app.edit->getUndoManager();
    const double beat = jmax(0., viewStart + (point.x - 56.) / pixels());
    const int cell = jmax(0, int(std::floor((beat - drawOffset) / drawStep + 1.e-8)));
    const int targetPitch = lockPitch ? drawFirstPitch : pointerPitch(point.y);
    // Interpolate coalesced events, including vertical strokes within a single step.
    const int row0 = pitchRow(drawLastPitch), row1 = pitchRow(targetPitch);
    const int count = first ? 1 : jmax(std::abs(cell - drawLastCell), std::abs(row1 - row0));
    if (count < 1) return;
    // At extreme zoom a single screen pixel can represent thousands of musical
    // subdivisions. Resolve at most one position per screen pixel in that case.
    const int events = jmin(count, jmax(1, getWidth() + getHeight()));
    int previousCell = drawLastCell, previousPitch = drawLastPitch;
    te::MidiNote* lastAdded = nullptr;
    for (int i = 1; i <= events; ++i) {
        const double progress = double(i) / events;
        const int nextCell = roundToInt(drawLastCell + (cell - drawLastCell) * progress);
        int nextPitch = targetPitch;
        if (!lockPitch && row0 >= 0 && row1 >= 0)
            nextPitch = pointerPitch(51.f + (roundToInt(row0 + (row1 - row0) * progress) + .5f) * noteHeight());
        if (!first && nextCell == previousCell && nextPitch == previousPitch) continue;
        // Move back toward the start of a pitch-locked stroke: retract the
        // departing step, preserving the step currently beneath the pointer.
        if (lockPitch && !first && std::abs(nextCell - drawOriginCell) < std::abs(previousCell - drawOriginCell)) {
            for (auto it = drawnSteps.begin(); it != drawnSteps.end();) {
                if (it->cell == previousCell) {
                    if (auto* note = seq.getNoteFor(it->state)) {
                        if (note == lastAdded) lastAdded = nullptr;
                        selection.removeFirstMatchingValue(it->state);
                        seq.removeNote(*note, undo);
                    }
                    it = drawnSteps.erase(it);
                } else ++it;
            }
        } else {
            const double start = drawOffset + nextCell * drawStep;
            const double probe = first ? beat : start + 1.e-8;
            te::MidiNote* existing = nullptr;
            for (auto* item : seq.getNotes()) {
                if (item->getStartBeat().inBeats() > probe + 1.e-8) break;
                if (item->getNoteNumber() == nextPitch && item->getEndBeat().inBeats() > probe + 1.e-8)
                    existing = item;
            }
            if (existing) {
                if (!lockPitch || first || !selection.contains(existing->state)) {
                    if (existing == lastAdded) lastAdded = nullptr;
                    selection.removeFirstMatchingValue(existing->state);
                    seq.removeNote(*existing, undo);
                }
            } else {
                lastAdded = seq.addNote(nextPitch, BP(start), BD(drawStep), lastVelocity, 0, undo);
                selection.add(lastAdded->state);
                if (lockPitch) drawnSteps.push_back({nextCell, lastAdded->state});
            }
        }
        previousCell = nextCell;
        previousPitch = nextPitch;
    }
    drawLastCell = cell;
    drawLastPitch = targetPitch;
    if (lastAdded) {
        audition(lastAdded->getNoteNumber(), lastAdded->getVelocity());
        auditionTicks = 6;
    }
}

void Piano::drawVelocityTo(te::MidiClip& clip, Point<float> point) {
    const double q = app.noteGrid.quantum(pixels());
    const double from = std::floor(pointerBeat(jmin(lastStroke.x, point.x), false) / q) * q;
    const double to = (1 + std::floor(pointerBeat(jmax(lastStroke.x, point.x), false) / q)) * q;
    for (auto* n : clip.getSequence().getNotes()) {
        auto start = n->getStartBeat().inBeats();
        if (start >= to - 1.e-8) break;
        if (start < from - 1.e-8 || (!selection.isEmpty() && !selection.contains(n->state))) continue;
        float x = 56.f + float((start - viewStart) * pixels());
        float f = point.x == lastStroke.x ? 1.f : jlimit(0.f, 1.f, (x - lastStroke.x) / (point.x - lastStroke.x));
        auto y = lastStroke.y + f * (point.y - lastStroke.y);
        pointerVelocity = jlimit(laneMin(), laneMax(), roundToInt((velocityBottom() - 6 - y) * laneMax() / 48.f));
        setLaneValue(*n, pointerVelocity, &app.edit->getUndoManager());
        if (!chanceLane) lastVelocity = pointerVelocity;
    }
    lastStroke = point;
}

void Piano::splitNotesTo(te::MidiClip& clip, Point<float> point, bool snap) {
    auto& seq = clip.getSequence();
    auto* undo = &app.edit->getUndoManager();
    const float top = jmin(lastStroke.y, point.y), bottom = jmax(lastStroke.y, point.y);
    // Gather candidates before splitting: neither half should be cut again on
    // this stroke, even when the pointer rapidly crosses several key tracks.
    for (auto* note : seq.getNotes()) {
        auto row = pitchRow(note->getNoteNumber());
        if (row < 0) continue;
        auto area = noteBounds(*this, *note);
        if (top >= area.getBottom() || bottom < area.getY()) continue;
        bool seen = std::any_of(strokeCuts.begin(), strokeCuts.end(), [&](const CutSource& cut) {
            return cut.left == note->state || cut.right == note->state;
        });
        if (!seen && area.getRight() > jmin(point.x, lastStroke.x) && area.getX() < jmax(point.x, lastStroke.x) + 1.f)
            strokeCuts.push_back({note->state, {}, note->state.createCopy()});
    }
    for (auto& cut : strokeCuts) {
        if (!seq.getNoteFor(cut.left)) continue;
        te::MidiNote source(cut.original);
        auto bounds = noteBounds(*this, source);
        if (bottom < bounds.getY() || top >= bounds.getBottom()) continue;
        const float y = jlimit(top, bottom, bounds.getCentreY());
        const float f = top == bottom || bounds.contains(point) ? 1.f : (y - lastStroke.y) / (point.y - lastStroke.y);
        const float x = lastStroke.x + f * (point.x - lastStroke.x);
        double beat = viewStart + (x - 56.) / pixels();
        double q = app.noteGrid.quantum(pixels());
        if (snap) beat = std::round(beat / q) * q;
        double offset = beat - source.getStartBeat().inBeats(), duration = source.getLengthBeats().inBeats();
        if (offset < GridSettings::minimum || duration - offset < GridSettings::minimum) continue;
        if (auto* left = seq.getNoteFor(cut.left); cut.right.isValid() && left && std::abs(left->getLengthBeats().inBeats() - offset) < 1.e-8) continue;
        auto left = pianoNoteEdits::slice(source, 0., offset);
        auto right = pianoNoteEdits::slice(source, offset, duration);
        cut.left.copyPropertiesAndChildrenFrom(left, undo);
        if (cut.right.isValid()) cut.right.copyPropertiesAndChildrenFrom(right, undo);
        else {
            te::MidiNote part(right);
            cut.right = seq.addNote(part, undo)->state;
            if (selection.contains(cut.left)) selection.addIfNotAlreadyThere(cut.right);
        }
    }
    lastStroke = point;
}

void Piano::mouseDown(const MouseEvent& e) {
    auto& a = app;
    grabKeyboardFocus();
    a.focus = Main::notes;
    down = e.position;
    stretching = StretchHandle::none; stretchPoints.clear();
    velocityDigits.clear();
    pointerVelocity = -1; lastVelocityMotion = 0;
    active = nullptr;
    gestureNote = {};
    dragOrigins.clear();
    drawnSteps.clear();
    strokeCuts.clear();
    splitStroke = false;
    marqueeBase.clear();
    copiedDrag = movedNotes = createdNote = snapEngaged = altVelocity = false;
    drawing = paintingVelocity = marquee = velocityDrag = false;
    navigationDrag = resizeNote = 0;
    navStart = viewStart; navBeats = viewBeats; navBase = baseNote; navRows = rows;
    auto* c = a.midiClip();
    if(!a.flLayout&&a.livePiano->hitHeader(e))return;
    if (a.flLayout&&e.y < 30) {
        int w=getWidth(),left=w>=600?442:w>=485?331:222;
        if(e.x>=left){
            if(e.x>=w-125)a.gridMenu(true);
            else if(e.x>=w-182&&w-left>=190)setSetting("pvlseFold",!setting("pvlseFold"));
            else if(e.x>=w-257&&w-left>=280)setSetting("pvlseScaleOnly",!setting("pvlseScaleOnly"));
            else if(w>820)showLayerMenu();
        }
        return;
    }
    if (!c) return;
    updatePitches();
    auto* n = hit(e.position);
    if (!n && !a.draw && e.mods.withoutMouseButtons()==ModifierKeys() && e.mods.isLeftButtonDown()
        && !KeyPress::isKeyCurrentlyDown('E') && focusLayerAt(e.position)) return;
    if (e.mods.isPopupMenu()) {
        if (n && !selection.contains(n->state)) { selection.clear(); selection.add(n->state); }
        if(a.flLayout)a.pianoMenu();else a.livePiano->menu();
        return;
    }
    if (!e.mods.isCtrlDown() && e.y < 50 && beginStretch(*c, e.position)) return;
    if (e.y < 50 || (e.mods.isCtrlDown() && e.mods.isAltDown())) {
        navigationDrag = e.y < 50 ? 1 : 3;
        return;
    }
    if (e.x < 56) {
        if (e.y >= velocityTop()) return;
        navigationDrag = 2;
        int target = pitchAt(e.position.y);
        audition(target, lastVelocity);
        if (e.mods.isShiftDown()) {
            bool remove = true;
            for (auto* note : c->getSequence().getNotes())
                if (note->getNoteNumber() == target && !selection.contains(note->state)) remove = false;
            for (auto* note : c->getSequence().getNotes()) if (note->getNoteNumber() == target) {
                if (remove) selection.removeFirstMatchingValue(note->state);
                else selection.addIfNotAlreadyThere(note->state);
            }
            repaint();
        }
        return;
    }
    rangeAnchor.reset(); timeRangeFocused = false; rangeClipID = c->itemID;
    velocityLaneFocused = e.y >= velocityTop();
    if (velocityLaneFocused) {
        if (a.draw && a.clipsEditable()) {
            a.transaction(); pauseFollowForEdit();
            paintingVelocity = true;
            lastStroke = e.position;
            drawVelocityTo(*c, e.position);
            repaint(); a.timeline.repaint();
            return;
        }
        float nearest = 10.f;
        for (auto* candidate : c->getSequence().getNotes()) {
            Point<float> marker { 56.f + float((candidate->getStartBeat().inBeats() - viewStart) * pixels()),
                                  laneY(*candidate) };
            float distance = marker.getDistanceFrom(e.position);
            if (distance < nearest) { nearest = distance; n = candidate; }
        }
        if (!n) { if (!e.mods.isShiftDown()) selection.clear(); repaint(); return; }
    }
    if (!velocityLaneFocused && KeyPress::isKeyCurrentlyDown('E') && a.clipsEditable()) {
        a.transaction(); pauseFollowForEdit();
        splitStroke = true;
        lastStroke = e.position;
        splitNotesTo(*c, e.position, e.mods.isCtrlDown());
        repaint(); a.timeline.repaint(); return;
    }
    if (a.draw && !velocityLaneFocused) {
        if (!a.clipsEditable()) return;
        a.transaction(); pauseFollowForEdit();
        selection.clear();
        drawing = true;
        drawStep = a.noteGrid.quantum(pixels());
        auto beat = pointerBeat(e.position.x, false);
        drawOffset = a.noteGrid.snap ? 0. : beat - std::floor(beat / drawStep) * drawStep;
        drawOriginCell = drawLastCell = int(std::floor((beat - drawOffset) / drawStep + 1.e-8));
        drawFirstPitch = drawLastPitch = pointerPitch(e.position.y);
        drawNotesTo(*c, e.position, setting("pvlseLockDrawPitch") != e.mods.isAltDown(), true);
        repaint(); a.timeline.repaint(); return;
    }
    if (n) {
        if (e.mods.isShiftDown() && selection.contains(n->state)) {
            selection.removeFirstMatchingValue(n->state); repaint(); return;
        }
        if (!e.mods.isShiftDown() && !selection.contains(n->state)) selection.clear();
        selection.addIfNotAlreadyThere(n->state);
        a.transaction();
        velocityDrag = velocityLaneFocused;
        beginNoteDrag(*c, *n, velocityDrag ? 0 : noteEdge(noteBounds(*this, *n), e.position.x));
        if (velocityDrag) pointerVelocity = laneValue(*n);
        else if (!resizeNote) auditionSelection(*c);
    } else {
        if (!e.mods.isShiftDown()) selection.clear();
        marqueeBase = selection;
        marqueeStart = pointerBeat(e.position.x, e.mods.isAltDown());
        moveInsertMarker(*c, marqueeStart);
        marquee = true;
        selectionRect = {down, down};
    }
    repaint();
}

void Piano::mouseDoubleClick(const MouseEvent& e) {
    if(!app.flLayout&&app.livePiano->tab)return;
    auto* clip = app.midiClip();
    if (!clip || e.mods.isPopupMenu() || e.y < 30) return;
    if (stretching != StretchHandle::none) return;
    if (e.y < 50) { zoomTimeSelection(); return; }
    if (e.y >= velocityTop()) return;
    if (e.x < 56) { zoomPitchSelection(); return; }
    if (app.draw || splitStroke || !app.clipsEditable()) return;
    app.transaction(); pauseFollowForEdit();
    marquee = velocityDrag = false;
    rangeAnchor.reset(); timeRangeFocused = false;
    if (auto* existing = hit(e.position)) {
        selection.removeFirstMatchingValue(existing->state);
        active = nullptr; gestureNote = {};
        clip->getSequence().removeNote(*existing, &app.edit->getUndoManager());
    } else {
        updatePitches();
        auto* n = clip->getSequence().addNote(pointerPitch(e.position.y), BP(pointerBeat(e.position.x, e.mods.isAltDown())),
                         BD(app.noteGrid.quantum(pixels())), lastVelocity, 0, &app.edit->getUndoManager());
        selection.clear(); selection.add(n->state);
        beginNoteDrag(*clip, *n, 1);
        createdNote = true;
        down = e.position;
        auditionSelection(*clip);
    }
    repaint(); app.timeline.repaint();
}

void Piano::mouseDrag(const MouseEvent& e) {
    if(!app.flLayout&&app.livePiano->loopDrag){if(auto* cl=app.midiClip())app.livePiano->moveLoop(*cl,e);return;}
    if(!app.flLayout&&app.livePiano->editing){if(auto* cl=app.midiClip())app.livePiano->writeCurve(*cl,e,false);return;}
    auto* c = app.midiClip();
    if (!c) return;
    if (stretching != StretchHandle::none) {
        if (rangeClipID == c->itemID && app.clipsEditable()) moveStretch(*c,e.position,e.mods.isAltDown());
        return;
    }
    if (navigationDrag) { dragNavigation(e); return; }
    if (rangeClipID != c->itemID) return;
    const auto point = e.position;
    if (splitStroke) {
        if (app.clipsEditable()) splitNotesTo(*c, point, e.mods.isCtrlDown());
        repaint(); app.timeline.repaint(); return;
    }
    if (drawing || paintingVelocity) {
        if (!app.clipsEditable()) return;
        if (paintingVelocity) drawVelocityTo(*c, point);
        else if (point.x >= 56 && point.y >= 50 && point.y < velocityTop())
            drawNotesTo(*c, point, setting("pvlseLockDrawPitch") != e.mods.isAltDown(), false);
        repaint(); app.timeline.repaint(); return;
    }
    const auto dx = point.x - down.x, dy = point.y - down.y;
    if (std::abs(dx) < 2 && std::abs(dy) < 2 && !movedNotes && !rangeAnchor) return;
    if (marquee) {
        selectionRect = Rectangle<float>(down, point);
        selection = marqueeBase;
        for (auto* n : c->getSequence().getNotes())
            if (pitchRow(n->getNoteNumber()) >= 0 && selectionRect.intersects(noteBounds(*this, *n)))
                selection.addIfNotAlreadyThere(n->state);
        rangeAnchor = marqueeStart;
        moveInsertMarker(*c, pointerBeat(point.x, e.mods.isAltDown()));
        timeRangeFocused = selection.isEmpty();
        repaint(); return;
    }
    if (!active || !app.clipsEditable()) return;
    auto& seq = c->getSequence();
    auto* n = seq.getNoteFor(gestureNote);
    if (!n) return;
    if (!movedNotes) {
        pauseFollowForEdit();
        altVelocity = !resizeNote && e.mods.isAltDown() && std::abs(dy) > std::abs(dx);
    }
    if (!copiedDrag && !resizeNote && !velocityDrag && !altVelocity && e.mods.isCtrlDown())
        duplicateDragNotes(*c);
    n = seq.getNoteFor(gestureNote);
    if (!n) return;
    movedNotes = true;
    auto* undo = &app.edit->getUndoManager();
    if (velocityDrag || altVelocity) {
        int motion = -roundToInt(dy * (velocityDrag ? laneMax() / 48.f : 1.f));
        int delta = motion - lastVelocityMotion;
        for (const auto& origin : dragOrigins)
            if (auto* note = seq.getNoteFor(origin.state)) {
                if (velocityDrag) {
                    auto value = jlimit(laneMin(), laneMax(), laneValue(*note) + delta);
                    if (point.y <= velocityBottom() - 54) value = laneMax();
                    else if (point.y >= velocityBottom() - 6) value = laneMin();
                    setLaneValue(*note, value, undo);
                } else {
                    note->setVelocity(jlimit(1, 127, note->getVelocity() + delta), undo);
                }
            }
        lastVelocityMotion = motion;
        pointerVelocity = laneValue(*n);
        if (!velocityDrag || !chanceLane) lastVelocity = n->getVelocity();
    } else {
        const double edgeBeat = startBeat + (resizeNote == 1 ? length : 0.);
        double db = gesturePosition(edgeBeat, dx / pixels(), e.mods.isAltDown()) - edgeBeat;
        int dp = 0;
        if (!resizeNote) {
            const int row = pitchRow(pitch);
            if (row >= 0)
                dp = pointerPitch(51.f + (row + std::round(dy / noteHeight()) + .5f) * noteHeight()) - pitch;
        }
        for (const auto& origin : dragOrigins) {
            if (resizeNote != 1) db = jmax(db, -origin.beat);
            if (resizeNote == -1) db = jmin(db, origin.duration - GridSettings::minimum);
            if (resizeNote == 1) db = jmax(db, GridSettings::minimum - origin.duration);
            dp = jlimit(-origin.pitch, 127 - origin.pitch, dp);
        }
        const int before = n->getNoteNumber();
        for (const auto& origin : dragOrigins) if (auto* note = seq.getNoteFor(origin.state)) {
            double b = origin.beat + (resizeNote == 1 ? 0. : db);
            double dur = origin.duration + resizeNote * db;
            note->setStartAndLength(BP(b), BD(dur), undo);
            note->setNoteNumber(origin.pitch + dp, undo);
        }
        if (n->getNoteNumber() != before) auditionSelection(*c);
    }
    repaint(); app.timeline.repaint();
}

void Piano::mouseUp(const MouseEvent&) {
    if(!app.flLayout){app.livePiano->repaint();if(app.livePiano->loopDrag){app.livePiano->loopDrag=0;return;}if(app.livePiano->editing){app.livePiano->editing=false;app.livePiano->target={};return;}}
    if (stretching != StretchHandle::none) {
        if (auto* c = app.midiClip(); c && c->itemID == rangeClipID && stretchTime && stretchTarget != stretchPivot) {
            double from = stretching == StretchHandle::left ? stretchTarget : stretchStart;
            double to = stretching == StretchHandle::right ? stretchTarget : stretchEnd;
            rangeAnchor = stretchForward ? from : to;
            moveInsertMarker(*c, stretchForward ? to : from);
        }
        stretching = StretchHandle::none; stretchPoints.clear(); dragOrigins.clear();
        repaint(); app.timeline.repaint(); return;
    }
    if (auto* c = app.midiClip(); c && c->itemID == rangeClipID && app.clipsEditable()) {
        bool changed = drawing || createdNote || copiedDrag;
        if (movedNotes && active && !altVelocity && !velocityDrag && !changed)
            for (const auto& origin : dragOrigins)
                if (auto* note = c->getSequence().getNoteFor(origin.state))
                    if (note->getNoteNumber() != origin.pitch ||
                        std::abs(note->getStartBeat().inBeats() - origin.beat) > 1.e-8 ||
                        std::abs(note->getLengthBeats().inBeats() - origin.duration) > 1.e-8) { changed = true; break; }
        if (changed) finishOverlaps(*c);
    }
    if (navigationDrag == 2 || auditionTicks <= 0) stopAudition();
    dragOrigins.clear(); drawnSteps.clear(); strokeCuts.clear(); marqueeBase.clear();
    splitStroke = false;
    navigationDrag = 0;
    active = nullptr; gestureNote = {};
    drawing = paintingVelocity = marquee = velocityDrag = false;
    repaint(); app.timeline.repaint();
}
