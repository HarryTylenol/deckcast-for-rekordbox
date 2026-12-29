// SPDX-License-Identifier: GPL-2.0-or-later
#include <obs-module.h>
#include "Painter.h"
#include <condition_variable>
OBS_DECLARE_MODULE()
MODULE_EXPORT const char *obs_module_name(void){return "DeckCast for rekordbox";}
MODULE_EXPORT const char *obs_module_description(void){return "Two live rekordbox decks • local waveform data • no window capture";}
static const char *sourceName(void*){return "DeckCast for rekordbox · Decks 1 + 2";}
using Lanes=std::array<Lane,2>;
struct Source{
    std::atomic<bool> stop=false,visible=false,background=true;
    std::atomic<int> span=8;
    std::mutex lock;
    std::condition_variable cv;
    Lanes frame;
    NSString *status=@"OBS 미리보기에서 소스를 표시하세요.";
    NSString *xml=nil;
    std::atomic<int> generation=0;
    std::thread worker;
    Canvas canvas;
    gs_texture_t *tex=nullptr;
    bool repaint=true;
    uint64_t lastFrame=0;
    void update(obs_data_t *settings){
        NSString *s=[NSString stringWithUTF8String:obs_data_get_string(settings,"xml")];
        if(!s.length)s=defaultXML();
        int seconds=std::clamp((int)obs_data_get_int(settings,"span"),4,16);
        background=obs_data_get_bool(settings,"background");span=seconds;
        std::lock_guard<std::mutex> guard(lock);
        if(![s isEqual:xml]){xml=s;generation++;frame={};}
        cv.notify_all();
    }
    Source(obs_data_t *settings){
        update(settings);
        worker=std::thread([this]{
            pthread_set_qos_class_self_np(QOS_CLASS_UTILITY,0);
            @autoreleasepool{run();}
        });
    }
    ~Source(){
        stop=true;cv.notify_all();if(worker.joinable())worker.join();
        if(tex){obs_enter_graphics();gs_texture_destroy(tex);obs_leave_graphics();}
    }
    void submit(NSString *value,const Lanes& next={}){
        std::lock_guard<std::mutex> guard(lock);status=value;frame=next;
    }
    void wait(int ms){
        std::unique_lock<std::mutex> guard(lock);
        if(!stop)cv.wait_for(guard,std::chrono::milliseconds(ms));
    }
    void run(){
        int current=-1;DSKLibrary *lib=nil;
        id app=nil;pid_t pid=0;
        Fields fields[2];Cursor clocks[2];
        Lanes lanes;
        double refresh=0,check=0;
        while(!stop)@autoreleasepool{
            @try{
                if(!visible){
                    submit(@"소스가 숨겨져 있습니다.");app=nil;pid=0;refresh=check=0;lanes={};
                    fields[0]=fields[1]=Fields{};wait(600);continue;
                }
                if(!AXIsProcessTrusted()){
                    submit(@"시스템 설정 → 개인정보 보호 및 보안 → 손쉬운 사용에서 OBS를 허용하세요.");
                    wait(1200);continue;
                }
                if(current!=generation){
                    submit(@"라이브러리를 읽는 중입니다.");
                    NSString *p;
                    {std::lock_guard<std::mutex> guard(lock);current=generation;p=xml;}
                    lib=[DSKLibrary new];
                    if(p.length && [NSFileManager.defaultManager fileExistsAtPath:p] && ![lib load:p])
                        lib=[DSKLibrary new];
                    indexAnalysis(lib,stop);lanes={};refresh=0;
                    if(!lib.tracks.count){
                        submit(@"rekordbox에서 내보낸 컬렉션 XML을 선택하세요.");current=-1;wait(3000);continue;
                    }
                }
                if(!app||nowSec()>=check){
                    auto rb=[NSRunningApplication runningApplicationsWithBundleIdentifier:@"com.pioneerdj.rekordboxdj"].firstObject;
                    check=nowSec()+1;
                    if(!rb||rb.terminated){
                        app=nil;pid=0;refresh=0;lanes={};
                        fields[0]=fields[1]=Fields{};
                        submit(@"rekordbox 실행 대기 중");wait(900);continue;
                    }
                    if(pid!=rb.processIdentifier){
                        pid=rb.processIdentifier;app=CFBridgingRelease(AXUIElementCreateApplication(pid));
                        AXUIElementSetMessagingTimeout((__bridge AXUIElementRef)app,.09);
                        refresh=0;lanes={};
                    }
                }
                if(nowSec()>=refresh){
                    id win=attr(app,kAXMainWindowAttribute);
                    Items labels[2];CGRect window=CGRectZero;int budget=1900;
                    if(!win||!readTree(win,window,labels,0,budget,nowSec()+.65)){
                        submit(@"rekordbox 메인 창을 읽을 수 없습니다. PERFORMANCE 창을 확인하세요.");wait(700);continue;
                    }
                    for(int i=0;i<2;i++)fields[i]=bindDeck(labels[i],lib);
                    refresh=nowSec()+((fields[0].song&&fields[1].song)?3.:1.25);
                }
                int ready=0,hits=0;
                for(int i=0;i<2&&!stop;++i){
                    auto &f=fields[i];auto &v=lanes[i];
                    if(!f.song){v={};continue;}
                    if(![norm(f.title.refresh()) isEqual:norm(f.title.s)]){v={};refresh=0;continue;}
                    if(v.song!=f.song){
                        v={};clocks[i]={};submit(@"파형을 준비하고 있습니다.",lanes);
                        v.song=f.song;v.wave=std::make_shared<Wave>(loadWave(f.song,lib,stop));
                    }
                    hits++;
                    if(!v.wave||v.wave->samples.empty())continue;
                    bool remaining=false;
                    double before=nowSec();
                    double t=timeValue(f.clockText(),remaining);
                    double acquired=(before+nowSec())*.5;
                    if(!std::isfinite(t)){refresh=0;v={};continue;}
                    double position=remaining?v.wave->duration-t:t;
                    if(position< -2||position>v.wave->duration+2){v={};refresh=0;continue;}
                    v.bpm=f.bpm();v.keyText=f.key.refresh();if(!v.keyText.length)v.keyText=f.song.keyText;
                    v.stamp=acquired;
                    v.position=clocks[i].sample(position,v.stamp,v.bpm,v.song.bpm);v.rate=clocks[i].rate;
                    ready++;
                }
                if(visible && current==generation){
                    NSString *msg=ready?[NSString stringWithFormat:@"덱 %d개 연결됨 · 곡과 파형을 찾았습니다.",ready]:
                      hits?@"분석 데이터 또는 XML의 로컬 파일 경로를 확인하세요.":@"PERFORMANCE → 2Deck Horizontal에서 분석된 곡을 로드하세요.";
                    submit(msg,lanes);
                }
                wait(ready?32:250);
            }@catch(NSException *e){
                submit(@"입력 정보를 읽지 못했습니다. 다시 연결합니다.");app=nil;pid=0;lanes={};refresh=0;wait(1200);
            }
        }
    }
    void tick(){
        if(!canvas.ctx||!visible)return;
        const uint64_t pts=obs_get_video_frame_time();
        // Preview and Program can request the same source in a single frame.
        if(pts && pts==lastFrame && tex)return;
        lastFrame=pts;
        Lanes v;{std::lock_guard<std::mutex> guard(lock);v=frame;}
        double sec=pts?pts*1e-9:nowSec(),ts=std::max(v[0].stamp,v[1].stamp);
        bool live=ts>0&&sec-ts<1;
        if(!live&&!repaint)return;
        canvas.draw(v,sec,span,background);
        if(!tex)tex=gs_texture_create(width,height,GS_BGRA,1,nullptr,GS_DYNAMIC);
        if(tex)gs_texture_set_image(tex,canvas.pixels.data(),width*4,false);
        repaint=live;
    }
};
static obs_properties_t *properties(void *ptr){
    @autoreleasepool{
        auto p=obs_properties_create();
        NSString *state=@"설정 창을 다시 열면 연결 상태가 갱신됩니다.";
        if(ptr){auto &s=*(Source*)ptr;std::lock_guard<std::mutex> guard(s.lock);state=s.status;}
        obs_properties_add_text(p,"state",state.UTF8String,OBS_TEXT_INFO);
        obs_properties_add_path(p,"xml","rekordbox 컬렉션 XML",OBS_PATH_FILE,"rekordbox XML (*.xml)",nullptr);
        obs_properties_add_int_slider(p,"span","파형 범위 (초)",4,16,1);
        obs_properties_add_bool(p,"background","반투명 배경");
        obs_properties_add_button2(p,"reload","라이브러리 다시 읽기",[](obs_properties_t*,obs_property_t*,void *ptr){
            if(ptr){auto &s=*(Source*)ptr;s.generation++;s.cv.notify_all();}return true;
        },ptr);
        return p;
    }
}
MODULE_EXPORT bool obs_module_load(void){
    static obs_source_info info={};
    // Preserve the source ID for existing OBS scenes.
    info.id="deckscope_rb_dual";info.type=OBS_SOURCE_TYPE_INPUT;info.output_flags=OBS_SOURCE_VIDEO;
    info.get_name=sourceName;
    info.get_defaults=[](obs_data_t *d){@autoreleasepool{
        obs_data_set_default_string(d,"xml",defaultXML().UTF8String);
        obs_data_set_default_int(d,"span",8);obs_data_set_default_bool(d,"background",true);
    }};
    info.get_properties=properties;
    info.create=[](obs_data_t *d,obs_source_t*)->void*{@autoreleasepool{return new Source(d);}};
    info.destroy=[](void *p){@autoreleasepool{delete (Source*)p;}};
    info.update=[](void *p,obs_data_t *d){@autoreleasepool{((Source*)p)->update(d);}};
    info.get_width=[](void*){return width;};info.get_height=[](void*){return height;};
    info.show=[](void *p){auto s=(Source*)p;s->visible=true;s->cv.notify_all();};
    info.hide=[](void *p){auto s=(Source*)p;s->visible=false;s->cv.notify_all();};
    info.video_render=[](void *p,gs_effect_t*){@autoreleasepool{
        auto &s=*(Source*)p;s.tick();if(s.tex && s.visible)obs_source_draw(s.tex,0,0,width,height,false);
    }};
    obs_register_source(&info);return true;
}
#ifdef TEST_DECKCAST
#include "Tests.h"
#endif
