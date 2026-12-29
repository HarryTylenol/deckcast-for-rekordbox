// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "Library.h"
#import <ApplicationServices/ApplicationServices.h>

// This is a read-only, process-scoped AX client. No simulated input, screen pixels or clipboard.
static id attr(id obj,CFStringRef key){
    if(!obj)return nil;
    CFTypeRef value=nullptr;
    if(AXUIElementCopyAttributeValue((__bridge AXUIElementRef)obj,key,&value)!=kAXErrorSuccess)return nil;
    return CFBridgingRelease(value);
}
static NSString *stringValue(id v){
    if([v isKindOfClass:NSString.class])return v;
    if([v isKindOfClass:NSAttributedString.class])return [v string];
    return @"";
}
static const void *keys[]={kAXRoleAttribute,kAXPositionAttribute,kAXSizeAttribute,kAXValueAttribute,kAXTitleAttribute,kAXDescriptionAttribute,kAXChildrenAttribute};
struct Item{
    __strong id ref;
    __strong NSString *s;
    CGRect rect;
    int field;
    bool header=false,liveTempo=false,liveKey=false;
    NSString *refresh()const{
        if(!ref)return s;
        return stringValue(attr(ref,(CFStringRef)keys[field]));
    }
};
using Items=std::vector<Item>;
static bool isDeckKey(NSString *value){
    if(!value.length || value.length>4)return false;
    static NSRegularExpression *kp=[NSRegularExpression regularExpressionWithPattern:@"^(?:[A-G][#♯♭b]?m?|(?:[1-9]|1[012])[AB])$" options:0 error:nil];
    return [kp numberOfMatchesInString:value options:0 range:NSMakeRange(0,value.length)]==1;
}
static double bpmValue(NSString *s);
static bool readTree(id element,CGRect &window,Items out[2],int depth,int &limit,double deadline){
    if(!element||depth>28||--limit<0||nowSec()>deadline)return false;
    static NSArray *attrs=@[(__bridge NSString*)kAXRoleAttribute,(__bridge NSString*)kAXPositionAttribute,(__bridge NSString*)kAXSizeAttribute,(__bridge NSString*)kAXValueAttribute,(__bridge NSString*)kAXTitleAttribute,(__bridge NSString*)kAXDescriptionAttribute,(__bridge NSString*)kAXChildrenAttribute];
    CFArrayRef raw=nullptr;
    if(AXUIElementCopyMultipleAttributeValues((__bridge AXUIElementRef)element,(__bridge CFArrayRef)attrs,0,&raw)!=kAXErrorSuccess)return false;
    NSArray *v=CFBridgingRelease(raw);if(v.count!=7)return false;
    NSString *role=stringValue(v[0]);
    // Library rows are not deck labels. Excluding them also bounds IPC cost independently of collection size.
    static NSSet *ignored=[NSSet setWithArray:@[@"AXTable",@"AXOutline",@"AXRow",@"AXCell",@"AXMenuBar",@"AXMenu",@"AXList",@"AXScrollBar",@"AXToolbar"]];
    if([ignored containsObject:role])return true;
    CGRect r=CGRectZero;
    if(CFGetTypeID((__bridge CFTypeRef)v[1])==AXValueGetTypeID())AXValueGetValue((__bridge AXValueRef)v[1],kAXValueTypeCGPoint,&r.origin);
    if(CFGetTypeID((__bridge CFTypeRef)v[2])==AXValueGetTypeID())AXValueGetValue((__bridge AXValueRef)v[2],kAXValueTypeCGSize,&r.size);
    if(!depth){window=r;if(r.size.width<420||r.size.height<240)return false;}
    if(!CGRectIsEmpty(r)){
        if(!CGRectIntersectsRect(window,r)||CGRectGetMinY(r)>window.origin.y+.78*window.size.height)return true;
        int side=CGRectGetMidX(r)<CGRectGetMidX(window)?0:1;
        // Current Key is a button next to the deck clock. Its AXTitle changes
        // with Key Shift and Key Sync, while the static label stays original.
        if([role isEqual:@"AXButton"] && isDeckKey(stringValue(v[4])))
            out[side].push_back({element,stringValue(v[4]),r,4,false,false,true});
        // rekordbox 7 exposes the pitch-adjusted BPM as an editable AX value
        // below the header. Keep it separate from title, clock and key candidates.
        if([role isEqual:@"AXTextArea"] || [role isEqual:@"AXTextField"]){
            NSString *value=stringValue(v[3]);
            if(r.size.height<130 && r.size.width<window.size.width*.25 && bpmValue(value)>0){
                NSString *help=stringValue(attr(element,kAXHelpAttribute));
                if([help localizedCaseInsensitiveContainsString:@"BPM"])
                    out[side].push_back({element,value,r,3,false,true});
            }
            return true;
        }
        // In rekordbox 7 each track title is the text immediately before
        // its artwork. MASTER, pad letters and deck numbers can be song names too.
        if([role isEqual:@"AXImage"] && !out[side].empty()){
            auto &prev=out[side].back();
            if(fabs(CGRectGetMidY(prev.rect)-CGRectGetMidY(r))<45)prev.header=true;
        }
        if([role isEqual:@"AXStaticText"] && r.size.width<=window.size.width*.55 && r.size.height<130){
            for(int k=3;k<=5;k++){
                NSString *s=stringValue(v[k]);
                if(s.length>0 && s.length<380){out[side].push_back({element,s,r,k});break;}
            }
        }
    }
    if([v[6] isKindOfClass:NSArray.class])for(id child in v[6]){
        if(limit<0||nowSec()>deadline)break;
        readTree(child,window,out,depth+1,limit,deadline);
    }
    return limit>=0&&nowSec()<=deadline;
}

