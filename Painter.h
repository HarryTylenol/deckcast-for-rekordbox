// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "Reader.h"
#import <CoreText/CoreText.h>
static constexpr unsigned width=1920,height=360;
struct Lane{
    DSKSong *song=nil;
    NSString *keyText=nil;
    std::shared_ptr<const Wave> wave;
    double position=0,stamp=0,rate=0,bpm=0;
    double at(double frameTime)const{
        // A worker update may arrive a few ms after this frame was scheduled.
        return position+rate*std::clamp(frameTime-stamp,-.06,.22);
    }
};
static NSString *formatTime(double sec){
    int t=(int)ceil(std::clamp(sec,0.,99999.));
    return [NSString stringWithFormat:@"−%02d:%02d",t/60,t%60];
}
struct Canvas{
    CGContextRef ctx;
    std::vector<uint8_t> pixels;
    Canvas():pixels(width*height*4){
        auto space=CGColorSpaceCreateDeviceRGB();
        ctx=CGBitmapContextCreate(pixels.data(),width,height,8,width*4,space,kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Little);
        CGColorSpaceRelease(space);
        if(ctx){CGContextTranslateCTM(ctx,0,height);CGContextScaleCTM(ctx,1,-1);}
    }
    ~Canvas(){if(ctx)CGContextRelease(ctx);}
    void color(int rgb,float alpha=1){
        CGContextSetRGBFillColor(ctx,((rgb>>16)&255)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.,alpha);
    }
    void bar(double x,double y,double w,double h){
        CGContextFillRect(ctx,CGRectMake(x,y,w,h));
    }
    void label(NSString *s,double x,double y,double size,int ink,bool bold,double limit){
        if(!s.length)return;
        CGContextSaveGState(ctx);CGContextTranslateCTM(ctx,x,y);CGContextScaleCTM(ctx,1,-1);
        CGContextSetTextMatrix(ctx,CGAffineTransformIdentity);CGContextSetTextPosition(ctx,0,0);
        CTFontRef font=CTFontCreateWithName(bold?CFSTR("HelveticaNeue-Bold"):CFSTR("HelveticaNeue"),size,nullptr);
        NSDictionary *attrs=@{(__bridge NSString*)kCTFontAttributeName:(__bridge id)font,(__bridge NSString*)kCTForegroundColorFromContextAttributeName:@YES};
        auto make=[&](NSString *text){return CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)[[NSAttributedString alloc]initWithString:text attributes:attrs]);};
        CTLineRef line=make(s);color(ink);
        if(CTLineGetTypographicBounds(line,nullptr,nullptr,nullptr)>limit){
            CTLineRef token=make(@"…"),trim=CTLineCreateTruncatedLine(line,limit,kCTLineTruncationEnd,token);
            if(trim){CTLineDraw(trim,ctx);CFRelease(trim);}CFRelease(token);
        }else CTLineDraw(line,ctx);
        CFRelease(line);CFRelease(font);CGContextRestoreGState(ctx);
    }
    void lane(const Lane& v,int index,double sec,double span,bool bg){
        if(!v.song||sec-v.stamp>1.0||!v.wave||v.wave->samples.empty())return;
        const Wave &w=*v.wave;
        double p=std::clamp(v.at(sec),0.,w.duration);
        constexpr int white=0xf6faff, muted=0xb6c7d8;
        int accent=index?0xffab53:0x5ad8ff;
        CGContextSaveGState(ctx);CGContextTranslateCTM(ctx,0,index*186);
        if(bg){
            auto path=CGPathCreateWithRoundedRect(CGRectMake(0,0,width,174),14,14,nullptr);
            color(0x060d1a,.84);CGContextAddPath(ctx,path);CGContextFillPath(ctx);CGPathRelease(path);
        }
        color(accent);bar(18,19,5,51);
        label(index?@"DECK  2":@"DECK  1",36,37,21,accent,true,130);
        label(formatTime(w.duration-p),382,37,23,white,false,103);
        label(v.song.title,35,77,31,white,true,444);
        label(v.song.artist,36,110,23,muted,false,440);
        label(v.bpm>0?[NSString stringWithFormat:@"%.2f",v.bpm]:@"—",35,154,28,white,true,100);
        label(@"BPM",139,153,16,muted,true,50);
        label(@"KEY",204,153,16,muted,true,44);
        label(v.keyText.length?v.keyText:@"—",249,154,25,accent,true,90);
        color(muted,.34);bar(350,145,125,4);bar(498,15,1,144);color(accent);bar(350,145,125*p/w.duration,4);
        constexpr double left=516,right=1908,cx=(left+right)*.5;
        double zoom=(right-left)/span;
        CGContextClipToRect(ctx,CGRectMake(left,0,right-left,174));
        color(0xb8ccdf,.38);bar(left,87,right-left,1);
        auto it=std::lower_bound(w.beats.begin(),w.beats.end(),p-span*.5);
        for(;it!=w.beats.end()&&*it<=p+span*.5;++it){
            double x=round(cx+(*it-p)*zoom);
            color(muted,.18);bar(x,21,1,132);color(white,.7);bar(x,8,1,11);bar(x,155,1,11);
        }
        // Rasterize the three nested amplitudes in one pass. Thousands of individual
        // CoreGraphics paths on the OBS graphics thread are expensive at 60 fps.
        CGContextFlush(ctx);
        uint32_t *row=reinterpret_cast<uint32_t *>(pixels.data())+(index*186+87)*width;
        for(int x=left;x<right;x++){
            double j=(p+(x+.5-cx)/zoom)*w.hz;
            if(j<0||j>=w.samples.size())continue;
            size_t k=size_t(j);
            auto a=w.samples[k],b=w.samples[std::min(k+1,w.samples.size()-1)];
            float f=float(j-k);
            int lo=int(68*(a.lo+f*(b.lo-a.lo))+.5);
            int mid=int(68*(a.mid+f*(b.mid-a.mid))+.5);
            int hi=int(68*(a.hi+f*(b.hi-a.hi))+.5);
            for(int y=0;y<lo;y++){
                uint32_t pixel=y<hi?0xfffff0cd:(y<mid?0xffff962e:0xff247dff);
                row[x+y*int(width)]=row[x-(y+1)*int(width)]=pixel;
            }
        }
        if(bg){color(0x01040a,.19);bar(left,20,cx-left,134);}
        color(0,.6);bar(cx-3,0,6,174);color(white);bar(cx-2,0,2,174);color(0xff405b);bar(cx,0,2,174);
        CGContextRestoreGState(ctx);
    }
    void draw(const std::array<Lane,2>& lanes,double sec,double span,bool bg){
        CGContextClearRect(ctx,CGRectMake(0,0,width,height));
        for(int i=0;i<2;i++)lane(lanes[i],i,sec,span,bg);
    }
};
