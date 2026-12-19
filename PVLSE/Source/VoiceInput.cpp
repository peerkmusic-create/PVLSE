#include "VoiceInput.h"
#include <mutex>
#include <thread>
#include "VoiceCapture.h"
#if JUCE_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#include <mmddk.h>
#include <sapi.h>
#include "VoiceCatalog.h"
#include <cwchar>
#include "VoiceSapiStream.h"
#include "LocalSpeechInput.h"
#endif

#if JUCE_WINDOWS
namespace {
template<class T> struct ComObject final {
    T* p = nullptr;
    ComObject() = default;
    ComObject(const ComObject&) = delete;
    ~ComObject() { if (p) p->Release(); }
    T* operator->() const { return p; }
};
juce::String localized(bool english, const char* en, const char* es) {
    return juce::String::fromUTF8(english ? en : es);
}

// SAPI recognizer tokens list hexadecimal LCIDs. Prefer the selected locale,
// then any installed dialect of the requested language.
HRESULT chooseEngine(ISpRecognizer& recognizer, bool english, LANGID& language) {
    ComObject<ISpObjectTokenCategory> category;
    auto hr = CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_INPROC_SERVER,
                               IID_ISpObjectTokenCategory, reinterpret_cast<void**>(&category.p));
    if (FAILED(hr) || FAILED(hr = category->SetId(SPCAT_RECOGNIZERS, FALSE))) return hr;
    ComObject<IEnumSpObjectTokens> tokens;
    if (FAILED(hr = category->EnumTokens(nullptr, nullptr, &tokens.p))) return hr;
    const auto primary = english ? LANG_ENGLISH : LANG_SPANISH;
    LANGID preferred = GetUserDefaultUILanguage();
    if (PRIMARYLANGID(preferred) != primary) preferred = english ? 0x0409 : 0x0c0a;
    ComObject<ISpObjectToken> best;
    bool exact = false;
    for (;;) {
        ComObject<ISpObjectToken> token;
        ULONG count = 0;
        hr = tokens->Next(1, &token.p, &count);
        if (FAILED(hr)) return hr;
        if (!count) break;
        ComObject<ISpDataKey> attrs;
        wchar_t* codes = nullptr;
        if (FAILED(token->OpenKey(L"Attributes", &attrs.p)) ||
            FAILED(attrs->GetStringValue(L"Language", &codes)) || !codes) continue;
        const auto parts = juce::StringArray::fromTokens(juce::String(codes), ";, ", "");
        CoTaskMemFree(codes);
        for (const auto& part : parts) {
            const auto code = static_cast<LANGID>(part.getHexValue32());
            if (PRIMARYLANGID(code) != primary) continue;
            if (!best.p || code == preferred) {
                if (best.p) best->Release();
                best.p = token.p;
                best->AddRef();
                language = code;
            }
            if (code == preferred) { exact = true; break; }
        }
        if (exact) break;
    }
    return best.p ? recognizer.SetRecognizer(best.p) : HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

struct Microphone {
    UINT device = WAVE_MAPPER;
    juce::String name;
};

Microphone defaultMicrophone(bool english) {
    Microphone mic;
    mic.name = localized(english, "Default microphone", "Micrófono predeterminado");
    DWORD preferred = 0, flags = 0;
    const auto mapper = reinterpret_cast<HWAVEIN>(static_cast<UINT_PTR>(WAVE_MAPPER));
    if (waveInMessage(mapper, DRVM_MAPPER_PREFERRED_GET, reinterpret_cast<DWORD_PTR>(&preferred),
                      reinterpret_cast<DWORD_PTR>(&flags)) == MMSYSERR_NOERROR) {
        mic.device = preferred;
        WAVEINCAPSW caps{};
        if (waveInGetDevCapsW(preferred, &caps, sizeof(caps)) == MMSYSERR_NOERROR && caps.szPname[0])
            mic.name = juce::String(caps.szPname);
    }
    return mic;
}

// Use the SAPI recording endpoint when the legacy WaveIn endpoint cannot be bound.
HRESULT bindDefaultSpeechInput(ISpRecognizer& recognizer) {
    ComObject<ISpObjectTokenCategory> category;
    HRESULT hr = CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_INPROC_SERVER,
        IID_ISpObjectTokenCategory, reinterpret_cast<void**>(&category.p));
    if (FAILED(hr) || FAILED(hr = category->SetId(SPCAT_AUDIOIN, FALSE))) return hr;
    wchar_t* id = nullptr;
    if (FAILED(hr = category->GetDefaultTokenId(&id))) return hr;
    ComObject<ISpObjectToken> token;
    hr = CoCreateInstance(CLSID_SpObjectToken, nullptr, CLSCTX_INPROC_SERVER,
        IID_ISpObjectToken, reinterpret_cast<void**>(&token.p));
    if (SUCCEEDED(hr)) hr = token->SetId(nullptr, id, FALSE);
    CoTaskMemFree(id);
    return FAILED(hr) ? hr : recognizer.SetInput(token.p, TRUE);
}

