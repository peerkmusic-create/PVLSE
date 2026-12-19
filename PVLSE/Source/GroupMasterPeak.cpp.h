// Measure the post-master stereo signal, including sample peaks above full scale.
namespace groupMasterPeak {
constexpr double target = 0.5011872336272722; // -6 dBFS
constexpr double maximumGain = 1.9952623149688795; // +6 dB, top of the group fader
constexpr double toleranceDb = 0.025;

struct PeakReader final : AudioFormatWriter::ThreadedWriter::IncomingDataReceiver {
    double peak = 0;
    int64 frames = 0;
    bool valid = false;
    void reset(int channels, double, int64) override {
        frames = 0; peak = 0; valid = channels == 2;
    }
    void addBlock(int64 at, const AudioBuffer<float>& data, int offset, int count) override {
        valid &= at == frames;
        frames += count;
        for (int c = 0; c < data.getNumChannels(); ++c) {
            const auto* samples = data.getReadPointer(c, offset);
            for (int i = 0; i < count; ++i) {
                if (!std::isfinite(samples[i])) { valid = false; return; }
                peak = std::max(peak, std::abs(double(samples[i])));
            }
        }
    }
};

struct Trial { double gain, peak; };

// First try the exact correction for a fully grouped mix. For parallel paths or
// dynamics, estimate the response from actual renders and bracket when possible.
static std::optional<double> nextGain(const std::vector<Trial>& trials) {
    auto last = trials.back();
    auto fresh = [&](double gain) {
        return std::none_of(trials.begin(), trials.end(), [gain](Trial t) {
            return std::abs(t.gain - gain) < 1.e-7;
        });
    };
    if (trials.size() == 1 && last.peak > 0) {
        const double first = std::clamp(last.gain * target / last.peak, 0., maximumGain);
        if (fresh(first)) return first;
    }
    const Trial* opposite = nullptr;
    for (auto& trial : trials) {
        if ((trial.peak < target) != (last.peak < target)
            && (!opposite || std::abs(trial.gain-last.gain) < std::abs(opposite->gain-last.gain)))
            opposite = &trial;
    }
    if (opposite || trials.size() > 1) {
        const Trial& earlier = opposite ? *opposite : trials[trials.size()-2];
        double span = last.peak - earlier.peak;
        if (std::abs(span) > 1.e-9) {
            double estimate = std::clamp(last.gain + (target-last.peak)*(last.gain-earlier.gain)/span,
                                         0., maximumGain);
            if (fresh(estimate)) return estimate;
        }
        if (opposite) {
            double mid = (last.gain + opposite->gain)*.5;
            if (fresh(mid)) return mid;
        }
    }
    const double limit = last.peak < target ? maximumGain : 0.;
    if (fresh(limit)) return limit;
    if (fresh(maximumGain-limit)) return maximumGain-limit;
    return {};
}
}

