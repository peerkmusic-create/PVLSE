
class ExternalDeviceModule final : public Component, private Timer {
    te::Plugin::Ptr keep;
    Label message;
    std::unique_ptr<Params> controls;
    std::function<void(te::AutomatableParameter::Ptr)> touched;
    void timerCallback() override {
        auto* ext=dynamic_cast<te::ExternalPlugin*>(keep.get());
        if(!ext||ext->isInitialisingAsync())return;
        stopTimer();
        if(!ext->getAudioPluginInstance()){message.setText(ext->getLoadError(),dontSendNotification);return;}
        if(!keep->getNumAutomatableParameters()){message.setText(String::fromUTF8("Sin parámetros publicados"),dontSendNotification);return;}
        message.setVisible(false);
        controls=std::make_unique<Params>(keep);
        controls->setComponentID("vst-controls");controls->onParam=touched;
        addAndMakeVisible(*controls);
        resized();
    }
public:
    ExternalDeviceModule(te::Plugin::Ptr p,std::function<void(te::AutomatableParameter::Ptr)> changed)
        :keep(p),touched(std::move(changed)){
        message.setText("Cargando...",dontSendNotification);addAndMakeVisible(message);
        setSize(531,180);startTimerHz(5);timerCallback();
    }
    void paint(Graphics& g) override {g.fillAll(palette::panel);}
    void resized() override {message.setBounds(getLocalBounds().reduced(8));if(controls)controls->setBounds(getLocalBounds());}
};
static bool separateMasteringEditor(te::Plugin* p){
    auto* ext=dynamic_cast<te::ExternalPlugin*>(p);
    return ext && (bool(ext->state["pvlseSeparateEditor"]) || MasteringLoadCheck::applies(ext->desc));
}
class PendingDeviceEditor final:public Component,private Timer {
 Component::SafePointer<Main> owner;te::Plugin::Ptr keep;Label message;
 void timerCallback()override{auto* p=dynamic_cast<te::ExternalPlugin*>(keep.get());if(!p)return;
  if(p->getAudioPluginInstance()){stopTimer();auto id=p->itemID;MessageManager::callAsync([safe=owner,id]{if(safe&&safe->edit){int n=safe->chain.getSelectedItemIndex();if(isPositiveAndBelow(n,safe->currentPlugins().size())&&safe->currentPlugins()[n]->itemID==id){safe->clearDevicePanel();safe->refreshDevicePanel();}}});}
  else message.setText(p->isInitialisingAsync()?"Cargando la interfaz del plugin...":p->getLoadError(),dontSendNotification);
 }
public:PendingDeviceEditor(Main& main,te::Plugin::Ptr plugin):owner(&main),keep(plugin){addAndMakeVisible(message);setSize(800,160);timerCallback();startTimerHz(5);}void resized()override{message.setBounds(getLocalBounds().reduced(20));}
};
#include "DeviceRow.cpp.h"
void Main::fitDeviceRow(){if(deviceRow&&devices.isVisible())static_cast<DeviceRow*>(deviceRow.get())->layout(false);}
void Main::clearDevicePanel(){
 devices.setViewedComponent(nullptr,false);parameters=nullptr;devicePanel=nullptr;deviceRow.reset();
}
#include "PortableRackPanel.h"
std::unique_ptr<Component> Main::makeDeviceEditor(te::Plugin::Ptr p,bool explicitWindow){
 if(auto* rack=dynamic_cast<NativeRack*>(p.get()))if(auto doc=rack->document())return std::make_unique<PortableRackPanel>(*this,*rack,std::move(doc));
 if(dynamic_cast<RetiredIgniteSlot*>(p.get())){
     auto message=std::make_unique<Label>();
     message->setText(String::fromUTF8("Ignite está retirado. La señal pasa sin procesar. Puedes quitar esta referencia de la cadena."),dontSendNotification);
     message->setSize(680,70);
     return message;
 }
 if(!explicitWindow)if(auto* span=dynamic_cast<factoryDevices::SpanInstance*>(p.get()))
     return std::make_unique<SpanDock>(span->tap,[safe=Component::SafePointer<Main>(this),p]{
        if(safe&&safe->edit)safe->requestExternalWindow(p);
     },[p]{auto& ext=static_cast<te::ExternalPlugin&>(*p);return ext.isInitialisingAsync()?String("Cargando..."):ext.getLoadError();});
 if(!explicitWindow && dynamic_cast<te::ExternalPlugin*>(p.get()))
     return std::make_unique<ExternalDeviceModule>(p,[this](auto par){chooseAutomationParameter(par);});
 if(auto mlEditor=mltools::makePanel(p))return mlEditor;
 if(auto panel=pmidi::makePanel(p,[this](auto par){chooseAutomationParameter(par);}))return panel;
 if(auto editor=pvfx::makePanel(p,[this](auto par){chooseAutomationParameter(par);}))return editor;
 if(auto* eq=dynamic_cast<EQ8*>(p.get()))return std::make_unique<EqualiserPanel>(*this,*eq);
 if(auto* meter=dynamic_cast<Loudness*>(p.get()))return std::make_unique<LoudnessPanel>(*meter);
 if(auto* sampler=dynamic_cast<te::SamplerPlugin*>(p.get()))return std::make_unique<SamplerPanel>(*this,*sampler);
 AudioProcessor* processor=nullptr;if(auto* native=dynamic_cast<InstrumentBridge*>(p.get()))processor=native->processor.get();
 if(auto* external=dynamic_cast<te::ExternalPlugin*>(p.get())){processor=external->getAudioPluginInstance();if(!processor)return std::make_unique<PendingDeviceEditor>(*this,p);}
 if(processor){if(!processor->getActiveEditor())if(auto* editor=processor->createEditorIfNeeded())return std::unique_ptr<Component>(editor);
  auto view=std::make_unique<Params>(p);view->onParam=[this](auto parameter){chooseAutomationParameter(parameter);};return view;}
 return std::make_unique<NativeGraphPanel>(*this,p);
}
void Main::refreshDevicePanel(){sessionDiagnostics::Action uiAction{"device editor"};
 int index=chain.getSelectedItemIndex();if(!edit||!isPositiveAndBelow(index,currentPlugins().size())){clearDevicePanel();pluginStrip.repaint();return;}
 te::Plugin::Ptr p=currentPlugins()[index];bypassFx.setToggleState(p->isEnabled()&&!bool(p->state["recoveryParked"]),dontSendNotification);parameterView.setToggleState(showDeviceParameters,dontSendNotification);
 if(!deviceRow){
     deviceRow=std::make_unique<DeviceRow>(*this);
     devices.setScrollBarsShown(false,true);devices.setScrollBarThickness(11);
     devices.setViewedComponent(deviceRow.get(),false);
 }
 static_cast<DeviceRow*>(deviceRow.get())->sync();
 pluginStrip.repaint();
}
void Main::openDevice(){sessionDiagnostics::Action uiAction{"open device window"};
 if(!edit)return;auto& list=currentPlugins();int index=chain.getSelectedItemIndex();if(!isPositiveAndBelow(index,list.size()))return;te::Plugin::Ptr p=list[index];
 for(auto* w:windows)if(w->keep==p){w->setVisible(true);w->toFront(true);return;}
 std::unique_ptr<Component> editor;
 if(dynamic_cast<te::ExternalPlugin*>(p.get())){requestExternalWindow(p);return;}
 if(devicePanel&&devicePanel->plugin()==p.get()){
     editor=devicePanel->releaseEditor();
     if(editor&&bool(editor->getProperties()["pvlseDock"])){
         editor->getProperties().set("pvlseDock",false);editor->setSize(1120,850);
     }
 }
 if(!editor)editor=makeDeviceEditor(p,true);if(!editor)return;
 auto* window=windows.add(new FloatWindow(p->getName(),editor.release(),p));
 window->onHide=[safe=Component::SafePointer<Main>(this),w=Component::SafePointer<FloatWindow>(window)]{
     MessageManager::callAsync([safe,w]{
         if(!safe||!w||w->isVisible())return;
         safe->windows.removeObject(w.getComponent());
         safe->refreshDevicePanel();
     });
 };
 showDeviceParameters=false;
 refreshDevicePanel();
}

