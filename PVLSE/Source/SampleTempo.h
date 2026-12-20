#pragma once
#include <tracktion_engine/tracktion_engine.h>
#include "WarpRender.h"

namespace sampletempo {
struct Hit { double seconds; float strength; };
struct Analysis {
    double bpm = 0, beats = 0, rate = 0, renderedBpm = 0;
    int64_t frames = 0, leadingSilence = 0;
    juce::String method;
    std::vector<Hit> hits;
};

inline juce::StringArray words(juce::String text) {
    auto result = juce::StringArray::fromTokens(text.toLowerCase().replaceCharacter(',', '.'), " _-()[]{}/\\", "");
    result.removeEmptyStrings(); return result;
}
inline double number(const juce::String& s) {
    if (s.isEmpty() || !s.containsOnly("0123456789.") || s.indexOfChar('.') != s.lastIndexOfChar('.')) return 0;
    return s.getDoubleValue();
}
inline bool valid(double value) { return std::isfinite(value) && value >= 30 && value <= 300; }
inline double fromFilename(const juce::String& text) {
    auto tokens = words(text);
    for (int i=0; i<tokens.size(); ++i) {
        const auto token = tokens[i];
        if (!token.contains("bpm")) continue;
        double bpm = number(token.replace("bpm",""));
        if (valid(bpm)) return bpm;
        if (token=="bpm" && i>0 && valid(number(tokens[i-1]))) return number(tokens[i-1]);
        if (token=="bpm" && i+1<tokens.size() && valid(number(tokens[i+1]))) return number(tokens[i+1]);
    }
    return 0;
}
inline bool nearBeatCount(double beats) {
    return beats>=.49 && std::abs(beats - std::round(beats*2)/2) < .045;
}
inline bool namedOneShot(const juce::String& name) {
    auto compact=name.toLowerCase().retainCharacters("abcdefghijklmnopqrstuvwxyz");
    return compact.contains("oneshot") || compact.contains("singlehit");
}

// Compare energy rises in 4 ms bins. Keep stereo channels separate through
// detection so a phase-inverted loop has the same timing as its mono version.
inline std::vector<Hit> onsets(juce::AudioFormatReader& reader) {
    const double sr=reader.sampleRate;
    const int hop=std::max(16,int(std::lround(sr*.004)));
    const int channels=int(std::min(2u,reader.numChannels));
    juce::AudioBuffer<float> data(channels,hop*64);
    const int64_t end=std::min<int64_t>(reader.lengthInSamples,int64_t(sr*60));
    std::vector<float> novelty;
    double slow=0,previous=0;
    float previousSample[2]{};
    for(int64_t start=0;start<end;start+=data.getNumSamples()) {
        int n=int(std::min<int64_t>(data.getNumSamples(),end-start));
        if(!reader.read(&data,0,n,start,true,true)) return {};
        for(int i=0;i<n;i+=hop) {
            double e=0;
            const int count=std::min(hop,n-i);
            for(int ch=0;ch<channels;++ch) {
                auto p=data.getReadPointer(ch,i);
                for(int j=0;j<count;++j) {double d=p[j]-previousSample[ch]; previousSample[ch]=p[j]; e+=p[j]*p[j]+3*d*d;}
            }
            e=std::sqrt(e/(count*channels));
            novelty.push_back(float(std::max(0.,e-std::max(previous*.80,slow*1.14))));
            previous=e;slow+=.14*(e-slow);
        }
    }
    std::vector<Hit> hits;
    if(novelty.size()<4)return hits;
    float peak=*std::max_element(novelty.begin(),novelty.end());
    if(peak < 1.e-6f)return hits;
    for(size_t i=0;i<novelty.size();++i) {
        float v=novelty[i];
        if(v<peak*.045f || (i&&v<novelty[i-1]) || (i+1<novelty.size()&&v<=novelty[i+1]))continue;
        size_t first=i;
        while(first>0 && i-first<3 && novelty[first-1]>v*.15f)--first;
        Hit h{double(first*hop)/sr,v};
        if(!hits.empty() && h.seconds-hits.back().seconds<.055) {
            if(v>hits.back().strength*1.5f)hits.back()=h;
        }else hits.push_back(h);
    }
    return hits;
}

inline double pulseTempo(const std::vector<Hit>& hits,double duration,double project) {
    if(hits.size()<3)return 0;
    // A repeating quarter-note interval disambiguates a loop from isolated hits.
    // Beat/subdivision phase allows syncopation without interpreting every hat as a beat.
    double best=0,bestTempo=0;
    std::vector<double> candidates;
    for(int count=2;count<=int(std::ceil(duration*206./60));++count) {
        const double b=60*count/duration;
        if(b>=58 && b<=206)candidates.push_back(b);
    }
    const size_t exact=candidates.size();
    std::array<int,297> votes{}; // Half-BPM histogram independent of file endpoints.
    for(size_t i=0;i<hits.size();++i)
        for(size_t j=i+1;j<hits.size() && hits[j].seconds-hits[i].seconds<1.04;++j) {
            double b=60/(hits[j].seconds-hits[i].seconds);
            if(b>=58 && b<=206)++votes[size_t(std::lround(2*(b-58)))];
        }
    for(int pass=0;pass<6;++pass) {
        auto peak=std::max_element(votes.begin(),votes.end());
        if(*peak<2)break;
        int idx=int(peak-votes.begin());
        candidates.push_back(58.+idx*.5);
        for(int j=std::max(0,idx-2);j<=std::min(idx+2,296);++j)votes[size_t(j)]=0;
    }
    for(size_t k=0;k<candidates.size();++k) {
        double bpm=candidates[k],period=60/bpm;
        int count=int(std::round(duration*bpm/60));
        double pairs=0,weight=0; int matches=0;
        for(size_t i=0,j=0;i<hits.size();++i) {
            const double t=hits[i].seconds+period;
            if(t>hits.back().seconds+.045)break;
            while(j+1<hits.size() && std::abs(hits[j+1].seconds-t)<std::abs(hits[j].seconds-t))++j;
            double w=std::sqrt(hits[i].strength),err=std::abs(hits[j].seconds-t)/period;
            double score=std::exp(-.5*std::pow(err/.070,2));
            if(err<.105 && j>i)++matches;
            pairs+=w*score;weight+=w;
        }
        if(matches<2 || weight==0 || pairs/weight<.58)continue;
        double phaseX=0,phaseY=0,total=0;
        for(auto hit:hits){double w=std::sqrt(hit.strength),angle=juce::MathConstants<double>::twoPi*hit.seconds/period;phaseX+=w*std::cos(angle);phaseY+=w*std::sin(angle);total+=w;}
        double score=.72*pairs/weight+.18*std::hypot(phaseX,phaseY)/total
            +.055*(count%4==0)+.012*(k<exact)+.025*std::exp(-1.3*std::abs(std::log(bpm/project)));
        if(score>best){best=score;bestTempo=bpm;}
    }
    return bestTempo;
}

inline Analysis analyse(tracktion::Engine& engine, juce::AudioFormatManager& formats,
                        const juce::File& source,double project) {
    Analysis a;
    std::unique_ptr<juce::AudioFormatReader> r(formats.createReaderFor(source));
    if(!r || r->sampleRate<=0 || r->lengthInSamples<=0 || r->numChannels==0)return a;
    a.rate=r->sampleRate;a.frames=r->lengthInSamples;
    double duration=a.frames/a.rate;
    auto name=source.getFileNameWithoutExtension();
    auto parent=source.getParentDirectory();
    auto lower=name.toLowerCase(), folder=parent.getFileName().toLowerCase();
    bool loop=lower.contains("loop")||lower.contains("groove")||folder.contains("loop");
    if(namedOneShot(name)||(!loop&&(namedOneShot(folder)||namedOneShot(parent.getParentDirectory().getFileName())))
       ||r->metadataValues[juce::WavAudioFormat::acidOneShot]=="1"
       ||r->metadataValues[juce::AiffAudioFormat::appleOneShot]=="1" ||duration<.24)return a;
    double explicitTempo=fromFilename(name);
    if(!explicitTempo)explicitTempo=fromFilename(folder);
    auto tags=r->metadataValues;
    for(auto key:{"acid tempo","BPM","TBPM","TEMPO","tmpo"}) {
        auto value=tags.getValue(key,{}).getDoubleValue(); if(valid(value)){a.bpm=value;break;}
    }
    const double declaredBeats=tags[juce::WavAudioFormat::acidBeats].getDoubleValue();
    if(declaredBeats>0 && valid(declaredBeats*60/duration))a.bpm=declaredBeats*60/duration;
    if(valid(a.bpm))a.method="metadata";
    else if(valid(explicitTempo)){a.bpm=explicitTempo;a.method="filename";}
    else {
        for(const auto& token:words(name)) {
            double n=number(token);
            if(n>=55 && n<=220 && nearBeatCount(duration*n/60)) {
                if(valid(a.bpm)){a.bpm=0;break;} a.bpm=n;
            }
        }
        if(valid(a.bpm))a.method="filename";
        else {
            tracktion::LoopInfo info(engine,source);
            auto count=info.getNumBeats();
            if(count>0 && valid(count*60/duration)){a.bpm=count*60/duration;a.method="metadata";}
        }
    }
    bool hitLabel=words(name).contains("kick")||words(name).contains("snare")||words(name).contains("clap")||words(name).contains("hat");
    if(duration<=60 && (duration>=.65 || loop || valid(a.bpm)))a.hits=onsets(*r);
    if(a.hits.size()>=3 && a.hits.front().seconds>.006 && a.hits.front().seconds<.16) {
        const int n=int(std::min<int64_t>(a.frames,int64_t(a.rate*(a.hits.front().seconds+.03))));
        juce::AudioBuffer<float> head(int(std::min(2u,r->numChannels)),n);
        if(r->read(&head,0,n,0,true,true)) {
            const float floor=std::max(1.e-6f,head.getMagnitude(0,n)*.003f);
            for(int i=0;i<n;++i) {
                float v=0;
                for(int ch=0;ch<head.getNumChannels();++ch)v=std::max(v,std::abs(head.getSample(ch,i)));
                if(v>floor){a.leadingSilence=i;break;}
            }
        }
    }
    if(!loop && hitLabel && a.hits.size()<3){a.bpm=0;return a;}
    if(!valid(a.bpm) && duration<=60) {
        a.bpm=pulseTempo(a.hits,duration,std::max(30.,project));a.method="audio";
        if(!valid(a.bpm) && loop && duration>=.45) {
            // With no pulse evidence only a loop explicitly identified by its pack
            // may use the nearest standard phrase length as an estimate.
            double beats=std::pow(2.,std::round(std::log2(std::max(1.,duration*project/60))));
            a.bpm=beats*60/duration;a.method="duration-estimate";
        }
    }
    if(!valid(a.bpm)){a.bpm=0;return a;}
    a.beats=duration*a.bpm/60.;
    if(nearBeatCount(a.beats)){a.beats=std::round(2*a.beats)/2;a.bpm=60*a.beats/duration;}
    if(a.beats<.49){a.bpm=0;a.beats=0;}
    return a;
}

inline int64_t headShift(const Analysis& a,double grid) {
    if(grid<=0 || a.bpm<=0 || a.leadingSilence<a.rate*.007)return 0;
    return a.leadingSilence < a.rate*60/a.bpm*std::min(1.,grid)*.46 ? a.leadingSilence : 0;
}

// Resolve collisions by keeping the strongest attack for a subdivision.
inline std::map<size_t,size_t> anchors(const Analysis& a,double grid) {
    std::map<size_t,Hit> chosen;
    if(!valid(a.bpm)||a.hits.size()<3||grid<=0)return {};
    const double step=std::min(1.,grid)*60/a.bpm;
    for(auto hit:a.hits) {
        double target=std::round(hit.seconds/step)*step;
        if(target<=0 || std::abs(target-hit.seconds)>.46*step || target>=a.frames/a.rate-.015)continue;
        auto frame=size_t(std::llround(target*a.rate));
        auto it=chosen.find(frame);
        if(it==chosen.end()||hit.strength>it->second.strength)chosen[frame]=hit;
    }
    bool changed=headShift(a,grid)>0;std::map<size_t,size_t> map{{0,0},{size_t(a.frames),size_t(a.frames)}};
    for(auto [dest,hit]:chosen) {
        auto src=size_t(std::llround(hit.seconds*a.rate));
        if(src==0||src>=size_t(a.frames))continue;
        if(std::abs(double(src)-dest)<a.rate*.007)src=dest;
        else changed=true;
        map[src]=dest;
    }
    return changed ? map : std::map<size_t,size_t>{};
}

inline bool removeLeadingSilence(const juce::File& input,const juce::File& output,int64_t skip,
                                 const std::function<bool()>& cancel) {
    juce::AudioFormatManager fm;fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(input));
    if(!reader||reader->lengthInSamples<=skip)return false;
    juce::WavAudioFormat wav;
    auto stream=output.createOutputStream();if(!stream)return false;
    std::unique_ptr<juce::AudioFormatWriter> writer(wav.createWriterFor(stream.get(),reader->sampleRate,reader->numChannels,32,{},0));
    if(!writer)return false;
    stream.release();
    juce::AudioBuffer<float> buf(int(reader->numChannels),4096);
    for(int64_t start=0;start<reader->lengthInSamples;start+=buf.getNumSamples()){
        if(cancel())return false;
        int n=int(std::min<int64_t>(buf.getNumSamples(),reader->lengthInSamples-start));
        int available=int(std::clamp<int64_t>(reader->lengthInSamples-start-skip,0,n));
        buf.clear();
        if(available&&!reader->read(&buf,0,available,start+skip,true,true))return false;
        if(!writer->writeFromAudioSampleBuffer(buf,0,n))return false;
    }
    return true;
}

