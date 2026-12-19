#include "../src/StudioEditor.h"
#include <iostream>
#include <stdexcept>
using namespace pk;
void need(bool q, const char *msg) {
    if (!q)
        throw std::runtime_error(msg);
}
double rms(const Wave &w) {
    double a = 0;
    for (auto v : w)
        for (auto x : v)
            a += x * x;
    return std::sqrt(a / std::max<size_t>(1, 2 * w.size()));
}
double difference(const Wave &a, const Wave &b) {
    double e = 0;
    int n = (int)std::max(a.size(), b.size());
    for (int i = 0; i < n; ++i)
        for (int c = 0; c < 2; ++c) {
            double x = i < (int)a.size() ? a[i][c] : 0., y = i < (int)b.size() ? b[i][c] : 0.;
            e += (x - y) * (x - y);
        }
    return std::sqrt(e / (2 * n));
}
void capture(Component &ed, File f) {
    auto img = ed.createComponentSnapshot(ed.getLocalBounds(), true, 1.0);
    auto stream = f.createOutputStream();
    need(bool(stream), "screenshot output");
    stream->setPosition(0);
    stream->truncate();
    need(PNGImageFormat().writeImageToStream(img, *stream), "screenshot");
}
Wave audio(Studio &p, int samples, int note = 41, bool trigger = true) {
    Wave w(samples);
    AudioBuffer<float> block(2, 128);
    MidiBuffer midi;
    if (trigger)
        midi.addEvent(MidiMessage::noteOn(1, note, (uint8)127), 0);
    for (int j = 0; j < samples; j += 128) {
        block.clear();
        p.processBlock(block, midi);
        for (int k = 0; k < 128 && j + k < samples; k++)
            w[j + k] = {block.getSample(0, k), block.getSample(1, k)};
    }
    return w;
}
void mouseClick(Component &c, float x, float y) {
    auto src = Desktop::getInstance().getMainMouseSource();
    auto pt = Point<float>(x, y);
    MouseEvent m(src, pt, ModifierKeys(ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0, &c, &c,
                 Time::getCurrentTime(), pt, Time::getCurrentTime(), 1, false);
    c.mouseDown(m);
    c.mouseUp(m);
}
int main(int argc, char **argv) {
    ScopedJuceInitialiser_GUI gui;
    File folder(String::fromUTF8(argv[1]));
    folder.createDirectory();
    auto demo = folder.getChildFile("audio");
    demo.createDirectory();
    Studio p;
    p.prepareToPlay(48000, 128);
    p.generate("Hardgroove", 2831);
    double sr;
    int ch;
    auto w = p.exportAudio(sr, ch);
    need(p.route == Synth && p.profiles.size() == 1546 && !std::atomic_load(&p.published) && rms(w) > .01,
         "independent default synthesizer");
    std::cout << "Synth profiles " << p.profiles.size() << " groups " << p.groups.size()
              << " engine parameters " << p.coreCount << std::endl;
    p.plot(w);
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    editor->setSize(1160, 740);
    capture(*editor, folder.getChildFile("01_Generador.png"));
    auto *studioEditor = dynamic_cast<StudioEditor *>(editor.get());
    need(studioEditor != nullptr, "studio editor");
    studioEditor->showSection("Envolventes");
    capture(*editor, folder.getChildFile("10_Envolventes.png"));
    auto gain0 = p.controls[p.index("eq0gain")]->get(), gain2 = p.controls[p.index("eq2gain")]->get();
    p.value(p.index("eq0gain"), 4.5f);
    p.value(p.index("eq2gain"), -5.f);
    studioEditor->showSection("EQ");
    capture(*editor, folder.getChildFile("11_Ecualizador.png"));
    p.value(p.index("eq0gain"), gain0);
    p.value(p.index("eq2gain"), gain2);
    studioEditor->showSection("Rumble");
    capture(*editor, folder.getChildFile("12_Rumble_Sintesis.png"));
    studioEditor->showSection("Oscilador");
    std::cout << "Generator screenshot" << std::endl;
    // Scroll each secondary dial at least once through the visible UI, including envelope and EQ pages.
    StringArray sections;
    for(int i=0;i<p.coreCount+ClickRef;++i)sections.addIfNotAlreadyThere(desk::section(p.defs[i].id));
    sections.add("Mezcla");sections.add("Variacion");
    std::set<int> touched;
    for(const String& name:sections) {
        studioEditor->showSection(name);
        for(int page=0;page<20;page++) {
            auto snapshot=editor->createComponentSnapshot(editor->getLocalBounds(),true,.25f);
            int added=0;
            for(auto* child:editor->getChildren()) {
                auto* d=dynamic_cast<desk::Dial*>(child);
                if(!d || !d->isVisible() || d->getX()<740)continue;
                if(!touched.insert(d->idx).second)continue;
                ++added;
                auto* param=d->parameter();
                float old=param->get();
                MouseWheelDetails wheel{};wheel.deltaY=param->convertTo0to1(old)>.5f?-1.f:1.f;
                auto m=Desktop::getInstance().getMainMouseSource();
                auto pt=Point<float>(12,12);
                MouseEvent event(m,pt,ModifierKeys{},0,0,0,0,0,d,d,Time::getCurrentTime(),pt,Time::getCurrentTime(),1,false);
                d->mouseWheelMove(event,wheel);
                need(param->get()!=old,"visible dial has no effect on parameter");
                param->setValueNotifyingHost(param->convertTo0to1(old));
            }
            if(!added)break;
            mouseClick(*editor,1102,578);
        }
    }
    need(touched.size()==(size_t)(p.coreCount+ClickRef+9),"missing engine dial");
    std::cout << touched.size() << " secondary parameters respond through visible rotary controls" << std::endl;
    studioEditor->showSection("Oscilador");
    // Test scopes and controls via normal audio export and compare the two channels.
    for (int i = 0; i < 8; i++) {
        auto k = p.slotsMap[i].load();
        auto old = p.controls[k]->get();
        float alt = old < p.defs[k].lo + .54 * (p.defs[k].hi - p.defs[k].lo)
                        ? p.defs[k].lo + .86 * (p.defs[k].hi - p.defs[k].lo)
                        : p.defs[k].lo + .11 * (p.defs[k].hi - p.defs[k].lo);
        p.value(k, alt);
        auto v = p.exportAudio(sr, ch);
        double df = difference(w, v);
        std::cout << p.defs[k].id << " delta RMS " << df << std::endl;
        need(df > 1.e-6, "macro ineffective");
        p.value(k, old);
    }
    Wave reel;
    for (auto group : {"Hardgroove", "Industrial", "Rumble", "Schranz", "Rawstyle", "Zaag"}) {
        p.generate(group, 1423);
        auto one = p.exportAudio(sr, ch);
        p.generate(group, 2864);
        auto two = p.exportAudio(sr, ch);
        need(difference(one, two) > .001, "distinct generation");
        for (auto *q : {&one, &one, &two, &two})
            for (int i = 0; i < (int)std::round(sr * 60. / 140); i++)
                reel.push_back(i < (int)q->size() ? (*q)[i] : Stereo{});
    }
    need(writeWave(demo.getChildFile("Generador.wav"), reel, 48000), "demo");
    for (auto group : p.generationStyles()) {
        p.generate(group, 1749);
        auto s = p.exportAudio(sr, ch);
        need(rms(s) > .0005, "style silent");
    }
    std::cout << "All 18 generation styles pass" << std::endl;
    Item chosen;
    for (auto &i : p.bank.items)
        if (i.group == "Hardgroove" && i.name == "Kick 1") {
            chosen = i;
            break;
        }
    need(chosen.id.isNotEmpty(), "bank item");
    need(p.auditionBank(chosen.id, false, false), "wave audition");
    auto raw = p.exportAudio(sr, ch);
    need(rms(raw) > .0001, "wave audio");
    auto original = std::atomic_load(&p.original);
    auto src = demo.getChildFile("reference-test.wav");
    need(writeNative(src, raw, original->rate, original->channels), "fixture");
    need(p.importReference(src), "reference import");
    need(src.deleteFile(), "reference removed");
    p.fire = false;
    auto reconstructed = p.exportAudio(sr, ch);
    need(reconstructed == raw, "reference null");
    p.plot(reconstructed);
    editor->resized();
    capture(*editor, folder.getChildFile("02_Copia.png"));
    MemoryBlock state;
    p.getStateInformation(state);
    Studio q;
    q.prepareToPlay(48000, 128);
    q.setStateInformation(state.getData(), (int)state.getSize());
    need(q.exportAudio(sr, ch) == raw, "reference recall without WAV");
    for (int k = ClickRef; k <= WidthRef; k++) {
        if (k == WidthRef && original->channels == 1)
            continue;
        p.value(p.coreCount + k, k == PitchRef ? 4 : k == WidthRef ? .1f : -16.f);
        auto edited = p.exportAudio(sr, ch);
        std::cout << studioExtras[k].id << " reference delta " << difference(edited, raw) << std::endl;
        p.value(p.coreCount + k, studioExtras[k].def);
    }
    p.generateFromReference();
    need(p.route == Synth && rms(p.exportAudio(sr, ch)) > .0005, "reference variation");
    p.auditionBank(chosen.id, false, false);
    editor->resized();
    capture(*editor, folder.getChildFile("03_Banco_WAV.png"));
    for (auto rate : {44100, 48000, 96000}) {
        p.prepareToPlay(rate, 128);
        p.generate("Hardgroove", 3421);
        auto note = audio(p, rate / 2);
        need(rms(note) > .008, "host MIDI");
    }
    p.prepareToPlay(48000, 128);
    p.generate("Industrial", 600);
    auto oldTune = p.controls[p.index("tune")]->get();
    MidiBuffer midi;
    midi.addEvent(MidiMessage::controllerEvent(1, 16, 127), 0);
    AudioBuffer<float> block(2, 128);
    p.processBlock(block, midi);
    need(p.controls[p.index("tune")]->get() > oldTune, "CC channel mapping");
    p.setRoute(Layers);
    for (int i = 0; i < 1500 && !std::atomic_load(&p.published); i++)
        Thread::sleep(5);
    editor->resized();
    Component *child = nullptr;
    for (auto *c : editor->getChildren())
        if (dynamic_cast<Editor *>(c)) {
            child = c;
            break;
        }
    need(child, "layer editor");
    StringArray names{"04_Capas.png", "05_Rumble.png",      "06_Blend.png",
                      "07_FX.png",    "08_Banco_Capas.png", "09_Ajustes.png"};
    for (int i = 0; i < 6; i++) {
        capture(*editor, folder.getChildFile(names[i]));
        if(i==2){
            auto before=val(blend(p.copy()),"wet",-4);
            auto pt=Point<float>(310*child->getWidth()/1120.f,(360-72)*child->getHeight()/638.f);
            auto src=Desktop::getInstance().getMainMouseSource();
            MouseEvent event(src,pt,ModifierKeys{},0,0,0,0,0,child,child,Time::getCurrentTime(),pt,Time::getCurrentTime(),1,false);
            MouseWheelDetails wheel{};wheel.deltaY=-1.f;
            child->mouseWheelMove(event,wheel);
            auto after=val(blend(p.copy()),"wet",-4);
            need(after<before && after>before-2.0,"layer rotary wheel");
        }
        if (i < 5)
            mouseClick(*child, (18 + 117 * (i + 1) + 30) * child->getWidth() / 1120.f,
                       (93 - 72) * child->getHeight() / 638.f);
    }
    // Full-bank null test. The inverse takes the stored model after the independent PCM reader has been
    // released.
    AudioFormatManager fm;
    fm.registerBasicFormats();
    int tested = 0;
    for (const auto &item : p.bank.items) {
        if (item.group.isEmpty())
            continue;
        auto dec = [&](bool model) {
            return Material::fromReader(
                std::unique_ptr<AudioFormatReader>(fm.createReaderFor(factoryStream(item.path))), item.name,
                model);
        };
        auto direct = dec(false);
        auto model = dec(true);
        need(direct && model && direct->channels == model->channels && direct->rate == model->rate &&
                 direct->audio == model->audio,
             "factory null");
        ++tested;
    }
    std::cout << "Reconstructed " << tested
              << " factory WAVs: all samples and channels equal at their original rate." << std::endl;
    // A deliberately different L/R pair also tests the width dial and gain separation.
    Wave stereo(12000);
    for (int i = 0; i < 12000; i++) {
        stereo[i] = {float(.5 * std::sin(i * .055)), float(.4 * std::sin(i * .041))};
    }
    auto fixture = demo.getChildFile("stereo-fixture.wav");
    need(writeWave(fixture, stereo, 48000) && p.importReference(fixture), "stereo import");
    fixture.deleteFile();
    p.value(p.coreCount + WidthRef, 0);
    auto mono = p.exportAudio(sr, ch);
    need(difference(stereo, mono) > .1, "width control");
    for (auto f : mono)
        need(f[0] == f[1], "width mono");
    std::cout
        << "Raw bank, lossless reconstruction, deleted source, recall, MIDI, 8 macros and 6 layer pages: PASS"
        << std::endl;
}
