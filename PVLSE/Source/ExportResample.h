#pragma once
#include "../third_party/soxr/src/soxr.h"
namespace audioExport {
inline Result downsample(AudioFormatReader& input,const File& destination,int outRate,int64 expected,
                         const std::function<bool()>& stop) {
    auto io=soxr_io_spec(SOXR_FLOAT32_S,SOXR_FLOAT32_S);
    auto quality=soxr_quality_spec(SOXR_VHQ,0);auto runtime=soxr_runtime_spec(1);
    soxr_error_t error=nullptr;
    std::unique_ptr<soxr,decltype(&soxr_delete)> converter(soxr_create(input.sampleRate,outRate,input.numChannels,&error,&io,&quality,&runtime),soxr_delete);
    if(!converter||error)return Result::fail("No se ha podido iniciar el remuestreo SoXR.");
    WavAudioFormat wave;auto stream=destination.createOutputStream();
    if(!stream)return Result::fail("No se ha podido crear el archivo intermedio.");
    std::unique_ptr<AudioFormatWriter> writer(wave.createWriterFor(stream.get(),outRate,input.numChannels,32,input.metadataValues,0));
    if(!writer)return Result::fail(String::fromUTF8("No se ha podido preparar la conversión de frecuencia."));
    stream.release();
    AudioBuffer<float> in(int(input.numChannels),8192),out(int(input.numChannels),8192);
    float* channels[2]={out.getWritePointer(0),out.getWritePointer(out.getNumChannels()-1)};
    int64 read=0,written=0;
    while(true){
        if(stop())return Result::fail(String::fromUTF8("Exportación cancelada."));
        const int n=int(std::min<int64>(in.getNumSamples(),input.lengthInSamples-read));
        if(n&&!input.read(&in,0,n,read,true,true))return Result::fail("Error al leer el audio para el remuestreo.");
        size_t used=0,made=0;
        error=soxr_process(converter.get(),n?static_cast<const void*>(in.getArrayOfReadPointers()):nullptr,size_t(n),&used,channels,8192,&made);
        if(error||(!made&&!used&&n))return Result::fail(String::fromUTF8("Falló la conversión de frecuencia."));
        read+=int64(used);const int keep=int(std::min<int64>(int64(made),expected-written));
        if(keep&&!writer->writeFromAudioSampleBuffer(out,0,keep))return Result::fail("Error de escritura durante el remuestreo.");
        written+=keep;
        if(!n&&!made)break;
    }
    // The two independent time-to-sample roundings can differ by one frame.
    if(expected-written==1){out.clear();if(writer->writeFromAudioSampleBuffer(out,0,1))++written;}
    return written==expected&&writer->flush()?Result::ok():Result::fail(String::fromUTF8("La duración del remuestreo no coincide con el intervalo."));
}
}
