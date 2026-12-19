#pragma once
struct PianoPopup final:Component {
 LivePiano& ui;
 struct Entry {Rectangle<int> r;int id;String label,key;bool enabled,checked;};
 std::vector<Entry> list;
 Array<int> separators;
 int chosen=-1;
 explicit PianoPopup(LivePiano& owner):ui(owner){setWantsKeyboardFocus(true);setAlwaysOnTop(true);}
 void present(Point<int> pos){
    list.clear();separators.clear();chosen=-1;
    auto& p=ui.p;auto& a=ui.a;auto& grid=a.noteGrid;
    auto* c=a.midiClip();if(!c)return;
    double b=0,e=0;bool sel=!p.selection.isEmpty(),range=p.timeSelection(*c,b,e);
    int y=3;
    auto row=[&](int id,String name,String key="",bool enabled=true,bool checked=false){
       list.push_back({{2,y,306,15},id,name,key,enabled,checked});y+=15;
    };
    auto sep=[&]{separators.add(y+4);y+=10;};
    row(1,"Cuantizar","Ctrl+U");row(2,"Ajustes de Cuantizar...",String::fromUTF8("Ctrl+Mayús+U"));
    row(3,"Activar/Desactivar nota(s)","0",sel);row(4,"Extraer Groove(s)");sep();
    row(5,"Dividir Nota(s)","Ctrl+E");row(6,"Unir notas","Ctrl+J",sel);
    row(7,"Ajustar al rango de tiempo","Ctrl+Alt+J",sel);sep();
    row(8,"Recortar Clip(s)",String::fromUTF8("Ctrl+Mayús+J"),range||sel);row(9,"Dividir clip",String::fromUTF8("Ctrl+Mayús+E"),range||a.selectionIsRange);
    sep();row(10,String::fromUTF8("Ajustar 1.1.1 aquí"));sep();
    row(11,c->isLooping()?"Desactivar Loop":"Activar Loop","Ctrl+L");row(12,"Ajustar marcador de inicio","Ctrl+F9");row(13,"Ajustar inicio del loop","Ctrl+F10");sep();
    row(14,"Zoom para encajar","Z");row(15,"Alejar zoom del clip totalmente","X");
    row(16,"Fit Content To View Width","W");row(17,"Fit Content To View Height","H");sep();
    row(1051,"Ajustar a la rejilla","Ctrl+4",true,grid.snap);y+=4;
    row(0,"Rejilla adaptable:","",false);
    const String labels[]{String::fromUTF8("La más ancha"),"Ancha","Media","Estrecha",String::fromUTF8("La más estrecha")};
    for(int i=0;i<5;++i){
       list.push_back({{2+(i%3)*102,y,102,16},1044-i,labels[i],{},true,grid.adaptive&&grid.density==4-i});
       if(i==2||i==4)y+=16;
    }
    y+=2;row(0,"Rejilla fija:","",false);
    for(int i=0;i<9;++i){
       double q=32./(1<<i);
       String label=i<=3?String(int(q/4.))+(i==3?" Bar":" Bars"):GridSettings::name(q);
       list.push_back({{2+(i%5)*61,y,61,16},1000+i,label,{},true,!grid.adaptive&&std::abs(grid.step-q)<1.e-9});
       if(i==4||i==8)y+=16;
    }
    sep();row(18,"Estrechar rejilla","Ctrl+1");row(19,"Ensanchar rejilla","Ctrl+2");sep();
    row(1050,"Rejilla de tresillos","Ctrl+3",true,grid.triplet);sep();
    row(20,p.setting("pvlseLockDrawPitch")?"Modo Dibujar (Desactivar Bloqueo de tono)":"Modo Dibujar","B",true,a.draw);
    sep();row(21,"Resaltar Escalas","K",true,!p.setting("pvlseHideScaleHighlight"));
    row(22,String::fromUTF8("Más opciones de edición..."),">");y+=3;
    setBounds(jlimit(0,jmax(0,a.getWidth()-310),pos.x),jlimit(0,jmax(0,a.getHeight()-y),pos.y),310,y);
    a.addAndMakeVisible(this);toFront(true);enterModalState(true);
 }
 void paint(Graphics& g)override{
    g.fillAll(Colour(0xff29193f));g.setColour(ui.ink);g.drawRect(getLocalBounds());for(int y:separators)g.drawHorizontalLine(y,1,309);
    g.setFont(Font(11.9f,Font::bold));int i=0;
    for(auto& item:list){
       bool hot=i++==chosen&&item.enabled;
       if(hot){g.setColour(Colour(0xff86c9ef));g.fillRect(item.r);}
       g.setColour(hot?ui.edge:(item.enabled||!item.id)?ui.ink:Colour(0xff9f92b3));
       if(item.checked){int x=item.r.getX()+3,y=item.r.getCentreY();g.drawLine(x,y,x+3,y+3,1.3f);g.drawLine(x+3,y+3,x+8,y-3,1.3f);}
       int key=item.key.isEmpty()?0:item.key.length()>8?85:item.key.length()>2?66:23;
       g.drawFittedText(item.label,item.r.withTrimmedLeft(item.id?14:3).withTrimmedRight(key),Justification::centredLeft,1,.74f);
       if(key)g.drawText(item.key,item.r.withTrimmedRight(3),Justification::centredRight);
    }
 }
 int at(Point<int> pt)const{for(size_t i=0;i<list.size();++i)if(list[i].r.contains(pt)&&list[i].enabled)return int(i);return -1;}
 void mouseMove(const MouseEvent& e) override{chosen=at(e.getPosition());repaint();}
 void close(){exitModalState(0);setVisible(false);if(ui.p.isShowing())ui.p.grabKeyboardFocus();}
 void inputAttemptWhenModal() override{close();}
 void use(int i){if(i<0)return;int n=list[size_t(i)].id;close();if(ui.a.noteGrid.apply(n)){ui.a.saveUI();ui.redraw();}else ui.command(n);}
 void mouseDown(const MouseEvent& e)override{use(at(e.getPosition()));}
 bool keyPressed(const KeyPress& key)override{
    int code=key.getKeyCode();
    if(code==KeyPress::escapeKey){close();return true;}
    if(code==KeyPress::returnKey){use(chosen);return true;}
    int d=code==KeyPress::upKey?-1:code==KeyPress::downKey?1:0;
    if(d){int n=int(list.size());do{chosen=(chosen+n+d)%n;}while(!list[size_t(chosen)].enabled);repaint();return true;}
    return false;
 }
};
void LivePiano::menu(){
 if(!popup)popup=std::make_unique<PianoPopup>(*this);
 static_cast<PianoPopup&>(*popup).present(p.getPosition()+p.down.roundToInt());
}
