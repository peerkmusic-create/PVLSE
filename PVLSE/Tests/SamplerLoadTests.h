// Exercises entry points used by the library and the waveform, with long mono/stereo files.
{
    File source = dir.getChildFile("Sampler_60s.wav");
    source.deleteFile();
    AudioBuffer<float> oneSecond(2, 48000);
    for (int i = 0; i < 48000; ++i)
    {
        oneSecond.setSample(0,i,.2f * std::sin(float(i) * .032f));
        oneSecond.setSample(1,i,.1f * std::sin(float(i) * .021f));
    }
    WavAudioFormat wav;
    auto stream = source.createOutputStream();
    std::unique_ptr<AudioFormatWriter> writer(stream ? wav.createWriterFor(stream.release(),48000,2,16,{},0) : nullptr);
    bool written = writer != nullptr;
    for (int i = 0; written && i < 60; ++i) written = writer->writeFromAudioSampleBuffer(oneSecond,0,48000);
    writer.reset();
    check(written,"Fixture estereo de sesenta segundos para carga y recorte en segundo plano");
    if (written)
    {
        auto now = [] { return Time::getMillisecondCounterHiRes(); };
        auto waitUntil = [&](auto ready)
        {
            const auto deadline = now() + 15000.;
            while (!ready() && now() < deadline) MessageManager::getInstance()->runDispatchLoopUntil(5);
            return ready();
        };
        int before = tracksList().size();
        auto t = now();
        loadSampleInstrument(source);
        auto submit = now() - t;
        check(tracksList().size() == before,
              "Importar un sample largo devuelve el control antes de publicar la pista");
        bool installed = waitUntil([&]{ return tracksList().size() > before; });
        Logger::writeToLog("QA SAMPLER 60s/48k/stereo submit-ms=" + String(submit,2) + " ready-ms=" + String(now()-t,2));
        auto* longPanel = installed && devicePanel ? dynamic_cast<SamplerPanel*>(devicePanel->editor()) : nullptr;
        check(longPanel && std::abs(longPanel->total - 60.) < .001 && longPanel->displayedFile != source &&
                  longPanel->displayedFile.existsAsFile(),
              "La carga publica el Sampler y su copia de proyecto una vez preparado todo el audio");
        if (longPanel)
        {
            longPanel->commitExcerpt(3., 47.);
            longPanel->commitExcerpt(7., 48.);
            auto& instrument = longPanel->sampler;
            check(std::abs(instrument.getSoundStartTime(0)) < .001,
                  "El motor sigue leyendo la zona confirmada mientras se prepara un recorte");
            bool edited = waitUntil([&]{return std::abs(instrument.getSoundStartTime(0) - 7.) < .001;});
            check(edited && std::abs(instrument.getSoundLength(0)-41.) < .001,
                  "El ultimo recorte reemplaza un trabajo pendiente sin publicar el tramo anterior");
            longPanel->commitExcerpt(4.,23.);
            sampleLoads.cancelAll();
            MessageManager::getInstance()->runDispatchLoopUntil(50);
            check(std::abs(instrument.getSoundStartTime(0) - 7.) < .001,
                  "Cancelar una carga pendiente mantiene la zona reproducible anterior");
        }
    }
}
