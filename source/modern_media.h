#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <d2d1.h>
#include <dwrite_3.h>
#include <wincodec.h>
#include <xaudio2.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <vector>
#include <stdexcept>
#include <thread>
#include <tuple>
#include <string>

#include <windowsx.h>
#include <mmsystem.h>

namespace adventure {
using Microsoft::WRL::ComPtr;
using namespace std;
namespace fs=std::filesystem;
using Clock=chrono::steady_clock;
inline void check(HRESULT hr){if(FAILED(hr))throw runtime_error("Windows graphics or audio initialization failed.");}
struct Reader {
    ifstream f;
    explicit Reader(const fs::path& path):f(path,ios::binary){f.exceptions(ios::badbit|ios::failbit);}
    void bytes(void* p,size_t len){f.read((char*)p,len);}
    template<typename T>T get(){T value;bytes(&value,sizeof value);return value;}
    unsigned n(unsigned limit=100000){auto v=get<unsigned>();if(v>limit)throw runtime_error("Invalid content size");return v;}
    string str(){string s(n(1024),0);bytes(s.data(),s.size());return s;}
};
struct Layer {unsigned tile,mask;float opacity;D2D1_MATRIX_3X2_F mat;};
static_assert(sizeof(Layer)==36);
struct Track {
    unsigned fps; int trigger;float pivotX,pivotY,scale;
    vector<vector<Layer>> frames;
    // Map PAMs store a nested display-list slot in place of an armor mask.
    // Pair those slots once. Particles can enter or leave between frames.
    vector<vector<int>> following;
    void linkScene(){
        following.resize(frames.size());
        vector<int> indices;
        for(size_t i=0;i<frames.size();++i){
            auto& next=frames[(i+1)%frames.size()];
            auto& links=following[i];
            fill(indices.begin(),indices.end(),-1);
            for(int j=0;j<int(next.size());++j){
                auto id=next[j].mask;
                if(!id||id>100000)throw runtime_error("Bad map layer identity. Rebuild the art pack.");
                if(id>=indices.size())indices.resize(id+1,-1);
                indices[id]=j;
            }
            for(auto& l:frames[i])links.push_back(l.mask<indices.size()?indices[l.mask]:-1);
        }
    }
    // Tween only a continuing layer. Normalize the interpolated axes back
    // to their authored lengths so rotation does not shrink the sprite.
    static Layer sample(const Layer& a,const Layer& b,float f){
        if(f<=0||a.tile!=b.tile||a.mask!=b.mask)return a;
        auto& x=a.mat;auto& y=b.mat;
        float dx=y._31-x._31,dy=y._32-x._32;
        if(dx*dx+dy*dy>96*96)return a;
        Layer out=a;auto& m=out.mat;
        auto axis=[&](float& u,float& v,float endX,float endY){
            float dot=u*endX+v*endY;
            if(dot<=0)return false;
            if(u==endX&&v==endY)return true;
            float l0=sqrtf(u*u+v*v),l1=sqrtf(endX*endX+endY*endY);
            if(dot<.7f*l0*l1||l1>2*l0||l0>2*l1)return false;
            u+=(endX-u)*f;v+=(endY-v)*f;
            float scale=(l0+(l1-l0)*f)/sqrtf(u*u+v*v);
            u*=scale;v*=scale;return true;
        };
        if(!axis(m._11,m._12,y._11,y._12)||!axis(m._21,m._22,y._21,y._22))return a;
        m._31+=dx*f;m._32+=dy*f;out.opacity+=(b.opacity-a.opacity)*f;
        return out;
    }
    double duration() const{return frames.size()/double(fps);}
    double release() const{return trigger<0?min(.25,duration()*.45):trigger/double(fps);}
};
// Keep the artwork file-backed so visiting one island doesn't copy every
// world's texture pages into the player's private working set.
struct AtlasFile {
    const BYTE* data=nullptr;
    size_t length=0;
    AtlasFile()=default;
    AtlasFile(const AtlasFile&)=delete;
    AtlasFile& operator=(const AtlasFile&)=delete;
    ~AtlasFile(){if(data)UnmapViewOfFile(data);}
    void open(const wchar_t* path){
        HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE)throw runtime_error("Missing content/art.pak");
        LARGE_INTEGER n{};
        HANDLE mapping=GetFileSizeEx(file,&n)?CreateFileMappingW(file,nullptr,PAGE_READONLY,0,0,nullptr):nullptr;
        CloseHandle(file);
        if(!mapping)throw runtime_error("Cannot map content/art.pak");
        data=static_cast<const BYTE*>(MapViewOfFile(mapping,FILE_MAP_READ,0,0,0));
        CloseHandle(mapping);
        if(!data)throw runtime_error("Cannot read content/art.pak");
        length=size_t(n.QuadPart);
    }
};
struct Tile {unsigned w,h;const BYTE* pixels;ComPtr<ID2D1Bitmap> bitmap,impact;};
struct Art {
    AtlasFile atlas;
    vector<Tile> tiles;
    map<string,unsigned> images;
    map<string,Track> tracks;
    void load(){
        atlas.open(L"content/art.pak");
        Reader file(L"content/art.pak");
        char hdr[8];file.bytes(hdr,8);
        if(memcmp(hdr,"PVZ1363A",8))throw runtime_error("Wrong art pack version.");
        while(!file.str().empty()){
            auto w=file.n(4096),h=file.n(4096);
            const auto offset=size_t(file.f.tellg()),bytes=size_t(w)*h*4;
            if(!bytes||offset>atlas.length||bytes>atlas.length-offset)throw runtime_error("Invalid texture in content/art.pak");
            tiles.push_back({w,h,atlas.data+offset,{}});
            file.f.seekg(bytes,ios::cur);
        }
        for(auto n=file.n();n--;){auto key=file.str();images[key]=file.n(unsigned(tiles.size()-1));}
        for(auto n=file.n();n--;){
            auto key=file.str();auto& t=tracks[key];t.fps=file.n(240);t.frames.resize(file.n(10000));
            t.trigger=file.get<int>();t.pivotX=file.get<float>();t.pivotY=file.get<float>();t.scale=file.get<float>();
            if(!t.fps || t.frames.empty())throw runtime_error("Empty animation.");
            for(auto& f:t.frames){
                f.resize(file.n(5000));file.bytes(f.data(),sizeof(Layer)*f.size());
                for(auto& l:f)if(l.tile>=tiles.size())throw runtime_error("Invalid layer.");
            }
            if(key.starts_with("POPANIM_WORLDMAP_"))t.linkScene();
        }
    }
    const Track* lookup(const string& id) const{
        auto i=tracks.find(id);return i==tracks.end()?nullptr:&i->second;
    }
    double duration(const string& id)const{auto t=lookup(id);return t?t->duration():.42;}
};

