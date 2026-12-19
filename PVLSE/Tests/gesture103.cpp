#include "../Source/FactoryDistributions/Tripaloski Generator/gesture.h"
#include <thread>
#include <cassert>
int main(){
 Gesture knob, other;
 std::atomic<double> a{.2},b{.1};
 knob.begin();a=.75;
 for(int i=0;i<10000;i++)assert(!knob.accept(a,.2));
 assert(other.accept(b,.8)&&b==.8);
 knob.finish();assert(!knob.accept(a,.3)&&a==.75);
 std::this_thread::sleep_for(std::chrono::milliseconds(65));
 assert(knob.accept(a,.4)&&a==.4);
 knob.begin();knob.reset();assert(knob.accept(a,.9));
}
