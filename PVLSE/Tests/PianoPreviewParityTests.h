#pragma once
#include "../third_party/modules/tracktion_engine/playback/graph/tracktion_NotePlaybackVariations.h"

static void testMidiVariationPlayback(Main& app, std::function<void(bool, String)> check) {
    TemporaryFile sample(".wav");
    AudioBuffer<float> tone(1, 96000);
    for (int i = 0; i < tone.getNumSamples(); ++i)
        tone.setSample(0, i, float(.35 * std::sin(i * .05)));
    editing::write(sample.getFile(), tone, 48000.);
    app.newProject(false);
    app.edit->tempoSequence.getTempo(0)->setBpm(120);
    app.selectTrack(1);
    auto plugin = app.edit->getPluginCache().createNewPlugin(te::SamplerPlugin::xmlTypeName, {});
    auto* sampler = dynamic_cast<te::SamplerPlugin*>(plugin.get());
    if (!sampler || sampler->addSound(sample.getFile().getFullPathName(), "Referencia", 0., 2., 0.).isNotEmpty()) {
        check(false, "Preparar instrumento para render de probabilidad MIDI");
        return;
    }
    sampler->setSoundParams(0, 60, 0, 127);
    app.track()->pluginList.insertPlugin(plugin, 0, nullptr);
    app.createMidi(0, 4);
    auto* clip = app.midiClip();
    auto& seq = clip->getSequence();
    auto* skipped = seq.addNote(60, BP(0), BD(.8), 108, 0, nullptr);
    auto* played = seq.addNote(66, BP(1), BD(.8), 47, 0, nullptr);
    skipped->state.setProperty("pvlseNoteChance", 0, nullptr);
    played->state.setProperty("pvlseVelocityDeviation", 34, nullptr);
    clip->setLoopRangeBeats({BP(0), BP(2)});

    auto render = [&](double start, double end, AudioBuffer<float>& result) {
        TemporaryFile wavFile(".wav");
        WavAudioFormat wav;
        te::Renderer::Parameters settings(*app.edit);
        settings.tracksToDo.setRange(0, te::getAllTracks(*app.edit).size(), true);
        settings.destFile = wavFile.getFile();
        settings.audioFormat = &wav;
        settings.sampleRateForAudio = 48000;
        settings.bitDepth = 24;
        settings.time = {TP(start), TP(end)};
        settings.endAllowance = TD(0);
        const auto output = renderDetached("Probabilidad MIDI", settings);
        double sr = 0;
        String error;
        return editing::read(output, result, sr, error) && result.getNumSamples() >= int((end-start)*48000.)-2;
    };

    auto peakAt = [](const AudioBuffer<float>& samples, double t) {
        return samples.getMagnitude(roundToInt(t * 48000.), 800);
    };
    AudioBuffer<float> both;
    bool valid = render(0., 2., both);
    check(valid && peakAt(both, .1) < .0001f && peakAt(both, .6) > .003f &&
          peakAt(both, 1.1) < .0001f && peakAt(both, 1.6) > .003f,
          "Render WAV de dos vueltas omite 0 % y hace sonar la nota al 100 % en ambas");
    AudioBuffer<float> mid;
    bool silent = render(.12, .26, mid) && peakAt(mid, .06) < .0001f;
    bool sounding = render(.62, .76, mid) && peakAt(mid, .06) > .003f;
    check(silent && sounding, "Comenzar el render dentro de una nota mantiene el silencio o recupera la voz sostenida");

    played->state.setProperty("pvlseNoteChance", 52, nullptr);
    played->state.setProperty("pvlseVelocityDeviation", -120, nullptr);
    for (bool mpe : {false, true}) {
        clip->setMPEMode(mpe);
        auto& expanded = clip->getSequenceLooped();
        auto events = expanded.exportToPlaybackMidiSequence(*clip, te::MidiList::TimeBase::seconds, mpe);
        events.updateMatchedPairs();
        te::NotePlaybackVariations rules;
        rules.prepare(*clip, expanded, events, te::MidiList::TimeBase::seconds);
        rules.startPass(42);
        bool paired = true, rejected = false, admitted = false;
        int minimum = 128, maximum = 0;
        for (int pass = 0; pass < 160; ++pass) {
            for (int i = 0; i < events.getNumEvents(); ++i) {
                auto source = events.getEventPointer(i)->message;
                if (!source.isNoteOn() || source.getNoteNumber() != 66) continue;
                auto offIndex = events.getIndexOfMatchingKeyUp(i);
                if (offIndex < 0) { paired = false; continue; }
                auto off = events.getEventPointer(offIndex)->message;
                bool playedThisTime = rules.apply(i, source);
                paired &= playedThisTime == rules.apply(offIndex, off);
                rejected |= !playedThisTime;
                admitted |= playedThisTime;
                if (playedThisTime) {
                    minimum = jmin(minimum, int(source.getVelocity()));
                    maximum = jmax(maximum, int(source.getVelocity()));
                }
            }
            rules.nextPass();
        }
        check(rejected && admitted && paired && minimum >= 1 && maximum <= 47 && minimum < maximum,
              String(mpe ? "MPE" : "MIDI") + " empareja Note On/Off, sortea cada vuelta y limita desviacion negativa al rango MIDI");
    }
}


