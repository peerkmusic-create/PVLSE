newProject(false,false);
stopTimer();
auto* sourceTrack = tracksList()[0];
const int sampleRate = 48000;
AudioBuffer<float> tone(2, sampleRate);
tone.clear();
for (int i = 0; i < sampleRate; ++i)
    tone.setSample(1, i, 0.8f * std::sin(i * 2 * MathConstants<double>::pi / 48));
auto file = dir.getChildFile("GroupCalibration.wav");
check(editing::write(file, tone, sampleRate), "Write right-channel reference tone");
auto addTone = [&](te::AudioTrack* t) {
    auto clip = t->insertWaveClip("Calibration", file, {{TP(0),TP(1)},TD(0)}, false);
    if (clip) { clip->setAutoTempo(false); clip->setAutoCrossfade(false); }
    return clip != nullptr;
};
check(addTone(sourceTrack), "Insert group source");
selectHeader(tracksList().indexOf(sourceTrack), ModifierKeys());
auto* group = createBus(true);
if (!group) { check(false,"Create group"); return 1; }
auto* fader = group->getVolumePlugin();
auto master = edit->getMasterVolumePlugin();
master->setVolumeDb(-1.f);
sourceTrack->getVolumePlugin()->setVolumeDb(0.f);
auto verifyOutput = [&](String label) {
    WavAudioFormat wav;
    te::Renderer::Parameters settings(*edit);
    settings.destFile = dir.getChildFile(label + ".wav"); settings.audioFormat = &wav;
    settings.sampleRateForAudio = sampleRate; settings.bitDepth = 32;
    settings.tracksToDo.setRange(0,te::getAllTracks(*edit).size(),true);
    settings.time = {TP(0),TP(1)}; settings.useMasterPlugins = true;
    settings.canRenderInMono = false;
    auto output = renderDetached("QA group", settings);
    std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(output));
    AudioBuffer<float> audio(2,sampleRate);
    bool ok = reader && reader->lengthInSamples == sampleRate && reader->read(&audio,0,sampleRate,0,true,true);
    auto peakDb = ok ? Decibels::gainToDecibels(audio.getMagnitude(0,sampleRate)) : -100.f;
    check(ok && std::abs(peakDb+6.f)<0.035f,label+" / peak "+String(peakDb,4)+" dBFS");
};
const float rawDb = Decibels::gainToDecibels(0.8f) - 1.f;
for (auto initialMaster : {-3.2f, -8.f}) {
    fader->setVolumeDb(initialMaster - rawDb);
    auto before = fader->getVolumeDb();
    bool success = matchGroupToMaster(group->itemID);
    check(success && std::abs(fader->getVolumeDb()-before+6.f+initialMaster)<0.03f,
          "Correct group delta from "+String(initialMaster,1)+" dBFS / "+status);
    if (success) {
        verifyOutput(initialMaster > -6.f ? "attenuate" : "raise");
        history(false);
        check(std::abs(fader->getVolumeDb()-before)<.002f,"Undo group fader");
        history(true);
        check(std::abs(fader->getVolumeDb()-(before-6.f-initialMaster))<.03f,"Redo group fader");
    }
}
auto* outside = tracksList().getLast();
check(outside != group && outside != sourceTrack && addTone(outside), "Insert parallel dry signal");
outside->getVolumePlugin()->setVolumeDb(-16.f);
fader->setVolumeDb(0.f);
if (matchGroupToMaster(group->itemID)) verifyOutput("parallel");
else check(false,"Parallel routing / "+status);
check(std::abs(master->getVolumeDb()+1.f)<.001f && std::abs(outside->getVolumePlugin()->getVolumeDb()+16.f)<.001f,
      "Master and parallel faders preserve their gains");
outside->getVolumePlugin()->setVolumeDb(0.f);
auto last=fader->getSliderPos();
check(!matchGroupToMaster(group->itemID) && fader->getSliderPos()==last,"Unreachable parallel peak preserves fader");
outside->setMute(true);
sourceTrack->setMute(true);
check(!matchGroupToMaster(group->itemID) && fader->getSliderPos()==last,"Silence preserves fader");
check(!matchGroupToMaster(sourceTrack->itemID),"Ordinary track rejected");
