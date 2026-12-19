// Reproduce only host buffer acquisition plus the same 16-channel copies in both paths.
{
    constexpr int workers=8, frames=128,channels=16,blocks=8000;
    auto run=[](bool shared){
        std::atomic<int> ready{0},done{0};std::atomic<bool> go{false};
        std::array<std::thread,workers> threads;
        std::array<double,workers> checksums{};
        for(int worker=0;worker<workers;++worker)threads[worker]=std::thread([&,worker]{
            AudioBuffer<float> source(channels,frames),storage(channels,frames);
            for(int c=0;c<channels;++c)FloatVectorOperations::fill(source.getWritePointer(c),float(c+1+worker)*.03125f,frames);
            ++ready;
            while(!go.load(std::memory_order_acquire))std::this_thread::yield();
            auto copy=[&](AudioBuffer<float>& scratch,int i){
                for(int c=0;c<channels;++c)scratch.copyFrom(c,0,source,c,0,frames);
                checksums[worker]+=scratch.getSample(i%channels,i%frames);
            };
            for(int i=0;i<blocks;++i){
                if(shared){te::AudioScratchBuffer scratch(channels,frames);copy(scratch.buffer,i);}
                else{storage.setSize(channels,frames,false,false,true);copy(storage,i);}
            }
            ++done;
        });
        while(ready.load()<workers)std::this_thread::yield();
        const auto start=Time::getMillisecondCounterHiRes();go.store(true,std::memory_order_release);
        for(auto& thread:threads)thread.join();
        double total=0;for(auto sum:checksums)total+=sum;
        return std::pair<double,double>{(Time::getMillisecondCounterHiRes()-start)*1000./(workers*blocks),total};
    };
    (void)run(true);(void)run(false);
    StringArray csv;csv.add("pair,shared_microseconds_per_buffer,private_microseconds_per_buffer,checksum");
    for(int i=0;i<5;++i){
        std::pair<double,double> shared,local;
        if(i%2==0){shared=run(true);local=run(false);}else{local=run(false);shared=run(true);}
        check(shared.second==local.second && local.second>0,"Per-instance buffers match shared-pool data "+String(i+1));
        csv.add(String(i+1)+","+String(shared.first,5)+","+String(local.first,5)+","+String(local.second,5));
    }
    dir.getChildFile("buffer-benchmark.csv").replaceWithText(csv.joinIntoString("\n"));
}
