// Feed known blocks through the running device callback. No hardware buffer is included.
auto& dm = engine.getDeviceManager();
auto& device = dm.getHostedAudioDeviceInterface();
te::HostedAudioDeviceInterface::Parameters config;
config.sampleRate = 48000;
config.blockSize = 256;
config.inputChannels = 0;
config.outputChannels = 2;
device.initialise(config);
device.prepareToPlay(config.sampleRate, config.blockSize);
dm.dispatchPendingUpdates();
newProject(false, false);
stopTimer();
auto& transport = edit->getTransport();
AudioBuffer<float> signal(2, 96000);
signal.clear();
for (int n = 0; n < signal.getNumSamples(); ++n)
    signal.setSample(0, n, 0.4f * std::sin(n * 2 * MathConstants<double>::pi / 96));
const auto file = dir.getChildFile("transport-tone.wav");
check(editing::write(file, signal, config.sampleRate), "Write left-channel arrangement tone");
auto clip = track()->insertWaveClip("Tone", file, {{TP(0), TP(2)}, TD(0)}, false);
if (!clip) { check(false, "Insert arrangement tone"); return 1; }
clip->setAutoTempo(false);
clip->setAutoCrossfade(false);
clip->setFadeIn(TD(0));
edit->dispatchPendingUpdatesSynchronously();
transport.ensureContextAllocated();
MessageManager::getInstance()->runDispatchLoopUntil(120);
AudioBuffer<float> block(2, config.blockSize);
MidiBuffer midi;
auto nextBlock = [&] {
    block.clear();
    midi.clear();
    device.processBlock(block, midi);
};
for (int i = 0; i < 12; ++i) nextBlock();
check(play.getTriggeredOnMouseDown(), "Mouse press dispatches Play before release");
auto verifyStart = [&](const String& label, auto start) {
    start();
    check(transport.isPlaying(), label + ": transport started");
    int firstSample = -1;
    for (int i = 0; i < 8; ++i) {
        nextBlock();
        for (int s = 0; s < block.getNumSamples() && firstSample < 0; ++s)
            if (std::abs(block.getSample(0, s)) > 0.0001f)
                firstSample = i * block.getNumSamples() + s;
    }
    check(firstSample >= 0 && firstSample < config.blockSize,
          label + ": first arrangement sample above threshold = " + String(firstSample));
    transport.stop(false, false);
    for (int i = 0; i < 4; ++i) nextBlock();
};
marker = 0;
auto mouseEvent = [&](bool down) {
    auto point = play.getLocalBounds().getCentre().toFloat();
    auto now = Time::getCurrentTime();
    return MouseEvent(Desktop::getInstance().getMainMouseSource(), point,
                      ModifierKeys(down ? ModifierKeys::leftButtonModifier : 0),
                      1, 0, 0, 0, 0, &play, &play, now, point, now, 1, false);
};
verifyStart("Play", [&]{
    static_cast<Component&>(play).mouseDown(mouseEvent(true));
    check(transport.isPlaying(), "Play starts while the mouse is still held");
    static_cast<Component&>(play).mouseUp(mouseEvent(false));
});
marker = 1;
verifyStart("Space from marker", [&]{ keyPressed(KeyPress(KeyPress::spaceKey), this); });
transport.looping = true;
transport.setLoopRange({TP(0), TP(1)});
verifyStart("Resume in loop", [&]{ togglePlay(true); });
transport.looping = false;

// Silent on the left so the outgoing preview cannot satisfy the onset check.
signal.clear();
for (int s = 0; s < signal.getNumSamples(); ++s) signal.setSample(1, s, 0.25f);
const auto previewFile = dir.getChildFile("transport-preview.wav");
check(editing::write(previewFile, signal, config.sampleRate) && preview->load(previewFile, format),
      "Load right-channel preview");
for (int i = 0; i < 8; ++i) nextBlock();
check(block.getMagnitude(1, 0, config.blockSize) > 0.01f, "Preview audible before Play");
auto cancelled = preview->cancelled = std::make_shared<std::atomic<bool>>(false);
preview->pending = true;
verifyStart("Play during preview", [&]{
    play.onClick();
    check(!preview->transport.isPlaying() && !preview->transport.hasStopped(),
          "Play returned before the next preview callback");
    check(cancelled->load() && !preview->pending, "Pending preview cannot resume over the arrangement");
});
check(preview->transport.hasStopped() && block.getMagnitude(1, 0, config.blockSize) == 0,
      "Preview stopped after its fade");
preview->detachIfStopped();

// Cursor movement must not conceal changes to clips, transport options or plug-ins.
SessionRecovery journal(dir.getChildFile("play-start-journal"));
journal.observe(edit->state);
auto revision = journal.revision();
transport.setPosition(TP(0.75));
check(journal.revision() == revision, "Moving the transport cursor leaves project content clean");
transport.looping = !transport.looping;
check(journal.revision() > revision, "Loop changes still dirty the project");
revision = journal.revision();
clip->setName("Edited tone");
check(journal.revision() > revision, "Clip changes still dirty the project");
startRecovery(dir.getChildFile("play-start-recovery"));
backupEdit(true);
const auto initialSequence = int64(recovery->latest()["sequence"]);
marker = 2;
transport.setPosition(TP(seconds(marker)));
backupTime = 0;
backupEdit(false);
while (recovery->busy()) Thread::sleep(1);
auto savedView = recovery->latest();
check(int64(savedView["sequence"]) == initialSequence
      && std::abs(double(savedView["position"]) - seconds(marker)) < 1.e-6,
      "Stopped cursor recovered without copying project content");
clip->setName("Recovered tone");
backupTime = 0;
backupEdit(false);
while (recovery->busy()) Thread::sleep(1);
auto savedContent = recovery->latest();
check(int64(savedContent["sequence"]) > initialSequence
      && savedContent.getChildWithName(te::IDs::EDIT).toXmlString().contains("Recovered tone"),
      "Project edit receives a new complete recovery checkpoint");
recovery->clean();
recovery.reset();
