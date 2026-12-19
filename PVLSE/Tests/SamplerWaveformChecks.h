// Runs inside Main::runWorkflowTests with the actual docked Sampler and stereo fixture.
if (auto* panel = devicePanel ? dynamic_cast<SamplerPanel*>(devicePanel->editor()) : nullptr)
{
    auto pump = [] { MessageManager::getInstance()->runDispatchLoopUntil(30); };
    auto deadline = Time::getMillisecondCounterHiRes() + 5000;
    while (!panel->thumbnail.isFullyLoaded() && Time::getMillisecondCounterHiRes() < deadline) pump();
    check(panel->thumbnail.getNumChannels() == 2 && std::abs(panel->total - 2.) < .0001,
          "Sampler muestra la onda estereo desde la apertura de la pista");
    auto area = panel->waveBounds();
    auto mouse = [&](float x, float downX, int modifiers)
    {
        Point<float> pos{x, float(area.getCentreY())}, origin{downX, pos.y};
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), pos, ModifierKeys(modifiers),
                          1,0,0,0,0,panel,panel,Time::getCurrentTime(),origin,Time::getCurrentTime(),1,x != downX);
    };
    float centre = float(area.getCentreX()), left = float(area.getX());
    auto anchor = panel->timeAt(centre);
    MouseWheelDetails wheel{}; wheel.deltaY = .45f;
    panel->mouseWheelMove(mouse(centre, centre, ModifierKeys::ctrlModifier), wheel);
    check(panel->view.getLength() < 1. && std::abs(panel->timeAt(centre) - anchor) < .0001,
          "Ctrl rueda amplia la onda de Sampler manteniendo el tiempo bajo el puntero");
    panel->fit.onClick();
    panel->mouseDown(mouse(left, left, ModifierKeys::leftButtonModifier));
    float target = left + area.getWidth() * .25f;
    panel->mouseDrag(mouse(target, left, ModifierKeys::leftButtonModifier));
    check(sampler->getSoundStartTime(0) == 0 && panel->excerpt.getStart() > .49,
          "Arrastrar un marcador da respuesta visual sin releer el sample en cada pixel");
    panel->mouseUp(mouse(target, left, 0));
    check(std::abs(sampler->getSoundStartTime(0) - .5) < .0001 && std::abs(sampler->getSoundLength(0) - 1.5) < .0001,
          "Soltar marcador guarda el inicio y conserva el fin de la muestra");
    edit->getUndoManager().undo(); pump();
    check(sampler->getSoundStartTime(0) == 0 && panel->excerpt.getStart() == 0,
          "Deshacer recupera el tramo de Sampler y sus marcadores");
    {
        auto& transport = edit->getTransport();
        te::TransportControl::ScopedContextAllocator restore(transport);
        transport.stop(false,true);
        transport.freePlaybackContext();
        sampler->initialise({TP(0),48000,256});
        BigInteger keys;
        keys.setBit(60);
        sampler->playNotes(keys);
        AudioBuffer<float> block(2,256);
        te::PluginRenderContext context(&block,AudioChannelSet::stereo(),0,256,nullptr,0,{TP(0),TP(256./48000)},true,false,false,false);
        auto peak = [&]{block.clear();sampler->applyToBuffer(context);return block.getMagnitude(0,256);};
        float before = peak();
        sampler->setSoundGains(0,-3,.1f);
        pump();
        check(before > .0001f && peak() > .0001f,
              "Editar los niveles de la zona conserva el audio de la nota sostenida");
        sampler->allNotesOff();
        sampler->deinitialise();
    }
    // The second layer is intentionally a different file, envelope and stereo image.
    // It also makes incorrect source reuse visible in the real panel snapshot.
    File percussion = dir.getChildFile("Percusion_140bpm.wav");
    constexpr int frames = 82286;  // one 4/4 bar at 140 BPM / 48 kHz
    AudioBuffer<float> rhythm(2, frames);
    for (int i = 0; i < frames; ++i)
    {
        double time = i / 48000.;
        double beat = time * 140. / 60.;
        int eighth = int(beat * 2.);
        double local = (beat * 2. - eighth) * 30. / 140.;
        double kick = (eighth % 2 == 0) ? .8 * std::exp(-local * 27.) * std::sin(2. * MathConstants<double>::pi * (48. * local + 2.1 * (1. - std::exp(-local * 65.)))) : 0.;
        double hat = (eighth % 2 == 1) ? .36 * std::exp(-local * 65.) * std::sin(54000. * local) * std::cos(28900. * local) : 0.;
        rhythm.setSample(0, i, float(kick + .5 * hat));
        rhythm.setSample(1, i, float(kick + hat));
    }
    editing::write(percussion, rhythm, 48000);
    bool added = panel->loadSample(percussion, true);
    panel->root.setValue(48, sendNotificationSync);
    check(added && sampler->getNumSounds() == 2 && sampler->getKeyNote(0) == 60 && sampler->getKeyNote(1) == 48,
          "Anadir y editar una capa de Sampler conserva la raiz de la anterior");
    panel->layers.setSelectedId(1, sendNotificationSync);
    check(panel->selected == 0 && int(panel->root.getValue()) == 60,
          "Selector de capa recupera su nota raiz y su forma de onda");
    panel->layers.setSelectedId(2, sendNotificationSync);
    deadline = Time::getMillisecondCounterHiRes() + 5000;
    while (!panel->thumbnail.isFullyLoaded() && Time::getMillisecondCounterHiRes() < deadline) pump();
    check(panel->displayedFile == percussion && std::abs(panel->total - frames / 48000.) < .0001,
          "La onda cambia al fichero y duracion de la capa elegida");
    panel->commitExcerpt(.045, 1.53);
    pump();
    FileOutputStream output(dir.getChildFile("PVLSE_0.5.6_Sampler.png"));
    PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),output);
}
