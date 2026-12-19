Rectangle<int> ClipEditor::waveArea() const
{
    return {10, 42, std::max(0, getWidth() - 20), std::max(0, getHeight() - 166)};
}

double ClipEditor::length() const
{
    return keep ? keep->getPosition().getLength().inSeconds() : 0;
}

double ClipEditor::relativeAt(float x) const
{
    auto area = waveArea();
    return view.getStart() + (x - area.getX()) / std::max(1, area.getWidth()) * view.getLength();
}

void ClipEditor::setView(double start, double span)
{
    auto total = length();
    if (total <= 0) return;
    // Individual frames remain visible even for a file at 192 kHz.
    span = jlimit(std::min(total, .0001), total, span);
    start = jlimit(0., total - span, start);
    auto next = Range<double>(start, start + span);
    if (view != next)
    {
        view = next;
        playX = -1;
        repaint(waveArea());
    }
}

void ClipEditor::zoomBy(double factor, double centre)
{
    if (view.isEmpty()) return;
    centre = view.clipValue(centre);
    auto ratio = (centre - view.getStart()) / view.getLength();
    auto span = std::min(length(), view.getLength() / factor);
    setView(centre - ratio * span, span);
}

bool ClipEditor::navigationKey(const KeyPress& key)
{
    if (!keep || key.getModifiers().isCtrlDown() || key.getModifiers().isAltDown()
        || key.getModifiers().isCommandDown()) return false;
    const auto code = key.getKeyCode();
    const auto ch = CharacterFunctions::toLowerCase(code);
    const auto typed = key.getTextCharacter();
    if (ch == 'z' && !key.getModifiers().isShiftDown())
    {
        const auto target = selection.isEmpty() ? Range<double>(0., length()) : selection;
        if (target != view)
        {
            zoomHistory.push_back(view);
            setView(target.getStart(), target.getLength());
        }
    }
    else if (ch == 'x' && !key.getModifiers().isShiftDown())
    {
        if (!zoomHistory.empty())
        {
            const auto previous = zoomHistory.back();
            zoomHistory.pop_back();
            setView(previous.getStart(), previous.getLength());
        }
    }
    else if (code == '+' || typed == '+' || code == '-' || typed == '-'
             || code == KeyPress::numberPadAdd || code == KeyPress::numberPadSubtract)
    {
        const bool out = code == '-' || typed == '-' || code == KeyPress::numberPadSubtract;
        zoomBy(out ? .8 : 1.25, selection.isEmpty() ? (view.getStart()+view.getEnd())*.5 : (selection.getStart()+selection.getEnd())*.5);
    }
    else return false;
    pausedFollow = true;
    return true;
}

void ClipEditor::mouseDown(const MouseEvent& e)
{
    if (!keep || !waveArea().contains(e.getPosition()) || e.mods.isPopupMenu()) return;
    grabKeyboardFocus();
    app.focus = Main::arrangement;
    pausedFollow = true;
    initialView = view;
    anchor = jlimit(0., length(), relativeAt(e.position.x));
    if (e.y >= waveArea().getBottom() - 14)
    {
        drag = Drag::overview;
        const auto normalized = (e.position.x-waveArea().getX()) / std::max(1,waveArea().getWidth());
        const double t = jlimit(0.,length(),normalized*length());
        if (!view.contains(t)) setView(t-view.getLength()*.5,view.getLength());
        initialView=view;
        anchor = view.clipValue(t);
    }
    else if ((e.mods.isCtrlDown() && e.mods.isAltDown()) || e.mods.isMiddleButtonDown()) drag = Drag::pan;
    else if (e.y < waveArea().getY() + 20) drag = Drag::ruler;
    else
    {
        drag = Drag::select;
        selection = {anchor, anchor};
        app.edit->getTransport().setPosition(keep->getPosition().getStart() + TD(anchor));
        repaint(waveArea());
    }
}

void ClipEditor::mouseDrag(const MouseEvent& e)
{
    if (drag == Drag::none) return;
    if (drag == Drag::select)
    {
        const double end = jlimit(0., length(), relativeAt(e.position.x));
        selection = Range<double>::between(anchor,end);
        repaint(waveArea());
        return;
    }
    if (drag == Drag::overview)
    {
        const double dx = e.getDistanceFromDragStartX() * length() / std::max(1,waveArea().getWidth());
        const double factor = std::exp(jlimit(-12.,12., e.getDistanceFromDragStartY() * .013));
        const double span = jlimit(std::min(length(),.0001),length(),initialView.getLength()/factor);
        const double ratio = (anchor-initialView.getStart())/initialView.getLength();
        setView(anchor+dx-ratio*span,span);
        return;
    }
    const double factor = drag == Drag::ruler ? std::exp(jlimit(-12.,12.,e.getDistanceFromDragStartY() * .013)) : 1.;
    const double span = jlimit(std::min(length(), .0001), length(), initialView.getLength() / factor);
    const auto area = waveArea();
    const double at = (e.position.x - area.getX()) / std::max(1, area.getWidth());
    setView(anchor - at * span, span);
}

void ClipEditor::mouseUp(const MouseEvent&) { drag = Drag::none; }

void ClipEditor::mouseDoubleClick(const MouseEvent& e)
{
    if (!keep || !waveArea().contains(e.getPosition()) || e.y >= waveArea().getY()+20) return;
    if (view.getLength() < length()) zoomHistory.push_back(view);
    setView(0., length());
}