// A command grammar works even with engines that do not provide free dictation.
HRESULT enableCommands(ISpRecoGrammar& grammar, LANGID language, bool english) {
    HRESULT hr = grammar.ResetGrammar(language);
    if (FAILED(hr)) return hr;
    SPSTATEHANDLE root = nullptr;
    hr = grammar.GetRule(L"PVLSE", 1, SPRAF_TopLevel | SPRAF_Active | SPRAF_Dynamic, TRUE, &root);
    if (FAILED(hr)) return hr;
    juce::StringArray phrases;
    for (const auto& entry : pvlseVoice::catalog::entries) {
        phrases.add(juce::String::fromUTF8(english ? entry.en : entry.es));
        phrases.addTokens(juce::String::fromUTF8(english ? entry.aliasEn : entry.aliasEs), ";", "");
    }
    phrases.add(english?"extract vocals":"extrae la vocal");phrases.add(english?"separate stems":"separa los stems");
    phrases.add(english ? "stop listening" : "sal del modo voz");
    phrases.add(english ? "play" : "reproduce");
    phrases.add(english ? "stop" : "para");
    phrases.add(juce::String::fromUTF8(english ? "insert the selected sample from the browser" : "mete lo que tengo seleccionado en la librería"));
    phrases.removeEmptyStrings();
    phrases.removeDuplicates(true);
    for (const auto& phrase : phrases) {
        hr = grammar.AddWordTransition(root, nullptr, phrase.toWideCharPointer(), L" ", SPWT_LEXICAL, 1.0f, nullptr);
        if (FAILED(hr)) return hr;
    }
    if (FAILED(hr = grammar.Commit(0))) return hr;
    return grammar.SetRuleState(L"PVLSE", nullptr, SPRS_ACTIVE);
}

struct SpeechEvent {
    SPEVENT event{};
    ~SpeechEvent() {
        if (!event.lParam) return;
        if (event.elParamType == SPET_LPARAM_IS_OBJECT || event.elParamType == SPET_LPARAM_IS_TOKEN)
            reinterpret_cast<IUnknown*>(event.lParam)->Release();
        else if (event.elParamType == SPET_LPARAM_IS_POINTER || event.elParamType == SPET_LPARAM_IS_STRING)
            CoTaskMemFree(reinterpret_cast<void*>(event.lParam));
    }
};

juce::String recognizedText(ISpRecoResult& result) {
    SPPHRASE* phrase = nullptr;
    if (FAILED(result.GetPhrase(&phrase)) || !phrase) return {};
    const bool usable = phrase->Rule.Confidence >= SP_NORMAL_CONFIDENCE;
    CoTaskMemFree(phrase);
    if (!usable) return {};
    wchar_t* words = nullptr;
    if (FAILED(result.GetText(SP_GETWHOLEPHRASE, SP_GETWHOLEPHRASE, TRUE, &words, nullptr)) || !words) return {};
    auto text = juce::String(words).trim();
    CoTaskMemFree(words);
    return text;
}
}
#endif

struct VoiceInput::Impl {
    std::mutex lock;
    std::atomic<int> windowsLevel{0};
    std::vector<Event> events;
#if JUCE_WINDOWS
    const HANDLE wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::thread worker;
    uint64_t generation = 0;
    std::shared_ptr<VoiceCapture> selected;
    bool enabled = false, english = false, closing = false;

    ~Impl() {
        { std::lock_guard guard(lock); closing = true; if(selected) selected->closed = true; ++generation; }
        if (wake) SetEvent(wake);
        if (worker.joinable()) worker.join();
        if (wake) CloseHandle(wake);
    }

    bool current(uint64_t id) {
        std::lock_guard guard(lock);
        return enabled && !closing && generation == id;
    }

    void publish(uint64_t id, Kind kind, juce::String text) {
        std::lock_guard guard(lock);
        if (generation != id || !enabled || closing) return;
        if (kind == Kind::error) { enabled = false; events.clear(); }
        if ((kind == Kind::phrase || kind == Kind::feedback) && events.size() >= 32) return;
        events.push_back({kind, std::move(text)});
    }

