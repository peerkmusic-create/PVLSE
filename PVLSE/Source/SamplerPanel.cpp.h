#pragma once

SamplerPanel::SamplerPanel(Main& owner, te::SamplerPlugin& plugin)
    : app(owner), keep(&plugin), sampler(plugin)
{
    selected=int(sampler.state["pvlseSamplerLayer"]);
    formats.registerBasicFormats();
    thumbnail.addChangeListener(this);
    sampler.state.addListener(this);
    for (Component* child : std::initializer_list<Component*>{&layers, &load, &addLayer, &audition, &fit, &oneShot})
        addAndMakeVisible(child);
    layers.setTextWhenNothingSelected("Sin muestra");
    layers.onChange = [this]
    {
        if (updating) return;
        stopAudition();
        selected = jmax(0, layers.getSelectedId() - 1);
        selectedSound = {};
        refresh();
    };
    load.onClick = [this] { chooseSample(false); };
    addLayer.onClick = [this] { chooseSample(true); };
    fit.onClick = [this] { setView(0, total); };
    audition.onStateChange = [this]
    {
        if (audition.isDown() && audition.isEnabled() && !auditioning)
        {
            BigInteger keys;
            keys.setBit(jlimit(sampler.getMinKey(selected), sampler.getMaxKey(selected), sampler.getKeyNote(selected)));
            sampler.playNotes(keys);
            auditioning = true;
        }
        else if (!audition.isDown())
            stopAudition();
    };
    oneShot.onClick = [this]
    {
        if (!selectedSound.isValid()) return;
        app.transaction();
        sampler.setSoundOpenEnded(selected, oneShot.getToggleState());
    };
    const char* names[]{"Nota raíz", "Nota mínima", "Nota máxima", "Ganancia (dB)", "Panorama", "Inicio (s)", "Fin (s)"};
    Slider* controls[]{&root, &minKey, &maxKey, &gain, &pan, &start, &end};
    for (int i = 0; i < 7; ++i)
    {
        auto* label = labels.add(new Label());
        label->setText(String::fromUTF8(names[i]), dontSendNotification);
        addAndMakeVisible(label);
        controls[i]->setSliderStyle(Slider::LinearHorizontal);
        controls[i]->setTextBoxStyle(Slider::TextBoxRight, false, 66, 22);
        controls[i]->setChangeNotificationOnlyOnRelease(true);
        addAndMakeVisible(controls[i]);
    }
    for (auto* key : {&root, &minKey, &maxKey}) key->setRange(0, 127, 1);
    gain.setRange(-48, 48, .1);
    pan.setRange(-1, 1, .01);
    auto keysChanged = [this]
    {
        if (updating || !selectedSound.isValid()) return;
        stopAudition();
        app.transaction();
        sampler.setSoundParams(selected, int(root.getValue()), int(minKey.getValue()), int(maxKey.getValue()));
    };
    root.onValueChange = minKey.onValueChange = maxKey.onValueChange = keysChanged;
    auto levelsChanged = [this]
    {
        if (updating || !selectedSound.isValid()) return;
        app.transaction();
        sampler.setSoundGains(selected, float(gain.getValue()), float(pan.getValue()));
    };
    gain.onValueChange = pan.onValueChange = levelsChanged;
    start.onValueChange = [this]
    {
        if (!updating && total > 0)
            commitExcerpt(jlimit(0., excerpt.getEnd() - minimumLength(), start.getValue()), excerpt.getEnd());
    };
    end.onValueChange = [this]
    {
        if (!updating && total > 0)
            commitExcerpt(excerpt.getStart(), jlimit(excerpt.getStart() + minimumLength(), total, end.getValue()));
    };
    refresh();
    getProperties().set("fitHeight",true);
    addAndMakeVisible(removeLayer);addAndMakeVisible(sampleTools);sampleTools.onClick=[this]{sampleMenu();};
    removeLayer.onClick=[this]{
        if(!selectedSound.isValid())return;
        stopAudition();app.transaction("Eliminar capa");sampler.removeSound(selected);selectedSound={};refresh();
    };
    setSize(884,338);startTimerHz(20);
}

