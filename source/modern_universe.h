#pragma once
static_assert(size(worldIcons)==worldCount+1);
static_assert(size(worldGate)==size(worldIcons)&&size(worldIntro)==size(worldIcons));

// Use the same frontier as the battle picker, including historical saves
// with gaps. The preview never grants a clear or a seed.
bool canEnterWorld(int wi,const Clears& wins){
    if(wi<=1)return true;
    for(auto& stop:itinerary)if(stop.wi&&stop.wi<=wi&&!wins.contains(stop.id)){
        if(stop.wi==wi)return true;
        return worldStats(wi,wins).won!=0;
    }
    return true;
}

struct Universe {
    Paint& p;
    WorldSelect& ui;
    const Clears& wins;
    double now;
    float width;
    int first,selected,hot,pressed;
    static constexpr float cx=W/2,cy=H/2;
    // The 13.6.3 spiral is stored as a quadrant. The brighter accent and
    // motes at the center follow the destination, independent of combat RNG.
    struct Theme {unsigned sky,halo,spark;};
    static constexpr Theme themes[]={
        {0x132454,0x117b91,0xc3ff91},{0x171847,0xaf6721,0xffda64},
        {0x082653,0x027f93,0x69f8ff},{0x321833,0xb64e21,0xffb552},
        {0x102856,0x2697db,0xc4ffff},{0x092d36,0x5d9724,0xfedd49},
        {0x102659,0x008dae,0x41fff0},{0x100f38,0x573480,0xd0c5ff},
        {0x24104e,0x9e2397,0xff70f1},{0x112732,0x44843e,0xc9ff59},
        {0x102b60,0x009598,0x87ffef},{0x160f42,0x493c9e,0xae86ff}};
    static float phase(double t){return float(t-floor(t));}
    static unsigned blend(unsigned a,unsigned b,float u){
        unsigned c=0;
        for(int n:{0,8,16})c|=unsigned(((a>>n)&255)*(1-u)+((b>>n)&255)*u+.5f)<<n;
        return c;
    }
    void quarters(const char* key,float radius,float start,float opacity){
        for(int i=0;i<4;i++){
            p.rt->SetTransform(D2D1::Matrix3x2F::Rotation(start+i*90,D2D1::Point2F(cx,cy))*p.screen);
            p.pic(key,cx,cy,radius,radius,opacity,false);
        }
        p.rt->SetTransform(p.screen);
    }
    void sky(float pos){
        int i=clamp(int(pos),first,worldCount),j=min(worldCount,i+1);
        float mix=clamp(pos-i,0.f,1.f);
        auto color=[&](unsigned Theme::*c){return blend(themes[i].*c,themes[j].*c,mix);};
        float night=worldIcons[i].night*(1-mix)+worldIcons[j].night*mix;
        float t=float(fmod(now,3600.));
        float left=cx-width/2;
        // The dust strip tiles horizontally in the original widget. Let the
        // upper and lower edges run past the viewport so no tile edge shows.
        p.box(left,0,width,H,0x010419);
        p.box(left,0,width,H,color(&Theme::sky),0,.59f);
        p.pic("skySecondary",left,0,width,H,.075f,false);
        float shift=sin(t*.035f+pos*.11f)*86;
        p.pic("skyDust",left-100+shift,-82,width+200,H+164,.79f,false);
        quarters("skySpiral",720,t*5-pos*8,.77f-.12f*night);
        // A single halo is shared across the whole screen. Interpolate the
        // colors in the source palette without rebuilding a gradient brush.
        auto halo=p.images.at("skyRadial");
        auto& tile=p.tiles[halo];
        auto glow=[&](unsigned rgb,ComPtr<ID2D1Bitmap>& texture,float alpha){
            if(alpha<.001f)return;
            if(!texture){
                vector<BYTE> pixels(tile.pixels,tile.pixels+size_t(tile.w)*tile.h*4);
                for(size_t k=0;k<pixels.size();k+=4)for(int c=0;c<3;++c)
                    pixels[k+c]=BYTE(pixels[k+3]*((rgb>>(8*c))&255)/255);
                check(p.rt->CreateBitmap({tile.w,tile.h},pixels.data(),tile.w*4,
                    D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&texture));
            }
            for(int k=0;k<4;k++){
                p.rt->SetTransform(D2D1::Matrix3x2F::Rotation(k*90.f,D2D1::Point2F(cx,cy))*p.screen);
                p.rt->DrawBitmap(texture.Get(),D2D1::RectF(cx,cy,cx+865,cy+865),alpha);
            }
            p.rt->SetTransform(p.screen);
        };
        glow(0x0081a1,tile.impact,1-night);glow(0x3e59ff,tile.charged,night);
        // Nearer drifting time debris moves faster than the distant stars.
        for(int k=0;k<3;k++){
            float x=cx+width*(phase(.07+k*.38+t*.003-.041*(pos-1))-.5f);
            const char* key=k==0?"skyClock":k==1?"skyHourglass":"skyPyramid";
            p.spin(key,x,167+((k*283)%374)+sin(t*.28f+k)*25,95+26*k,t*(k==0?4.f:-3.f),.30f);
        }
        for(int n=0;n<89;n++){
            float q=phase(n*.754877+t*.002-pos*.018);
            float x=cx+width*(q-.5f),y=H*phase(n*.56984+.09);
            float a=.48f+.30f*sin(t*(1.2f+n%3)+n*17);
            if(n%7)p.disk(x,y,1,1,0xc6f6ff,a);
            else p.pic("skyTwinkle",x-8,y-8,16,16,a);
        }
    }
    void portal(float pos,float strength){
        // Keep the edge round at every aspect ratio. Fade the two nearest
        // worlds' light into one another, even while the pointer is held.
        int i=clamp(int(pos),first,worldCount);
        for(int id=i;id<=min(i+1,worldCount);id++){
            float weight=1-abs(pos-id);
            if(weight<=0)continue;
            auto& brush=p.portalGlow[id];
            auto theme=themes[id];
            if(!brush){
                using D2D1::ColorF;
                D2D1_GRADIENT_STOP stops[]={
                    {0,ColorF(theme.halo,.24f)},{.46f,ColorF(theme.halo,.55f)},
                    {.62f,ColorF(theme.halo,.72f)},{.702f,ColorF(theme.spark,.38f)},
                    {.729f,ColorF(theme.spark,.92f)},{.737f,ColorF(blend(theme.spark,0xffffff,.64f),1)},
                    {.746f,ColorF(theme.spark,.78f)},{.765f,ColorF(theme.halo,.68f)},
                    {.87f,ColorF(theme.halo,.23f)},{1,ColorF(theme.halo,0.f)}};
                ComPtr<ID2D1GradientStopCollection> colors;
                check(p.rt->CreateGradientStopCollection(stops,UINT(size(stops)),&colors));
                check(p.rt->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(
                    {cx,cy},{0,0},252,252),colors.Get(),&brush));
            }
            float radius=252+2.5f*sin(float(now*2.4));
            brush->SetRadiusX(radius);brush->SetRadiusY(radius);
            brush->SetOpacity(weight*strength);
            p.rt->FillEllipse(D2D1::Ellipse({cx,cy},radius,radius),brush.Get());
            motes(id,weight*strength);
        }
    }
    void motes(int id,float strength){
        float t=float(fmod(now,3600.));
        unsigned spark=themes[id].spark;
        auto line=[&](float x,float y,float dx,float dy,float a,float w){
            p.brush->SetColor(D2D1::ColorF(spark,a));
            p.rt->DrawLine({x,y},{x+dx,y+dy},p.brush.Get(),w);
        };
        for(int n=0;n<36;n++){
            float u=phase(n*.618+t*(.13+.017*(n%4))),a=strength*sin(u*3.141593f);
            float angle=6.283185f*phase(.382*n-.04*t);
            float r=160+100*u,x=cx+r*cos(angle),y=cy+r*sin(angle);
            if(id==1||id==3){
                x=cx+480*u-240;y=157+phase(.613*n)*397+14*sin(t*2+n);
                if(id==3&&n%3){line(x,y,11+n%7,1,a*.77f,1.75f);continue;}
            }
            if(id==2||id==10){
                x=cx+225*sin(n*21.f+t*.17f);y=588-413*u;
                if(n%2||id==10){
                    float size=2.5f+(n%4)*1.4f;
                    p.brush->SetColor(D2D1::ColorF(spark,a*.88f));
                    p.rt->DrawEllipse(D2D1::Ellipse({x,y},size,size),p.brush.Get(),1.3f);
                    p.disk(x-size*.38f,y-size*.46f,1,1,0xffffff,a);
                    continue;
                }
            }
            if(id==4){
                x=cx+242*sin(n*37.f)+14*sin(t*2+n);y=110+474*u;
                if(n%4==0){p.spin("snow2",x,y,18,t*25+n,a);continue;}
            }
            if(id==5||id==7){
                y+=17*sin(4*t+n);a*=.77f+.23f*cos(6*t+n);
                p.disk(x,y,7,7,spark,.22f*a);
            }
            if(id==6){x=round(x/16)*16;y=round(y/16)*16;p.box(x,y,5,5,spark,0,a*.95f);continue;}
            if(id==8&&n%4==0){
                p.disk(x,y,5,3.8f,spark,a);line(x+4,y,0,-15,a,2.4f);line(x+4,y-14,6,3,a,3);continue;
            }
            if(id==9){y=569-420*u;x=cx+217*sin(n*2.f)+18*cos(3*u+n);}
            if(id==11&&n%2==0){line(x,y,9*sin(angle),-9*cos(angle),a,2);continue;}
            if(n%5==0)p.pic("skyTwinkle",x-11,y-11,22,22,a);
            else p.disk(x,y,1.6f+(n%3)*.72f,1.9f,spark,a*.97f);
        }
    }
    void peppers(int id,float y){
        p.text(universeText[1],cx-124,y-24,111,46,21,0xffedb5);
        for(int k=0;k<5;k++){
            float x=cx-8+25*k;
            p.pic("pepperBg",x,y-21,26,42);
            if(k<(id==1?1:worldIcons[id].difficulty))p.pic("pepper",x,y-21,26,42);
        }
    }
    void island(int wi,float pos,bool locked){
        auto& icon=worldIcons[wi];
        float x=cx+(wi-pos)*WorldSelect::pitch(width);
        if(abs(x-cx)>width*.5f+190)return;
        float distance=max(0.f,abs(x-cx)-12.8f);
        float scale=max(.4f,.9f-distance/(.75f*width));
        if(pressed==wi)scale*=.965f;
        float bob=sin(float(now*1.6+wi*1.36))*6-(hot==wi?6.f:0);
        float y=398+bob+icon.y*1.28f*scale;
        auto key=p.images.at(icon.image);auto& im=p.tiles[key];
        float w=im.w*.5f*scale,h=im.h*.5f*scale;
        x+=icon.x*1.28f*scale;
        bool opening=ui.reveal==wi&&now-ui.revealed<p.duration("worldLock/open");
        // The HD artwork can be five source pixels per screen pixel.
        // Filter in premultiplied space once, so thin rigging and palm leaves
        // do not sparkle as the island moves by fractions of a pixel.
        bool dark=locked&&!opening;
        if(dark||scale*p.zoom<1.35f){
            auto& filtered=dark?im.impact:im.charged;
            if(!filtered){
                unsigned nx=im.w/2,ny=im.h/2;
                vector<BYTE> data(size_t(nx)*ny*4);
                for(unsigned j=0;j<ny;j++){
                    auto src=im.pixels+j*im.w*8;
                    auto dst=data.data()+j*nx*4;
                    for(unsigned k=0;k<nx;k++,src+=8,dst+=4)for(unsigned c=0;c<4;c++){
                        auto row=src+4*im.w;
                        unsigned total=src[c]+src[4+c]+row[c]+row[4+c];
                        dst[c]=BYTE((total+2)>>(dark&&c<3?3:2));
                    }
                }
                check(p.rt->CreateBitmap({nx,ny},data.data(),nx*4,
                    D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED)),&filtered));
            }
            p.rt->DrawBitmap(filtered.Get(),D2D1::RectF(x-w/2,y-h/2,x+w/2,y+h/2));
        }else p.pic(icon.image,x-w/2,y-h/2,w,h);
        if(locked||opening)
            p.pose(opening?"worldLock/open":"worldLock/idle",opening?now-ui.revealed:0,
                x-w*.13f+32*scale,y-h/6+34*scale,.7f*scale);
    }
    void preview(int id){
        p.box(cx-width/2,0,width,H,0x02010e,0,.7f);
        p.box(279,64,808,655,0x4a382b,30);
        p.frame("border",269,54,828,675,58);
        p.pic("grassBack",606,17,155,71);
        p.pic("daveFlower",621,4+4*sin(float(now*3)),124,103);
        p.pic("grassTop",407.5f,54,551,108);
        p.text(worlds[id],cx-280,68,560,86,38,0xffedb5);
        p.strip("brown",1020,57,78,73);
        p.text(L"X",1020,52,78,73,34);
        string background=string(worldIcons[id].image).substr(3);
        p.rt->PushAxisAlignedClip(D2D1::RectF(307,159,1059,350),D2D1_ANTIALIAS_MODE_ALIASED);
        p.pic(background,307,159-177,752,564,1,false);
        if(id==11)p.pic("grass5",307+230*.734375f,-18+197*.734375f,791*.734375f,498*.734375f);
        p.rt->PopAxisAlignedClip();
        p.text(worldIntro[id],326,360,714,117,23);
        p.text(universeText[4],326,480,714,45,24,0xffdf77);
        vector<string> seeds;
        for(auto& d:decorations)if(d.world==id&&string_view(d.key).starts_with("seed"))seeds.emplace_back(d.key);
        float pitch=min(108.f,710.f/max(1.f,float(seeds.size())));
        for(int k=0;k<int(seeds.size());k++){
            float scale=(pitch-4)/119,x=cx+(k-seeds.size()*.5f)*pitch+2,y=572-37.5f*scale;
            packetFace(p,seeds[k],x,y,scale);
        }
        auto stats=worldStats(id,wins);
        wstring status=canEnterWorld(id,wins)?to_wstring(stats.won)+L" / "+to_wstring(stats.total)+(id==7?L" nights":L" days"):worldGate[id];
        p.text(status,320,629,726,55,27,0xaef573);
    }
    void draw(){
        if(ui.focus!=selected)ui.select(selected,now,ui.focus>=0);
        float pos=ui.position(now);
        sky(pos);
        bool open=canEnterWorld(selected,wins);
        double age=max(0.,now-ui.since);
        bool unlock=ui.reveal==selected&&now-ui.revealed<p.duration("ring/unlock");
        if(unlock)p.pose("ring/unlock",now-ui.revealed,cx,cy);
        else if(open){
            double duration=p.duration("ring/open");
            if(age<duration)p.pose("ring/open",age,cx,cy);
            else p.pose("ring/idle",age-duration,cx,cy);
        }else if(age<p.duration("ring/close")&&ui.from!=selected&&canEnterWorld(int(round(ui.from)),wins))
            p.pose("ring/close",age,cx,cy);
        else p.pose("ring/idle",now,cx,cy,1,0,.27f);
        float pulse=float(sin(now*2.4));
        float power=open?.98f:.59f;
        if(open)power*=.35f+.65f*min(1.f,float(age/p.duration("ring/open")));
        portal(pos,power);
        for(int j=0;j<3;j++){
            float a=float(j*2.094395+now*.43);
            float r=185+2*pulse,x=cx+r*cos(a),y=cy+r*sin(a);
            p.spin("skyTwinkle",x,y,27+pulse*6,90*a,.85f);
        }
        for(int i=first;i<=worldCount;i++)if(abs(i-pos)<4)island(i,pos,!canEnterWorld(i,wins));
        float dx=(selected-pos)*WorldSelect::pitch(width);
        if(abs(dx)<WorldSelect::pitch(width)*.56f){
            auto base=p.screen;
            p.screen=D2D1::Matrix3x2F::Translation(dx,0)*base;
            p.rt->SetTransform(p.screen);
            p.text(worlds[selected],cx-230,405,460,77,selected==8?32:37,0xffedb5,true,true);
            peppers(selected,504);
            auto stats=worldStats(selected,wins);
            p.strip("counter",cx-74,537,148,47);
            p.text(to_wstring(stats.won)+L"/"+to_wstring(stats.total),cx-76,530,152,55,25);
            if(selected){
                float y=WorldSelect::buttonY+(pressed==-2?4:0);
                p.strip("purple",cx-85,y,170,57);
                if(hot==-2)p.box(cx-80,y+4,160,46,0xffffff,12,.15f);
                p.text(universeText[open?3:2],cx-84,y-4,168,57,24);
            }
            p.screen=base;p.rt->SetTransform(base);
        }
        int count=worldCount-first+1;
        for(int i=0;i<count;i++){
            float x=cx+(i-(count-1)*.5f)*33;
            p.pic("dots",x-13.5f,690.5f,27,27);
        }
        p.pic("dotOn",cx+(pos-(worldCount+first)*.5f)*33-13.5f,690.5f,27,27);
        for(int dir:{-1,1}){
            float x=cx+dir*248;
            p.pic(dir<0?"prev":"next",x-34,670+(pressed==(dir<0?-3:-4)?4:0),68,68);
        }
    }
    void header(const wstring& player,int stars,int coins){
        float left=cx-width*.5f,right=left+width;
        p.shadeHeader(left,right);
        p.pic("return",left+15,7,83,70);
        p.text(player,left+102,6,132,61,player.size()>9?16:21);
        p.text(universeText[0],cx-265,5,530,66,width<1200?21:25,0xffecaa);
        if(stars>=0){
            p.strip("counter",right-227,14,75,46);
            p.pic("star",right-251,7,59,58);
            p.text(to_wstring(stars),right-202,6,53,56,21);
        }
        p.strip("counter",right-121,14,110,46);
        p.pic("coinBank",right-154,7,60,58);
        p.text(to_wstring(coins),right-99,6,85,56,coins>99999?16:21);
        if(ui.preview)preview(ui.preview);
    }
};

