// Geometry shared by the cursor, click handling and Arrangement preview.
namespace clipedges {
struct Hit { te::Clip* clip=nullptr; int side=0; };
Hit hit(Main& app,Point<float> point) {
    if(point.x<0||point.x>=app.contentWidth()||point.y<36||(point.y>=app.trackAreaBottom()&&!app.onReturnDock(int(point.y))))return {};
    int row=app.trackAtY(int(point.y));if(row<0)return {};
    const int top=app.trackY(row)+2;
    if(point.y<top||point.y>=top+app.trackBaseHeight(row)-6)return {};
    const auto& clips=app.tracksList()[row]->getClips();
    Hit inside,nearEnd;float closest=3.01f;
    for(int i=clips.size();--i>=0;){
        auto* clip=clips[i];auto p=clip->getPosition();
        const float left=app.xAt(app.beats(p.getStart()));
        const float right=jmax(left+2.f,app.xAt(app.beats(p.getEnd())));
        const float l=point.x-left,r=right-point.x;
        if(!inside.clip&&l>=0&&r>0){
            inside={clip,jmin(l,r)>6.f?0:(r<=l?1:-1)};
            if(l>.5f)return inside;
        }
        const float distance=std::abs(r);
        if(r<=.5f&&distance<closest){nearEnd={clip,1};closest=distance;}
    }
    if(nearEnd.clip&&(!inside.clip||closest<=.5f))return nearEnd;
    return inside;
}
float fadeTop(Rectangle<float> rect) {
    return rect.getY()+jlimit(7.f,29.f,rect.getHeight()*.32f);
}
float fadeHandle(Rectangle<float> rect,float actual,bool end) {
    const auto inset=jmin(12.f,rect.getWidth()*.3f);
    return end?jmin(actual,rect.getRight()-inset):jmax(actual,rect.getX()+inset);
}
void paintNotes(Main& app,Graphics& g,te::MidiClip& clip,Rectangle<float> rect,double shift=0,double previewEnd=-1) {
    const auto& notes=clip.getSequence().getNotes();
    if(notes.isEmpty())return;
    int low=127,high=0;
    for(auto* n:notes){low=jmin(low,n->getNoteNumber());high=jmax(high,n->getNoteNumber());}
    const bool singlePitch=app.flLayout&&low==high;
    high=jmax(high,low+(app.flLayout?1:12));
    const auto bounds=g.getClipBounds();
    const double clipStart=app.beats(clip.getPosition().getStart())+shift;
    const double clipEnd=previewEnd>=0?previewEnd:app.beats(clip.getPosition().getEnd());
    const double from=jmax(clipStart,app.beatAt(float(bounds.getX()-1)));
    const double to=jmin(clipEnd,app.beatAt(float(bounds.getRight()+1)));
    if(to<=from)return;
    const double origin=app.beats(clip.getTimeOfContentBeat(BP(0)))+shift;
    const double loop=clip.isLooping()?clip.getLoopLengthBeats().inBeats():0.;
    const double loopStart=clip.getLoopStartBeats().inBeats();
    for(auto* note:notes){
        const double start=note->getStartBeat().inBeats(),end=start+note->getLengthBeats().inBeats();
        const float y=singlePitch?rect.getY()+22.f+jmax(0.f,rect.getHeight()-25.f)*.5f:rect.getBottom()-7-(note->getNoteNumber()-low)*jmax(0.f,rect.getHeight()-38)/float(high-low);
        auto line=[&](double l,double r){
            l=jmax(l,clipStart);r=jmin(r,clipEnd);
            if(r<=l||r<from||l>to)return;
            // Keep the original note geometry when only the playhead strip is repainted.
            const float x=app.xAt(l),endX=jmin(app.xAt(clipEnd),jmax(x+1.f,app.xAt(r)));
            g.fillRect(Rectangle<float>(x,y,endX-x,3.f));
        };
        if(loop<=0){line(origin+start,origin+end);continue;}
        const double a=jmax(0.,start-loopStart),b=jmin(loop,end-loopStart);
        if(b<=a)continue;
        if(loop*app.pxBeat<1.){line(origin,clipEnd);continue;}
        double cycle=jmax(0.,std::floor((from-origin)/loop));
        const auto first=origin+cycle*loop;
        for(double repeat=first;repeat+a<to;repeat+=loop)line(repeat+a,repeat+b);
    }
}
}