static NSString *clean(NSString *text){
    NSString *s=[[text stringByReplacingOccurrencesOfString:@"−" withString:@"-"]stringByReplacingOccurrencesOfString:@"：" withString:@":"];
    return [[s stringByReplacingOccurrencesOfString:@"," withString:@"."] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
}
static double timeValue(NSString *value,bool &remaining){
    static NSRegularExpression *pat=[NSRegularExpression regularExpressionWithPattern:@"^([-+]?)([0-9]{1,3}):([0-5][0-9])(?:[.:]([0-9]{1,3}))?$" options:0 error:nil];
    NSString *s=clean(value);NSTextCheckingResult *m=[pat firstMatchInString:s options:0 range:NSMakeRange(0,s.length)];
    if(!m)return NAN;
    remaining=[s hasPrefix:@"-"];
    auto fn=[&](int i){return [s substringWithRange:[m rangeAtIndex:i]].doubleValue;};
    NSRange f=[m rangeAtIndex:4];
    return fn(2)*60+fn(3)+(f.location==NSNotFound?0:fn(4)*pow(.1,f.length));
}
static double bpmValue(NSString *s){
    NSString *v=[clean(s).uppercaseString stringByReplacingOccurrencesOfString:@"BPM" withString:@""];
    NSScanner *scan=[NSScanner scannerWithString:v];double n;
    return [scan scanDouble:&n]&&scan.isAtEnd&&n>=35&&n<=350?n:0;
}
struct Fields{
    DSKSong *song=nil;
    Item title={},clock={},frac={},tempo={},key={},tempoFrac={},liveTempo={},liveKey={};
    NSString *currentKey()const{
        NSString *value=clean(liveKey.refresh());
        if(isDeckKey(value))return value;
        value=clean(key.refresh());
        return isDeckKey(value)?value:song.keyText;
    }
    NSString *clockText()const{
        NSString *t=clean(clock.refresh());
        if(frac.s.length && [t rangeOfString:@"."].location==NSNotFound){
            NSString *f=clean(frac.refresh());
            // Seconds and tenths are separate AX elements. Avoid reading
            // 12.9 -> 12.0 at the instant of a seconds rollover.
            if(f.length && ([f isEqual:@".0"] || [f isEqual:@".9"])){
                NSString *check=clean(clock.refresh());
                if(check.length && ![check isEqual:t]){ t=check;f=clean(frac.refresh()); }
            }
            if([f hasPrefix:@"."])t=[t stringByAppendingString:f];
        }
        return t;
    }
    double headerBpm()const{
        NSString *t=clean(tempo.refresh());
        if(tempoFrac.s.length && ![t containsString:@"."]){
            NSString *f=clean(tempoFrac.refresh());
            if([f hasPrefix:@"."])t=[t stringByAppendingString:f];
        }
        return bpmValue(t);
    }
    double originalBpm()const{
        return song.bpm>0?song.bpm:headerBpm();
    }
    double bpm()const{
        double live=bpmValue(liveTempo.refresh());
        if(live>0)return live;
        double header=headerBpm();
        return header>0?header:song.bpm;
    }
};
static DSKSong *match(DSKLibrary *lib,const Item& i,const Items& items){
    NSArray<DSKSong*> *options=lib.tracks[norm(i.s)];
    if(!options.count)return nil;
    // Do not interpret tempo or key labels as numeric song titles.
    if(bpmValue(i.s) && ([i.s containsString:@"."]||[i.s containsString:@"BPM"]))return nil;
    if(options.count==1)return options.firstObject;
    DSKSong *best=nil;int score=-1;
    for(DSKSong *t in options){
        int v=0;
        for(auto &j:items)if(t.artist.length&&[norm(t.artist)isEqual:norm(j.s)]){v+=5;break;}
        if([NSFileManager.defaultManager fileExistsAtPath:t.path])v+=2;
        if(v>score){best=t;score=v;}
        else if(v==score&&![best.path isEqual:t.path])best=nil;
    }
    return best;
}
static Item fractional(const Item& main,const Items& arr){
    if(!main.s || [main.s containsString:@"."])return {};
    for(auto &j:arr){
        NSString *s=clean(j.s);
        if(s.length<2||s.length>4||![s hasPrefix:@"."])continue;
        double gap=CGRectGetMinX(j.rect)-CGRectGetMaxX(main.rect);
        if(gap>=-8 && gap<22 && fabs(CGRectGetMidY(main.rect)-CGRectGetMidY(j.rect))<14)return j;
    }
    return {};
}
static Fields bindDeck(const Items& arr,DSKLibrary *lib){
    Fields result;
    double best=-1e6;
    bool anchored=std::any_of(arr.begin(),arr.end(),[](const Item& i){return i.header;});
    for(auto &c:arr){
        bool neg=false;double t=timeValue(c.s,neg);if(!std::isfinite(t))continue;
        Item frac=fractional(c,arr);
        if(!frac.s && ![clean(c.s) containsString:@"."])continue;
        for(auto &j:arr){
            if(j.liveTempo || j.liveKey || (anchored&&!j.header))continue;
            if(!anchored && (j.rect.size.width<50 || j.s.length<2 || [norm(j.s) isEqual:@"not loaded."]))continue;
            if(&j==&c || CGRectGetMinX(j.rect)>=CGRectGetMinX(c.rect))continue;
            DSKSong *song=match(lib,j,arr);if(!song)continue;
            if(song.length>0&&t>song.length+6)continue;
            double dy=CGRectGetMidY(c.rect)-CGRectGetMidY(j.rect);
            if(dy< -15||dy>65)continue;
            double score=(neg?210:0)+(([clean(c.s) containsString:@"."]||frac.s)?160:0)
                +std::min(30.,c.rect.size.height)*3+std::min(25.,j.rect.size.height)-.22*fabs(dy)
                -.018*fabs(CGRectGetMidX(c.rect)-CGRectGetMidX(j.rect));
            if(score>best){
                best=score;result.song=song;result.title=j;result.clock=c;result.frac=frac;
            }
        }
    }
    if(!result.song)return result;
    // The second clock on this layout counts up. Prefer it to subtracting
    // time remaining from a possibly rounded file duration.
    if([clean(result.clock.s) hasPrefix:@"-"]){
        for(auto &other:arr){
            bool rem=false;
            if(!std::isfinite(timeValue(other.s,rem)) || rem ||
               CGRectGetMidX(other.rect)<=CGRectGetMidX(result.clock.rect) ||
               fabs(CGRectGetMidY(other.rect)-CGRectGetMidY(result.clock.rect))>5)continue;
            Item frac=fractional(other,arr);
            if(!frac.s)continue;
            result.clock=other;result.frac=frac;break;
        }
    }
    best=-1e6;double keyScore=-1e6;
    for(auto &j:arr){
        if(j.liveTempo){
            if(!result.liveTempo.s || fabs(CGRectGetMidY(j.rect)-CGRectGetMidY(result.clock.rect))<
                fabs(CGRectGetMidY(result.liveTempo.rect)-CGRectGetMidY(result.clock.rect)))result.liveTempo=j;
            continue;
        }
        double dist=fabs(CGRectGetMidY(j.rect)-CGRectGetMidY(result.clock.rect));
        if(dist>45 || CGRectEqualToRect(j.rect,result.title.rect))continue;
        if(j.liveKey){
            double dx=CGRectGetMinX(j.rect)-CGRectGetMinX(result.clock.rect);
            if(dist<=24 && dx>=0 && dx<360 &&
               (!result.liveKey.s || dx<CGRectGetMinX(result.liveKey.rect)-CGRectGetMinX(result.clock.rect)))
                result.liveKey=j;
            continue;
        }
        if(isDeckKey(j.s) && (j.s.length>1 || [j.s isEqual:result.song.keyText])){
            double v=([j.s isEqual:result.song.keyText]?100:0)+(j.s.length>1?50:0)-dist*.1+j.rect.size.height;
            if(v>keyScore){keyScore=v;result.key=j;}
        }
        double bpm=bpmValue(j.s);if(!bpm)continue;
        double score=j.rect.size.height-dist*.22+(([j.s containsString:@"."]||[j.s containsString:@"BPM"])?36:0);
        if(result.song.bpm>0)score-=fabs(result.song.bpm-bpm)*.3;
        if(score>best){best=score;result.tempo=j;result.tempoFrac=fractional(j,arr);}
    }
    return result;
}
// Track the phase of the 10 Hz readout without snapping to each new
// display tick. All times below are seconds on the OBS monotonic clock.
struct Cursor{
    double raw=NAN,changed=0,rate=0,phase=0,last=0;
    double sample(double t,double sec,double bpm,double original){
        double speed=bpm>0&&original>0?std::clamp(bpm/original,.25,3.):1.;
        double dt=sec-last,age=sec-changed;
        last=sec;
        if(!std::isfinite(raw)||dt<0||dt>.45){
            changed=sec;rate=0;return phase=raw=t;
        }
        phase+=dt*rate;
        if(fabs(t-raw)<.0005){
            // Freeze only once; repeated samples must not restart the clock.
            if(rate && age>.1/std::abs(rate)+.075){rate=0;phase=raw;}
            return phase;
        }
        double step=t-raw;
        raw=t;changed=sec;
        double sign=std::copysign(1.,step);
        double error=t-phase;
        if(fabs(error)>.19 || (!rate && fabs(step)>.15)){
            // Seek, cue or loop wrap. Wait for the next tick to detect motion.
            rate=0;return phase=t;
        }
        if(rate==0 || rate*step<0){
            rate=sign*speed;
            return phase=t;
        }
        // An observed tick landed between two polls. Steer the slope only,
        // never the position, with a jitter dead band and limited correction.
        error+=sign*.5*std::min(dt,.05)*speed;
        double correction=std::copysign(std::max(0.,fabs(error)-.008),error);
        double target=sign*speed+std::clamp(correction*1.8,-.06,.06);
        rate+=std::clamp(age/.26,.15,1.)*(target-rate);
        return phase;
    }
};
