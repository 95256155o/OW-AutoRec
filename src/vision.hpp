// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "match.hpp"
#include "banner.hpp"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Ocr.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Globalization.h>
#include <winrt/Windows.Security.Cryptography.h>
#include <vector>
#include <cstdint>
#include <cmath>

namespace ow {
using namespace winrt::Windows;
using namespace Graphics::Imaging;
using Media::Ocr::OcrEngine;
using Pixels=std::vector<uint8_t>;
constexpr int W=960,H=540;
struct Reader {
    OcrEngine en{nullptr},zh{nullptr};
    bool verbose=false;
    unsigned sequence=0;
    Reader(int lang=0) {
        if(lang!=2) en=OcrEngine::TryCreateFromLanguage(Globalization::Language(L"en-US"));
        if(lang!=1) zh=OcrEngine::TryCreateFromLanguage(Globalization::Language(L"zh-Hans"));
        if(!zh && !en) throw std::runtime_error("Install English or Simplified Chinese Windows OCR");
    }
    static bool dark(const Pixels &p) {
        for(size_t i=0;i+2<p.size();i+=4*131)
            if((p[i]|p[i+1]|p[i+2])>24) return false;
        return true;
    }
    // Windows OCR works better with dark glyphs. Use the largest colour channel
    // so red / gold text is still legible after conversion. BGRA input.
    Cue scan(const Pixels &p,int x,int y,int width,int height,bool center,bool mask=false) {
        Pixels plane(width*height,255);
        for(int j=0;j<height;j++) {
            int shift=mask?int((j-height/2)*0.20):0;
            for(int i=0;i<width;i++){
                int sx=x+i-shift;
                if(sx<0 || sx>=W) continue;
                auto b=&p[4*((j+y)*W+sx)];
                int r=b[2],g=b[1],blue=b[0];
                int v=(2*r+g+blue)/4;
                if(center) v=std::max({r,v,std::min(g,blue)});
                if(mask) v=(r>200 && (r-blue>60 || (g>207 && blue>190)))?255:0;
                plane[j*width+i]=uint8_t(255-v);
            }
        }
        auto buffer=Security::Cryptography::CryptographicBuffer::CreateFromByteArray(plane);
        auto bmp=SoftwareBitmap::CreateCopyFromBuffer(buffer,BitmapPixelFormat::Gray8,width,height);
        for(const auto &engine:{en,zh}) {
            if(!engine) continue;
            auto ocr=engine.RecognizeAsync(bmp).get();
            for(auto const &line:ocr.Lines()) {
                wstring text(line.Text());
                if(verbose) fwprintf(stderr,L"%ls\n",text.c_str());
                if(center) {
                    float maxHeight=0,left=float(width),right=0;
                    for(auto const &word:line.Words()) {
                        auto rect=word.BoundingRect();
                        maxHeight=std::max(maxHeight,rect.Height);
                        left=std::min(left,rect.X); right=std::max(right,rect.X+rect.Width);
                    }
                    if(maxHeight<26 || left>width*.61f || right<width*.39f) continue;
                    Cue c=banner(text);
                    if(result(c)) return c;
                } else {
                    Cue c=words(text);
                    if(c!=Cue::none) return c;
                }
            }
            if(!center) {
                auto c=words(wstring(ocr.Text()));
                if(c!=Cue::none) return c;
            }
        }
        return Cue::none;
    }
    Cue read(const Pixels &p,bool recording) {
        if(p.size()!=W*H*4 || dark(p)) return Cue::missing;
        sequence++;
        if(recording) {
            auto shape=Banner::detect(p);
            if(result(shape)) return shape;
            // Only run the extra OCR pass for frames with a bright central banner.
            int bright=0;
            for(int y=142;y<340;y+=2) for(int x=320;x<640;x+=2) {
                auto b=&p[4*(y*W+x)];
                if((b[2]>200 && (b[2]-b[0]>60 || (b[1]>207 && b[0]>190))) ||
                   (b[0]>195 && b[0]-b[2]>95 && b[1]>120)) bright++;
            }
            if(bright>160) {
                auto c=scan(p,168,128,624,224,true);
                if(result(c)) return c;
                c=scan(p,168,128,624,224,true,true);
                if(result(c)) return c;
            }
            if(sequence%3!=0) return Cue::skip;
        }
        auto c=scan(p,0,0,960,165,false);
        if(c!=Cue::none) return c;
        return scan(p,90,166,780,334,false);
    }
};
} // namespace ow
