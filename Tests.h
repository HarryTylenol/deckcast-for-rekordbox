#include <cassert>
#include <cstdio>
static Item mock(NSString *s,CGFloat x,CGFloat y,CGFloat w=90,CGFloat h=22){
    return {nil,s,CGRectMake(x,y,w,h),3};
}
static void save(Canvas& c){
    auto image=CGBitmapContextCreateImage(c.ctx);
    auto dest=CGImageDestinationCreateWithURL((__bridge CFURLRef)[NSURL fileURLWithPath:@"build/preview.png"],CFSTR("public.png"),1,nullptr);
    CGImageDestinationAddImage(dest,image,nullptr);assert(CGImageDestinationFinalize(dest));
    CFRelease(dest);CGImageRelease(image);
}
// Replay the same quantized clock and irregular polling against both algorithms.
static void motionTest(double speed,int fps){
    Cursor updated;
    Lane lane;
    double next=0,oldRaw=-1,oldEdge=0,oldPrev=0,prev=0;
    double oldMin=99,oldMax=-99,min=99,max=-99,maxError=0;
    int count=0;
    for(int i=0;i<fps*30;i++){
        double frame=double(i)/fps;
        while(next<=frame){
            double t=floor(next*speed*10)/10;
            if(t!=oldRaw){oldRaw=t;oldEdge=next;}
            lane.position=updated.sample(t,next,speed*150,150);
            lane.stamp=next;lane.rate=updated.rate;
            next+=.032+.002*((count++*7)%6);
        }
        double old=oldRaw+speed*(std::min(.115,lane.stamp-oldEdge)+frame-lane.stamp);
        double current=lane.at(frame);
        if(i>=fps){
            double dx=(current-prev)*174,odx=(old-oldPrev)*174;
            oldMin=std::min(oldMin,odx);oldMax=std::max(oldMax,odx);
            min=std::min(min,dx);max=std::max(max,dx);
            maxError=std::max(maxError,std::abs(current-frame*speed));
        }
        prev=current;oldPrev=old;
    }
    fprintf(stderr,"motion %d fps %.2fx old [%.3f, %.3f] new [%.3f, %.3f] px, max phase %.1f ms\n",fps,speed,oldMin,oldMax,min,max,maxError*1000);
    assert(min>0 && max-min<.4 && maxError<.05);
}
struct RenderCheck{
    Source *src;
    Lanes lanes;
    double start=0,previous=0,peak=0,sum=0;
    int distinct=0;
    std::atomic<int> frames=0;
    static void draw(void *ctx,uint32_t,uint32_t){
        auto &r=*static_cast<RenderCheck*>(ctx);
        @autoreleasepool{
            double now=nowSec(),time=obs_get_video_frame_time()*1e-9;
            assert(fabs(time-now)<.35);
            if(!r.start)r.start=time;
            for(auto &v:r.lanes){v.position=30+(time-r.start);v.stamp=time;v.rate=1;}
            r.src->submit(@"test",r.lanes);
            r.src->tick();
            if(time>r.previous)r.distinct++;
            r.previous=time;
            double ms=1000*(nowSec()-now);
            r.sum+=ms;r.peak=std::max(r.peak,ms);r.frames++;
        }
    }
};
int main(){@autoreleasepool{
    for(double speed:{.92,1.,1.08})for(int fps:{30,60})motionTest(speed,fps);
    Cursor stall;
    stall.sample(0,0,120,120);
    stall.sample(.1,.1,120,120);
    assert(fabs(stall.sample(.3,.31,120,120)-.31)<.001);
    assert(stall.sample(5,.32,120,120)==5);
    assert(stall.sample(2,.35,120,120)==2);
    bool rem=false;
    assert(timeValue(@"−01:27.2",rem)==87.2 && rem);
    assert(timeValue(@"04:33.05",rem)==273.05&&!rem);
    assert(isnan(timeValue(@"01:62",rem)));
    assert(bpmValue(@"172,40")==172.4);
    Cursor cursor;assert(cursor.sample(2,2,130,130)==2);
    cursor.sample(2.1,2.1,130,130);assert(cursor.rate==1);
    assert(cursor.sample(2.1,2.31,130,130)==2.1&&cursor.rate==0);
    assert(cursor.sample(64,2.35,130,130)==64&&cursor.rate==0);
    std::atomic<bool> stop=false;
    DSKLibrary *lib=[DSKLibrary new];
    NSMutableArray<DSKSong*> *samples=[NSMutableArray array];
    double start=0;
    const bool useLibrary=getenv("DECKCAST_TEST_LIBRARY")!=nullptr;
    if(useLibrary){
        assert([lib load:defaultXML()]);
        start=nowSec();indexAnalysis(lib,stop);
        fprintf(stderr,"ANLZ index %zu names, %.2fs\n",lib.analysis.count,nowSec()-start);
        DSKLibrary *native=[DSKLibrary new];indexAnalysis(native,stop);
        assert(native.tracks.count>0);
        fprintf(stderr,"Without XML: %lu title and filename aliases from local ANLZ files\n",(unsigned long)native.tracks.count);
        int found=0,total=0;
        for(NSString *k in [lib.tracks.allKeys sortedArrayUsingSelector:@selector(compare:)]){
            NSArray *list=lib.tracks[k];
            for(DSKSong *t in list){
                if(![k isEqual:norm(t.title)]||![NSFileManager.defaultManager fileExistsAtPath:t.path])continue;
                total++;
                if([lib.analysis[norm(t.path.lastPathComponent)] count]!=1)continue;
                found++;
                if(t.length>95 && t.bpm>100 && t.artist.length && list.count==1 && samples.count<2){
                    auto w=loadWave(t,lib,stop);if(!w.analyzed||w.beats.empty())continue;
                    [samples addObject:t];
                }
            }
        }
        fprintf(stderr,"XML local recordings matched by unique filename: %d/%d\n",found,total);
        assert(samples.count==2);
    }else{
        for(NSString *title in @[@"Night Transit",@"Solar Drift"]){
            auto song=[DSKSong new];
            song.title=title;
            song.artist=samples.count?@"Ember Coast":@"Luma Vale";
            song.bpm=128;song.length=120;song.keyText=samples.count?@"Cm":@"Fm";
            [lib add:song alias:title];[samples addObject:song];
        }
    }
    cursor.sample(63.9,2.45,130,130);assert(cursor.rate<0);
    assert(!bindDeck(Items{mock(@"00:22",12,12)},lib).song);
    Items emptyDeck={mock(@"Not Loaded.",55,76),mock(@"-00:00",790,91,42),mock(@".0",832,91,12),mock(@"MASTER",850,100)};
    emptyDeck[0].header=true;
    assert(!bindDeck(emptyDeck,lib).song);
    Items realDeck=emptyDeck;
    realDeck[0].s=samples[0].title;
    realDeck.push_back(mock(@"00:17",855,91,42));
    realDeck.push_back(mock(@".6",897,91,12));
    realDeck.push_back(mock(@"00:10",50,185));
    auto observed=bindDeck(realDeck,lib);
    assert(observed.song==samples[0] && [observed.clockText() isEqual:@"00:17.6"]);
    // A tempo change updates the editable value, not the static track BPM.
    auto tempoLib=[DSKLibrary new];
    auto track=[DSKSong new];track.title=@"Tempo fixture";
    [tempoLib add:track alias:track.title];
    Items pitched={mock(track.title,55,76),mock(@"00:12.3",790,91),mock(@"160.00",420,91),
                   mock(@" 161.80",650,320)};
    pitched.front().header=true;
    pitched.back().liveTempo=true;
    auto deck=bindDeck(pitched,tempoLib);
    assert(deck.song==track && deck.originalBpm()==160 && deck.bpm()==161.8);
    deck.liveTempo.s=@" 168,00";
    assert(deck.bpm()==168 && deck.originalBpm()==160);
    Cursor pitchedCursor;
    pitchedCursor.sample(0,0,deck.bpm(),deck.originalBpm());
    pitchedCursor.sample(.1,.095,deck.bpm(),deck.originalBpm());
    assert(fabs(pitchedCursor.rate-1.05)<.001);
    deck.liveTempo.s=@"";
    assert(deck.bpm()==160);
    deck.tempo.s=@"160";deck.tempoFrac.s=@".9";
    assert(deck.bpm()==160.9);
    track.keyText=@"Dm";
    pitched.push_back(mock(@"Dm",500,90));
    pitched.push_back(mock(@"E",945,96,27));
    pitched.back().liveKey=true;
    pitched.push_back(mock(@"A",850,280,27)); // unrelated pad
    pitched.back().liveKey=true;
    auto shifted=bindDeck(pitched,tempoLib);
    assert([shifted.currentKey() isEqual:@"E"]);
    for(NSString *value in @[@"F#m",@"B♭m",@"12A",@"Dm"]){
        shifted.liveKey.s=value;
        assert([shifted.currentKey() isEqual:value]);
    }
    shifted.liveKey.s=@"±0";
    assert([shifted.currentKey() isEqual:@"Dm"]);
    shifted.key.s=@"";
    assert([shifted.currentKey() isEqual:track.keyText]);
    Lanes lanes;
    for(int i=0;i<2;++i){
        DSKSong *song=samples[i];
        auto w=std::make_shared<Wave>();
        if(useLibrary)*w=loadWave(song,lib,stop);
        else{
            w->duration=120;
            // Synthetic amplitudes for the public preview. No audio or library metadata.
            double period=60/song.bpm;
            for(int k=0;k<w->duration*w->hz;k++){
                double beat=k/(w->hz*period);
                double phase=beat-floor(beat);
                double kick=exp(-phase*(i?6:4));
                double hat=exp(-fmod(phase+.5,1.)*14);
                double snare=int(beat)%2?exp(-phase*9):0;
                double texture=.5+.25*sin(k*1.37)+.25*cos(k*2.51);
                double bed=.14+.12*sin(beat*2.4+i);
                double gain=i && int(beat)%8>=6?.34:1.;
                float lo=gain*std::min(1.,(bed+.86*kick+.29*hat)*(.67+.5*texture));
                float mid=lo*(.18+.34*texture+.36*hat+.12*snare);
                float hi=mid*(.16+.54*hat+.26*snare);
                w->samples.push_back({lo,mid,hi});
            }
            for(int k=0;k*period<w->duration;k++)w->beats.push_back(k*period);
        }
        assert(w->duration>90 && !w->beats.empty() && w->samples.size()>9000);
        Items items={mock(song.title,55,76),mock(song.artist,55,110),mock(i?@"00:42":@"−00:53",150,130),mock(@".4",240,130),mock(@"168",385,130),mock(@".10",475,130),mock(@"Fm",650,130),mock(@"03:50",325,106,45,12)};
        auto view=bindDeck(items,lib);assert(view.song==song);
        auto t=timeValue(view.clockText(),rem);
        assert(rem==(i==0) && fabs(t-(i?42.4:53.4))<.001);
        assert(fabs(view.bpm()-168.10)<.001);
        assert([view.currentKey() isEqual:@"Fm"]);
        lanes[i]={song,song.keyText,w,rem?w->duration-t:t,1,1,song.bpm};
        if(useLibrary){auto backup=localWave(song,stop);assert(backup.samples.size()>10000);}
    }
    Canvas c;assert(c.ctx);
    c.draw(lanes,1,8,true);save(c);
    auto previous=c.pixels;c.draw(lanes,1.07,8,true);assert(previous!=c.pixels);
    c.draw(lanes,2.3,8,true);assert(std::none_of(c.pixels.begin(),c.pixels.end(),[](auto v){return v;}));
    start=nowSec();for(int k=0;k<40;k++)@autoreleasepool{c.draw(lanes,1+k*.01,8,true);}
    fprintf(stderr,"DeckCast OK: dual mock AX, split times, tempo, reverse/seek, transparent stale frame. Drawing %.2f ms/frame\n",1000*(nowSec()-start)/40);
    assert(obs_startup("en-US",nullptr,nullptr));
    obs_video_info vi{};
    vi.graphics_module="/Applications/OBS.app/Contents/Frameworks/libobs-opengl.dylib";
    vi.fps_num=60;vi.fps_den=1;vi.base_width=vi.output_width=width;vi.base_height=vi.output_height=height;
    vi.output_format=VIDEO_FORMAT_BGRA;vi.colorspace=VIDEO_CS_709;vi.range=VIDEO_RANGE_FULL;vi.scale_type=OBS_SCALE_BILINEAR;
    assert(obs_reset_video(&vi)==OBS_VIDEO_SUCCESS);
    {
        auto settings=obs_data_create();obs_data_set_int(settings,"span",8);obs_data_set_bool(settings,"background",true);
        Source src(settings);obs_data_release(settings);
        src.stop=true;src.cv.notify_all();src.worker.join();
        src.visible=true;for(auto &v:lanes)v.stamp=nowSec();
        src.submit(@"test",lanes);obs_enter_graphics();
        src.tick();assert(src.tex);
        auto surface=gs_stagesurface_create(width,height,GS_BGRA);assert(surface);
        gs_stage_texture(surface,src.tex);
        uint8_t *data=nullptr;uint32_t stride=0;
        assert(gs_stagesurface_map(surface,&data,&stride));
        for(int y:{35,87,221,273})assert(data[stride*y+1212*4+3]>170);
        assert(data[stride*179+1212*4+3]==0);
        gs_stagesurface_unmap(surface);gs_stagesurface_destroy(surface);obs_leave_graphics();
        fprintf(stderr,"libobs texture readback OK: both lanes, transparent gap\n");
        RenderCheck r{&src,lanes};
        auto lag=obs_get_lagged_frames();
        obs_add_main_render_callback(RenderCheck::draw,&r);
        double until=nowSec()+6;
        while(r.frames<180&&nowSec()<until)std::this_thread::sleep_for(std::chrono::milliseconds(10));
        obs_remove_main_render_callback(RenderCheck::draw,&r);
        fprintf(stderr,"libobs 60fps test: %d frames, %d unique times, %.2f fps, %.2f ms avg, %.2f ms max, %u lagged\n",r.frames.load(),r.distinct,(r.distinct-1)/(r.previous-r.start),r.sum/r.frames,r.peak,obs_get_lagged_frames()-lag);
        assert(r.frames>=180 && r.distinct==r.frames && (r.distinct-1)/(r.previous-r.start)>58);
    }
    obs_shutdown();
    return 0;
}}