static void runPianoPreviewParityTests(Main& app, std::function<void(bool, String)> check) {
    testMidiVariationPlayback(app, check);
    struct Monitor final : te::AudioTrack::Listener {
        explicit Monitor(te::AudioTrack& target) : track(target) { track.addListener(this); }
        ~Monitor() override { track.removeListener(this); }
        void injectLiveMidiMessage(te::AudioTrack&, const te::MidiMessageWithSource& msg, bool&) override {
            messages.add(msg);
        }
        void recordedMidiMessageSentToPlugins(te::AudioTrack&, const MidiMessage&) override {}
        te::AudioTrack& track;
        Array<MidiMessage> messages;
        bool has(int index, int channel, int pitch, int velocity) const {
            if (!isPositiveAndBelow(index, messages.size())) return false;
            const auto& m = messages.getReference(index);
            return m.getChannel() == channel && m.getNoteNumber() == pitch &&
                   (velocity ? m.isNoteOn() && int(m.getVelocity()) == velocity : m.isNoteOff());
        }
    };
    auto& p = app.piano;
    const bool oldPreference = p.previewEnabled;
    app.newProject(false);
    app.selectTrack(1);
    app.createMidi(0, 4);
    auto* clip = app.midiClip();
    if (!clip || !clip->getAudioTrack() || app.tracksList().size() < 2) {
        check(false, "Preparar pista de instrumento y clip de preescucha");
        return;
    }
    auto& seq = clip->getSequence();
    clip->setMidiChannel(te::MidiChannel(7));
    auto* root = seq.addNote(60, BP(0), BD(.5), 46, 0, nullptr);
    auto* third = seq.addNote(64, BP(0), BD(.5), 91, 0, nullptr);
    auto* muted = seq.addNote(67, BP(0), BD(.5), 126, 0, nullptr);
    muted->setMute(true, nullptr);
    const auto oldBounds = p.getBounds();
    const auto oldMode = p.chanceLane;
    const auto oldDraw = app.draw;
    const auto oldVelocity = p.lastVelocity;
    p.setSize(840, 420);
    p.setChanceLane(false);
    p.laneButton.onClick();
    app.draw = false;
    root->state.setProperty("pvlseNoteChance", 30, nullptr);
    const Point<float> start(58, p.laneY(*root)), end(58, float(p.velocityBottom()-6));
    auto mouse = [&](Point<float> pt) {
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), pt,
            ModifierKeys(ModifierKeys::leftButtonModifier), 1, 0, 0, 0, 0, &p, &p,
            Time::getCurrentTime(), start, Time::getCurrentTime(), 1, pt != start);
    };
    p.mouseDown(mouse(start));
    p.mouseDrag(mouse(end));
    p.mouseUp(mouse(end));
    check(p.chanceLane && p.laneValue(*root)==0 && root->getVelocity()==46 && p.lastVelocity==oldVelocity,
          "Arrastrar el marcador de probabilidad al suelo fija 0 % y conserva la velocidad");
    app.draw = true;
    const Point<float> middle(58, float(p.velocityBottom()-30));
    p.mouseDown(mouse(middle)); p.mouseUp(mouse(middle));
    check(p.laneValue(*root)==50 && p.laneValue(*third)==100 && root->getVelocity()==46,
          "Dibujar en el carril de probabilidad escribe 50 % en la seleccion");
    app.keyPressed(KeyPress('3'), &p);
    app.keyPressed(KeyPress('2'), &p);
    app.keyPressed(KeyPress(KeyPress::returnKey), &p);
    app.keyPressed(KeyPress(KeyPress::upKey), &p);
    app.keyPressed(KeyPress(KeyPress::downKey, ModifierKeys::shiftModifier, 0), &p);
    check(p.laneValue(*root)==41 && root->getVelocity()==46 && root->getNoteNumber()==60,
          "32 e Intro, Arriba y Mayus+Abajo ajustan la probabilidad a 41 % sin transponer");
    p.laneButton.onClick();
    check(!p.chanceLane && p.laneValue(*root)==46,
          "Cambiar a velocidad recupera el carril y el valor original de la nota");
    p.setChanceLane(oldMode); app.draw=oldDraw; p.setBounds(oldBounds);
    Monitor target(*clip->getAudioTrack()), other(*app.tracksList()[0]);
    app.selectTrack(0);
    p.setPreviewEnabled(true);
    p.audition(56, 27);
    check(target.has(0, 7, 56, 27) && other.messages.isEmpty(),
          "La preescucha entra en la pista y el canal MIDI del clip con su velocidad");
    p.audition(57, 78);
    p.stopAudition();
    p.stopAudition();
    check(target.messages.size() == 4 && target.has(1, 7, 56, 0) &&
          target.has(2, 7, 57, 78) && target.has(3, 7, 57, 0),
          "Cambio de altura y fin del gesto envian una sola liberacion por nota");
    target.messages.clear();
    p.selection = { root->state, third->state, muted->state, root->state };
    p.auditionSelection(*clip, 2);
    p.updatePlayback();
    bool sounded = target.messages.size() == 2 && target.has(0, 7, 60, 46) && target.has(1, 7, 64, 91);
    p.updatePlayback();
    check(sounded && target.messages.size() == 4 && target.has(2, 7, 60, 0) && target.has(3, 7, 64, 0),
          "El acorde conserva dinamica, omite notas mudas y libera cada voz al vencer la preescucha");
    target.messages.clear();
    p.audition(63, 80);
    p.setPreviewEnabled(false);
    p.audition(66, 27);
    p.auditionSelection(*clip);
    check(!p.previewButton.getToggleState() && target.messages.size() == 2 && target.has(1, 7, 63, 0),
          "Desactivar preescucha libera las voces y silencia tanto las notas como la seleccion");
    target.messages.clear();
    p.setPreviewEnabled(true);
    p.audition(61, 64);
    app.selectClip(nullptr);
    p.audition(62, 64);
    check(target.messages.size() == 2 && target.has(1, 7, 61, 0),
          "Cerrar el clip libera la nota en su canal de origen");
    p.setPreviewEnabled(oldPreference);
}
