#pragma once

// Decoding touches file streams and PCM only. Edit, zone and UI changes are
// committed together from the message thread once all frames are available.
class SamplerPreloader
{
public:
    struct Audio
    {
        juce::File file;
        juce::AudioBuffer<float> pcm;
        double sampleRate = 0;
        juce::int64 sourceSize = 0;
        juce::Time sourceModified;
        int startFrame = 0, frames = 0;
        juce::String error;
        std::unique_ptr<juce::TemporaryFile> copy;
    };
    using Completion = std::function<void(Audio&)>;

    ~SamplerPreloader() { cancelAll(); }
    void cancelAll()
    {
        for (auto& request : requests) request->cancelled = true;
        requests.clear();
    }
    void cancel(const juce::ValueTree& zone)
    {
        if (zone.isValid())
            for (auto& request : requests)
                if (request->zone == zone) request->cancelled = true;
    }

    void start(juce::File source, juce::File copyTo, juce::Range<double> range,
               juce::ValueTree zone, Completion complete)
    {
        cancel(zone);
        auto request = std::make_shared<Request>();
        request->zone = zone;
        requests.push_back(request);
        workers.addJob([this, request, source, copyTo, range, complete=std::move(complete)]
        {
            auto audio = std::make_shared<Audio>();
            if (!request->cancelled)
                prepare(*audio, *request, source, copyTo, range);
            juce::MessageManager::callAsync([this, request, audio, complete]
            {
                // cancelAll invalidates every closure before owner destruction.
                if (request->cancelled) return;
                requests.erase(std::remove(requests.begin(), requests.end(), request), requests.end());
                if (audio->copy && audio->error.isEmpty() && !audio->copy->overwriteTargetFileWithTemporary())
                    audio->error = "No se pudo guardar la copia del sample";
                if (!audio->copy && audio->error.isEmpty() &&
                    (audio->file.getSize() != audio->sourceSize || audio->file.getLastModificationTime() != audio->sourceModified))
                    audio->error = juce::String::fromUTF8("El archivo cambió mientras se preparaba la muestra");
                complete(*audio);
            });
        });
        requests.erase(std::remove_if(requests.begin(), requests.end(),
            [](const auto& item) { return item->cancelled.load(); }), requests.end());
    }
private:
    struct Request { std::atomic<bool> cancelled{false}; juce::ValueTree zone; };
    std::vector<std::shared_ptr<Request>> requests;
    juce::ThreadPool workers{1};

    static void prepare(Audio& out, Request& request, const juce::File& source,
                        const juce::File& copyTo, juce::Range<double> range)
    {
        out.file = copyTo == juce::File() ? source : copyTo;
        out.sourceSize = source.getSize();
        out.sourceModified = source.getLastModificationTime();
        juce::File toRead = source;
        if (copyTo != juce::File())
        {
            out.copy = std::make_unique<juce::TemporaryFile>(copyTo);
            toRead = out.copy->getFile();
            auto in = source.createInputStream();
            auto dest = toRead.createOutputStream();
            if (!in || !dest) { out.error = "No se pudo abrir el sample o su destino"; return; }
            char bytes[65536];
            while (!in->isExhausted() && !request.cancelled)
            {
                int n = in->read(bytes, sizeof(bytes));
                if (n <= 0 || !dest->write(bytes, size_t(n))) { out.error = "Error al copiar el sample"; return; }
            }
            dest->flush();
            if (dest->getStatus().failed() || dest->getPosition() != out.sourceSize ||
                source.getLastModificationTime() != out.sourceModified)
            { out.error = juce::String::fromUTF8("La copia del sample está incompleta"); return; }
        }
        if (request.cancelled) return;
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(toRead));
        if (!reader || reader->sampleRate <= 0 || reader->lengthInSamples <= 0)
        { out.error = "El Sampler no puede decodificar la muestra"; return; }
        auto first = std::llround(reader->sampleRate * range.getStart());
        auto last = std::min(static_cast<long long>(reader->lengthInSamples),
                             std::llround(reader->sampleRate * range.getEnd()));
        if (first < 0 || last <= first || last > std::numeric_limits<int>::max() - 32)
        { out.error = "Tramo de muestra fuera del rango del Sampler"; return; }
        out.sampleRate = reader->sampleRate;
        out.startFrame = int(first);
        out.frames = int(last - first);
        try
        {
            out.pcm.setSize(int(reader->numChannels), out.frames + 32);
            out.pcm.clear();
            for (int offset = 0; offset < out.frames && !request.cancelled;)
            {
                int count = juce::jmin(8192, out.frames - offset);
                if (!reader->read(&out.pcm, offset, count, first + offset, true, true))
                { out.error = "No se pudo leer el tramo completo"; return; }
                offset += count;
            }
        }
        catch (const std::bad_alloc&) { out.error = "Memoria insuficiente para la muestra"; }
    }
};
