#include "../Engine.h"
#include <cstdio>
#include <fstream>
#include <cassert>
int main() {
 rave::Engine engine;
 std::ofstream demo("rave/demo.f32", std::ios::binary);
 for (int preset=0; preset<20; ++preset) {
  engine.layers[0].sample=preset; engine.stop(); engine.rate=48000; engine.on(60,.85f);
  double energy=0;
  for (int i=0;i<72000;++i) {
   if(i==24000)engine.off(60);
   float left,right;engine.tick(left,right);
   assert(std::isfinite(left)&&std::isfinite(right));energy+=left*left+right*right;
   demo.write(reinterpret_cast<char*>(&left),4);demo.write(reinterpret_cast<char*>(&right),4);
  }
  assert(energy>1);printf("Preset %02d energy %.2f\n",preset+1,energy);
 }
 for(double rate:{44100.,48000.,96000.,192000.}) {
  engine.rate=rate;
  for(bool reverse:{false,true}) {
   engine.layers[0].reverse=reverse;engine.layers[0].loop=true;
   engine.layers[0].start=.98f;engine.layers[0].end=.981f;
   engine.pitchAmount=24;engine.stop();engine.on(127,1);
   for(int i=0;i<10000;++i){float left,right;engine.tick(left,right);assert(std::isfinite(left));}
   engine.off(127);
   for(int i=0;i<int(rate*4);++i){float left,right;engine.tick(left,right);}
   for(auto& voice:engine.voices)assert(voice.stage==0);
  }
 }
 puts("PASS bank, sample rates, pitch envelope, short loops, reverse and note-off");
}
