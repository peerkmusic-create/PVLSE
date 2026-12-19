#include "../Source/Catalog/MidiExtract/Engine.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>
#include <stdexcept>
using namespace extract;
constexpr double tau=6.283185307179586;
static void check(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
static void tone(std::vector<float>& audio,int key,double begin,double end,bool harmonics) {
    double hz=440*std::pow(2.,(key-69)/12.);
    for(int i=int(begin*rate);i<int(end*rate);++i){
        double t=double(i)/rate-begin;
        double env=std::clamp(std::min(t,end-begin-t)*150.,0.,1.);
        double a=std::sin(tau*hz*t);
        if(harmonics)a+=.4*std::sin(tau*hz*t*2)+.22*std::sin(tau*hz*t*3);
        audio[i]+=float(.18*env*a);
    }
}
static void show(const Notes& n){for(auto t:n)std::cout<<t.key<<"@"<<t.start<<".."<<t.end<<" ";std::cout<<"\n";}
int main(){
    std::vector<float> x(2*rate);
    tone(x,36,.12,.48,true);tone(x,43,.56,.94,true);tone(x,48,1.1,1.55,true);
    auto bass=transcribe(x,Mode::melody,.5f);show(bass);
    check(bass.size()==3 && bass[0].key==36 && bass[1].key==43 && bass[2].key==48,"bass pitches");
    check(std::abs(bass[0].start-.12)<.065 && std::abs(bass[2].end-1.55)<.07, "bass timing");
    std::fill(x.begin(),x.end(),0);
    for(int k:{60,64,67})tone(x,k,.1,1.2,true);
    auto chord=transcribe(x,Mode::chords,.5f);show(chord);
    check(chord.size()==3,"triad precision");
    for(int k:{60,64,67})check(std::any_of(chord.begin(),chord.end(),[&](Note n){return n.key==k && n.end-n.start>.9;}),"triad recall");
    std::fill(x.begin(),x.end(),0);
    for(int k:{55,60,67})tone(x,k,.1,.18,true);
    for(int k:{46,53,62})tone(x,k,.21,.29,true);
    auto stabs=transcribe(x,Mode::chords,.5f);
    check(stabs.size()==6,"two nearby short triads");
    for(int k:{55,60,67,46,53,62})
        check(std::any_of(stabs.begin(),stabs.end(),[&](Note n){return n.key==k;}),"short chord note");
    std::fill(x.begin(),x.end(),0);
    std::mt19937 gen(1);std::uniform_real_distribution<float> rand(-1,1);
    float mid=0,prev=0;
    for(int i=0;i<int(x.size());++i){
        double t=double(i)/rate;
        for(double at:{.1,.6,1.1,1.6}) if(t>=at && t<at+.23) {
            double u=t-at;x[i]+=float(.75*std::exp(-u*24)*std::sin(tau*(49*u+2.7*(1-std::exp(-u*32)))));
        }
        float noise=rand(gen);
        for(double at:{.35,1.35})if(t>=at && t<at+.15){double u=t-at;mid+=.3f*(noise-mid);x[i]+=float(.7*std::exp(-u*26)*mid);}
        for(double at:{.1,.85,1.85})if(t>=at && t<at+.08){double u=t-at;x[i]+=float(.28*std::exp(-u*65)*(noise-prev));}
        prev=noise;
    }
    auto hits=transcribe(x,Mode::drums,.5f);show(hits);
    for(auto expected:std::vector<std::pair<int,double>>{{36,.1},{36,.6},{36,1.1},{36,1.6},{38,.35},{38,1.35},{42,.1},{42,.85},{42,1.85}})
        check(std::any_of(hits.begin(),hits.end(),[&](Note n){return n.key==expected.first && std::abs(n.start-expected.second)<.035;}),"drum hits");
    check(hits.size()<=11,"drum false positives");
    check(transcribe(std::vector<float>(rate),Mode::chords,.85f).empty(),"silence");
    bool called=false;
    check(transcribe(x,Mode::melody,.5f,[&](float){called=true;return false;}).empty() && called,"cancel");
    Notes q{{.21,.31,60,90},{.49,.62,60,110}};
    quantise(q,120,16,2);check(std::abs(q.front().start-.25)<1e-8,"snap");
    auto smf=midi(q,120,true,2);check(smf.size()>35 && smf[4]==0 && smf[13]==192 &&
            std::find(smf.begin(),smf.end(),0x99)!=smf.end(),"midi type 0 ppq channel");
    std::cout<<"OK\n";
}
