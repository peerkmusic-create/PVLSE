#pragma once

void Main::runGuideTests(const File& dir, std::function<void(bool,String)> check)
{
    using arrangementGuides::Scale;
    const auto oldZoom=pxBeat;
    const bool oldDetail=showDetail;
    const auto oldGrid=arrangementGrid;
    newProject(true);
    showDetail=false; resized();
    for (int i=0;i<2;++i) {
        auto* clip=dynamic_cast<te::MidiClip*>(tracksList()[i]->getClips()[0]);
        clip->setLoopRangeBeats({BP(0),BP(16)});
        clip->setEnd(TP(seconds(640)),false);
    }
    selA=selB=marker=0; lastTransportX=-1;
    auto render=[&] {
        Image im(Image::RGB,timeline.getWidth(),timeline.getHeight(),true);
        Graphics g(im);timeline.paint(g);return im;
    };
    bool scales=true,tones=true,panStable=true;
    const double examples[][2]={{1.5,64},{4.5,64},{8.5,16},{28,4},{90,1},{233,1},{800,.25},{1600,.0625}};
    for (const auto& example:examples) {
        pxBeat=example[0]; const double band=example[1];
        scales &= Scale(pxBeat).band==band;
        leftBeat=64;
        const double first=(std::floor(leftBeat/band)+.313)*band;
        const double next=first+band;
        const auto frame=render();
        const int x=roundToInt(xAt(first)), x2=roundToInt(xAt(next));
        for (int trackNumber : {0,2}) {
            const int y=trackY(trackNumber)+38;
            tones &= frame.getPixelAt(x,y)!=frame.getPixelAt(x2,y)
                  && frame.getPixelAt(x,y)==frame.getPixelAt(roundToInt(xAt(first+2*band)),y);
        }
        const int shift=19;
        leftBeat+=shift/pxBeat;
        const auto shifted=render();
        for (int trackNumber:{0,2}) {
            const int y=trackY(trackNumber)+38;
            // Average out the one-pixel editing lines whose rasterisation can round
            // in either direction when the musical coordinate falls on half a pixel.
            auto tone=[](const Image& image,int cx,int cy) {
                std::array<int,9> values{};
                for(int k=-4;k<=4;++k)values[size_t(k+4)]=image.getPixelAt(cx+k,cy).getGreen();
                std::sort(values.begin(),values.end());
                return values[4];
            };
            const auto before=tone(frame,x2,y),after=tone(shifted,x2-shift,y);
            if(std::abs(before-after)>1)
                Logger::writeToLog("Guide pan zoom="+String(pxBeat)+" track="+String(trackNumber)+" x="+String(x2)+" before="+String(before)+" after="+String(after));
            panStable &= std::abs(before-after)<=1;
        }
    }
    check(scales,"Ocho escalas de zoom: frases de 16 y 4 compases, un compas, un pulso y subdivisiones");
    check(tones,"Alternancia clara y oscura tanto en clips MIDI largos como en pistas vacias");
    check(panStable,"El sombreado conserva el mismo compas de origen al desplazar la vista");
    check(Scale(4.5).label==16 && Scale(1.6).label==32 && Scale(90).label==1
           && arrangementGuides::position(72)=="19" && arrangementGuides::position(73)=="19.2"
           && arrangementGuides::position(73.5)=="19.2.3","Numeracion de compases, pulsos y semicorcheas segun el zoom");
    pxBeat=28; leftBeat=64;
    const auto straight=render();
    arrangementGrid.triplet=!arrangementGrid.triplet;
    arrangementGrid.snap=!arrangementGrid.snap;
    const auto triplet=render();
    bool stable=true;
    for (int row:{0,2}) for (double beat:{64.48,68.48,72.48}) {
        const int x=roundToInt(xAt(beat)),y=trackY(row)+38;
        stable &= straight.getPixelAt(x,y)==triplet.getPixelAt(x,y);
    }
    check(stable,"Los bloques de frase son independientes de los tresillos y del ajuste magnetico");
    arrangementGrid=oldGrid;
    for(int i=0;i<=24;++i) {
        pxBeat=1.6*std::pow(2.,i/3.);
        leftBeat=jmax(0.,72.-contentWidth()*.48/pxBeat);
        auto file=dir.getChildFile("zoom-"+String(i).paddedLeft('0',2)+".png");file.deleteFile();
        auto snapshot=render();
        auto view=snapshot.getClippedImage({0,0,snapshot.getWidth(),jmin(trackAreaBottom(),trackY(3)+37)});
        if(auto out=file.createOutputStream())PNGImageFormat().writeImageToStream(view,*out);
    }
    pxBeat=oldZoom;showDetail=oldDetail;newProject(true);resized();

    if (auto* window=findParentComponentOfClass<ProjectWindow>()) {
        auto pump=[] {MessageManager::getInstance()->runDispatchLoopUntil(200);};
        auto* display=Desktop::getInstance().getDisplays().getDisplayForRect(window->getScreenBounds());
        if (!display) { check(false,"Monitor disponible para probar F11"); return; }
        const auto total=display->totalArea;
        const auto before=window->getBounds();
        keyPressed(KeyPress(KeyPress::F11Key),this);pump();
        check(window->inPresentation() && window->getScreenBounds()==total
              && !window->isUsingNativeTitleBar() && window->getTitleBarHeight()==0,
              "F11 cubre el rectangulo total del monitor y elimina el marco");
        keyPressed(KeyPress(KeyPress::F11Key),this);pump();
        check(!window->inPresentation() && window->isUsingNativeTitleBar() && window->getBounds()==before,
              "Segundo F11 restaura exactamente la posicion y las dimensiones previas");
    }
}
