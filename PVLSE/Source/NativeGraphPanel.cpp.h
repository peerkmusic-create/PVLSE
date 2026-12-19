// Generic editor for native devices without a dedicated panel.
class NativeGraphPanel final:public Component,private Timer {
 Main& app;
 te::Plugin::Ptr keep;
 Params controls;
 TextButton report{"INFORME DEL RACK"};
 int controlsTop()const{return dynamic_cast<Saturator*>(keep.get())?248:72;}
 void timerCallback()override{if(isShowing())repaint();}
public:
 NativeGraphPanel(Main& owner,te::Plugin::Ptr plugin):app(owner),keep(plugin),controls(plugin,false){
  addAndMakeVisible(controls);
  controls.onParam=[this](auto p){app.chooseAutomationParameter(p);};
  if(auto* rack=dynamic_cast<NativeRack*>(keep.get())){addAndMakeVisible(report);report.onClick=[this,rack]{auto* text=new TextEditor;text->setMultiLine(true);text->setReadOnly(true);text->setText(rack->rack().description());text->setSize(800,540);app.windows.add(new FloatWindow(keep->getName(),text,keep));};}
  setSize(960,controlsTop()+controls.getHeight()+8);
  if(dynamic_cast<Saturator*>(keep.get()))startTimerHz(15);
 }
 void resized()override{
  controls.setBounds(0,controlsTop(),getWidth(),controls.getHeight());
  report.setBounds(getWidth()-200,18,180,28);
 }
 void paint(Graphics& g)override{
  g.fillAll(palette::bg);g.setColour(palette::accent);g.setFont(Font(21,Font::bold));
  g.drawText(keep->getName().toUpperCase(),20,10,getWidth()-240,30,Justification::centredLeft);
  g.setColour(palette::dim);g.setFont(11);
  g.drawText(dynamic_cast<NativeRack*>(keep.get())?"MACROS / RECONSTRUCCION PARCIAL ADG":"CONTROLES DEL DISPOSITIVO",20,40,getWidth()-40,20,Justification::centredLeft);
  if(!dynamic_cast<Saturator*>(keep.get()))return;
  Rectangle<float> area{20,66,float(getWidth()-40),164};
  g.setColour(palette::panel);g.fillRect(area);g.setColour(palette::line);g.drawRect(area);
  if(auto* sat=dynamic_cast<Saturator*>(keep.get())){Path curve;for(int i=0;i<=400;++i){float x=i/200.f-1;float y=((1-sat->val(1))*x+sat->val(1)*std::tanh(Decibels::decibelsToGain(sat->val(0))*x))*Decibels::decibelsToGain(sat->val(2));auto px=area.getX()+i*area.getWidth()/400,py=area.getCentreY()-jlimit(-1.f,1.f,y)*(area.getHeight()/2-8);if(i)curve.lineTo(px,py);else curve.startNewSubPath(px,py);}g.setColour(palette::accent);g.strokePath(curve,PathStrokeType(2));
  }
 }
};
