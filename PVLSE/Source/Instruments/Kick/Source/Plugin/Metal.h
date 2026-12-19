#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace peerkui {
// Cached at editor startup; painting never generates texture pixels.
inline const juce::Image& metalGrain() {
    static const auto image = [] {
        juce::Image result(juce::Image::ARGB,1120,850,true);
        juce::Image::BitmapData data(result,juce::Image::BitmapData::writeOnly);
        juce::Random rng(0x504545524b);
        for(int y=0;y<850;++y) {
            float line=(rng.nextFloat()-.5f)*.12f, streak=0;
            for(int x=0;x<1120;++x) {
                streak=.94f*streak+.06f*(rng.nextFloat()-.5f);
                float grain=line+streak*1.1f+(rng.nextFloat()-.5f)*.07f;
                data.setPixelColour(x,y,(grain>0?juce::Colours::white:juce::Colours::black).withAlpha(juce::jlimit(0.f,.2f,std::abs(grain)*.42f)));
            }
        }
        juce::Graphics g(result);
        for(int i=0;i<120;++i) {
            float x=rng.nextFloat()*1120,y=rng.nextFloat()*850,len=8+rng.nextFloat()*110;
            float rise=(rng.nextFloat()-.5f)*len*.2f;
            g.setColour(juce::Colours::black.withAlpha(.10f));g.drawLine(x,y,x+len,y+rise,.6f);
            g.setColour(juce::Colours::white.withAlpha(.07f));g.drawLine(x,y+.7f,x+len,y+rise+.7f,.45f);
        }
        return result;
    }();
    return image;
}
inline void grain(juce::Graphics& g,juce::Rectangle<float> r,float opacity) {
    juce::Graphics::ScopedSaveState state(g);
    g.reduceClipRegion(r.toNearestInt());g.setOpacity(opacity);
    g.setTiledImageFill(metalGrain(),0,0,opacity);g.fillRect(r);
}
inline const juce::Image& knobMetal(bool light) {
    static const auto images=[] {
        std::array<juce::Image,2> output;
        for(int theme=0;theme<2;++theme) {
            auto& image=output[theme];image=juce::Image(juce::Image::ARGB,192,192,true);
            juce::Image::BitmapData data(image,juce::Image::BitmapData::writeOnly);
            juce::Random rng(4721);
            for(int y=0;y<192;++y)for(int x=0;x<192;++x) {
                const double dx=(x-95.5)/94.,dy=(y-95.5)/94.,r=std::sqrt(dx*dx+dy*dy);
                if(r>1)continue;
                const double angle=std::atan2(dy,dx);
                const double anisotropy=std::cos(2*(angle+.72));
                const double groove=std::sin(r*1200)*.025+std::sin(r*571)*.012;
                double level=(theme?.57:.24)+.16*anisotropy-.06*dy+groove+(rng.nextFloat()-.5)*.025;
                if(r>.88) level+=(r>.96?-.14:.10)*std::cos(angle+.85);
                const auto value=juce::uint8(juce::jlimit(0.,255.,level*255));
                data.setPixelColour(x,y,juce::Colour(value,value,value).withAlpha(float(juce::jlimit(0.,1.,(1-r)*110))));
            }
        }
        return output;
    }();
    return images[light?1:0];
}
} // namespace peerkui
