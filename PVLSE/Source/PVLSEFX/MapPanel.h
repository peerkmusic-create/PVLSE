// Device-local mapping strip. The same row geometry is used for painting and hit testing.
struct MapPanel final:Component {
 Effect& src;
 bool expanded=false;
 int chosen=0,dragSlot=-1,initial=0;
 String dragKey;

 explicit MapPanel(Effect& f):src(f){setComponentID("pv-map");setMouseCursor(MouseCursor::PointingHandCursor);}
 R fieldAt(int i,int col)const{
  const float y=expanded?i*26.f:0.f;
  const float edges[]={0,139,160,183,250,283,337,391};
  return {edges[col],y,edges[col+1]-edges[col]-3,23};
 }
 void paint(Graphics& g)override{
  bar(g,getLocalBounds().toFloat(),ink);
  for(int i=0;i<8;i++){
   if(!expanded&&i!=chosen)continue;
   auto n=mapping::route(src,i);bool has=n.isValid(),active=mapping::learn.waiting(src,i);
   auto box=[&](int col,String s,Colour c,bool lit=false){
    auto r=fieldAt(i,col);
    bar(g,r,lit?c:black);g.setColour(c.withAlpha(lit?1.f:.55f));g.drawRect(r);
    label(g,s,r.reduced(3,0),lit?black:c,13,Justification::centred,true);
   };
   bool remote=n["remote"];
   auto col=has?accent:dim;
   auto name=has?n["name"].toString():String("MAP");
   box(0,String(i+1).paddedLeft('0',2)+"   "+(active?"PULSA...":name),accent,active||has);
   box(1,"v",blue);
   box(2,has?String::fromUTF8("×"):"-",has?text:grid);
   box(3,remote?"REMOTE":"MOD",remote?aqua:orange,has);
   if(remote){
    box(4,String::fromUTF8("↔"),col);box(5,String(int(n["low"]))+"%",aqua);box(6,String(int(n.getProperty("high",100)))+"%",aqua);
   }else{
    box(4,StringArray{String::fromUTF8("±"),"+","-"}[jlimit(0,2,int(n["polarity"]))],has?orange:dim);
    auto r=fieldAt(i,5).withRight(fieldAt(i,6).getRight());
    bar(g,r,tile);int amount=n.getProperty("amount",50);
    bar(g,r.withTop(r.getBottom()-2).withWidth(r.getWidth()*std::abs(amount)*.01f),has?orange:grid);
    label(g,String(amount)+" %",r,col,13,Justification::centred,true);
   }
  }
  if(expanded){
   label(g,"DESTINO",{1,208,135,19},dim,11);
   label(g,"MODO",{183,208,64,19},dim,11,Justification::centred);
   label(g,"RANGO",{281,208,107,19},dim,11,Justification::centred);
  }
 }
 void browse(int i){
  PopupMenu all;
  struct Choice {te::EditItemID device;String param;};
  auto choices=std::make_shared<std::vector<Choice>>();
  for(auto* p:te::getAllPlugins(src.edit,true)){
   int count=p->getNumAutomatableParameters();if(p==&src||!count)continue;
   PopupMenu group;
   for(int t=0;t<count;t+=32){
    PopupMenu page;
    for(int j=t;j<jmin(t+32,count);++j){
     auto par=p->getAutomatableParameter(j);if(!par||par->paramID.isEmpty())continue;
     choices->push_back({p->itemID,par->paramID});
     (count>32?page:group).addItem(int(choices->size()),String(j+1)+"   "+par->getParameterName());
    }
    if(count>32)group.addSubMenu(String(t+1)+" - "+String(jmin(t+32,count)),page);
   }
   String track=p->getOwnerTrack()?p->getOwnerTrack()->getName():String("Main");
   all.addSubMenu(track+"   /   "+p->getName(),group);
  }
  all.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[s=SafePointer<MapPanel>(this),i,choices](int id){
   if(!s||id<=0||id>int(choices->size()))return;
   auto opt=(*choices)[size_t(id-1)];
   if(auto p=te::findPluginForID(s->src.edit,opt.device)){mapping::learn.arm(s->src,i);mapping::learn.take(p->getAutomatableParameterByID(opt.param));}
  });
 }
 void mouseDown(const MouseEvent& e)override{
  dragSlot=-1;
  for(int i=0;i<8;i++)if(expanded||i==chosen)for(int c=0;c<=6;c++)if(fieldAt(i,c).contains(e.position)){
   chosen=i;auto n=mapping::route(src,i);
   if(c==1||e.mods.isPopupMenu()){mapping::learn.cancel();browse(i);return;}
   if(c==0){mapping::learn.arm(src,i);repaint();return;}
   if(!n.isValid())return;
   auto& u=src.edit.getUndoManager();u.beginNewTransaction("MAP");
   bool remote=n["remote"];
   if(c==2){mapping::learn.cancel();mapping::clear(src,i);}
   if(c==3)n.setProperty("remote",!remote,&u);
   if(c==4){
    if(remote){int lo=n["low"],hi=n.getProperty("high",100);n.setProperty("low",hi,&u).setProperty("high",lo,&u);}
    else n.setProperty("polarity",(int(n["polarity"])+1)%3,&u);
   }
   if(c>=5){
    dragKey=remote?(c==5?"low":"high"):"amount";dragSlot=i;
    int val=remote?(c==5?0:100):50;initial=n.getProperty(dragKey,val);
    if(e.getNumberOfClicks()>1)n.setProperty(dragKey,val,&u);
   }
   repaint();return;
  }
 }
 void mouseDrag(const MouseEvent& e)override{
  if(dragSlot<0)return;
  auto n=mapping::route(src,dragSlot);
  int d=e.getDistanceFromDragStartX()-e.getDistanceFromDragStartY();
  if(n.isValid())n.setProperty(dragKey,jlimit(dragKey=="amount"?-100:0,100,initial+d/(e.mods.isShiftDown()?5:1)),src.getUndoManager());
  repaint();
 }
 void mouseUp(const MouseEvent&)override{if(dragSlot>=0)src.edit.getUndoManager().beginNewTransaction();dragSlot=-1;}
};
