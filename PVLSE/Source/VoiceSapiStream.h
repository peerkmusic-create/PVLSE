#pragma once
// Live, forward-only PCM stream for the in-process Windows recognizer.
class VoiceSapiStream final : public ISpStreamFormat {
public:
    explicit VoiceSapiStream(std::shared_ptr<VoiceCapture> c) : source(std::move(c)), reader(source) {}
    bool valid() const {return reader.valid();}
    ULONGLONG bytesRead() const {return position.load();}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        *out=nullptr;
        if (iid!=IID_IUnknown && iid!=IID_ISequentialStream && iid!=IID_IStream && iid!=IID_ISpStreamFormat)
            return E_NOINTERFACE;
        *out=static_cast<ISpStreamFormat*>(this);AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return ++refs;}
    ULONG STDMETHODCALLTYPE Release() override {ULONG n=--refs;if(!n)delete this;return n;}
    HRESULT STDMETHODCALLTYPE GetFormat(GUID* id,WAVEFORMATEX** fmt) override {
        if (!id||!fmt) return E_POINTER;
        *fmt=static_cast<WAVEFORMATEX*>(CoTaskMemAlloc(sizeof(WAVEFORMATEX)));
        if (!*fmt) return E_OUTOFMEMORY;
        // SPDFID_WaveFormatEx is declared but not exported by MinGW's SAPI library.
        static constexpr GUID waveFormatEx{0xc31adbae,0x527f,0x4ff5,{0xa2,0x30,0xf6,0x2b,0xb6,0x1f,0xf7,0x0c}};
        *id=waveFormatEx; **fmt={WAVE_FORMAT_PCM,1,16000,32000,2,16,0};return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Read(void* dst,ULONG bytes,ULONG* done) override {
        if (done) *done=0;
        if (!dst && bytes) return STG_E_INVALIDPOINTER;
        ULONG total=0;
        auto last=GetTickCount64();
        std::lock_guard guard(readLock);
        while (total<bytes && !source->closed.load()) {
            auto n=reader.read(static_cast<BYTE*>(dst)+total,static_cast<int>(std::min<ULONG>(bytes-total,16384)));
            if(n) {total+=static_cast<ULONG>(n);last=GetTickCount64();}
            else if(GetTickCount64()-last>4000) {source->closed=true;break;}
            else Sleep(3);
        }
        position.fetch_add(total);if(done)*done=total;
        return total==bytes?S_OK:S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER delta,DWORD origin,ULARGE_INTEGER* pos) override {
        const auto current=position.load();
        if (!((origin==STREAM_SEEK_CUR && !delta.QuadPart) ||
              (origin==STREAM_SEEK_SET && delta.QuadPart>=0 && static_cast<ULONGLONG>(delta.QuadPart)==current))) return STG_E_INVALIDFUNCTION;
        if(pos)pos->QuadPart=current;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Stat(STATSTG* s,DWORD) override {
        if(!s)return E_POINTER;*s={};s->type=STGTY_STREAM;s->grfMode=STGM_READ;
        s->cbSize.QuadPart=static_cast<ULONGLONG>(-1);return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Write(const void*,ULONG,ULONG*) override{return STG_E_ACCESSDENIED;}
    HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER) override{return STG_E_ACCESSDENIED;}
    HRESULT STDMETHODCALLTYPE CopyTo(IStream*,ULARGE_INTEGER,ULARGE_INTEGER*,ULARGE_INTEGER*) override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE Commit(DWORD) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE Revert() override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER,ULARGE_INTEGER,DWORD) override{return STG_E_INVALIDFUNCTION;}
    HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER,ULARGE_INTEGER,DWORD) override{return STG_E_INVALIDFUNCTION;}
    HRESULT STDMETHODCALLTYPE Clone(IStream**) override{return E_NOTIMPL;}
private:
    std::atomic<ULONG> refs{1};
    std::atomic<ULONGLONG> position{0};
    std::mutex readLock;
    std::shared_ptr<VoiceCapture> source;
    VoicePcmReader reader;
};
