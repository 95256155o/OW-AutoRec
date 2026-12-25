// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "match.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace ow {
// The English result is a condensed italic word at the centre of a 960x540 frame.
// Separate the colour planes before reading it. In particular the bright yellow
// characters and white effects can be nearly identical in greyscale.
struct Glyph {
    int x,y,right,bottom,n;
    int w() const {return right-x+1;}
    int h() const {return bottom-y+1;}
};
struct Banner {
    static constexpr int width=360,height=116;
    using Mask=std::array<uint8_t,width*height>;
    static Cue classify(const Glyph *g,int count) {
        int h=0;
        for(int i=0;i<count;i++) h+=g[i].h();
        h/=count;
        int span=g[count-1].right-g[0].x+1;
        if(std::abs(g[0].x+g[count-1].right-width)>h*.82 ||
           span<h*2.18 || span>h*4.05) return Cue::none;
        for(int i=0;i<count;i++){
            const auto &a=g[i];
            if(std::abs(a.h()-h)>h*.13 || std::abs(a.y-g[0].y)>h*.12 ||
               std::abs(a.bottom-g[0].bottom)>h*.12 ||
               a.w()<h*.075 || a.w()>h*.73 || a.n<h*h*.047) return Cue::none;
            if(i && (a.x-g[i-1].right<0 || a.x-g[i-1].right>h*.24)) return Cue::none;
        }
        if(count==6) {
            // D E F E A T: wider D and A, repeated E, less ink in F and T.
            int e=(g[1].w()+g[3].w())/2;
            if(e>=h*.23 && e<=h*.43 && std::abs(g[1].w()-g[3].w())<=h*.08 &&
               std::abs(g[2].w()-e)<=h*.09 && g[0].w()>e*1.12 && g[4].w()>e*1.1 &&
               g[0].n>g[1].n*1.18 && g[4].n>g[3].n*1.16 && g[5].n<g[4].n*.83)
                return Cue::loss;
        } else if(count==7) {
            // V I C T O R Y: narrow I, broad V/C, more ink in O/R than T.
            if(g[1].w()<=h*.25 && g[0].w()>g[1].w()*1.45 &&
               g[2].w()>g[1].w()*1.45 && g[4].w()>g[1].w()*1.55 &&
               g[4].n>g[3].n*1.15 && g[5].n>g[3].n*1.08 && g[6].w()>h*.27)
                return Cue::win;
        }
        return Cue::none;
    }
    static Cue components(Mask &m) {
        std::array<Glyph,12> glyphs{};
        int count=0;
        std::vector<int> stack;
        for(int k=0;k<int(m.size());k++) {
            if(!m[k]) continue;
            Glyph a{width,height,0,0,0};
            m[k]=0;stack.push_back(k);
            while(!stack.empty()) {
                int p=stack.back();stack.pop_back();
                int x=p%width,y=p/width;
                a.x=std::min(a.x,x);a.y=std::min(a.y,y);
                a.right=std::max(a.right,x);a.bottom=std::max(a.bottom,y);a.n++;
                // The outside border of m is always empty.
                for(int adjacent:{p-1,p+1,p-width,p+width})
                    if(m[adjacent]) {m[adjacent]=0;stack.push_back(adjacent);}
            }
            if(a.h()<51 || a.h()>96 || a.w()<5 || a.w()>64 || a.n<160 ||
               std::abs(a.bottom+a.y-height)>23) continue;
            if(count==int(glyphs.size())) return Cue::none;
            glyphs[count++]=a;
        }
        if(count<6) return Cue::none;
        std::sort(glyphs.begin(),glyphs.begin()+count,[](auto a,auto b){return a.x<b.x;});
        for(int n:{7,6}) for(int i=0;i+n<=count;i++) {
            auto c=classify(glyphs.data()+i,n);
            if(result(c)) return c;
        }
        return Cue::none;
    }
    static Cue detect(const std::vector<uint8_t> &pixels) {
        if(pixels.size()!=960*540*4) return Cue::none;
        Mask gold{},white{},red{},blue{};
        int ng=0,nw=0,nr=0,nb=0;
        for(int j=1;j<height-1;j++) {
            int shift=(j-height/2)/4;
            auto row=pixels.data()+4*((270+j-height/2)*960+480-width/2-shift);
            for(int i=1;i<width-1;i++) {
                int b=row[4*i],g=row[4*i+1],r=row[4*i+2],k=j*width+i;
                if(r>=180 && g>=152 && std::min(r,g)-b>=76) {gold[k]=1;ng++;}
                if(std::min({r,g,b})>=204) {white[k]=1;nw++;}
                if(r>=190 && r-std::max(b,g)>=75) {red[k]=1;nr++;}
                if(b>=185 && b-r>=78) {blue[k]=1;nb++;}
            }
        }
        if(ng>2100) {auto c=components(gold);if(result(c))return c;}
        if(nw>2100) {auto c=components(white);if(result(c))return c;}
        if(nr>2100) {auto c=components(red);if(result(c))return c;}
        if(nb>2100) return components(blue);
        return Cue::none;
    }
};
} // namespace ow