void Main::requestExternalWindow(te::Plugin::Ptr p){
    auto* external=dynamic_cast<te::ExternalPlugin*>(p.get());
    if(!edit||!external)return;
    for(auto* window:windows)if(window->keep==p){window->setVisible(true);window->toFront(true);return;}
    std::unique_ptr<Component> editor;
  if(external->isInitialisingAsync()){pendingExternalWindows.addIfNotAlreadyThere(p->itemID);return;}
  if(!external->getAudioPluginInstance()){setStatus(p->getName()+juce::String::fromUTF8(" · ")+external->getLoadError());return;}
  Logger::writeToLog("VST3 NATIVE WINDOW BEGIN "+p->getName());
  editor=makeDeviceEditor(p,true);
  if(editor){
      auto* window=windows.add(new FloatWindow(p->getName(),editor.release(),p));
      setPluginOwner(*window,getTopLevelComponent());
      int earlier=0;
      for(auto* other:windows)if(other!=window&&other->keep&&other->isVisible())++earlier;
      const int offset=28*(earlier%8);
      const auto top=getScreenBounds().getPosition()+Point<int>(12+offset,48+offset);
      if(auto* display=Desktop::getInstance().getDisplays().getDisplayForPoint(top))
          window->setBounds(window->getBounds().withPosition(top).constrainedWithin(display->userArea));
  }
  Logger::writeToLog("VST3 NATIVE WINDOW END "+p->getName());return;
 }