bool Main::matchGroupToMaster(te::EditItemID groupID) {
    using namespace groupMasterPeak;
    auto fail = [&](String reason) { setStatus(reason); return false; };
    if (!edit || edit->getTransport().isRecording()) return fail(String::fromUTF8("Detén la grabación para medir el máster."));
    auto* group = te::findAudioTrackForID(*edit, groupID);
    if (!group || !bool(group->state["pvlseGroupBus"])) return false;
    auto* volume = group->getVolumePlugin();
    if (!volume || !volume->isEnabled() || group->isMuted(true))
        return fail(String::fromUTF8("Activa el grupo y su fader para ajustar el máster."));
    auto param = volume->volParam;
    if (param->isAutomationActive() || param->hasAutomationPoints())
        return fail(String::fromUTF8("La automatización controla el volumen del grupo."));
    auto length = edit->getLength();
    if (!(length.inSeconds() > 0)) return fail(String::fromUTF8("El Arrangement está vacío."));
    const auto original = param->getCurrentExplicitValue();
    const auto pluginID = param->getOwnerID();
    auto* liveEdit = edit.get();
    edit->flushState();
    te::Edit::Options options{engine, edit->state.createCopy(), edit->getProjectItemID(), te::Edit::forRendering};
    options.editFileRetriever = [file=project] { return file; };
    auto copy = te::Edit::createEdit(options);
    if (!copy) return fail("No se pudo preparar la mezcla.");
    auto* copyGroup = te::findAudioTrackForID(*copy, groupID);
    auto* copyFader = copyGroup ? copyGroup->getVolumePlugin() : nullptr;
    if (!copyFader) return fail("No se pudo localizar el fader del grupo.");
    for (auto* t : te::getAudioTracks(*copy)) for (auto* c : t->getClips()) {
        auto* wave = dynamic_cast<te::WaveAudioClip*>(c);
        if (!wave) continue;
        auto* source = dynamic_cast<te::WaveAudioClip*>(te::findClipForID(*edit, c->itemID));
        if (!source) return fail("No se pudo localizar un clip de la mezcla.");
        auto file = source->getSourceFileReference().getFile();
        if (!file.existsAsFile() && !c->isMuted() && t->shouldBePlayed())
            return fail(String::fromUTF8("Falta el audio de «") + c->getName() + String::fromUTF8("»."));
        wave->getSourceFileReference().setToDirectFileReference(file, false);
    }
    te::Edit::ScopedRenderStatus rendering(*copy, true);
    WavAudioFormat wav;
    te::Renderer::Parameters settings(*copy);
    settings.audioFormat = &wav;
    settings.bitDepth = 32;
    settings.usePlugins = settings.useMasterPlugins = true;
    settings.canRenderInMono = settings.checkNodesForAudio = false;
    settings.time = {TP(0), TP(length.inSeconds())};
    auto& devices = engine.getDeviceManager();
    settings.sampleRateForAudio = devices.getSampleRate() > 0 ? devices.getSampleRate() : 48000.;
    settings.blockSizeForAudio = devices.getBlockSize() > 0 ? devices.getBlockSize() : 512;
    settings.tracksToDo.setRange(0, te::getAllTracks(*copy).size(), true);
    std::vector<Trial> trials;
    for (int pass = 0; pass < 10; ++pass) {
        if (pass > 0) {
            auto next = nextGain(trials);
            if (!next) break;
            copyFader->setVolumeDb(*next > 0 ? float(20.*std::log10(*next)) : -100.f);
        }
        copy->dispatchPendingUpdatesSynchronously();
        PeakReader measurement;
        te::Renderer::RenderTask render(String::fromUTF8("Medir pico del máster · ") + String(pass+1),
                                       settings, nullptr, &measurement);
        engine.getUIBehaviour().runTaskWithProgressBar(render);
        if (render.shouldExit()) return fail(String::fromUTF8("Medición cancelada."));
        if (render.errorMessage.isNotEmpty() || !measurement.valid
            || measurement.frames != te::toSamples(length, settings.sampleRateForAudio))
            return fail(String::fromUTF8("No se pudo medir el máster completo. ") + render.errorMessage);
        if (pass == 0 && measurement.peak == 0) return fail(String::fromUTF8("El máster está en silencio."));
        double gain = te::volumeFaderPositionToGain(copyFader->getSliderPos());
        trials.push_back({gain, measurement.peak});
        if (measurement.peak == 0 || std::abs(20.*std::log10(measurement.peak / target)) > toleranceDb)
            continue;
        if (edit.get() != liveEdit || te::findAudioTrackForID(*edit, groupID) != group
            || group->getVolumePlugin() != volume || !volume->isEnabled() || group->isMuted(true)
            || param->getCurrentExplicitValue() != original || param->isAutomationActive()
            || param->hasAutomationPoints() || edit->getTransport().isRecording())
            return fail(String::fromUTF8("La mezcla ha cambiado durante la medición. Vuelve a medir."));
        if (pass == 0) { setStatus(String::fromUTF8("El pico del máster ya está a −6,0 dBFS.")); return true; }
        auto result = copyFader->volParam->getCurrentExplicitValue();
        transaction(String::fromUTF8("−6 dB total"));
        edit->getUndoManager().perform(new DeviceParameterAction(*edit, {{pluginID, param->paramID, original, result}}));
        masterMeter.reset();
        if (auto meter = meters.find(groupID.toString()); meter != meters.end()) meter->second->reset();
        if (mixConsole) mixConsole->refresh();
        if (mixer) mixer->refresh();
        timeline.repaint();
        setStatus(group->getName() + "  " + String(copyFader->getVolumeDb(),2)
                  + String::fromUTF8(" dB   /   Pico del máster  ") + String(20.*std::log10(measurement.peak),2) + " dBFS");
        return true;
    }
    return fail(String::fromUTF8("No se ha alcanzado −6 dBFS con el fader de este grupo."));
}
