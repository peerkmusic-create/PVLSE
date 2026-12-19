#pragma once

void Main::runRulerTests(const File& dir, std::function<void(bool, String)> check)
{
    const auto oldSize = getBounds();
    const auto oldZoom = pxBeat;
    const bool oldDetail = showDetail, oldAutomation = automation;
    newProject(true);
    while (visibleTracks().size() < 12)
        addTrack(false);

    setSize(1500, 900);
    showDetail = false;
    automation = true;
    selectTrack(0);
    setTrackBaseHeight(0, 104);
    setTrackBaseHeight(1, 150);
    pxBeat = 32;
    leftBeat = 0;
    lastTransportX = -1;
    resized();
    scrollVertical(0);

    auto render = [&] {
        Image image(Image::RGB, timeline.getWidth(), timeline.getHeight(), true);
        Graphics g(image);
        timeline.paint(g);
        return image;
    };
    auto equals = [](const Image& a, const Image& b, Rectangle<int> area) {
        for (int y = area.getY(); y < area.getBottom(); ++y)
            for (int x = area.getX(); x < area.getRight(); ++x)
                if (a.getPixelAt(x,y) != b.getPixelAt(x,y))
                    return false;
        return true;
    };
    const Rectangle<int> upper(0, 0, contentWidth(), barRulerHeight);
    const Rectangle<int> lower(0, timeRulerTop(), contentWidth(), timeRulerHeight);
    const Rectangle<int> clock(contentWidth(), timeRulerTop(), headerWidth, timeRulerHeight);
    const auto first = render();
    bool topStable = true, bottomStable = true, bodyChanged = false;
    for (const int offset : {15, 64, 130, 219}) {
        scrollVertical(offset);
        const auto next = render();
        topStable &= equals(first, next, upper);
        bottomStable &= equals(first, next, lower);
        bodyChanged |= !equals(first, next, {20, barRulerHeight, 180, 90});
    }
    check(topStable && bodyChanged, "Cuatro desplazamientos verticales: los clips se mueven y la regla de compases permanece identica pixel a pixel");
    check(bottomStable, "Las pistas no pintan sobre la regla inferior al desplazarse");
    scrollVertical(64);
    check(trackAtY(35) == -1 && trackAtY(36) == 0 && trackAtY(trackAreaBottom()) == -1
          && clipAt({50,28}) == nullptr && clipAt({50,float(trackAreaBottom()+2)}) == nullptr,
          "Las dos reglas excluyen la seleccion de clips y pistas");
    scrollVertical(1.e7);
    check(trackAtY(trackAreaBottom()-1) == visibleTracks().getLast(),
          "La ultima pista queda accesible encima de la regla inferior");

    scrollVertical(64);
    tempo.setValue(120,sendNotificationSync);
    const auto at120 = render();
    check(arrangementClock::format(seconds(4),true)=="0:02" && arrangementClock::format(seconds(120),true)=="1:00",
          "A 120 BPM el compas 2 cae en 0:02 y el 31 en 1:00");
    tempo.setValue(140,sendNotificationSync);
    const auto at140 = render();
    check(arrangementClock::format(seconds(4),true)=="0:01.714" && arrangementClock::format(seconds(140),true)=="1:00"
          && !equals(at120,at140,lower), "A 140 BPM el texto se redibuja y el compas 36 coincide con 1:00");
    check(arrangementClock::format(59.9998,true)=="1:00" && arrangementClock::format(59.9998,false)=="0:59"
          && arrangementClock::format(3672.3,false)=="61:12", "Redondeo de marcas y contador de minutos transcurridos");

    bool aligned = true;
    for (double zoom : {5., 12., 32., 120.}) {
        pxBeat = zoom;
        leftBeat = 8.5;
        const double step = arrangementClock::timeStep(zoom);
        const double beat = std::ceil((leftBeat+1)/step)*step;
        const int x = roundToInt(xAt(beat));
        const auto image = render();
        aligned &= step*zoom >= 82 && step*zoom < 164
            && image.getPixelAt(x,lower.getY()+2) == palette::dim
            && image.getPixelAt(x-1,lower.getY()+2) == palette::panel;
    }
    check(aligned, "Las marcas mantienen su coordenada musical con cuatro niveles de zoom y desplazamiento horizontal fraccionario");
    pxBeat=32; leftBeat=0;
    edit->getTransport().setPosition(TP(64.25));
    updateTransportDisplay(beats(TP(64.25)),false,false);
    const auto later = render();
    check(lastClockSecond==64 && !equals(at140,later,clock), "El transporte en 1:04 actualiza el contador inferior");
    edit->getTransport().setPosition(TP(seconds(8)));
    marker=8;
    updateTransportDisplay(8,false,false);
    const auto screenshot=dir.getChildFile("PVLSE_0.5.15_Reglas.png");
    screenshot.deleteFile();
    if (auto out=screenshot.createOutputStream())
        check(PNGImageFormat().writeImageToStream(render(),*out), "Captura del Arrangement con una pista parcialmente visible y las dos reglas");
    pxBeat=oldZoom;automation=oldAutomation;showDetail=oldDetail;
    setSize(oldSize.getWidth(),oldSize.getHeight());
    newProject(true);
}
