#pragma once
#include <tracktion_engine/tracktion_engine.h>
#include <thread>
class EngineUI final:public tracktion::UIBehaviour{
public:
 void runTaskWithProgressBar(tracktion::ThreadPoolJobWithProgress& job)override{
  if(juce::JUCEApplication::getCommandLineParameters().startsWith("--qa-headless ")){
   std::atomic<bool> finished{false};std::thread worker([&]{while(job.runJob()!=juce::ThreadPoolJob::jobHasFinished){}finished.store(true);});
   while(!finished.load())juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
   worker.join();return;
  }
  struct Worker:juce::ThreadWithProgressWindow{
   tracktion::ThreadPoolJobWithProgress& job;
   explicit Worker(tracktion::ThreadPoolJobWithProgress& j):ThreadWithProgressWindow(j.getJobName(),true,true),job(j){}
   void run()override{while(true){if(threadShouldExit())job.signalJobShouldExit();auto status=job.runJob();setProgress(job.getCurrentTaskProgress());if(status==juce::ThreadPoolJob::jobHasFinished)break;}}
  } worker(job);
  worker.runThread();
 }
};
