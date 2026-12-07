// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include "Reactor.h"
#include <algorithm>
#include <cmath>
#include <new>

namespace arc {
namespace {
constexpr float Pi = 3.14159265358979323846f;
constexpr float Tau = 2 * Pi;
float clamp(float x) { return std::max(0.0f, std::min(1.0f, x)); }
float smooth(float a, float b, float x) {
    const float t = clamp((x-a)/(b-a)); return t*t*(3-2*t);
}
float band(float r, float lo, float hi, float aa) {
    return smooth(lo-aa, lo+aa, r)*(1-smooth(hi-aa, hi+aa, r));
}
float ring(float r, float target, float width) {
    return clamp(1-std::fabs(r-target)/width);
}
uint16_t rgb(float r, float g, float b) {
    return uint16_t((uint16_t(clamp(r)*31+0.5f)<<11) |
                    (uint16_t(clamp(g)*63+0.5f)<<5) | uint16_t(clamp(b)*31+0.5f));
}
void dot(uint16_t* p, int w, int h, int x, int y, uint16_t c) {
    if(x>=0 && y>=0 && x<w && y<h) p[size_t(y)*w+x]=c;
}
// A deliberately small instrument typeface, independent of the display driver.
uint16_t glyph(char c) {
    switch(c) {
        case 'A':return 0x5BEA; case 'C':return 0x724F; case 'E':return 0x72CF;
        case 'R':return 0x5AEB; case 'O':return 0x7B6F; case 'T':return 0x2497;
        case 'I':return 0x7497; case 'V':return 0x2B6D; case 'N':return 0x5FFD;
        case 'S':return 0x79CF; case 'L':return 0x7249; case 'B':return 0x3AEB;
        case 'Q':return 0x4F6F; case 'U':return 0x7B6D; case 'D':return 0x3B6B;
        case 'Y':return 0x24AD; case 'F':return 0x12CF; case 'X':return 0x5AAD;
        case '0':return 0x7B6F; case '1':return 0x749A; case '2':return 0x73E7;
        case '3':return 0x79E7; case '4':return 0x49ED; case '5':return 0x79CF;
        case '6':return 0x7BCF; case '7':return 0x24A7; case '8':return 0x7BEF;
        case '9':return 0x79EF; case '-':return 0x01C0; case '.':return 0x2000;
        case '/':return 0x12A4; default:return 0;
    }
}
void text(uint16_t* p,int w,int h,int y,const char* s,uint16_t c,int spacing=2) {
    int n=0; while(s[n]) ++n;
    int x=(w-(n*(3+spacing)-spacing))/2;
    for(int k=0;k<n;++k) {
        const uint16_t g=glyph(s[k]);
        for(int j=0;j<5;++j) for(int i=0;i<3;++i)
            if(g & (1u<<(j*3+i))) dot(p,w,h,x+i,y+j,c);
        x+=3+spacing;
    }
}
}

bool Reactor::begin(uint16_t width, uint16_t height) {
    if(width<64 || height<64 || width>320 || height>320) return false;
    const uint16_t side=std::min(width,height);
    std::unique_ptr<Pixel[]> next(new(std::nothrow) Pixel[size_t(side)*side]);
    if(!next) return false;
    const float scale=side*0.49f, aa=0.65f/scale;
    for(int y=0;y<side;++y) for(int x=0;x<side;++x) {
        const float u=(x-(side-1)*0.5f)/scale, v=(y-(side-1)*0.5f)/scale;
        const float r=std::sqrt(u*u+v*v);
        const float a=std::atan2(v,u);
        const float sector=(a+Pi)*10/Tau;
        const float cell=sector-std::floor(sector)-0.5f;
        const float ac=std::fabs(cell);
        const float lighting=clamp(0.48f-0.31f*v-0.23f*u);
        float red=0.006f, green=0.014f, blue=0.023f;
        const auto layer=[&](float mask,float rr,float gg,float bb) {
            red=red*(1-mask)+rr*mask; green=green*(1-mask)+gg*mask; blue=blue*(1-mask)+bb*mask;
        };
        // Machined housing, recessed raceways, and a bevel caught by the upper-left light.
        const float shell=band(r,0.82f,0.965f,aa);
        const float bevel=ring(r,0.944f,0.018f)+ring(r,0.841f,0.012f);
        const float brushed=0.018f*std::sin(r*1800);
        layer(shell,0.07f+lighting*0.19f+bevel*0.20f+brushed,
                    0.10f+lighting*0.23f+bevel*0.26f+brushed,
                    0.13f+lighting*0.28f+bevel*0.32f+brushed);
        layer(band(r,0.855f,0.877f,aa),0.012f,0.029f,0.039f);
        // Ten copper toroidal windings. Their ribs stay fixed while light travels underneath.
        const float coil=band(r,0.619f,0.797f,aa)*(1-smooth(0.345f,0.405f,ac));
        const float wire=0.42f+0.58f*std::pow(0.5f+0.5f*std::cos(cell*Tau*13),3.0f);
        const float crown=std::sqrt(clamp(1-(cell/0.43f)*(cell/0.43f)));
        layer(coil,(0.18f+0.48f*wire)*crown,(0.065f+0.28f*wire)*crown,(0.027f+0.13f*wire)*crown);
        // Radial titanium bridges between the coils.
        const float bridge=band(r,0.52f,0.829f,aa)*smooth(0.40f,0.455f,ac);
        layer(bridge,0.12f+lighting*0.24f,0.18f+lighting*0.27f,0.22f+lighting*0.32f);
        layer(bridge*ring(ac,0.469f,0.016f),0.38f,0.49f,0.55f);
        layer(band(r,0.405f,0.493f,aa),0.07f+lighting*0.16f,0.12f+lighting*0.22f,0.15f+lighting*0.27f);
        layer(band(r,0.419f,0.437f,aa),0.015f,0.043f,0.061f);
        // Small fasteners with a dark slot on the outer bezel.
        const float boltR=0.905f, boltA=(std::floor(sector)+0.5f)*Tau/10-Pi;
        const float bx=u-boltR*std::cos(boltA), by=v-boltR*std::sin(boltA);
        const float bd=std::sqrt(bx*bx+by*by);
        layer(1-smooth(0.022f-aa,0.022f+aa,bd),0.30f,0.39f,0.44f);
        layer((1-smooth(0.016f,0.019f,bd))*(1-smooth(0.003f,0.009f,std::fabs(by))),0.018f,0.032f,0.04f);
        const float gap=1-smooth(0.32f,0.40f,ac);
        const float core=1-smooth(0.334f-aa,0.334f+aa,r);
        float light=core*(0.62f+0.26f*(1-clamp(r/0.34f)));
        light+=band(r,0.354f,0.383f,aa)*0.93f;
        light+=band(r,0.507f,0.585f,aa)*gap*0.92f;
        light+=band(r,0.801f,0.818f,aa)*0.78f;
        light+=band(r,0.976f,0.987f,aa)*gap*0.32f;
        const float halo=0.20f*std::exp(-std::pow((r-0.55f)/0.105f,2.0f))+
                         0.23f*std::exp(-std::pow((r-0.34f)/0.085f,2.0f))+
                         0.055f*std::exp(-std::pow((r-0.98f)/0.07f,2.0f));
        auto& p=next[size_t(y)*side+x];
        p.metal=rgb(red,green,blue);
        p.angle=uint16_t((a+Pi)/Tau*65535);
        p.light=uint8_t(clamp(light)*255);
        p.halo=uint8_t(clamp(halo)*255);
        p.radius=uint8_t(clamp(r)*255);
        p.zone=r<0.34f?0:(r<0.60f?1:2);
    }
    map_=std::move(next); width_=width; height_=height; side_=side;
    originX_=(width-side)/2; originY_=(height-side)/2;
    phaseTicks_=0; clockStarted_=false; surging_=false; quiet_=false;
    return true;
}

void Reactor::surge(uint32_t nowMs) {
    // Let an active envelope finish rather than snapping its brightness back to zero.
    if(surging_ && uint32_t(nowMs-surgeMs_)<1800) return;
    surgeMs_=nowMs; surging_=true;
}

bool Reactor::render(uint16_t* pixels,size_t count,uint32_t nowMs) {
    if(!map_ || !pixels || count<size_t(width_)*height_) return false;
    // Integer quarter-millisecond phase avoids drift and makes the loop exact,
    // regardless of the number of frames or a millis() wraparound.
    if(clockStarted_) phaseTicks_=uint32_t((phaseTicks_+
        uint64_t(uint32_t(nowMs-previousMs_))*(quiet_?1u:4u))%24000u);
    previousMs_=nowMs; clockStarted_=true;
    const float phase=phaseTicks_/24000.0f;
    const float t=phase*Tau;
    float boost=0;
    if(surging_) {
        const float age=uint32_t(nowMs-surgeMs_)/1800.0f;
        if(age>=1) surging_=false;
        else boost=std::sin(Pi*age)*std::sin(Pi*age);
    }
    float wave[256];
    for(int i=0;i<256;++i) wave[i]=0.5f+0.5f*std::cos(i*Tau/256);
    const int travel=int(phase*256);
    const float breathe=0.92f+0.08f*std::cos(2*t);
    std::fill(pixels,pixels+size_t(width_)*height_,rgb(0.006f,0.014f,0.023f));
    for(int y=0;y<side_;++y) for(int x=0;x<side_;++x) {
        const auto& p=map_[size_t(y)*side_+x];
        const int angle=p.angle>>8;
        const float sweep=wave[(angle+(p.zone==1?-travel:travel)*2)&255];
        const float sweep2=sweep*sweep, sweep4=sweep2*sweep2;
        const float energy=sweep4*sweep4;
        const float fine=wave[(angle*10-travel*4+p.radius*2)&255];
        const float power=breathe*(p.zone==0 ? 0.96f : 0.76f+0.24f*energy)+boost*0.35f;
        const float emit=p.light/255.0f*power*(p.zone==0 ? 1.20f : 1.0f);
        const float glow=p.halo/255.0f*(0.88f+0.12f*fine+boost*0.6f);
        float r=((p.metal>>11)&31)/31.0f, g=((p.metal>>5)&63)/63.0f, b=(p.metal&31)/31.0f;
        // White center with cyan edges; preserve texture and avoid a featureless white disk.
        const float white=p.zone==0 ? (0.96f-p.radius*0.0038f+0.035f*fine) :
            ((p.radius>=89 && p.radius<=99) ? 0.72f : 0.22f+energy*0.42f);
        r+=emit*white+glow*0.08f;
        g+=emit*(0.81f+white*0.16f)+glow*0.65f;
        b+=emit+glow;
        if(p.zone==0) {
            const float rip=wave[(int(p.radius)*6-travel*8)&255];
            r+=0.025f*rip; g+=0.025f*rip;
        }
        pixels[size_t(y+originY_)*width_+x+originX_]=rgb(r,g,b);
    }
    if(height_>side_+65) {
        const auto muted=rgb(0.15f,0.32f,0.39f), bright=rgb(0.48f,0.78f,0.84f);
        text(pixels,width_,height_,20,"ARC REACTOR",bright,3);
        text(pixels,width_,height_,33,"ION / 01",muted);
        for(int x=14;x<width_-14;++x) dot(pixels,width_,height_,x,48,muted);
        text(pixels,width_,height_,height_-47,quiet_?"QUIET FIELD":"CORE ACTIVE",bright);
        text(pixels,width_,height_,height_-33,"STABLE / 100",muted);
        for(int i=0;i<25;++i) {
            const int bar=2+int(5*wave[(i*13-travel*2)&255]);
            for(int j=0;j<bar;++j) dot(pixels,width_,height_,width_/2-36+i*3,height_-17-j,
                i<21?muted:bright);
        }
    }
    return true;
}
}
