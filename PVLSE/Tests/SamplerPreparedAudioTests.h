// Included inside the workflow QA where waveFile is a 48 kHz stereo test signal.
{
    constexpr int firstFrame = 6000, count = 4096, blockSize = 256;
    constexpr double sr = 48000.;
    auto referenceInstance = edit->getPluginCache().createNewPlugin(te::SamplerPlugin::xmlTypeName, {});
    auto preparedInstance = edit->getPluginCache().createNewPlugin(te::SamplerPlugin::xmlTypeName, {});
    auto* reference = dynamic_cast<te::SamplerPlugin*>(referenceInstance.get());
    auto* prepared = dynamic_cast<te::SamplerPlugin*>(preparedInstance.get());
    std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(waveFile));
    AudioBuffer<float> input(2, count + 32);
    input.clear();
    bool available = reference && prepared && reader && reader->read(&input,0,count,firstFrame,true,true);
    check(available, "Fuente y dos motores independientes disponibles para comprobar la carga PCM");
    if (available)
    {
        for (auto* plugin : {reference, prepared})
        {
            plugin->addSound(waveFile.getFullPathName(),"Muestra",firstFrame/sr,count/sr,0);
            plugin->setSoundParams(0,60,0,127);
            plugin->baseClassInitialise({TP(0),sr,blockSize});
        }

        AudioBuffer<float> wrongSource(2, count + 32);
        wrongSource.clear();
        bool refused = !reference->applyPreparedSample(dir.getChildFile("Otra_fuente.wav"),firstFrame,count,wrongSource);
        bool consumed = prepared->applyPreparedSample(waveFile,firstFrame,count,input);
        check(refused && consumed, "Sampler valida fuente y tramo antes de aceptar PCM preparado");

        auto render = [](te::SamplerPlugin& plugin, AudioBuffer<float>& output)
        {
            output.clear();
            BigInteger notes;
            notes.setBit(60);
            plugin.playNotes(notes);
            te::PluginRenderContext context(&output, AudioChannelSet::stereo(), 0, output.getNumSamples(),
                nullptr, 0, {TP(0),TP(output.getNumSamples()/48000.)}, true, false, false, false);
            plugin.applyToBuffer(context);
            plugin.allNotesOff();
        };
        AudioBuffer<float> expected(2,blockSize), actual(2,blockSize);
        render(*reference,expected);
        render(*prepared,actual);
        float error = 0.f;
        for (int ch=0; ch<2; ++ch)
            for (int frame=0; frame<blockSize; ++frame)
                error = jmax(error, std::abs(expected.getSample(ch,frame)-actual.getSample(ch,frame)));
        check(expected.getMagnitude(0,blockSize) > .001f && error < .00001f,
              "PCM preparado y lectura convencional reproducen el mismo tramo sin esperar a otro ciclo de interfaz");
        for (auto* plugin : {reference,prepared}) plugin->baseClassDeinitialise();
    }
}
