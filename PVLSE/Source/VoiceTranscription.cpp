#include "VoiceTranscription.h"
#include <chrono>
#include <juce_audio_formats/juce_audio_formats.h>
namespace voiceTranscription {
using namespace juce;
File assets(){return File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Voice");}
File executable(const String& folder,const String& name){
    return assets().getChildFile(folder).getChildFile(name+(SystemStats::getOperatingSystemType()&SystemStats::Windows?".exe":""));
}
struct Scratch {
    File path=File::getSpecialLocation(File::tempDirectory).getChildFile("PVLSE-"+Uuid().toString());
    Scratch(){path.createDirectory();}
    ~Scratch(){path.deleteRecursively();}
};
static bool run(const StringArray& args,int flags,String& output,const Cancel& cancel,int seconds){
    ChildProcess p;
    if(cancel()||!p.start(args,flags))return false;
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(seconds);
    while(p.isRunning()){
        if(cancel()||std::chrono::steady_clock::now()>deadline){p.kill();p.waitForProcessToFinish(1200);return false;}
        Thread::sleep(20);
    }
    if(flags&ChildProcess::wantStdOut)output=p.readAllProcessOutput();
    return !cancel()&&p.getExitCode()==0;
}
bool transcribe(const File& wav,bool en,String& text,const Cancel& cancel){
    Scratch tmp;auto out=tmp.path.getChildFile("transcript");String ignored;
    const auto cmd=executable("Speech","whisper-cli"), weights=assets().getChildFile("ggml-base.bin");
    StringArray args{cmd.getFullPathName(),"-m",weights.getFullPathName(),"-l",en?"en":"es","-t","3","-nt","-np","-otxt","-of",out.getFullPathName(),"-f",wav.getFullPathName()};
    WavAudioFormat format;
    std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(wav.createInputStream().release(),true));
    if(reader&&reader->sampleRate>0){
        const double duration=reader->lengthInSamples/reader->sampleRate;
        if(duration<=5.0){args.add("-ac");args.add(String(jmax(320,int(std::ceil((duration+2.)*50./64.))*64)));}
    }
    if(!run(args,0,ignored,cancel,70))return false;
    text=out.withFileExtension("txt").loadFileAsString().trim().replace("\r"," ").replace("\n"," ").trim();
    if(text.startsWithChar('[')||text.startsWithChar('('))text.clear();
    return true;
}
}