inline bool render(const juce::File& source,const juce::File& destination,
                   const Analysis& a,double grid,double tempo,const std::function<bool()>& cancel) {
    auto map=anchors(a,grid);
    if(map.empty())map={{0,0},{size_t(a.frames),size_t(a.frames)}};
    // Protect on-grid hits as well when only tempo changes.
    if(map.size()==2 && std::abs(a.bpm-tempo)>.01){
        for(auto hit:a.hits){
            const auto frame=size_t(std::llround(hit.seconds*a.rate));
            if(frame>0 && frame<size_t(a.frames)) map[frame]=frame;
        }
    }
    const int64_t skip=headShift(a,grid);
    juce::TemporaryFile trimmed(".wav");
    auto input=source;
    if(skip>0){
        if(!removeLeadingSilence(source,trimmed.getFile(),skip,cancel))return false;
        input=trimmed.getFile();
        auto adjusted=decltype(map){{0,0},{size_t(a.frames),size_t(a.frames)}};
        for(auto [in,out]:map)if(in>size_t(skip)&&in<size_t(a.frames))adjusted[in-size_t(skip)]=out;
        map=std::move(adjusted);
    }
    const double ratio=a.bpm/tempo;
    for(auto& anchor:map)anchor.second=size_t(std::llround(anchor.second*ratio));
    juce::TemporaryFile temp(destination);
    std::atomic<float> progress{0};
    return pvlse::renderWarpAudio(input,temp.getFile(),map,int64_t(map.rbegin()->second),0,cancel,progress)
        && !cancel() && temp.overwriteTargetFileWithTemporary();
}
}