void ClipEditor::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel)
{
    if (!keep || !waveArea().contains(e.getPosition())) return;
    pausedFollow = true;
    if (e.mods.isCtrlDown())
        zoomBy(std::exp(wheel.deltaY * 1.5), selection.isEmpty() ? relativeAt(e.position.x) : (selection.getStart()+selection.getEnd())*.5);
    else
        setView(view.getStart() - (wheel.deltaX != 0 ? wheel.deltaX : wheel.deltaY) * view.getLength() * .35,
                view.getLength());
}

void ClipEditor::updatePlayback()
{
    if (!keep || !isVisible() || !app.edit || view.isEmpty()) return;
    const auto& transport = app.edit->getTransport();
    const bool playing = transport.isPlaying();
    if (!wasPlaying && playing) pausedFollow = false;
    wasPlaying = playing;
    const auto relative = (transport.getPosition() - keep->getPosition().getStart()).inSeconds();
    if (playing && app.follow && !pausedFollow && relative >= 0 && relative < length()
        && !view.contains(relative))
        setView(relative, view.getLength());
    auto area = waveArea();
    int next = view.contains(relative) ? area.getX() + roundToInt((relative-view.getStart()) / view.getLength() * area.getWidth()) : -1;
    if (next == playX) return;
    if (playX >= 0) repaint(playX - 1, area.getY(), 3, area.getHeight());
    playX = next;
    if (playX >= 0) repaint(playX - 1, area.getY(), 3, area.getHeight());
}

void ClipEditor::paint(Graphics& g)
{
 const auto& skin=palette::dock(app.flLayout);

    g.fillAll(skin.panel);
    auto* clip = dynamic_cast<te::WaveAudioClip*>(keep.get());
    const auto area = waveArea();
    if (!clip || area.isEmpty() || view.isEmpty()) return;
    const auto origin = clip->getPosition().getStart().inSeconds();
    const auto pixels = area.getWidth() / view.getLength();
    auto xAtTime = [&](double time) { return area.getX() + (time - origin - view.getStart()) * pixels; };
    auto timeAtX = [&](int x) { return origin + view.getStart() + (x - area.getX()) / pixels; };
    g.setColour(skin.bg);
    g.fillRect(area);
    auto ruler = area.withHeight(20);
    auto wave = area.withTrimmedTop(20).withTrimmedBottom(14);
    auto overview = area.withTrimmedTop(area.getHeight()-14);
    if (g.clipRegionIntersects(overview))
    {
        const double fullScale = area.getWidth()/length();
        g.setColour(skin.dim);
        clipwave::draw(g,*clip,app.thumbnail(*clip),overview,
            [&](int x){return origin+(x-area.getX())/fullScale;},
            [&](double t){return area.getX()+(t-origin)*fullScale;});
        g.setColour(skin.clipHighlight.withAlpha(.20f));
        const Rectangle<float> window(float(area.getX()+view.getStart()*fullScale),float(overview.getY()),
                                      std::max(1.f,float(view.getLength()*fullScale)),float(overview.getHeight()));
        g.fillRect(window);
        g.setColour(skin.clipHighlight);
        g.drawRect(window,1.f);
    }
    if(getWidth()>850)
    {
        g.setColour(skin.text);g.setFont(12);
        g.drawFittedText(clip->getName()+"  /  "+String(length(),3)+" s",
                         {530,7,getWidth()-755,26},Justification::centredLeft,1);
    }
    g.setColour(skin.clipHighlight);
    if(g.clipRegionIntersects(wave)){
        Graphics::ScopedSaveState clipWaveArea(g);
        g.reduceClipRegion(wave);
        clipwave::draw(g,*clip,app.thumbnail(*clip),wave,timeAtX,xAtTime);
        for(bool outgoing : {false,true})
            clipwave::drawFade(g,*clip,outgoing,float(wave.getY()+2),float(wave.getBottom()-2),xAtTime);
    }
    g.setColour(skin.clipHighlight.withAlpha(.20f));
    auto sel = view.getIntersectionWith(selection);
    if (!sel.isEmpty())
        g.fillRect(Rectangle<float>(float(xAtTime(origin+sel.getStart())), float(wave.getY()),
                                    float(sel.getLength()*pixels), float(wave.getHeight())));
    g.setColour(skin.lane);
    g.fillRect(ruler);
    g.setColour(skin.text);
    g.setFont(11);
    const double base = std::pow(10.,std::floor(std::log10(85. / pixels)));
    const double step = base * (base*pixels >= 85 ? 1 : base*pixels*2 >= 85 ? 2 : base*pixels*5 >= 85 ? 5 : 10);
    for (auto t = std::ceil(view.getStart()/step)*step; t < view.getEnd(); t += step)
    {
        const int x = roundToInt(xAtTime(origin + t));
        g.drawVerticalLine(x,float(ruler.getY()+12),float(ruler.getBottom()));
        g.drawText(String(t, jlimit(0,6,int(std::ceil(-std::log10(step)))))+" s",x+3,ruler.getY(),78,16,Justification::centredLeft);
    }
    if (playX >= area.getX() && playX < area.getRight())
    {
        g.setColour(skin.text);
        g.drawVerticalLine(playX,float(wave.getY()),float(wave.getBottom()));
    }
}