SamplerPanel::~SamplerPanel()
{
    stopTimer();if(activeParam>=0)if(auto p=sampler.getAutomatableParameter(activeParam))p->parameterChangeGestureEnd();
    sampler.state.removeListener(this);
    thumbnail.removeChangeListener(this);
    cancelPendingUpdate();
    stopAudition();
}

void SamplerPanel::stopAudition()
{
    if (!auditioning) return;
    playingKey=-1;sampler.playNotes({});
    auditioning = false;
}

void SamplerPanel::chooseSample(bool add)
{
    FileChooser chooser(String::fromUTF8(add ? "Añadir muestra a una capa" : "Cargar muestra"),
                        displayedFile.getParentDirectory(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    if (chooser.browseForFileToOpen()) loadSample(chooser.getResult(), add);
}

bool SamplerPanel::loadSample(const File& file, bool add)
{
    te::AudioFile audio(app.engine, file);
    if (!audio.isValid() || audio.getLength() <= 0)
    {
        app.setStatus("El Sampler no puede leer " + file.getFileName());
        return false;
    }
    sampletempo::Analysis analysis;
    auto playable = app.prepareSample(file,file,app.bpm(),analysis);
    stopAudition();
    auto zone = add ? ValueTree() : selectedSound;
    auto id = sampler.itemID;
    Component::SafePointer<SamplerPanel> panel(this);
    auto* owner = &app;
    auto requestKey = zone.isValid() || add ? zone : sampler.state;
    auto original = zone.isValid() ? zone.createCopy() : ValueTree();
    auto apply = [owner, panel, id, zone, original, file, playable, tempo=analysis.bpm, duration=audio.getLength()](SamplerPreloader::Audio* prepared)
    {
        auto plugin = te::findPluginForID(*owner->edit, id);
        auto* target = dynamic_cast<te::SamplerPlugin*>(plugin.get());
        if (!target) return false;
        int index = 0;
        if (zone.isValid())
        {
            if (zone.getParent() != target->state) return false;
            for (auto property : {te::IDs::source, te::IDs::startTime, te::IDs::length})
                if (zone[property] != original[property]) return false;
            for (auto child : target->state)
            {
                if (child == zone) break;
                if (child.hasType(te::IDs::SOUND)) ++index;
            }
        }
        owner->transaction();
        if (!zone.isValid())
        {
            index = target->getNumSounds();
            auto error = target->addSound(playable.getFullPathName(), file.getFileNameWithoutExtension(), 0., duration, 0.);
            if (error.isNotEmpty()) { owner->setStatus(error); return false; }
            target->setSoundParams(index, 60, 0, 127);
        }
        else
        {
            target->setSoundMedia(index, playable.getFullPathName());
            target->setSoundName(index, file.getFileNameWithoutExtension());
            target->setSoundExcerpt(index, 0., duration);
        }
        int layer=0;
        for(auto sound:target->state)
            if(sound.hasType(te::IDs::SOUND) && layer++==index) {
                sound.setProperty("pvlseLoopTempo",tempo,&owner->edit->getUndoManager());
                break;
            }
        if (prepared)
            target->applyPreparedSample(playable, prepared->startFrame, prepared->frames, prepared->pcm);
        if (panel)
        {
            panel->selected = index;
            panel->selectedSound = {};
            panel->refresh();
        }
        owner->setStatus("Muestra cargada: " + file.getFileName());
        return true;
    };
    app.sampleLoads.cancel(requestKey);
    if (audio.getLength() <= 8. || audio.getNumChannels() > 2)
        return apply(nullptr);
    app.setStatus("Preparando muestra: " + file.getFileName());
    app.sampleLoads.start(playable, {}, {0., audio.getLength()}, requestKey, [owner, apply](SamplerPreloader::Audio& result)
    {
        if (result.error.isNotEmpty()) owner->setStatus(result.error);
        else apply(&result);
    });
    return true;
}

void SamplerPanel::valueTreePropertyChanged(ValueTree& tree, const Identifier&)
{
    if (tree.hasType(te::IDs::SOUND)) triggerAsyncUpdate();
}

void SamplerPanel::changeListenerCallback(ChangeBroadcaster*)
{
    repaint(waveBounds().expanded(0, 18));
}

void SamplerPanel::refresh()
{
    ScopedValueSetter<bool> guard(updating, true);
    Array<ValueTree> sounds;
    for (auto child : sampler.state)
        if (child.hasType(te::IDs::SOUND)) sounds.add(child);

    int previous = sounds.indexOf(selectedSound);
    selected = previous >= 0 ? previous : jlimit(0, jmax(0, sounds.size() - 1), selected);
    auto sound = sounds[selected];
    if (selectedSound != sound) drag = Drag::none;
    selectedSound = sound;
    if(selected!=int(sampler.state["pvlseSamplerLayer"]))sampler.state.setProperty("pvlseSamplerLayer",selected,nullptr);
    layers.clear(dontSendNotification);
    for (int i = 0; i < sounds.size(); ++i)
        layers.addItem(String(i + 1) + "  " + sampler.getSoundName(i), i + 1);
    layers.setSelectedId(sound.isValid() ? selected + 1 : 0, dontSendNotification);

    File file = sound.isValid() ? te::SourceFileReference::findFileFromString(sampler.edit, sound[te::IDs::source].toString()) : File();
    if (file != displayedFile)
    {
        drag = Drag::none;
        displayedFile = file;
        thumbnail.clear();
        total = rate = 0;
        if (file.existsAsFile())
        {
            te::AudioFile source(app.engine, file);
            total = source.getLength();
            rate = source.getSampleRate();
            thumbnail.setSource(new FileInputSource(file));
        }
        view = {0., total};
    }
    removeLayer.setEnabled(sound.isValid());
    bool available = total > 0 && rate > 0 && sound.isValid();
    for (Component* control : std::initializer_list<Component*>{&root,&minKey,&maxKey,&gain,&pan,&oneShot})
        control->setEnabled(sound.isValid());
    for (Component* control : std::initializer_list<Component*>{&start, &end, &fit, &audition})
        control->setEnabled(available);
    if (sound.isValid())
    {
        root.setValue(sampler.getKeyNote(selected), dontSendNotification);
        minKey.setValue(sampler.getMinKey(selected), dontSendNotification);
        maxKey.setValue(sampler.getMaxKey(selected), dontSendNotification);
        gain.setValue(sampler.getSoundGainDb(selected), dontSendNotification);
        pan.setValue(sampler.getSoundPan(selected), dontSendNotification);
        oneShot.setToggleState(sampler.isSoundOpenEnded(selected), dontSendNotification);
    }
    if (available && drag != Drag::start && drag != Drag::end)
    {
        double first = jlimit(0., total - minimumLength(), sampler.getSoundStartTime(selected));
        double duration = double(sound[te::IDs::length]);
        excerpt = {first, jlimit(first + minimumLength(), total, duration > 0 ? first + duration : total)};
        for (auto* edge : {&start, &end}) { edge->setRange(0, total, 1. / rate); edge->setNumDecimalPlacesToDisplay(5); }
        start.setValue(excerpt.getStart(), dontSendNotification);
        end.setValue(excerpt.getEnd(), dontSendNotification);
    }
    repaint();
}

double SamplerPanel::minimumLength() const { return rate > 0 ? jmin(total, 32. / rate) : 0; }

void SamplerPanel::commitExcerpt(double from, double to)
{
    if (!selectedSound.isValid() || total <= 0 || rate <= 0) return;
    from = jlimit(0., total - minimumLength(), std::round(from * rate) / rate);
    to = jlimit(from + minimumLength(), total, std::round(to * rate) / rate);
    auto zone = selectedSound;
    app.sampleLoads.cancel(zone);
    if (total <= 8. || thumbnail.getNumChannels() > 2)
    {
        app.transaction();
        sampler.setSoundExcerpt(selected, from, to - from);
        refresh();
        return;
    }
    auto* owner = &app;
    auto id = sampler.itemID;
    auto original = zone.createCopy();
    Component::SafePointer<SamplerPanel> panel(this);
    app.setStatus("Preparando recorte de " + displayedFile.getFileName());
    app.sampleLoads.start(displayedFile, {}, {from, to}, zone,
        [owner, id, zone, original, panel](SamplerPreloader::Audio& result)
    {
        if (result.error.isNotEmpty()) { owner->setStatus(result.error); if (panel) panel->refresh(); return; }
        auto target = te::findPluginForID(*owner->edit, id);
        auto* plugin = dynamic_cast<te::SamplerPlugin*>(target.get());
        if (!plugin || zone.getParent() != plugin->state) return;
        // An undo, relink or replacement made since the gesture takes precedence.
        for (auto property : {te::IDs::source, te::IDs::startTime, te::IDs::length})
            if (zone[property] != original[property]) return;
        int index = 0;
        for (auto child : plugin->state)
        {
            if (child == zone) break;
            if (child.hasType(te::IDs::SOUND)) ++index;
        }
        owner->transaction();
        plugin->setSoundExcerpt(index, result.startFrame / result.sampleRate, result.frames / result.sampleRate);
        plugin->applyPreparedSample(result.file, result.startFrame, result.frames, result.pcm);
        if (panel) panel->refresh();
        owner->setStatus("Recorte aplicado: " + result.file.getFileName());
    });
}

Rectangle<int> SamplerPanel::waveBounds() const { return {15, 48, jmax(1, getWidth() - 351), 93}; }

double SamplerPanel::timeAt(float x) const
{
    auto area = waveBounds();
    return view.getStart() + jlimit(0., 1., double(x - area.getX()) / area.getWidth()) * view.getLength();
}

float SamplerPanel::xAt(double t) const
{
    auto area = waveBounds();
    return area.getX() + float((t - view.getStart()) / jmax(1.e-12, view.getLength()) * area.getWidth());
}

void SamplerPanel::setView(double from, double span)
{
    if (total <= 0 || rate <= 0) return;
    span = jlimit(minimumLength(), total, span);
    from = jlimit(0., total - span, from);
    view = {from, from + span};
    repaint(waveBounds().expanded(0, 20));
}

SamplerPanel::Drag SamplerPanel::hitMarker(float x) const
{
    float a = std::abs(xAt(excerpt.getStart()) - x), b = std::abs(xAt(excerpt.getEnd()) - x);
    if (jmin(a, b) <= 9.f) return a <= b ? Drag::start : Drag::end;
    return Drag::pan;
}

void SamplerPanel::mouseMove(const MouseEvent& e)
{
    if (!waveBounds().contains(e.getPosition()) || total <= 0) setMouseCursor(MouseCursor::NormalCursor);
    else setMouseCursor(hitMarker(e.position.x) == Drag::pan ? MouseCursor::DraggingHandCursor : MouseCursor::LeftRightResizeCursor);
}

bool SamplerPanel::isInterestedInFileDrag(const StringArray& files){
    for(auto& path:files)if(File(path).hasFileExtension("wav;aif;aiff;flac;ogg;mp3"))return true;
    return false;
}
void SamplerPanel::filesDropped(const StringArray& files,int,int){
    bool add=ModifierKeys::getCurrentModifiers().isShiftDown()||files.size()>1;
    for(auto& path:files)if(File(path).hasFileExtension("wav;aif;aiff;flac;ogg;mp3"))loadSample(File(path),add);
}
void SamplerPanel::itemDropped(const SourceDetails&){if(app.rightLibrary)filesDropped(app.rightLibrary->selectedFiles(),0,0);}
void SamplerPanel::keyAt(int x){
    int key=jlimit(0,127,(x-keysBox().getX())*128/keysBox().getWidth());
    if(key==playingKey)return;
    BigInteger keys;keys.setBit(key);sampler.playNotes(keys);auditioning=true;playingKey=key;repaint(keysBox());
}
void SamplerPanel::mouseDown(const MouseEvent& e)
{
    if(e.mods.isPopupMenu()&&waveBounds().contains(e.getPosition())){sampleMenu();return;}
    if(keysBox().contains(e.getPosition())&&e.mods.isLeftButtonDown()&&selectedSound.isValid()){
        if(e.mods.isShiftDown())root.setValue(jlimit(0,127,(e.x-keysBox().getX())*128/keysBox().getWidth()),sendNotificationSync);
        else keyAt(e.x);
        return;
    }
    for(int j=0;j<7;++j)if(envParam(j).contains(e.getPosition()))if(auto p=sampler.getAutomatableParameter(j)){
        app.transaction();activeParam=j;paramStart=p->getCurrentNormalisedValue();p->parameterChangeGestureBegin();app.chooseAutomationParameter(p);return;}
    if(e.mods.isPopupMenu()){
        PopupMenu menu;menu.addItem(1,"Peerk MIDI Extract");menu.addItem(2,app.voiceEnglish()?"Extract vocals":"Extraer vocal",sampler.getNumSounds()>0);menu.addItem(3,app.voiceEnglish()?"Separate stems":"Separar stems",sampler.getNumSounds()>0);
        const auto layer=selected;auto plugin=keep;auto owner=Component::SafePointer<Main>(&app);
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[owner,plugin,layer](int choice){
            if(owner)if(auto* active=dynamic_cast<te::SamplerPlugin*>(plugin.get())){if(choice==1)owner->openSamplerExtract(*active,layer);if(choice==2||choice==3)owner->openStems({},nullptr,active,layer,choice==2);}
        });
        return;
    }
    if (total <= 0 || !e.mods.isLeftButtonDown() || !waveBounds().contains(e.getPosition())) return;
    drag = hitMarker(e.position.x);
    dragRange = excerpt;
    originalViewStart = view.getStart();
}

void SamplerPanel::mouseDrag(const MouseEvent& e)
{
    if(playingKey>=0){keyAt(e.x);return;}
    if(activeParam>=0){auto p=sampler.getAutomatableParameter(activeParam);float t=jlimit(0.f,1.f,paramStart+(e.getDistanceFromDragStartX()-e.getDistanceFromDragStartY())/(e.mods.isShiftDown()?1200.f:150.f));
        p->setParameter(p->valueRange.convertFrom0to1(t),sendNotification);repaint();return;}
    double t = timeAt(e.position.x);
    if (drag == Drag::pan)
        setView(originalViewStart - double(e.getDistanceFromDragStartX()) * view.getLength() / waveBounds().getWidth(), view.getLength());
    else if (drag == Drag::start || drag == Drag::end)
    {
        if (drag == Drag::start) excerpt.setStart(jlimit(0., excerpt.getEnd() - minimumLength(), t));
        else excerpt.setEnd(jlimit(excerpt.getStart() + minimumLength(), total, t));
        repaint(waveBounds().expanded(0, 20));
    }
}

void SamplerPanel::mouseUp(const MouseEvent&)
{
    if(activeParam>=0){auto p=sampler.getAutomatableParameter(activeParam);p->parameterChangeGestureEnd();activeParam=-1;return;}
    if(playingKey>=0){stopAudition();repaint();return;}
    bool edited = (drag == Drag::start || drag == Drag::end) && dragRange != excerpt;
    drag = Drag::none;
    if (edited) commitExcerpt(excerpt.getStart(), excerpt.getEnd());
}

void SamplerPanel::mouseDoubleClick(const MouseEvent& e)
{
    if (e.mods.isLeftButtonDown() && waveBounds().contains(e.getPosition())) setView(0, total);
}

void SamplerPanel::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel)
{
    if (!waveBounds().contains(e.getPosition()) || total <= 0 ||
        !(e.mods.isCtrlDown() || e.mods.isCommandDown()))
    {
        Component::mouseWheelMove(e, wheel);
        return;
    }
    double anchor = timeAt(e.position.x);
    double proportion = (anchor - view.getStart()) / view.getLength();
    double span = jlimit(minimumLength(), total, view.getLength() * std::exp(-2.5 * wheel.deltaY));
    setView(anchor - proportion * span, span);
}

