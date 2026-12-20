// Geometry is valid only for this synchronous paint or scrollbar update. Edits, folds
// and history operations can change every row before the next message is dispatched.
Main::TrackLayout Main::buildTrackLayout() const
{
    TrackLayout layout;
    layout.tracks = tracksList();
    layout.visible = visibleTracks();layout.returns=returnRows();
    for (auto* track : layout.tracks) {
        const bool folded=rowFolded(*track);
        const int base = folded?foldedHeight:jlimit(36, 900, int(track->state.getProperty("pvlseHeight",defaultLaneHeight())));
        const int takesHeight = !folded && bool(track->state["pvlseShowTakes"])
            ? takes::root(*track).getNumChildren() * 70 : 0;
        int height = base + takesHeight;
        if (!folded && automation && track->state.getChildWithName("PVLSE_LANES").getNumChildren() > 0)
            height += automationLanes(layout.baseHeight.size()).size() * 78;
        layout.baseHeight.add(base);
        layout.takesHeight.add(takesHeight);
        layout.totalHeight.add(height);
        layout.top.add(-10000);
    }
    int scrollOrigin = verticalOffset;
    for (int row = 0; row < jmin(trackScroll, layout.visible.size()); ++row)
        scrollOrigin += layout.totalHeight[layout.visible[row]];
    for (int index : layout.visible) {
        layout.top.set(index, 36 + layout.contentHeight - scrollOrigin);
        layout.contentHeight += layout.totalHeight[index];
    }
    for(int index:layout.returns)layout.returnHeight+=layout.totalHeight[index];
    {const int height=showReturns?jmin(layout.returnHeight,returnDockCapacity()):0;
     int y=masterTop()-height-jlimit(0,jmax(0,layout.returnHeight-height),returnScroll);
     for(int index:layout.returns){layout.top.set(index,y);y+=layout.totalHeight[index];}}
    return layout;
}

void Main::updateScrollRanges()
{
    const double widthBeats = contentWidth() / pxBeat;
    const double editEnd = beats(TP(edit->getLength().inSeconds()));
    horizontalScroll.setRangeLimits(0, jmax(leftBeat + widthBeats, editEnd) + 16);
    horizontalScroll.setCurrentRange(leftBeat, widthBeats, dontSendNotification);

    auto layout = buildTrackLayout();
    ScopedValueSetter<const TrackLayout*> geometry(paintLayout, &layout);
    returnScroll=returnScrollPosition();scrollVertical(verticalPosition());
    horizontalScroll.setTopLeftPosition(timeline.getX(),timeline.getY()+timeRulerTop()+timeRulerHeight);
    verticalScroll.setSize(10,jmax(0,trackAreaBottom()-barRulerHeight));
    verticalScroll.setRangeLimits(0, jmax(1, layout.contentHeight));
    verticalScroll.setCurrentRange(verticalPosition(), jmax(1, trackAreaBottom() - barRulerHeight), dontSendNotification);
}

void Main::updateTransportDisplay(double beat, bool playing, bool recording)
{
    const auto previousLeft = leftBeat;
    if (follow && !followPaused && playing && (xAt(beat) > contentWidth() - 30 || beat < leftBeat))
        leftBeat = jmax(0., beat - jmin(2.,0.15*contentWidth()/pxBeat));

    const auto second = static_cast<int64_t>(std::floor(jmax(0.0, edit->getTransport().getPosition().inSeconds())));
    if (lastClockSecond != second) {
        lastClockSecond = second;
        timeline.repaint(contentWidth(), timeRulerTop(), headerWidth, timeRulerHeight);
    }

    const int previousX = lastTransportX;
    const float x = xAt(beat);
    lastTransportX = playing && x >= 0 && x < contentWidth() ? int(x) : -1;
    if (leftBeat != previousLeft || recording) {
        timeline.repaint();
        navigator.repaint();
    } else if (previousX != lastTransportX) {
        for (int column : {previousX, lastTransportX})
            if (column >= 0)
                timeline.repaint(column - (flLayout?6:1), 0, flLayout?13:3, masterTop());
    }
}
