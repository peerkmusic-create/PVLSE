#pragma once
#include "RackSurface.h"
class PortableRackPanel final:public Component,private Timer {
    rackSurface::Look look;
    TextButton macrosTab{"MACROS"},chainTab{"CADENAS"},bankPage{"9 - 16"};
    bool editPage=false,secondBank=false;
    std::array<Rectangle<int>,16> cells{};
    Main& app; te::Plugin::Ptr keep;NativeRack& rack;
    std::unique_ptr<XmlElement> doc;
    ComboBox chainMenu,deviceMenu,paramMenu,macroMenu,variation;
    TextEditor rackName,number,lower,upper;
    TextButton zoneEdit{"ZONAS / NIVEL"},capture{"+ VAR"},newChain{"+ CADENA"},newDevice{"+ MODULO"},remove{"QUITAR"},up{"<"},down{">"},apply{"APLICAR"},save{"GUARDAR RACK"};
    std::array<Label,16> labels;std::array<rackSurface::Dial,16> knobs;
    Label feedback,trimName,widthName,selectorName;Slider trim,width,selector;
    XmlElement* selected(XmlElement* parent,const String& tag,int id)const{
        if(!parent||id<1)return nullptr;for(auto* x:parent->getChildWithTagNameIterator(tag))if(--id==0)return x;return nullptr;
    }
    XmlElement* chain()const{return selected(doc.get(),"Chain",chainMenu.getSelectedId());}
    XmlElement* device()const{return selected(chain(),"Device",deviceMenu.getSelectedId());}
    XmlElement* param()const{return selected(device(),"Param",paramMenu.getSelectedId());}
    void message(const String& text){feedback.setText(text,dontSendNotification);}
    bool commit(){
        doc->setAttribute("name",rackName.getText().trim().isEmpty()?"Rack":rackName.getText().trim());
        app.transaction("Editar rack");bool ok=rack.commit(*doc);message(ok?"Rack actualizado":"Formato de rack no valido");return ok;
    }
    void showParam(){
        auto* p=param();number.setText(p?p->getStringAttribute("value"):"",false);macroMenu.setSelectedId(p?p->getIntAttribute("macro")+1:1,dontSendNotification);
        lower.setText(p?p->getStringAttribute("min","0"):"0",false);upper.setText(p?p->getStringAttribute("max","127"):"127",false);
    }
    void showParams(){
        paramMenu.clear(dontSendNotification);if(auto* d=device()){int i=0;for(auto* p:d->getChildWithTagNameIterator("Param"))paramMenu.addItem(p->getStringAttribute("label",p->getStringAttribute("key")),++i);}
        paramMenu.setSelectedId(paramMenu.getNumItems()?1:0,dontSendNotification);showParam();
    }
    void showDevices(int select=1){
        deviceMenu.clear(dontSendNotification);if(auto* c=chain()){int i=0;for(auto* d:c->getChildWithTagNameIterator("Device")){
            auto key=d->getStringAttribute("type"),name=d->getStringAttribute("name");deviceMenu.addItem(String(i+1)+"  "+key+(name.isEmpty()?"":" / "+name),i+1);++i;}}
        if(deviceMenu.getNumItems())deviceMenu.setSelectedId(jlimit(1,deviceMenu.getNumItems(),select),dontSendNotification);showParams();
    }
    void showChains(int select=1){
        chainMenu.clear(dontSendNotification);int i=0;for(auto* c:doc->getChildWithTagNameIterator("Chain")){auto name=c->getStringAttribute("name");++i;chainMenu.addItem(name.isEmpty()?"Cadena "+String(i):name,i);}
        if(i)chainMenu.setSelectedId(jlimit(1,i,select),dontSendNotification);showDevices();
    }
    void move(int delta){
        auto* d=device();auto* c=chain();int old=deviceMenu.getSelectedId(),target=old+delta;
        if(!d||!c||target<1||target>deviceMenu.getNumItems())return;
        auto* other=selected(c,"Device",target);int index=0;for(auto* x:c->getChildIterator()){if(x==other)break;++index;}
        c->removeChildElement(d,false);c->insertChildElement(d,index);commit();showDevices(target);
    }
    void store(){
        FileChooser chooser("Guardar rack PVLSE",File::getSpecialLocation(File::userDocumentsDirectory).getChildFile(File::createLegalFileName(rackName.getText())+".pvlserack"),"*.pvlserack");
        if(!chooser.browseForFileToSave(true))return;
        auto copy=std::make_unique<XmlElement>(*doc);copy->setAttribute("name",rackName.getText());
        if(auto* ms=copy->getChildByName("Macros"))for(auto* m:ms->getChildWithTagNameIterator("Macro")){
            int n=m->getIntAttribute("slot")-1;if(isPositiveAndBelow(n,16))m->setAttribute("value",rack.val(n));}
        copy->setAttribute("selector",rack.val(16));auto* out=copy->getChildByName("Output");if(!out)out=copy->createNewChildElement("Output");
        out->setAttribute("trimDb",rack.val(17));out->setAttribute("width",rack.val(18));
        message(copy->writeTo(chooser.getResult().withFileExtension(".pvlserack"))?"Rack guardado":"Error al guardar el rack");
    }
    void editValue(){
        auto* p=param();if(!p)return;
        auto v=number.getText().trim().replaceCharacter(',','.');auto lo=lower.getText().trim().replaceCharacter(',','.');auto hi=upper.getText().trim().replaceCharacter(',','.');
        auto valid=[](String s){if(s.isEmpty())return false;char* end=nullptr;auto ptr=s.toRawUTF8();auto n=std::strtod(ptr,&end);return end!=ptr&&*end==0&&std::isfinite(n);};
        if(!(valid(v)||v=="true"||v=="false")||(macroMenu.getSelectedId()>1&&(!valid(lo)||!valid(hi)))){message("Introduce un valor numerico valido");return;}
        p->setAttribute("value",v);int slot=macroMenu.getSelectedId()-1;
        if(slot>0){p->setAttribute("macro",slot);p->setAttribute("min",lo);p->setAttribute("max",hi);p->setAttribute("anchor",rack.val(slot-1));}
        else for(auto key:{"macro","min","max","anchor","threshold"})p->removeAttribute(key);
        commit();showParam();
    }
    void zones(){
        auto* c=chain();if(!c)return;
        auto* mixer=c->getChildByName("Mixer");auto field=[&](String key,double fallback){
            if(mixer)for(auto* p:mixer->getChildWithTagNameIterator("Param"))if(p->getStringAttribute("key")==key)return p->getDoubleAttribute("value",fallback);
            return fallback;};
        AlertWindow dialog("Cadena",{},MessageBoxIconType::NoIcon);
        dialog.addTextEditor("name",c->getStringAttribute("name"),"Nombre");
        auto range=[&](String key,String label){dialog.addTextEditor(key,String(c->getIntAttribute(key+"Min",0))+" "+String(c->getIntAttribute(key+"Max",127)),label+"  (min max)");};
        range("key","Nota MIDI");range("vel","Velocidad");range("sel","Selector");
        dialog.addTextEditor("db",String(Decibels::gainToDecibels(float(field("Volume",1)),-100.f),2),"Volumen dB");
        dialog.addTextEditor("pan",String(field("Panorama",0),2),"Panorama (-1 a 1)");dialog.addButton("Aplicar",1);dialog.addButton("Cancelar",0);
        if(dialog.runModalLoop()!=1)return;
        for(auto key:{"key","vel","sel"}){auto range=StringArray::fromTokens(dialog.getTextEditorContents(key)," ,","");range.removeEmptyStrings();
            if(range.size()!=2||!range[0].containsOnly("0123456789")||!range[1].containsOnly("0123456789")||range[0].getIntValue()>range[1].getIntValue()||range[1].getIntValue()>127){message("Rango MIDI no valido");return;}}
        for(auto key:{"key","vel","sel"}){auto values=StringArray::fromTokens(dialog.getTextEditorContents(key)," ,","");values.removeEmptyStrings();
            int lo=values[0].getIntValue(),hi=values[1].getIntValue();
            if(lo!=c->getIntAttribute(String(key)+"Min",0)||hi!=c->getIntAttribute(String(key)+"Max",127)){
                c->setAttribute(String(key)+"Min",lo);c->setAttribute(String(key)+"Max",hi);
                c->setAttribute(String(key)+"CrossfadeMin",lo);c->setAttribute(String(key)+"CrossfadeMax",hi);}}
        if(!mixer)mixer=c->createNewChildElement("Mixer");
        auto set=[&](String key,double val){for(auto* p:mixer->getChildWithTagNameIterator("Param"))if(p->getStringAttribute("key")==key){p->setAttribute("value",val);return;}addParam(*mixer,key,float(val));};
        set("Volume",Decibels::decibelsToGain(jlimit(-100.f,18.f,dialog.getTextEditorContents("db").replaceCharacter(',','.').getFloatValue())));
        set("Panorama",jlimit(-1.,1.,dialog.getTextEditorContents("pan").replaceCharacter(',','.').getDoubleValue()));
        int index=chainMenu.getSelectedId();c->setAttribute("name",dialog.getTextEditorContents("name"));commit();showChains(index);
    }
    static void addParam(XmlElement& d,String key,float value){auto* p=d.createNewChildElement("Param");p->setAttribute("key",key);p->setAttribute("value",value);}
    void addModule(){
        if(!chain())return;PopupMenu choices;int i=0;for(auto k:pvlseRack::devices)choices.addItem(++i,k);
        int n=pvlseui::showMenu(choices);if(!isPositiveAndBelow(n-1,pvlseRack::devices.size()))return;
        auto type=pvlseRack::devices[n-1];auto* d=chain()->createNewChildElement("Device");d->setAttribute("type",type);addParam(*d,"On",1);
        auto add=[&](String key,float v){addParam(*d,key,v);};
        if((type=="PeerkKick"||type=="PeerkAcid")&&RackEngine::makeInstrument){if(auto inst=RackEngine::makeInstrument(type)){
            int i=0;for(auto& [label,defaultValue]:inst->parameters()){auto* p=d->createNewChildElement("Param");p->setAttribute("key","p"+String(i++));p->setAttribute("value",defaultValue);p->setAttribute("label",label);}
        }}else if(type=="Operator"){add("Globals/Volume",.6);add("Globals/Algorithm",4);add("Globals/Transpose",0);add("Filter/Frequency",8000);for(int k=0;k<4;++k){auto p="Operator."+String(k)+"/";add(p+"Volume",k==3?.6f:.15f);add(p+"Tune/Coarse",1);add(p+"WaveForm",0);add(p+"Envelope/DecayTime",250);add(p+"Envelope/ReleaseTime",80);}}
        else if(type=="MidiChord"){for(int k=1;k<=6;++k){add("Shift"+String(k),k==1?7:0);add("Velocity"+String(k),1);}}
        else if(type=="MidiArpeggiator"){add("Mode",0);add("Gate",85);add("SyncedRate",6);}
        else if(type=="StereoGain"){add("Gain",1);add("Balance",0);add("StereoWidth",1);}
        else if(type=="MidiPitch")add("Pitch",0);
        else if(type=="MidiVelocity"){add("OutLo",1);add("OutHi",127);}
        else if(type=="Shifter"){add("Pitch_Coarse",0);add("Global_DryWet",.5);}
        else if(type=="Reverb"){add("DecayTime",1200);add("MixDirect",.2);}
        else if(type=="Amp"){add("Gain",5);add("Volume",5);add("DryWet",1);}
        else if(type=="PhaserNew"){add("Mode",1);add("Modulation_Frequency",.2);add("Modulation_Amount",.3);add("DryWet",.35);}
        else if(type=="MultibandDynamics"){add("SplitLowMid",120);add("SplitMidHigh",2500);for(auto s:{"Low","Mid","High"})add(String("Gain")+s,0);}
        else if(type=="Delay"){add("DelayLine_SyncedSixteenthL",2);add("Feedback",.3);add("DryWet",.25);}
        else if(type=="DrumBuss"){add("DriveAmount",.15);add("BoomAmount",.3);add("BoomFrequency",70);add("DryWet",1);}
        else if(type=="Eq8"){add("Bands.0/ParameterA/IsOn",1);add("Bands.0/ParameterA/Mode",3);add("Bands.0/ParameterA/Freq",1000);add("Bands.0/ParameterA/Gain",0);}
        else if(type=="Saturator"){add("PreDrive",3);add("PostDrive",0);add("DryWet",1);}
        else {add("Threshold",-12);add("Ratio",4);add("DryWet",1);}
        commit();showDevices(deviceMenu.getNumItems()+1);
    }
    void changeMacro(int i,float v){if(auto p=rack.getAutomatableParameter(i))p->setParameter(v,sendNotification);}
    void timerCallback()override{if(!selector.isMouseButtonDown()&&!selector.hasKeyboardFocus(true))selector.setValue(rack.val(16),dontSendNotification);if(!trim.isMouseButtonDown()&&!trim.hasKeyboardFocus(true))trim.setValue(rack.val(17),dontSendNotification);if(!width.isMouseButtonDown()&&!width.hasKeyboardFocus(true))width.setValue(rack.val(18)*100,dontSendNotification);for(int i=0;i<16;++i)if(!knobs[i].isMouseButtonDown()&&!knobs[i].hasKeyboardFocus(true))knobs[i].setValue(rack.val(i),dontSendNotification);}
public:
    PortableRackPanel(Main& m,NativeRack& plugin,std::unique_ptr<XmlElement> xml):app(m),keep(&plugin),rack(plugin),doc(std::move(xml)){
        setLookAndFeel(&look);setOpaque(true);getProperties().set("fitRackViewport",true);
        for(auto* c:std::initializer_list<Component*>{&macrosTab,&chainTab,&bankPage,&zoneEdit,&selector,&selectorName,&trim,&width,&trimName,&widthName,&capture,&rackName,&chainMenu,&deviceMenu,&variation,&paramMenu,&number,&macroMenu,&lower,&upper,&apply,&newChain,&newDevice,&remove,&up,&down,&save,&feedback})addAndMakeVisible(c);
        macrosTab.onClick=[this]{editPage=false;resized();};chainTab.onClick=[this]{editPage=true;resized();};
        bankPage.onClick=[this]{secondBank=!secondBank;resized();};
        rackName.setFont(rackSurface::brand(23));rackName.setColour(TextEditor::backgroundColourId,rackSurface::paper);rackName.setColour(TextEditor::textColourId,rackSurface::ink);
        rackName.setColour(TextEditor::outlineColourId,rackSurface::paper);rackName.setColour(CaretComponent::caretColourId,rackSurface::ink);
        zoneEdit.onClick=[this]{zones();};selectorName.setText("SELECTOR",dontSendNotification);selector.setRange(0,127,1);selector.setTextBoxStyle(Slider::TextBoxRight,false,40,20);selector.setValue(rack.val(16),dontSendNotification);selector.onValueChange=[this]{changeMacro(16,float(selector.getValue()));};
        trimName.setText("SALIDA dB",dontSendNotification);widthName.setText("ANCHO %",dontSendNotification);
        trim.setRange(-48,18,.1);width.setRange(0,300,1);
        for(auto* s:{&trim,&width})s->setTextBoxStyle(Slider::TextBoxRight,false,48,20);
        trim.setValue(rack.val(17),dontSendNotification);width.setValue(rack.val(18)*100,dontSendNotification);
        trim.onValueChange=[this]{changeMacro(17,float(trim.getValue()));};width.onValueChange=[this]{changeMacro(18,float(width.getValue()*.01));};
        capture.onClick=[this]{auto* vs=doc->getChildByName("Variations");if(!vs)vs=doc->createNewChildElement("Variations");int id=variation.getNumItems()+1;
            auto* v=vs->createNewChildElement("Variation");auto name="Variacion "+String(id);v->setAttribute("name",name);
            for(int i=0;i<16;++i)v->setAttribute("m"+String(i+1),rack.val(i));commit();variation.addItem(name,id);variation.setSelectedId(id,dontSendNotification);};
        rackName.setText(doc->getStringAttribute("name"),false);rackName.onReturnKey=[this]{commit();};newChain.onClick=[this]{auto* c=doc->createNewChildElement("Chain");c->setAttribute("name","Cadena "+String(chainMenu.getNumItems()+1));commit();showChains(chainMenu.getNumItems()+1);};
        newDevice.onClick=[this]{addModule();};remove.onClick=[this]{if(auto* d=device()){int index=deviceMenu.getSelectedId();chain()->removeChildElement(d,true);commit();showDevices(index);}else if(chain()&&chainMenu.getNumItems()>1){int index=chainMenu.getSelectedId();doc->removeChildElement(chain(),true);commit();showChains(index);}};
        up.onClick=[this]{move(-1);};down.onClick=[this]{move(1);};apply.onClick=[this]{editValue();};save.onClick=[this]{store();};
        chainMenu.onChange=[this]{showDevices();};deviceMenu.onChange=[this]{showParams();};paramMenu.onChange=[this]{showParam();};number.onReturnKey=[this]{editValue();};
        macroMenu.addItem("Sin macro",1);auto* ms=doc->getChildByName("Macros");
        for(int i=0;i<16;++i){auto* macro=selected(ms,"Macro",i+1);auto name=macro?macro->getStringAttribute("name"):"Macro "+String(i+1);
            macroMenu.addItem(String(i+1)+" "+name,i+2);addAndMakeVisible(labels[i]);labels[i].setText(name,dontSendNotification);labels[i].setEditable(false,true,false);labels[i].onTextChange=[this,i]{
                auto* m=selected(doc->getChildByName("Macros"),"Macro",i+1);if(!m)return;auto n=labels[i].getText().trim();if(n.isEmpty())n="Macro "+String(i+1);
                m->setAttribute("name",n);macroMenu.changeItemText(i+2,String(i+1)+" "+n);commit();};addAndMakeVisible(knobs[i]);
            auto& s=knobs[i];s.setup(i);s.setName(name);s.setTooltip(name+" / Mayús + arrastre: ajuste fino");s.setRange(0,127,.01);
            s.setDoubleClickReturnValue(true,macro?macro->getDoubleAttribute("default",macro->getDoubleAttribute("value")):0);
            labels[i].setJustificationType(Justification::centred);labels[i].setFont(rackSurface::industrial(15));labels[i].setColour(Label::textColourId,rackSurface::white);s.setValue(rack.val(i),dontSendNotification);
            s.onDragStart=[this,i]{rack.getAutomatableParameter(i)->parameterChangeGestureBegin();};s.onValueChange=[this,i]{changeMacro(i,float(knobs[i].getValue()));};s.onDragEnd=[this,i]{rack.getAutomatableParameter(i)->parameterChangeGestureEnd();};
        }
        variation.setTextWhenNothingSelected("Variaciones");if(auto* vs=doc->getChildByName("Variations")){int j=0;for(auto* v:vs->getChildWithTagNameIterator("Variation")){++j;variation.addItem(v->getStringAttribute("name","Variation "+String(j)),j);}}
        variation.onChange=[this]{if(auto* v=selected(doc->getChildByName("Variations"),"Variation",variation.getSelectedId())){
            app.transaction("Variacion de rack");std::vector<DeviceParameterAction::Change> changes;
            for(int i=0;i<16;++i){auto x=v->getDoubleAttribute("m"+String(i+1),-1);if(x>=0){auto p=rack.getAutomatableParameter(i);changes.push_back({p->getOwnerID(),p->paramID,p->getCurrentValue(),float(x)});}}
            if(!changes.empty())app.edit->getUndoManager().perform(new DeviceParameterAction(*app.edit,std::move(changes)));timerCallback();}};
        showChains();setSize(1040,380);startTimerHz(12);
    }
    ~PortableRackPanel()override{stopTimer();setLookAndFeel(nullptr);}
    void paint(Graphics& g)override{
        using namespace rackSurface;
        g.fillAll(ink);g.setColour(paper);g.fillRect(0,0,getWidth(),39);
        g.setColour(orange);g.fillRect(0,0,8,39);g.setColour(ink);g.setFont(brand(23));g.drawText("PVLSE",16,1,79,23,Justification::centredLeft);
        g.setFont(mono(10));g.drawText("RACK",18,23,70,12,Justification::centredLeft);g.fillRect(96,7,1,24);
        if(!editPage){for(int i=0;i<16;++i){auto c=cells[i];if(c.isEmpty())continue;
            g.setColour(panel);g.fillRect(c);g.setColour(edge);g.drawRect(c);
            const int badgeWidth=25;auto badge=c.withTrimmedTop(23).removeFromTop(15).removeFromLeft(badgeWidth);g.setColour(Colour(0xff3b3d3f));g.fillRect(badge);
            g.setFont(mono(10));g.setColour(paper);g.drawText(String(i+1).paddedLeft('0',2),badge,Justification::centred);}
        }else{g.setFont(industrial(13));g.setColour(muted);
            for(auto p:{std::pair<Component*,String>{&chainMenu,"CADENA"},{&deviceMenu,"MÓDULO"},{&paramMenu,"PARÁMETRO"},{&number,"VALOR"},{&macroMenu,"ASIGNACIÓN"},{&lower,"MÍN."},{&upper,"MÁX."}}){
                auto r=p.first->getBounds();g.drawText(p.second,r.getX(),r.getY()-17,r.getWidth(),15,Justification::centredLeft);}
        }
    }
    void resized()override{
        using namespace rackSurface;
        auto r=getLocalBounds().reduced(7,0);auto top=r.removeFromTop(39).reduced(0,5);top.removeFromLeft(96);
        save.setBounds(top.removeFromRight(jmin(112,getWidth()/8)).reduced(2,0));capture.setBounds(top.removeFromRight(54).reduced(2,0));
        variation.setBounds(top.removeFromRight(jmin(188,getWidth()/4)).reduced(2,0));rackName.setBounds(top.reduced(3,0));
        auto nav=r.removeFromTop(34).reduced(0,4);macrosTab.setBounds(nav.removeFromLeft(95));nav.removeFromLeft(3);chainTab.setBounds(nav.removeFromLeft(95));
        macrosTab.setToggleState(!editPage,dontSendNotification);chainTab.setToggleState(editPage,dontSendNotification);
        bool paged=r.getHeight()<168||r.getWidth()<630;
        bankPage.setVisible(!editPage&&paged);if(bankPage.isVisible()){bankPage.setBounds(nav.removeFromRight(85));bankPage.setButtonText(secondBank?"1 - 8":"9 - 16");}
        feedback.setBounds(nav.reduced(9,0));
        for(auto* c:std::initializer_list<Component*>{&chainMenu,&newChain,&deviceMenu,&newDevice,&remove,&up,&down,&zoneEdit,&paramMenu,&number,&macroMenu,&lower,&upper,&apply,&trimName,&trim,&widthName,&width,&selectorName,&selector})c->setVisible(editPage);
        const int columns=paged&&r.getWidth()<630?4:8,rows=paged?8/columns:2;
        for(int i=0;i<16;++i){bool show=!editPage&&(!paged||i/8==int(secondBank));labels[i].setVisible(show);knobs[i].setVisible(show);cells[i]={};if(!show)continue;
            int k=paged?i%8:i,col=k%columns,row=k/columns;int x=r.getX()+col*r.getWidth()/columns,y=r.getY()+row*r.getHeight()/rows;
            auto cell=Rectangle<int>(x,y,r.getX()+(col+1)*r.getWidth()/columns-x,r.getY()+(row+1)*r.getHeight()/rows-y).reduced(1,2);
            cells[i]=cell;cell.removeFromTop(3);auto label=cell.removeFromTop(jmin(27,jmax(18,cell.getHeight()/5)));if(cell.getWidth()>94)label.reduce(9,0);
            labels[i].setBounds(label);knobs[i].setBounds(cell.reduced(2,2));}
        if(editPage){r=r.reduced(6,0);r.removeFromTop(17);auto line=r.removeFromTop(25);
            chainMenu.setBounds(line.removeFromLeft(jmax(75,line.getWidth()/4)).reduced(2,0));newChain.setBounds(line.removeFromLeft(84).reduced(2,0));
            zoneEdit.setBounds(line.removeFromLeft(106).reduced(2,0));deviceMenu.setBounds(line.removeFromLeft(jmax(85,line.getWidth()/2)).reduced(2,0));newDevice.setBounds(line.removeFromLeft(83).reduced(2,0));up.setBounds(line.removeFromLeft(30));down.setBounds(line.removeFromLeft(30));remove.setBounds(line.reduced(2,0));
            r.removeFromTop(27);line=r.removeFromTop(25);paramMenu.setBounds(line.removeFromLeft(r.getWidth()*30/100).reduced(2,0));number.setBounds(line.removeFromLeft(r.getWidth()/9).reduced(2,0));macroMenu.setBounds(line.removeFromLeft(r.getWidth()/4).reduced(2,0));lower.setBounds(line.removeFromLeft(r.getWidth()/10).reduced(2,0));upper.setBounds(line.removeFromLeft(r.getWidth()/10).reduced(2,0));apply.setBounds(line.reduced(2,0));
            r.removeFromTop(13);auto outputs=r.removeFromTop(25);for(auto group:{std::pair<Label*,Slider*>{&selectorName,&selector},{&trimName,&trim},{&widthName,&width}}){auto area=outputs.removeFromLeft(r.getWidth()/3);group.first->setBounds(area.removeFromLeft(76));group.second->setBounds(area.reduced(4,0));}
        }
        repaint();
    }
};