    void update(bool on, bool en, std::shared_ptr<VoiceCapture> capture) {
        std::lock_guard guard(lock);
        if(selected) selected->closed = true;
        selected = std::move(capture);
        windowsLevel.store(0);
        ++generation;
        events.clear();
        english = en;
        enabled = on;
        if (on && !worker.joinable() && wake) {
            try { worker = std::thread([this] { run(); }); }
            catch (const std::system_error&) { /* Report the failed worker below. */ }
        }
        if (on && !worker.joinable()) {
            enabled = false;
            events.push_back({Kind::error, localized(en, "Cannot start voice input.", "No se pudo iniciar el modo voz.")});
        }
        if (wake) SetEvent(wake);
    }

    void run() {
        const auto init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        for (;;) {
            uint64_t id; bool en, on; std::shared_ptr<VoiceCapture> capture;
            { std::lock_guard guard(lock); if (closing) break; id = generation; en = english; on = enabled;  capture = selected; }
            if (!on) { WaitForSingleObject(wake, INFINITE); continue; }
            if(en){listenLocal(id,en,capture);continue;}
            if (FAILED(init)) {
                publish(id, Kind::error, localized(en, "Windows speech could not start.", "Windows no pudo iniciar el reconocimiento."));
                continue;
            }
            listen(id, en, capture);
        }
        if (SUCCEEDED(init)) CoUninitialize();
    }

    void listenLocal(uint64_t id,bool en,const std::shared_ptr<VoiceCapture>& capture){
        auto tr=[&](const char* a,const char* b){return localized(en,a,b);};
        auto exe=voiceTranscription::executable("Speech","whisper-cli");
        if(!exe.existsAsFile()||!voiceTranscription::assets().getChildFile("ggml-base.bin").existsAsFile()){
            publish(id,Kind::error,tr("Local speech files missing. Reinstall PVLSE.","Faltan los archivos de reconocimiento local. Reinstala PVLSE."));return;
        }
        std::unique_ptr<VoicePcmReader> pcm;
        localSpeech::DefaultMic mic;
        if(capture){pcm=std::make_unique<VoicePcmReader>(capture);if(!pcm->valid()||capture->closed){publish(id,Kind::error,tr("DAW input unavailable.","Entrada del DAW no disponible."));return;}capture->armed=true;}
        else if(!mic.open()){publish(id,Kind::error,tr("Cannot open the default microphone. Select an active channel under MIC.","No se puede abrir el micro predeterminado. Selecciona un canal activo en MIC."));return;}
        std::array<int16_t,320> block{};localSpeech::Phrase phrase;bool ready=false;
        auto last=std::chrono::steady_clock::now();
        auto read=[&]{return pcm?pcm->read(block.data(),sizeof(block))/2:mic.read(block.data());};
        while(current(id)){
            const int n=read();
            if(n<0||(capture&&capture->closed)||std::chrono::steady_clock::now()-last>std::chrono::seconds(12)){
                publish(id,Kind::error,tr("Microphone stream interrupted. Check MIC.","Se ha interrumpido la señal del micro. Revisa MIC."));break;
            }
            if(!n){juce::Thread::sleep(8);continue;}
            last=std::chrono::steady_clock::now();
            if(!ready){publish(id,Kind::ready,(capture?capture->name:tr("Windows microphone","Micrófono Windows"))+" / Whisper");ready=true;}
            
            if(!capture){int peak=0;for(int i=0;i<n;++i)peak=std::max(peak,std::abs(int(block[i])));auto value=peak*100/32768;
                auto prev=windowsLevel.load();while(prev<value&&!windowsLevel.compare_exchange_weak(prev,value)){}}
            if(!phrase.push(block.data(),n))continue;
            if(phrase.voiced>=2400){
                juce::TemporaryFile temp(".wav");juce::String text;
                if(capture)capture->armed=false;
                bool ok=localSpeech::writeWav(temp.getFile(),phrase.audio)&&voiceTranscription::transcribe(temp.getFile(),en,text,[&]{return !current(id);});
                if(!current(id))break;
                for(int i=0;i<1000&&read()>0;++i){}
                if(capture)capture->armed=true;
                last=std::chrono::steady_clock::now();
                if(!ok){publish(id,Kind::error,tr("Local transcription failed.","Ha fallado la transcripción local."));break;}
                if(text.isNotEmpty())publish(id,Kind::phrase,text);
            }
            phrase.clear();
        }
        if(capture)capture->armed=false;
    }