struct Sound {
    struct Clip {WAVEFORMATEX fmt{};vector<BYTE> pcm;};
    map<string,Clip> clips;
    ComPtr<IXAudio2> engine;
    IXAudio2MasteringVoice* master=nullptr;
    IXAudio2SourceVoice* song=nullptr;
    IXAudio2SourceVoice* speedCue=nullptr;
    vector<IXAudio2SourceVoice*> voices;
    bool mute=false,testing=false,musicEnabled=true,effectsEnabled=true;
    string music;
    void load(){
        for(auto& p:fs::directory_iterator("content")){
            if(p.path().extension()!=L".wav")continue;
            Reader f(p.path());char header[12];f.bytes(header,12);
            if(memcmp(header,"RIFF",4)||memcmp(header+8,"WAVE",4))throw runtime_error("Audio format mismatch");
            auto& clip=clips[p.path().stem().string()];
            while(clip.pcm.empty()){
                auto id=f.get<DWORD>();auto n=f.n(100000000);
                auto next=f.f.tellg()+streamoff(n+(n&1));
                if(id==0x20746d66)f.bytes(&clip.fmt,min<size_t>(n,16));
                if(id==0x61746164){clip.pcm.resize(n);f.bytes(clip.pcm.data(),n);break;}
                f.f.seekg(next);
            }
            if(clip.fmt.wFormatTag!=WAVE_FORMAT_PCM||!clip.fmt.nChannels||clip.fmt.wBitsPerSample!=16)
                throw runtime_error("Invalid PCM format");
        }
        if(SUCCEEDED(XAudio2Create(engine.GetAddressOf()))){
            if(FAILED(engine->CreateMasteringVoice(&master)))engine.Reset();
            else master->SetVolume(testing?0.f:.8f);
        }
    }
    void gc(){
        erase_if(voices,[this](auto v){XAUDIO2_VOICE_STATE s{};v->GetState(&s,XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if(s.BuffersQueued)return false;
            if(v==speedCue)speedCue=nullptr;
            v->DestroyVoice();return true;});
    }
    void play(const string& key,float volume=.55f,bool loop=false,float pitch=1){
        if(!engine || !(loop?musicEnabled:effectsEnabled))return;
        auto i=clips.find(key);if(i==clips.end())return;
        auto& c=i->second;
        bool speed=!loop&&(key=="fastOn"||key=="fastOff");
        if(speed&&speedCue){
            erase(voices,speedCue);
            speedCue->DestroyVoice();speedCue=nullptr;
        }
        if(voices.size()>=32&&!loop)return;
        IXAudio2SourceVoice* v=nullptr;
        if(FAILED(engine->CreateSourceVoice(&v,&c.fmt)))return;
        XAUDIO2_BUFFER buf{};buf.Flags=XAUDIO2_END_OF_STREAM;buf.pAudioData=c.pcm.data();buf.AudioBytes=UINT32(c.pcm.size());
        if(loop)buf.LoopCount=XAUDIO2_LOOP_INFINITE;
        if(loop)if(auto intro=clips.find(key+"Intro");intro!=clips.end()){
            XAUDIO2_BUFFER lead{};
            lead.pAudioData=intro->second.pcm.data();lead.AudioBytes=UINT32(intro->second.pcm.size());
            if(FAILED(v->SubmitSourceBuffer(&lead))){v->DestroyVoice();return;}
        }
        v->SetVolume(volume);v->SetFrequencyRatio(pitch);
        if(FAILED(v->SubmitSourceBuffer(&buf))||FAILED(v->Start())){v->DestroyVoice();return;}
        if(loop)song=v;else voices.push_back(v);
        if(speed)speedCue=v;
    }
    void track(const string& name){
        if(name==music)return;
        if(song){song->DestroyVoice();song=nullptr;}
        music=name;if(!name.empty())play(name,.34f,true);
    }
    void toggle(){mute=!mute;if(master)master->SetVolume(mute||testing?0.f:.8f);}
    void pause(bool on){if(engine){if(on)engine->StopEngine();else engine->StartEngine();}}
    ~Sound(){for(auto v:voices)v->DestroyVoice();if(song)song->DestroyVoice();if(master)master->DestroyVoice();}
};

constexpr float W=1366,H=768,OX=171;
struct Paint:Art {
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> dw;
    ComPtr<IDWriteFontCollection1> garden;
    void gameFont(){
        // Private family from this OBB. Never install a font into Windows.
        ComPtr<IDWriteFactory5> factory5;
        ComPtr<IDWriteFontFile> file;
        ComPtr<IDWriteFontSetBuilder1> builder;
        ComPtr<IDWriteFontSet> set;
        auto path=fs::absolute(L"content/garden.ttf");
        if(FAILED(dw.As(&factory5)) ||
           FAILED(dw->CreateFontFileReference(path.c_str(),nullptr,&file)) ||
           FAILED(factory5->CreateFontSetBuilder(&builder)) ||
           FAILED(builder->AddFontFile(file.Get())) ||
           FAILED(builder->CreateFontSet(&set)))return;
        factory5->CreateFontCollectionFromFontSet(set.Get(),&garden);
    }
    ComPtr<ID2D1HwndRenderTarget> hwnd;
    ComPtr<ID2D1RenderTarget> rt;
    ComPtr<ID2D1SolidColorBrush> brush;
    ComPtr<ID2D1LinearGradientBrush> headerShade;
    map<int,ComPtr<IDWriteTextFormat>> fonts;
    // DirectWrite layouts are device independent. A single caption used
    // to be shaped five times per frame for the outline and the fill.
    using Caption=tuple<int,float,float,wstring>;
    map<Caption,ComPtr<IDWriteTextLayout>> layouts;
    D2D1::Matrix3x2F screen;
    float zoom=1,ox=0,oy=0;
    void init(){
        check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
        check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),(IUnknown**)dw.GetAddressOf()));
        gameFont();
        load();
    }
    void release(){
        for(auto& t:tiles){t.bitmap.Reset();t.impact.Reset();}
        headerShade.Reset();brush.Reset();rt.Reset();hwnd.Reset();
    }
    void size(UINT x,UINT y){
        if(!x||!y)return;
        zoom=min(x/W,y/H);ox=(x-W*zoom)/2;oy=(y-H*zoom)/2;
        screen=D2D1::Matrix3x2F::Scale(zoom,zoom)*D2D1::Matrix3x2F::Translation(ox,oy);
    }
    void open(HWND window){
        RECT r;GetClientRect(window,&r);size(r.right,r.bottom);
        auto props=D2D1::RenderTargetProperties();props.dpiX=props.dpiY=96;
        check(factory->CreateHwndRenderTarget(props,D2D1::HwndRenderTargetProperties(window,
            D2D1::SizeU(max(1L,r.right),max(1L,r.bottom)),D2D1_PRESENT_OPTIONS_IMMEDIATELY),&hwnd));
        rt=hwnd;
    }
    void begin(){
        if(!brush)check(rt->CreateSolidColorBrush(D2D1::ColorF(0),&brush));
        rt->BeginDraw();rt->SetTransform(screen);rt->Clear(D2D1::ColorF(0x0c1f29));
        rt->PushAxisAlignedClip(D2D1::RectF(0,0,W,H),D2D1_ANTIALIAS_MODE_ALIASED);
    }
    void end(){
        rt->PopAxisAlignedClip();auto status=rt->EndDraw();
        if(status==D2DERR_RECREATE_TARGET)release();else check(status);
    }
    ID2D1Bitmap* texture(unsigned i){
        auto& t=tiles[i];
        if(!t.bitmap)check(rt->CreateBitmap(D2D1::SizeU(t.w,t.h),t.pixels,t.w*4,
            D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&t.bitmap));
        return t.bitmap.Get();
    }
    // Keep hit frames opaque inside the silhouette. Flashing with global opacity
    // lets the lawn and other body parts show through the character.
    ID2D1Bitmap* impactTexture(unsigned i){
        auto& t=tiles[i];
        if(!t.impact){
            vector<BYTE> pixels(t.pixels,t.pixels+size_t(t.w)*t.h*4);
            for(size_t j=0;j<pixels.size();j+=4)
                for(int c=0;c<3;++c)pixels[j+c]=BYTE((pixels[j+c]*3+pixels[j+3]*2)/5);
            check(rt->CreateBitmap(D2D1::SizeU(t.w,t.h),pixels.data(),t.w*4,
                D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&t.impact));
        }
        return t.impact.Get();
    }
    void box(float x,float y,float w,float h,unsigned color,float r=0,float a=1){
        brush->SetColor(D2D1::ColorF(color,a));auto rect=D2D1::RectF(x,y,x+w,y+h);
        if(r)rt->FillRoundedRectangle(D2D1::RoundedRect(rect,r,r),brush.Get());else rt->FillRectangle(rect,brush.Get());
    }
    void shadeHeader(){
        if(!headerShade){
            D2D1_GRADIENT_STOP stops[]={{0,D2D1::ColorF(0x030518,.91f)},
                {.55f,D2D1::ColorF(0x030518,.69f)},{1,D2D1::ColorF(0x030518,0.f)}};
            ComPtr<ID2D1GradientStopCollection> colors;
            check(rt->CreateGradientStopCollection(stops,3,&colors));
            check(rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(
                D2D1::Point2F(0,0),D2D1::Point2F(0,116)),colors.Get(),&headerShade));
        }
        rt->FillRectangle(D2D1::RectF(0,0,W,116),headerShade.Get());
    }
    void disk(float x,float y,float w,float h,unsigned color,float a=1){
        brush->SetColor(D2D1::ColorF(color,a));rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x,y),w,h),brush.Get());
    }
    void text(const wstring& s,float x,float y,float w,float h,int sz,unsigned color=0xfff9d5,bool shade=true){
        if(s.empty())return;
        auto& fmt=fonts[sz];if(!fmt){
            check(dw->CreateTextFormat(garden?L"fbUsv8C5eI":L"Segoe UI",garden.Get(),DWRITE_FONT_WEIGHT_BLACK,DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,garden?sz*1.25f:float(sz),L"en-us",&fmt));
            fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
        Caption key{sz,w,h,s};
        auto entry=layouts.find(key);
        if(entry==layouts.end()){
            ComPtr<IDWriteTextLayout> layout;
            check(dw->CreateTextLayout(s.data(),UINT(s.size()),fmt.Get(),w,h,&layout));
            if(layouts.size()>=384)layouts.clear();
            entry=layouts.emplace(std::move(key),std::move(layout)).first;
        }
        auto draw=[&](float dx,float dy,unsigned c){
            brush->SetColor(D2D1::ColorF(c));rt->DrawTextLayout(D2D1::Point2F(x+dx,y+dy),entry->second.Get(),brush.Get());
        };
        if(shade){
            float stroke=sz>=32?2.f:1.35f;
            draw(stroke,stroke+1,0x241d23);draw(-stroke,stroke+1,0x241d23);
            draw(-stroke,-stroke,0x241d23);draw(stroke,-stroke,0x241d23);
        }
        draw(0,0,color);
    }
    void frame(const string& id,float x,float y,float w,float h,float edge){
        unsigned key=images.at(id);auto& t=tiles[key];
        float u=min(edge,t.w*.49f),v=min(edge,t.h*.49f),a=min(u,w*.5f),b=min(v,h*.5f);
        float sx[]={0,u,t.w-u,float(t.w)},sy[]={0,v,t.h-v,float(t.h)};
        float dx[]={x,x+a,x+w-a,x+w},dy[]={y,y+b,y+h-b,y+h};
        auto tex=texture(key);
        for(int j=0;j<3;++j)for(int i=0;i<3;++i)
            rt->DrawBitmap(tex,D2D1::RectF(dx[i],dy[j],dx[i+1],dy[j+1]),1,
                D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,D2D1::RectF(sx[i],sy[j],sx[i+1],sy[j+1]));
    }
    void spin(const string& id,float x,float y,float d,float degrees,float opacity){
        rt->SetTransform(D2D1::Matrix3x2F::Rotation(degrees,D2D1::Point2F(x,y))*screen);
        pic(id,x-d/2,y-d/2,d,d,opacity);
        rt->SetTransform(screen);
    }
    void strip(const string& id,float x,float y,float w,float h){
        unsigned key=images.at(id);auto& t=tiles[key];
        float edge=t.w*.28f,d=min(w*.48f,h*edge/t.h);
        float src[]={0,edge,t.w-edge,float(t.w)},dst[]={x,x+d,x+w-d,x+w};
        for(int i=0;i<3;i++)rt->DrawBitmap(texture(key),D2D1::RectF(dst[i],y,dst[i+1],y+h),1,
            D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,D2D1::RectF(src[i],0,src[i+1],float(t.h)));
    }
    void pic(const string& id,float x,float y,float w,float h,float alpha=1,bool fit=true){
        auto it=images.find(id);if(it==images.end())return;
        auto& tile=tiles[it->second];
        if(fit){
            float scale=min(w/tile.w,h/tile.h);
            x+=(w-scale*tile.w)/2;y+=(h-scale*tile.h)/2;w=tile.w*scale;h=tile.h*scale;
        }
        rt->DrawBitmap(texture(it->second),D2D1::RectF(x,y,x+w,y+h),alpha);
    }
    void pose(const string& key,double time,float x,float foot,float scale=1,int gear=0,float opacity=1,bool impact=false){
        auto track=lookup(key);if(!track)return;
        drawPose(*track,time,x,foot,scale,gear,opacity,impact,
            key.ends_with("/idle")||key.ends_with("/walk")||key.ends_with("/eat")||
            key=="west_bull/run"||key=="chicken_farmer/walk with chickens"||
            key=="chicken/idle2"||key=="chicken/chicken_bucket"||
            key.ends_with("/walk_norm")||key.ends_with("/eat_norm")||key.ends_with("/fly")||
            key.ends_with("/idle_stage1")||key.ends_with("/idle_stage2")||key.ends_with("/idle_stage3")||
            key.ends_with("/damage")||key.ends_with("/damage2")||
            key.ends_with("_idle")||key.ends_with("/finished")||key.ends_with("/unlocked")||key.ends_with("/active"));
    }
    void drawPose(const Track& t,double time,float x,float foot,float scale,int gear,float opacity,bool impact,bool loop){
        double ticks=max(0.,time)*t.fps+1.e-7;
        auto frame=size_t(ticks)%t.frames.size();
        auto& current=t.frames[frame];
        auto& nextFrame=t.frames[(frame+1)%t.frames.size()];
        // Keep one-shot cuts and equipment swaps on their authored frames.
        float fraction=float(ticks-floor(ticks));
        bool scene=!t.following.empty();
        bool smooth=fraction>.00001f&&t.frames.size()>1&&
            (frame+1<t.frames.size()||loop);
        // A blink or particle can change the layer count mid-stride. Match
        // unchanged runs at both ends, leaving ambiguous middle layers alone.
        size_t prefix=current.size(),suffix=0;
        if(smooth&&!scene&&current.size()!=nextFrame.size()){
            auto same=[](const Layer& a,const Layer& b){return a.tile==b.tile&&a.mask==b.mask;};
            size_t limit=min(current.size(),nextFrame.size());
            prefix=0;
            while(prefix<limit&&same(current[prefix],nextFrame[prefix]))++prefix;
            while(prefix+suffix<limit&&same(current[current.size()-1-suffix],nextFrame[nextFrame.size()-1-suffix]))++suffix;
        }
        float s=scale*t.scale;
        auto transform=D2D1::Matrix3x2F::Scale(s,s)*D2D1::Matrix3x2F::Translation(x-t.pivotX*s,foot-t.pivotY*s)*screen;
        for(size_t j=0;j<current.size();++j){
            auto& source=current[j];
            // Negative selectors combine independent layers, e.g. bull damage and rider.
            if(!scene&&source.mask&&(gear<0?!(source.mask&unsigned(-gear)):source.mask!=gear))continue;
            int pair=scene?t.following[frame][j]:int(j);
            if(!scene&&j>=prefix){
                size_t back=current.size()-j;
                pair=back<=suffix?int(nextFrame.size()-back):-1;
            }
            Layer layer=smooth&&pair>=0?Track::sample(source,nextFrame[pair],fraction):source;
            rt->SetTransform((*D2D1::Matrix3x2F::ReinterpretBaseType(&layer.mat))*transform);
            rt->DrawBitmap(impact?impactTexture(layer.tile):texture(layer.tile),nullptr,opacity*layer.opacity);
        }
        rt->SetTransform(screen);
    }
};