void SamplerPanel::paint(Graphics& g)
{
    g.fillAll(palette::ink);g.setColour(palette::accent);g.fillRect(0,0,getWidth(),3);
    g.setColour(palette::text);g.setFont(Font(19,Font::bold));g.drawText("SAMPLER",15,7,128,34,Justification::centredLeft);
    auto kb=keysBox();int startKey=int(minKey.getValue()),lastKey=int(maxKey.getValue()),key=int(root.getValue());
    for(int j=0;j<128;++j){
        auto x=kb.getX()+j*kb.getWidth()/128,xx=kb.getX()+(j+1)*kb.getWidth()/128;
        bool black=MidiMessage::isMidiNoteBlack(j);
        auto color=j==playingKey?palette::orange:j==key?palette::accent:j>=startKey&&j<=lastKey?(black?palette::line:palette::blue):(black?palette::ink:palette::line);
        g.setColour(color);g.fillRect(x,kb.getY(),xx-x-1,black?19:kb.getHeight());
        if(j%12==0){g.setColour(palette::ink);g.fillRect(x,kb.getBottom()-5,xx-x-1,3);}
    }
    auto eg=envBox();g.setColour(Colour(0xff180f2b));g.fillRect(eg);g.setColour(palette::lane);
    for(int j=1;j<=7;++j)g.drawVerticalLine(eg.getX()+eg.getWidth()*j/8,float(eg.getY()),float(eg.getBottom()));
    auto param=[this](int j){auto p=sampler.getAutomatableParameter(j);return p?p->getCurrentNormalisedValue():0.f;};
    auto base=eg.reduced(10,9);float y=base.getBottom(),x=base.getX(),w=base.getWidth();
    float a=x+(.03f+.25f*param(0))*w,b=a+(.05f+.23f*param(1))*w,c=x+w*(.96f-.36f*param(3)),sus=y-param(2)*(base.getHeight()-12);
    Path amp;amp.startNewSubPath(x,y);amp.lineTo(a,float(base.getY()+12));amp.lineTo(b,sus);amp.lineTo(c,sus);amp.lineTo(x+w,y);
    g.setColour(palette::aqua);g.strokePath(amp,PathStrokeType(2.f));amp.closeSubPath();g.setColour(palette::aqua.withAlpha(.11f));g.fillPath(amp);
    g.setFont(Font(12,Font::bold));g.setColour(palette::blue);g.drawText("AMPLITUDE",eg.reduced(8,3).withHeight(16),Justification::centredLeft);
    const char* names[]={"Attack","Decay","Sustain","Release","Cutoff","Q","Output"};
    const char* units[]={" ms"," ms"," %"," ms"," Hz",""," dB"};
    for(int j=0;j<7;++j)if(auto p=sampler.getAutomatableParameter(j)){
        auto box=envParam(j);g.setColour(activeParam==j?palette::line:palette::lane);g.fillRect(box);
        g.setColour(palette::dim);g.drawText(names[j],box.reduced(6,0),Justification::centredLeft);
        g.setColour(palette::text);g.drawText(String(p->getCurrentValue(),j==5?2:j==6?1:0)+units[j],box.reduced(6,0),Justification::centredRight);
        g.setColour(palette::aqua);g.fillRect(box.getX(),box.getBottom()-2,roundToInt(box.getWidth()*param(j)),2);
    }
    g.setColour(palette::dim);g.drawText("MIDI   "+String(key)+"   /   "+MidiMessage::getMidiNoteName(key,true,true,3),envParam(7),Justification::centred);
    auto area = waveBounds();
    g.setColour(Colour(0xff180f2b));
    g.fillRect(area);
    if (total <= 0 || rate <= 0)
    {
        g.setColour(palette::dim);
        g.drawText(selectedSound.isValid() ? "Archivo de audio no disponible" : "Arrastra una muestra de audio", area, Justification::centred);
        return;
    }
    {
        Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(area);
        g.setColour(palette::line);
        for (int i = 0; i < 8; ++i)
            g.drawVerticalLine(area.getX() + area.getWidth() * i / 8, float(area.getY()), float(area.getBottom()));
        auto channels = jmax(1, thumbnail.getNumChannels());
        for (int c = 0; c < channels; ++c)
        {
            float y = area.getY() + area.getHeight() * (c + .5f) / channels;
            g.drawHorizontalLine(roundToInt(y), float(area.getX()), float(area.getRight()));
        }
        g.setColour(palette::accent);
        thumbnail.drawChannels(g, area, view.getStart(), view.getEnd(), 1.f);
        if (!thumbnail.isFullyLoaded())
        {
            g.setColour(palette::text);
            g.drawText("Leyendo onda", area.reduced(6), Justification::centredRight);
        }
        auto left = xAt(excerpt.getStart()), right = xAt(excerpt.getEnd());
        g.setColour(Colours::black.withAlpha(.6f));
        float a = jlimit(float(area.getX()), float(area.getRight()), left);
        float b = jlimit(float(area.getX()), float(area.getRight()), right);
        g.fillRect(float(area.getX()), float(area.getY()), a - area.getX(), float(area.getHeight()));
        g.fillRect(b, float(area.getY()), area.getRight() - b, float(area.getHeight()));
        g.setColour(palette::accent);
        for (bool first : {true, false})
        {
            double marker = first ? excerpt.getStart() : excerpt.getEnd();
            if (marker < view.getStart() || marker > view.getEnd()) continue;
            float x = jlimit(float(area.getX()), float(area.getRight() - 1), xAt(marker));
            g.drawVerticalLine(roundToInt(x), float(area.getY()), float(area.getBottom()));
            Path flag;
            float y = float(area.getY());
            flag.addTriangle(x, y, x + (first ? 10.f : -10.f), y, x, y + 13.f);
            g.fillPath(flag);
        }
    }
    g.setFont(11);
    g.setColour(palette::dim);
    g.drawText(String(view.getStart(), 4) + " s", area.getX(), area.getBottom(), 130, 19, Justification::centredLeft);
    g.drawText(String(view.getEnd(), 4) + " s", area.getRight() - 130, area.getBottom(), 130, 19, Justification::centredRight);
}