    void listen(uint64_t id, bool en, const std::shared_ptr<VoiceCapture>& capture) {
        auto error = [&](HRESULT hr, const char* us, const char* es) {
            if(capture) capture->closed=true;
            publish(id, Kind::error, localized(en, us, es) + " (0x" +
                    juce::String::toHexString(static_cast<juce::uint32>(hr)).toUpperCase() + ")");
        };
        ComObject<ISpRecognizer> recognizer;
        auto hr = CoCreateInstance(CLSID_SpInprocRecognizer, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_ISpRecognizer, reinterpret_cast<void**>(&recognizer.p));
        if (FAILED(hr)) { error(hr, "Windows speech recognition is unavailable.", "Windows no tiene disponible el reconocimiento de voz."); return; }
        LANGID language = 0;
        if (FAILED(hr = chooseEngine(*recognizer.p, en, language))) {
            error(hr, "Install the English speech recognition pack in Windows language settings.",
                  "Instala el reconocimiento de voz en español en la configuración de idioma de Windows."); return;
        }
        if (!current(id)) return;
        Microphone mic;
        ComObject<ISpMMSysAudio> input;
        ComObject<VoiceSapiStream> asioStream;
        if (capture) {
            mic.name=capture->name;
            asioStream.p=new VoiceSapiStream(capture);
            if (!asioStream->valid() || capture->closed) {
                error(E_FAIL,"The DAW input is unavailable.","La entrada del DAW no está disponible.");return;
            }
            capture->armed=true;
            hr=recognizer->SetInput(asioStream.p,FALSE);
            if (FAILED(hr)) {
                error(hr,"The recognizer could not use the DAW input.","El reconocedor no ha podido usar la entrada del DAW.");return;
            }
        } else {
            mic=defaultMicrophone(en);
            if (FAILED(hr=CoCreateInstance(CLSID_SpMMAudioIn,nullptr,CLSCTX_INPROC_SERVER,IID_ISpMMSysAudio,
                                           reinterpret_cast<void**>(&input.p))) ||
                FAILED(hr=input->SetDeviceId(mic.device)) || FAILED(hr=recognizer->SetInput(input.p,TRUE))) {
                hr=bindDefaultSpeechInput(*recognizer.p);
                if (FAILED(hr)) {error(hr,"Check the Windows microphone permission and input.",
                                       "Comprueba el permiso y la entrada de micrófono de Windows.");return;}
                mic.name=localized(en,"Default speech input","Entrada de voz predeterminada");
            }
        }
        if (!current(id)) return;
        ComObject<ISpRecoContext> context;
        ComObject<ISpRecoGrammar> grammar, commands;
        const auto interest = SPFEI(SPEI_START_SR_STREAM) | SPFEI(SPEI_END_SR_STREAM) | SPFEI(SPEI_RECOGNITION) | SPFEI(SPEI_SOUND_START) | SPFEI(SPEI_FALSE_RECOGNITION) | SPFEI(SPEI_SR_AUDIO_LEVEL);
        if (FAILED(hr = recognizer->CreateRecoContext(&context.p)) ||
            FAILED(hr = context->SetNotifyWin32Event()) || FAILED(hr = context->SetInterest(interest, interest))) {
            error(hr, "Could not initialise speech events.", "No se pudieron iniciar los eventos de voz."); return;
        }
        HRESULT fixed = context->CreateGrammar(2, &commands.p);
        if (SUCCEEDED(fixed)) fixed = enableCommands(*commands.p, language, en);
        hr = context->CreateGrammar(1, &grammar.p);
        if (SUCCEEDED(hr)) hr = grammar->ResetGrammar(language);
        if (SUCCEEDED(hr)) hr = grammar->LoadDictation(nullptr, SPLO_STATIC);
        if (SUCCEEDED(hr)) hr = grammar->SetDictationState(SPRS_ACTIVE);
        if (FAILED(hr) && FAILED(fixed)) {
            error(hr, "Unable to activate speech commands or dictation.", "No se pudieron activar las órdenes ni el dictado."); return;
        }
        if (FAILED(hr))
            mic.name += localized(en, " (fixed commands only)", " (solo órdenes fijas)");
        if (!current(id)) return;
        if (FAILED(hr = recognizer->SetRecoState(SPRST_ACTIVE_ALWAYS))) {
            error(hr, "The default microphone could not be opened.", "No se pudo abrir el micrófono predeterminado."); return;
        }
        const HANDLE handles[] = {wake, context->GetNotifyEventHandle()};
        bool ready = false;
        const auto deadline = GetTickCount64() + 12000;
        while (current(id)) {
            const auto now = GetTickCount64();
            DWORD timeout = capture ? 180 : INFINITE;
            if (capture && capture->closed) {
                error(E_FAIL,"DAW input stopped. Check the audio device and restart voice.",
                      "Se ha interrumpido la entrada del DAW. Comprueba el dispositivo de audio y reactiva la voz.");break;
            }
            if (!ready) {
                SPRECOGNIZERSTATUS status{};
                if ((capture && asioStream->bytesRead() > 0) ||
                    (!capture && SUCCEEDED(recognizer->GetStatus(&status)) &&
                     status.AudioStatus.State == SPAS_RUN && status.AudioStatus.CurDevicePos > 0)) {
                    ready = true;
                    publish(id, Kind::ready, mic.name);
                } else if (now < deadline) {
                    timeout = static_cast<DWORD>(std::min<ULONGLONG>(200, deadline - now));
                } else {
                    publish(id, Kind::error, localized(en,
                        "No microphone audio. Check the Windows input and microphone permission.",
                        "No llega audio. Comprueba la entrada y el permiso de micrófono en Windows."));
                    break;
                }
            }
            const auto wait = WaitForMultipleObjects(2, handles, FALSE, timeout);
            if (wait == WAIT_OBJECT_0 || wait == WAIT_TIMEOUT) continue;
            if (wait != WAIT_OBJECT_0 + 1) {
                error(HRESULT_FROM_WIN32(GetLastError()), "Microphone connection failed.", "Se ha perdido la conexión con el micro.");
                break;
            }
            for (;;) {
                SpeechEvent item;
                ULONG count = 0;
                hr = context->GetEvents(1, &item.event, &count);
                if (FAILED(hr)) { error(hr, "Voice input stopped.", "Se ha interrumpido la escucha."); break; }
                if (!count || !current(id)) break;
                const auto eventId = item.event.eEventId;
                if (!capture && eventId == SPEI_SR_AUDIO_LEVEL) {
                    const int value=static_cast<int>(std::min<WPARAM>(100,item.event.wParam));
                    auto prior=windowsLevel.load();
                    while (prior<value && !windowsLevel.compare_exchange_weak(prior,value)) {}
                }
                if (!ready && ((!capture && eventId == SPEI_START_SR_STREAM) || eventId == SPEI_SOUND_START ||
                               eventId == SPEI_RECOGNITION || eventId == SPEI_FALSE_RECOGNITION)) {
                    ready = true;
                    publish(id, Kind::ready, mic.name);
                }
                if (item.event.eEventId == SPEI_END_SR_STREAM) {
                    publish(id, Kind::error, localized(en, "Microphone stream ended. Select an input and turn voice on again.",
                                                       "La entrada de micrófono se ha cerrado. Selecciona una entrada y vuelve a activar Voz."));
                } else if (ready && item.event.eEventId == SPEI_RECOGNITION && item.event.lParam) {
                    auto phrase = recognizedText(*reinterpret_cast<ISpRecoResult*>(item.event.lParam));
                    if (phrase.isNotEmpty()) publish(id, Kind::phrase, std::move(phrase));
                    else publish(id, Kind::feedback, localized(en, "Speech unclear. Repeat the command.", "Voz poco clara. Repite la orden."));
                } else if (eventId == SPEI_FALSE_RECOGNITION) {
                    publish(id, Kind::feedback, localized(en, "Command not recognised.", "Orden de voz no reconocida."));
                }
            }
        }
        if (capture) capture->closed=true;
        recognizer->SetRecoState(SPRST_INACTIVE_WITH_PURGE);
    }
#else
    void update(bool on, bool en, std::shared_ptr<VoiceCapture>) {
        std::lock_guard guard(lock);
        events.clear();
        if (on) events.push_back({Kind::error, en ? "Voice input requires Windows." : "El modo voz requiere Windows."});
    }
#endif
};

VoiceInput::VoiceInput() : impl(std::make_unique<Impl>()) {}
VoiceInput::~VoiceInput() = default;
void VoiceInput::start(bool english, std::shared_ptr<VoiceCapture> capture) { impl->update(true, english, std::move(capture)); }
void VoiceInput::stop() { impl->update(false, false, {}); }
std::vector<VoiceInput::Event> VoiceInput::drain() {
    std::lock_guard guard(impl->lock);
    std::vector<Event> result;
    result.swap(impl->events);
    return result;
}

int VoiceInput::takeWindowsLevel() {return impl->windowsLevel.exchange(0);}
