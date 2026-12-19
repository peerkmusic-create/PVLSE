// Isolated preview-control benchmark, independent of the output driver.
// The next callback is scheduled one block after the request at 48 kHz.
// Columns are frames, stop mode, median and 95th percentile in milliseconds.
#include <juce_audio_devices/juce_audio_devices.h>
#include <chrono>
#include <future>
#include <iostream>
#include <thread>

using Clock=std::chrono::steady_clock;
int main() {
    juce::ScopedJuceInitialiser_GUI gui;
    for (int frames : {128,256,512}) {
        juce::AudioBuffer<float> data(2, 4096), output(2,frames);
        data.clear();
        juce::MemoryAudioSource source(data, false, true);
        juce::AudioTransportSource player;
        player.setSource(&source);
        player.prepareToPlay(frames,48000);
        for (bool blocking : {true,false}) {
            std::vector<double> elapsed;
            for (int i=0;i<35;++i) {
                player.start();
                player.getNextAudioBlock({&output,0,frames});
                std::promise<Clock::time_point> go;
                auto next=go.get_future();
                std::thread driver([&]{
                    std::this_thread::sleep_until(next.get());
                    player.getNextAudioBlock({&output,0,frames});
                });
                auto at=Clock::now();
                go.set_value(at+std::chrono::nanoseconds(1000000000LL*frames/48000));
                if(blocking)player.stop(); else player.requestStop();
                elapsed.push_back(std::chrono::duration<double,std::milli>(Clock::now()-at).count());
                driver.join();
                if(!player.hasStopped()) {std::cerr<<"incomplete stop\n";return 1;}
            }
            std::sort(elapsed.begin(),elapsed.end());
            std::cout<<frames<<" "<<(blocking?"blocking":"request")<<" "<<elapsed[17]<<" "<<elapsed[33]<<"\n";
        }
    }
}