void SamplerPanel::resized()
{
    int w=getWidth();layers.setBounds(126,9,w-542,29);sampleTools.setBounds(w-405,9,94,29);
    load.setBounds(w-303,9,91,29);addLayer.setBounds(w-204,9,91,29);removeLayer.setBounds(w-106,9,91,29);
    auto zone=waveBounds();int half=zone.getWidth()/2;
    audition.setBounds(15,163,105,24);fit.setBounds(125,163,95,24);oneShot.setBounds(228,163,102,24);
    Slider* controls[]{&root,&minKey,&maxKey,&gain,&pan,&start,&end};
    for(int i=0;i<7;++i){
        int n=i<3?i:i<5?i-3:i-5;int width=i<3?zone.getWidth()/3:half;
        int x=15+n*width,y=i<3?192:i<5?225:258;
        int lw=i<3?75:94;
        labels[i]->setFont(Font(12,Font::bold));labels[i]->setBounds(x,y,lw,26);
        controls[i]->setTextBoxStyle(Slider::TextBoxRight,false,i<3?37:i<5?60:76,23);
        controls[i]->setBounds(x+lw,y,width-lw-3,26);
    }
}

void SamplerPanel::sampleMenu(){
    PopupMenu m;bool ok=selectedSound.isValid()&&displayedFile.existsAsFile()&&total>0&&rate>0;
    m.addItem(1,"Sustituir muestra…");m.addItem(2,"Añadir capa…");m.addItem(3,"Eliminar capa",ok);
    m.addSeparator();m.addItem(4,"Ampliar fragmento",ok);m.addItem(5,"Ver todo",ok);
    m.addItem(6,"Usar todo el archivo",ok);m.addItem(7,"Normalizar a −0,3 dB",ok);m.addItem(8,"Compensar panorama",ok);
    m.addSeparator();m.addItem(9,"Recortar a un WAV nuevo",ok);m.addItem(10,"Invertir en un WAV nuevo",ok);
    PopupMenu sub;for(int n:{4,8,16,32})sub.addItem(100+n,String(n)+" cortes");m.addSubMenu("Crear pista con cortes",sub,ok);
    int action=pvlseui::showMenu(m);if(!action)return;
    if(action==1||action==2){chooseSample(action==2);return;}if(!ok)return;
    stopAudition();
    if(action==3){removeLayer.triggerClick();return;}
    if(action==4){setView(excerpt.getStart(),excerpt.getLength());return;}
    if(action==5){setView(0,total);return;}if(action==6){commitExcerpt(0,total);return;}
    if(action>100){
        int count=action-100;auto file=displayedFile;auto section=excerpt;
        if(section.getLength()/count<.005){app.setStatus("Elige un fragmento más largo");return;}
        auto owner=Component::SafePointer<Main>(&app);
        MessageManager::callAsync([owner,count,file,section](){
            if(!owner||!owner->edit||!file.existsAsFile())return;
            auto& host=*owner;
            auto fx=host.edit->getPluginCache().createNewPlugin(te::SamplerPlugin::xmlTypeName,{});
            auto* s=dynamic_cast<te::SamplerPlugin*>(fx.get());if(!s)return;
            host.transaction("Muestra en cortes");double piece=section.getLength()/count;
            for(int j=0;j<count;j++){
                auto err=s->addSound(file.getFullPathName(),file.getFileNameWithoutExtension()+" "+String(j+1),section.getStart()+piece*j,piece,0.);
                if(err.isNotEmpty()){host.setStatus(err);return;}
                s->setSoundParams(j,36+j,36+j,36+j);s->setSoundOpenEnded(j,true);
            }
            host.addTrack(true);auto* dst=host.track();if(!dst)return;
            dst->setName(file.getFileNameWithoutExtension()+"   /   "+String(count));dst->pluginList.insertPlugin(fx,0,nullptr);
            dst->state.setProperty("flRoot",36,&host.edit->getUndoManager());host.refreshChain(0);
            host.setStatus("Cortes desde MIDI 36   /   "+String(count));
        });return;
    }
    std::unique_ptr<AudioFormatReader> reader(formats.createReaderFor(displayedFile));if(!reader)return;
    auto first=jmax<juce::int64>(0,juce::int64(std::llround(excerpt.getStart()*reader->sampleRate)));
    auto last=jmin(reader->lengthInSamples,juce::int64(std::llround(excerpt.getEnd()*reader->sampleRate)));
    int channels=jlimit(1,2,int(reader->numChannels));
    if(last<=first){app.setStatus("El fragmento está vacío");return;}
    if(action==7||action==8){
        AudioBuffer<float> tmp(channels,32768);float peak=0;double energy[2]{};
        for(auto n=first;n<last;){
            auto size=int(jmin<juce::int64>(32768,last-n));
            if(!reader->read(&tmp,0,size,n,true,true)){app.setStatus("No se pudo leer la muestra");return;}
            for(int k=0;k<channels;k++){peak=jmax(peak,tmp.getMagnitude(k,0,size));double a=tmp.getRMSLevel(k,0,size);energy[k]+=a*a*size;}n+=size;
        }
        if(peak<=1.e-8f)return;
        if(action==7)gain.setValue(jlimit(-48.,48.,-.3-20*std::log10(double(peak))),sendNotificationSync);
        else{auto l=std::sqrt(energy[0]),r=std::sqrt(energy[1]);pan.setValue(channels<2?0.:jlimit(-.95,.95,(l-r)/(l+r+1.e-9)),sendNotificationSync);}
        return;
    }
    auto dir=app.project.getSiblingFile(app.project.getFileNameWithoutExtension()+"_Media").getChildFile("Sampler");
    if(dir.createDirectory().failed()){app.setStatus("No se pudo crear la carpeta de medios");return;}
    auto file=dir.getNonexistentChildFile(displayedFile.getFileNameWithoutExtension()+(action==10?"_REV":"_CUT"),".wav");
    auto stream=file.createOutputStream();if(!stream||!stream->openedOk())return;
    WavAudioFormat wav;std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(stream.get(),reader->sampleRate,channels,32,{},0));
    if(!writer)return;stream.release();
    AudioBuffer<float> data(channels,32768);bool saved=true;
    for(juce::int64 n=0;n<last-first;){
        int size=int(jmin<juce::int64>(32768,last-first-n));
        if(!reader->read(&data,0,size,action==10?last-n-size:first+n,true,true)){saved=false;break;}
        if(action==10)data.reverse(0,size);
        if(!writer->writeFromAudioSampleBuffer(data,0,size)){saved=false;break;}n+=size;
    }
    writer.reset();if(!saved){file.deleteFile();app.setStatus("No se pudo guardar la muestra");return;}
    app.transaction("Editar muestra");sampler.setSoundMedia(selected,file.getFullPathName());
    sampler.setSoundName(selected,file.getFileNameWithoutExtension());sampler.setSoundExcerpt(selected,0.,double(last-first)/reader->sampleRate);refresh();
}