#ifdef PVZ_JOINED
// Keep the campaign window and its input system. The same D2D routine
// renders the carousel into the campaign framebuffer and the standalone view.
struct SelectorSurface:Paint {
    ComPtr<ID2D1DCRenderTarget> dc;
    SelectorSurface(){init(true);}
    void bind(HDC target,int w,int h,float scale){
        if(!rt){
            auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
            check(factory->CreateDCRenderTarget(&props,dc.ReleaseAndGetAddressOf()));
            rt=dc;
        }
        RECT r{0,0,w,h};
        check(dc->BindDC(target,&r));
        zoom=scale;ox=(w-W*zoom)/2;oy=(h-H*zoom)/2;
        screen=D2D1::Matrix3x2F::Scale(zoom,zoom)*D2D1::Matrix3x2F::Translation(ox,oy);
    }
};
void drawSelector(WorldSelect& ui,HWND window,HDC target,int w,int h,float scale,const Clears& wins,double now,
                  int selected,int hot,int pressed,const wstring& player,int stars,int coins){
    if(!ui.surface)ui.surface=make_shared<SelectorSurface>();
    auto& p=*ui.surface;
    if(window){
        if(!p.hwnd){p.release();p.dc.Reset();p.open(window);}
        auto size=p.hwnd->GetPixelSize();
        if(size.width!=w||size.height!=h)check(p.hwnd->Resize({UINT(w),UINT(h)}));
        p.zoom=scale;p.ox=(w-W*scale)/2;p.oy=(h-H*scale)/2;
        p.screen=D2D1::Matrix3x2F::Scale(scale,scale)*D2D1::Matrix3x2F::Translation(p.ox,p.oy);
    }else{
        if(p.hwnd)p.release();
        p.bind(target,w,h,scale);
    }
    float width=min(1580.f,w/scale);
    p.begin();
    p.rt->PopAxisAlignedClip();
    p.rt->PushAxisAlignedClip(D2D1::RectF((W-width)/2,0,(W+width)/2,H),D2D1_ANTIALIAS_MODE_ALIASED);
    Universe scene{p,ui,wins,now,width,1,selected,hot,pressed};
    scene.draw();scene.header(player,stars,coins);
    p.end();
}
#endif
