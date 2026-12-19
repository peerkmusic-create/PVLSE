#pragma once
#if JUCE_LINUX
#include <execinfo.h>
#include <csignal>
#include <unistd.h>
#include <thread>
#include <pthread.h>
static void installQADiagnostics(){std::signal(SIGSEGV,[](int code){void* frames[60];int count=backtrace(frames,60);backtrace_symbols_fd(frames,count,2);_exit(128+code);});}
static void startQAExitWatchdog(){std::signal(SIGUSR1,[](int){void* frames[60];int count=backtrace(frames,60);backtrace_symbols_fd(frames,count,2);});auto main=pthread_self();std::thread([main]{std::this_thread::sleep_for(std::chrono::seconds(10));pthread_kill(main,SIGUSR1);}).detach();}
#else
static void installQADiagnostics(){}
static void startQAExitWatchdog(){}
#endif
