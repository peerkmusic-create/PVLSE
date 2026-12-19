// Integrated smoke test through the same browser, track chain, serializer and renderer as the UI.
newProject(false);
selectTrack(0);
browser.refresh();
bool oldListed=false;
for(const auto& item:browser.items)oldListed|=item.type=="pvlse_circuit338";
check(!oldListed,"Circuit 338 original solo disponible para estados anteriores");
addDevice({"Peerk Circuit 338","pvlse_circuit338",{},true});
auto lookup = [&]() -> CatalogPlugin * {
    for (auto *plugin : currentPlugins())
        if (plugin->getPluginType() == "pvlse_circuit338")
            return dynamic_cast<CatalogPlugin *>(plugin);
    return nullptr;
};
auto *installed = lookup();
check(installed && installed->processor->getName() == "Peerk Circuit 338",
      "Instancia directa desde el navegador de PVLSE");
if (installed) {
    // Leave the arrangement clip free of notes; this is the instrument's own sequencer.
    auto clip = track()->insertMIDIClip("Circuit 338", te::TimeRange(TP(0), TP(4)), nullptr);
    clip = nullptr; // Release the test reference before load() destroys its owning Edit.
    installed->params[3]->parameter->setParameter(.83f, sendNotification);
    installed->flushPluginStateToValueTree();
    auto file = dir.getChildFile("Circuit338.pvlse");
    te::EditFileOperations(*edit).saveAs(file, true);
    load(file);
    selectTrack(0);
    auto *restored = lookup();
    check(restored && std::abs(restored->processor->getParameters()[3]->getValue() - .83f) < .015f,
          "Reapertura del proyecto con el cutoff guardado");
    if (restored) {
        WavAudioFormat wav;
        te::Renderer::Parameters settings(*edit);
        settings.tracksToDo.setRange(0, te::getAllTracks(*edit).size(), true);
        settings.destFile = dir.getChildFile("Circuit338.wav");
        settings.audioFormat = &wav;
        settings.sampleRateForAudio = 48000;
        settings.bitDepth = 24;
        settings.canRenderInMono = false;
        settings.time = {TP(0), TP(2)};
        settings.endAllowance = TD(0);
        settings.useMasterPlugins = true;
        auto rendered = renderDetached("Circuit 338", settings);
        std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(rendered));
        float rms = 0;
        if (reader) {
            AudioBuffer<float> audio(2, 48000);
            reader->read(&audio, 0, 48000, 0, true, true);
            rms = audio.getRMSLevel(0, 0, 48000);
        }
        check(rms > .001f,
              "Secuenciador nativo audible en la exportacion WAV a 48 kHz, RMS " + String(rms, 5));
    }
}
