// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "PluginProcessor.h"
#include "PlayerOperationDialog.h"
namespace biscot {
// Shared non-audio worker for VST3 and portable. It owns a frozen compile
// input, never a processor pointer. All dialog and completion work is UI-only.
class C64ExportOperation final:private juce::Timer {
 using Work=BiscotProcessor::NativeTrackerExportWork;
 using Completion=std::function<void(c64tracker::Program,juce::String)>;
 struct Worker final:juce::Thread {
  explicit Worker(Work w):juce::Thread("C64 deep export"),work(std::move(w)){}
  Work work;std::atomic<unsigned> percent{0};c64tracker::Program result;juce::String error;
  void run() override {
   try{c64tracker::DeepCompileOptions options;
    options.progress=[this](unsigned p){if(threadShouldExit())throw std::runtime_error("C64 export cancelled");percent.store(std::max(p,percent.load()));};
#if defined(BISCOT_NATIVE_SID_PLAYER)
    options.verify=BiscotProcessor::verifyNativeTrackerExport;
#endif
    result=work(options);options.update(100);
   }catch(const std::exception& e){error=juce::String::fromUTF8(e.what());}catch(...){error="C64 export failed";}
  }
 };
 std::unique_ptr<Worker> worker;
 std::unique_ptr<PlayerOperationDialog> dialog;
 Completion completion;int last=-1;
 void closeDialog(){if(dialog){dialog->exitModalState(0);dialog.reset();}}
 void timerCallback()override{
  if(!worker)return;
  if(worker->isThreadRunning()){
   const int p=int(worker->percent.load());if(p!=last){const bool speak=last<0||p/5!=last/5;last=p;
    if(dialog)dialog->updateProgress(p,(p<20?juce::String("Analyzing music, "):p<42?juce::String("Compiling candidates, "):juce::String("Optimizing and verifying 6510, "))+juce::String(p)+" percent",speak);}
   return;
  }
  stopTimer();worker->waitForThreadToExit(-1);auto error=worker->threadShouldExit()?juce::String("C64 export cancelled"):worker->error;
  auto result=std::move(worker->result);worker.reset();if(error.isEmpty()&&dialog)dialog->updateProgress(100,"100 percent. Optimization complete",true);closeDialog();auto done=std::move(completion);if(done)done(std::move(result),error);
 }
public:
 ~C64ExportOperation()override{stopTimer();if(worker){worker->signalThreadShouldExit();worker->waitForThreadToExit(-1);worker.reset();}closeDialog();}
 bool active()const noexcept{return bool(worker);}
 void start(juce::Component& owner,Work work,Completion done){
  if(active())return;completion=std::move(done);last=-1;worker=std::make_unique<Worker>(std::move(work));
  dialog=std::make_unique<PlayerOperationDialog>("Export C64 music","Analyzing music, 0 percent",&owner,[this]{if(worker)worker->signalThreadShouldExit();});
  dialog->enterModalState(true,nullptr,false);if(!worker->startThread()){worker.reset();closeDialog();auto failed=std::move(completion);if(failed)failed({},"Cannot start C64 export worker");return;}startTimer(80);
 }
};
}
