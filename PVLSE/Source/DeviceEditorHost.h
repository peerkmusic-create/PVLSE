#pragma once
class DeviceParameterAction final:public juce::UndoableAction {
public:
 struct Change{tracktion::EditItemID owner;juce::String id;float before=0,after=0;};
 tracktion::Edit& edit;std::vector<Change> changes;
 DeviceParameterAction(tracktion::Edit& e,std::vector<Change> c):edit(e),changes(std::move(c)){}
 bool apply(bool forward) {
    for(const auto& change:changes){
        auto plugin=edit.getPluginCache().getPluginFor(change.owner);
        auto parameter=plugin?plugin->getAutomatableParameterByID(change.id):tracktion::AutomatableParameter::Ptr{};
        if(!parameter){
            for(auto* candidate:edit.getAllAutomatableParams(true))
                if(candidate->getOwnerID()==change.owner&&candidate->paramID==change.id){parameter=candidate;break;}
        }
        const float target=forward?change.after:change.before;
        if(parameter&&parameter->getCurrentValue()!=target)parameter->setParameter(target,juce::sendNotification);
    }
    return true;
 }
 bool perform()override{return apply(true);}bool undo()override{return apply(false);}
};
// The editor is destroyed before its processor keep-alive is released.
class DeviceEditorHost final : public juce::Component, private juce::ComponentListener {
    tracktion::Plugin::Ptr keep;
    std::unique_ptr<juce::Component> content;
    bool scalable=true, layingOut=false;
    int availableWidth=800,availableHeight=300;
    void componentMovedOrResized(juce::Component&,bool,bool resized)override {if(resized&&!layingOut)fit(availableWidth,availableHeight);}
public:
    DeviceEditorHost(tracktion::Plugin::Ptr p,std::unique_ptr<juce::Component> editor,bool scale):keep(p),content(std::move(editor)),scalable(scale){
        addAndMakeVisible(*content);content->addComponentListener(this);
    }
    ~DeviceEditorHost()override{if(content)content->removeComponentListener(this);content.reset();}
    tracktion::Plugin* plugin()const{return keep.get();}
    juce::Component* editor()const{return content.get();}
    std::unique_ptr<juce::Component> releaseEditor(){
        if(content){content->removeComponentListener(this);content->setTransform({});removeChildComponent(content.get());}return std::move(content);
    }
    void fit(int width,int height){
        availableWidth=juce::jmax(100,width);availableHeight=juce::jmax(100,height);if(!content)return;
        juce::ScopedValueSetter<bool> guard(layingOut,true);
        if(bool(content->getProperties()["fitRackViewport"])){
            content->setTransform({});content->setBounds(0,0,juce::jmax(810,availableWidth),juce::jmax(195,availableHeight));setSize(content->getWidth(),content->getHeight());return;
        }
        float scale=1.f;
        if(scalable){
            scale=juce::jmin(1.f,float(availableWidth)/juce::jmax(1,content->getWidth()));
            if(bool(content->getProperties()["pvlseDock"])||bool(content->getProperties()["fitHeight"]))
                scale=juce::jmin(scale,juce::jmax(.49f,float(availableHeight-1)/juce::jmax(1,content->getHeight())));
        }
        const float dx=juce::jmax(0.f,(availableWidth-content->getWidth()*scale)*.5f);
        content->setTopLeftPosition(0,0);content->setTransform(juce::AffineTransform::scale(scale).translated(dx,0));
        setSize(juce::jmax(availableWidth,juce::roundToInt(std::ceil(content->getWidth()*scale))),juce::jmax(availableHeight,juce::roundToInt(std::ceil(content->getHeight()*scale))));
    }
};
