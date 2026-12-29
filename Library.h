// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#import <Cocoa/Cocoa.h>
#import <AVFoundation/AVFoundation.h>
#include <algorithm>
#include <vector>
#include <cmath>
#include <atomic>
#include <thread>
#include <mutex>
#include <memory>
#include <array>
#include <chrono>
#include <string>
#include <limits>

// Same monotonic time domain as obs_get_video_frame_time().
extern "C" uint64_t os_gettime_ns(void);
static double nowSec(){return os_gettime_ns()*1e-9;}
static NSString *norm(NSString *s){
    if(!s.length)return @"";
    static NSCharacterSet *spaces=[NSCharacterSet whitespaceAndNewlineCharacterSet];
    return [[s.lowercaseString precomposedStringWithCanonicalMapping] stringByTrimmingCharactersInSet:spaces];
}
static NSString *base(NSString *s){return norm(s.lastPathComponent.stringByDeletingPathExtension);}
static NSString *defaultXML(){return [@"~/Library/Pioneer/rekordbox/rekordbox.xml" stringByExpandingTildeInPath];}
static NSString *analysisRoot(){return [@"~/Library/Pioneer/rekordbox/share/PIONEER/USBANLZ" stringByExpandingTildeInPath];}

@interface DSKSong : NSObject
@property(copy) NSString *title,*artist,*keyText,*path;
@property double bpm,length;
@end
@implementation DSKSong @end
@interface DSKLibrary : NSObject<NSXMLParserDelegate>
@property(strong) NSMutableDictionary<NSString*,NSMutableArray<DSKSong*>*> *tracks;
@property(strong) NSMutableDictionary<NSString*,NSMutableArray<NSString*>*> *analysis;
@end
@implementation DSKLibrary
- (instancetype)init {
    if((self=[super init])){_tracks=[NSMutableDictionary dictionary];_analysis=[NSMutableDictionary dictionary];}
    return self;
}
- (void)add:(DSKSong *)t alias:(NSString*)s {
    NSString *k=norm(s);if(k.length==0)return;
    NSMutableArray *list=_tracks[k];
    if(!list)_tracks[k]=list=[NSMutableArray array];
    if(list.lastObject!=t)[list addObject:t];
}
- (void)parser:(NSXMLParser *)parser didStartElement:(NSString *)element namespaceURI:(NSString *)ns qualifiedName:(NSString*)q attributes:(NSDictionary<NSString*,NSString*>*)a {
    if(![element isEqual:@"TRACK"]||!a[@"Location"])return;
    NSURL *url=[NSURL URLWithString:a[@"Location"]];
    if(!url.isFileURL || (url.host.length && ![url.host.lowercaseString isEqual:@"localhost"]))return;
    DSKSong *t=[DSKSong new];
    t.path=url.path;t.title=a[@"Name"].length?a[@"Name"]:t.path.lastPathComponent.stringByDeletingPathExtension;
    t.artist=a[@"Artist"]?:@"";t.keyText=a[@"Tonality"]?:@"";
    t.bpm=a[@"AverageBpm"].doubleValue;t.length=a[@"TotalTime"].doubleValue;
    [self add:t alias:t.title];[self add:t alias:base(t.path)];
    if(t.artist.length)[self add:t alias:[NSString stringWithFormat:@"%@ - %@",t.artist,t.title]];
}
- (BOOL)load:(NSString*)path {
    NSXMLParser *p=[[NSXMLParser alloc]initWithContentsOfURL:[NSURL fileURLWithPath:path]];
    p.shouldResolveExternalEntities=NO;p.delegate=self;
    return [p parse] && _tracks.count;
}
@end
static uint32_t be32(const uint8_t* p){
    return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];
}
static NSString *recordingName(NSString *file){
    FILE *f=fopen(file.fileSystemRepresentation,"rb");if(!f)return nil;
    uint8_t bytes[4096];size_t n=fread(bytes,1,sizeof bytes,f);fclose(f);
    if(n<28||memcmp(bytes,"PMAI",4))return nil;
    size_t x=be32(bytes+4);
    if(x+16>n||memcmp(bytes+x,"PPTH",4))return nil;
    size_t count=be32(bytes+x+12);
    if(count<4||count%2||x+16+count>n)return nil;
    NSString *p=[[NSString alloc]initWithBytes:bytes+x+16 length:count-2 encoding:NSUTF16BigEndianStringEncoding];
    return p.lastPathComponent;
}
static void indexAnalysis(DSKLibrary *lib,const std::atomic<bool>& stop){
    NSString *root=analysisRoot();
    NSMutableDictionary *names=[NSMutableDictionary dictionary];
    NSDirectoryEnumerator *walk=[NSFileManager.defaultManager enumeratorAtPath:root];
    for(NSString *rel in walk)@autoreleasepool{
        if(stop)return;
        if(![rel.lastPathComponent isEqualToString:@"ANLZ0000.DAT"])continue;
        NSString *path=[root stringByAppendingPathComponent:rel], *filename=recordingName(path), *key=norm(filename);
        if(!key.length)continue;
        names[key]=filename;
        if(!lib.analysis[key])lib.analysis[key]=[NSMutableArray array];
        [lib.analysis[key] addObject:path];
    }
    // Native-only fallback for a library with no XML export. Match only exact
    // titles, never a substring. Neither a directory nor a file path is displayed.
    NSSet *indexed=[NSSet setWithArray:lib.tracks.allKeys];
    for(NSString *k in names)@autoreleasepool{
        if(stop)return;
        if(lib.analysis[k].count!=1)continue;
        NSString *name=names[k],*stem=name.stringByDeletingPathExtension;
        NSRange sep=[stem rangeOfString:@" - "];
        DSKSong *t=[DSKSong new];t.path=name;t.keyText=@"";
        t.artist=sep.location==NSNotFound?@"":[stem substringToIndex:sep.location];
        t.title=sep.location==NSNotFound?stem:[stem substringFromIndex:NSMaxRange(sep)];
        for(NSString *alias in @[stem,t.title]){
            if(![indexed containsObject:norm(alias)])[lib add:t alias:alias];
        }
    }
}
struct Bin{float lo,mid,hi;};
struct Wave{
    double hz=150,duration=0;
    std::vector<Bin> samples;
    std::vector<double> beats;
    bool analyzed=false;
};
static NSData *readAnalysis(NSString* p){
    NSDictionary *attrs=[NSFileManager.defaultManager attributesOfItemAtPath:p error:nil];
    if(attrs.fileSize>16*1024*1024)return nil;
    return [NSData dataWithContentsOfFile:p options:NSDataReadingMappedIfSafe error:nil];
}
template<class F> static void chunks(NSData *data,F consume){
    auto b=(const uint8_t *)data.bytes;size_t n=data.length;
    if(n<12||memcmp(b,"PMAI",4))return;
    for(size_t x=be32(b+4);x+12<=n;){
        size_t h=be32(b+x+4),l=be32(b+x+8);
        if(h<12||l<h||l>n-x)return;
        consume(b+x,h,l-h);x+=l;
    }
}
static Wave fromRB(NSString *file){
    Wave w;
    chunks(readAnalysis([file.stringByDeletingPathExtension stringByAppendingPathExtension:@"EXT"]),[&](const uint8_t *p,size_t h,size_t n){
        if(memcmp(p,"PWV5",4)||h<24||be32(p+12)!=2||n%2||be32(p+16)!=n/2||n>2*150*60*180)return;
        w.samples.resize(n/2);w.duration=n/(2*w.hz);
        for(size_t i=0;i<n/2;i++){
            unsigned raw=p[h+i*2]*256+p[h+i*2+1];
            float a=((raw>>2)&31)/31.f;
            float mid=((raw>>10)&7)/7.f,hi=((raw>>13)&7)/7.f;
            w.samples[i]={a,a*(.15f+.7f*mid),a*.67f*hi};
        }
        w.analyzed=true;
    });
    chunks(readAnalysis(file),[&](const uint8_t *p,size_t h,size_t n){
        if(memcmp(p,"PQTZ",4)||n%8)return;
        for(size_t i=0;i<n;i+=8){
            double t=be32(p+h+i+4)*.001;
            if(t>w.duration || (!w.beats.empty()&&t<=w.beats.back()))return;
            w.beats.push_back(t);
        }
    });
    return w;
}
// Fallback for renamed files or tracks with no color analysis. Read in chunks, never play audio.
static Wave localWave(DSKSong *t,const std::atomic<bool>& stop){
    Wave w;
    if(!t.path.isAbsolutePath)return w;
    NSURL *url=[NSURL fileURLWithPath:t.path];
    if(![@[@"wav",@"mp3",@"aiff",@"aif",@"m4a",@"flac",@"aac",@"alac"] containsObject:url.pathExtension.lowercaseString])return w;
    AVAudioFile *f=[[AVAudioFile alloc]initForReading:url commonFormat:AVAudioPCMFormatFloat32 interleaved:NO error:nil];
    double sr=f.processingFormat.sampleRate;
    if(!f||sr<8000||f.length<1||f.length/sr>10800||!f.processingFormat.channelCount)return w;
    w.duration=f.length/sr;w.samples.resize(size_t(ceil(w.duration*w.hz))+1);
    AVAudioPCMBuffer *pcm=[[AVAudioPCMBuffer alloc]initWithPCMFormat:f.processingFormat frameCapacity:16384];
    float low=0,high=0,al=1-exp(-2*M_PI*190/sr),ah=1-exp(-2*M_PI*3600/sr);
    size_t at=0;
    while(!stop && [f readIntoBuffer:pcm error:nil] && pcm.frameLength){
        auto a=pcm.floatChannelData[0];auto b=pcm.floatChannelData[f.processingFormat.channelCount>1?1:0];
        for(unsigned j=0;j<pcm.frameLength;j++,at++){
            size_t i=size_t(at*w.hz/sr);if(i>=w.samples.size())break;
            float v=(a[j]+b[j])*.5f;low+=al*(v-low);high+=ah*(v-high);
            auto &bin=w.samples[i];
            bin.lo=std::max(bin.lo,fabsf(low));bin.mid=std::max(bin.mid,fabsf(high-low));bin.hi=std::max(bin.hi,fabsf(v-high));
        }
    }
    if(stop||!at)return {};
    for(auto &bin:w.samples){
        float a=std::min(1.f,std::max({bin.lo,bin.mid,bin.hi})*.86f);
        bin={a,std::min(.9f*a,bin.mid*.87f),std::min(.65f*a,bin.hi*1.2f)};
    }
    return w;
}
static Wave loadWave(DSKSong *t,DSKLibrary *lib,const std::atomic<bool>& stop){
    auto files=lib.analysis[norm(t.path.lastPathComponent)];
    // Stale duplicate DAT files may not have a corresponding EXT.
    Wave candidate;
    for(NSString *file in files){
        if(stop)return {};
        Wave w=fromRB(file);
        if(w.samples.empty() || (t.length>0 && fabs(t.length-w.duration)>=1.6))continue;
        if(!candidate.samples.empty())return localWave(t,stop);
        candidate=std::move(w);
    }
    if(!candidate.samples.empty())return candidate;
    return localWave(t,stop);
}
