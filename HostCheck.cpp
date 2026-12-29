#include <obs.h>
#include <cstdio>
#include <cassert>
#include <string>
int main(int argc,char **argv){
    assert(argc==2 || argc==3);
    std::string locale=argc==3?argv[2]:"en-US";
    assert(obs_startup(locale.c_str(),nullptr,nullptr));
    obs_video_info vi{};
    vi.graphics_module="/Applications/OBS.app/Contents/Frameworks/libobs-opengl.dylib";
    vi.fps_num=60;vi.fps_den=1;
    vi.base_width=vi.output_width=1920;vi.base_height=vi.output_height=360;
    vi.output_format=VIDEO_FORMAT_BGRA;vi.colorspace=VIDEO_CS_709;vi.range=VIDEO_RANGE_FULL;
    vi.scale_type=OBS_SCALE_BILINEAR;
    assert(obs_reset_video(&vi)==OBS_VIDEO_SUCCESS);
    obs_module_t *m=nullptr;
    std::string folder(argv[1]);
    int rc=obs_open_module(&m,(folder+"/Contents/MacOS/DeckCast").c_str(),(folder+"/Contents/Resources").c_str());
    fprintf(stderr,"module load returned %d\n",rc);assert(rc==0&&m);
    assert(obs_init_module(m));
    const char *id="deckscope_rb_dual";
    auto name=obs_source_get_display_name(id);assert(name);
    auto source=obs_source_create_private(id,"DeckCastTest",nullptr);
    assert(source&&obs_source_get_width(source)==1920&&obs_source_get_height(source)==360);
    auto prop=obs_source_properties(source);
    assert(prop&&obs_properties_get(prop,"xml")&&obs_properties_get(prop,"span"));
    std::string label=obs_property_description(obs_properties_get(prop,"reload"));
    assert(label==(locale=="ko-KR"?"라이브러리 다시 읽기":locale=="ja-JP"?"ライブラリを再読み込み":"Reload library"));
    fprintf(stderr,"%s: %s\n",locale.c_str(),label.c_str());
    obs_properties_destroy(prop);
    fprintf(stderr,"libobs OK: %s (1920x360) settings OK\n",name);
    obs_source_release(source);obs_shutdown();
}
