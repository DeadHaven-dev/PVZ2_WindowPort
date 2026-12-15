#pragma once

// Schedule the next 60 Hz tick without rounding the wait up to a whole ms.
// Wake for input between draws. The performance test uses the same timer
// without dispatching player input to its scripted scenes.
struct FramePacer {
    HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                        TIMER_MODIFY_STATE|SYNCHRONIZE);
    bool fallback=!timer&&timeBeginPeriod(1)==TIMERR_NOERROR;
    FramePacer()=default;
    FramePacer(const FramePacer&)=delete;
    FramePacer& operator=(const FramePacer&)=delete;
    ~FramePacer(){
        if(timer)CloseHandle(timer);
        if(fallback)timeEndPeriod(1);
    }
    void sleepTo(Clock::time_point deadline,bool input=false){
        for(;;){
            auto left=deadline-Clock::now();
            if(left<=Clock::duration::zero())return;
            LARGE_INTEGER due{};
            due.QuadPart=-max<LONGLONG>(1,chrono::duration_cast<chrono::nanoseconds>(left).count()/100);
            if(timer&&SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE)){
                DWORD rc=input?MsgWaitForMultipleObjectsEx(1,&timer,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE)
                              :WaitForSingleObject(timer,INFINITE);
                if(rc==WAIT_OBJECT_0)continue;
                if(rc==WAIT_OBJECT_0+1)return;
            }
            if(input)MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(chrono::ceil<chrono::milliseconds>(left).count()),
                                                QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            else this_thread::sleep_until(deadline);
            return;
        }
    }
};

static LRESULT CALLBACK handler(HWND window,UINT msg,WPARAM key,LPARAM arg){
    auto game=reinterpret_cast<Front*>(GetWindowLongPtrW(window,GWLP_USERDATA));
    if(!game)return DefWindowProcW(window,msg,key,arg);
    auto& g=*game;
    switch(msg){
    case WM_DESTROY:PostQuitMessage(0);return 0;
    case WM_ERASEBKGND:return 1;
    case WM_ACTIVATEAPP:if(!key&&g.page==Page::Play)g.pauseGame();return 0;
    case WM_SIZE:
        if(g.hwnd&&key!=SIZE_MINIMIZED){
            g.size(LOWORD(arg),HIWORD(arg));
            if(FAILED(g.hwnd->Resize(D2D1::SizeU(LOWORD(arg),HIWORD(arg)))))g.release();
        }
        return 0;
    case WM_KEYDOWN:
        if(!(arg&(1<<30)))g.keyDown(int(key));
        return 0;
    case WM_CAPTURECHANGED:g.seedHeld=false;g.zoneHeld=-1;g.viewHeld=false;g.dragCol=-1;g.releasePower();g.draggingFood=false;g.dropMap(true);return 0;
    case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_LBUTTONUP:
        {
            float x=(GET_X_LPARAM(arg)-g.ox)/g.zoom,y=(GET_Y_LPARAM(arg)-g.oy)/g.zoom;
            if(msg==WM_LBUTTONDOWN&&(x<0||x>=W||y<0||y>=H))return 0;
            if(msg!=WM_MOUSEMOVE||x!=g.mx||y!=g.my){g.seedFocus=-1;g.tileFocus=false;}
            g.mx=x;g.my=y;
        }
        if(msg==WM_LBUTTONDOWN){
            if(g.page==Page::Chooser&&(g.pan==Game::Pan::Picking||g.pan==Game::Pan::Inspect)&&g.inside(1286,90,70,70)){
                g.viewHeld=true;g.audio.play("viewPress");SetCapture(window);
            }else if(g.page==Page::Zone&&g.zonePress())SetCapture(window);
            else if(g.holdSeeds()||g.holdMap()||g.holdCell())SetCapture(window);
            else if(g.page==Page::Play&&!g.story&&!g.inAssist()&&!g.foodOffer&&g.power.kind<0&&!g.cannonMode()&&!g.match&&g.overFood()){
                if(g.pressFood())SetCapture(window);
            }else{
                g.click();
                if(g.power.held)SetCapture(window);
            }
        }else if(g.seedHeld)g.slideSeeds(msg==WM_LBUTTONUP);
        else if(g.zoneHeld>=0){if(msg==WM_LBUTTONUP)g.zoneRelease();}
        else if(g.viewHeld){
            if(msg==WM_LBUTTONUP){
                g.viewHeld=false;
                if(g.page==Page::Chooser&&g.inside(1286,90,70,70)&&(g.pan==Game::Pan::Picking||g.pan==Game::Pan::Inspect))g.viewStreet();
            }
        }else if(g.dragCol>=0)g.moveCell(msg==WM_LBUTTONUP);
        else if(g.power.held){
            g.powerMove(g.fieldX(g.mx),g.fieldY(g.my),msg==WM_LBUTTONUP);
            if(!g.power.held&&GetCapture()==window)ReleaseCapture();
        }else if(msg==WM_MOUSEMOVE)g.moveMap();
        else if(g.draggingFood){
            g.releaseFood();
            if(GetCapture()==window)ReleaseCapture();
        }
        else if(g.page==Page::Play&&g.match&&g.held>=0){
            int c=g.col(),r=g.lane();
            if(abs(c-g.held%g.matchCols)+abs(r-g.held/g.matchCols)==1)g.use(c,r);
        }
        else if(g.mapHeld){
            g.moveMap();g.dropMap();
            if(GetCapture()==window)ReleaseCapture();
        }
        if(msg==WM_LBUTTONUP&&GetCapture()==window)ReleaseCapture();
        return 0;
    case WM_MOUSEWHEEL:g.turn(GET_WHEEL_DELTA_WPARAM(key)>0?-1:1);return 0;
    case WM_RBUTTONDOWN:if(g.page==Page::Play&&(g.foodOffer||g.selected!=-1||(g.power.kind>=0&&g.power.left<=0)))g.escape();return 0;
    }
    return DefWindowProcW(window,msg,key,arg);
}
void capture(Front& g,const string& name){
    g.release();g.size(UINT(W),UINT(H));
    ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmap> bitmap;
    check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
    check(factory->CreateBitmap(UINT(W),UINT(H),GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bitmap));
    auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
    check(g.factory->CreateWicBitmapRenderTarget(bitmap.Get(),props,&g.rt));
    g.draw();
    vector<BYTE> data(size_t(W*H*4));check(bitmap->CopyPixels(nullptr,UINT(W*4),UINT(data.size()),data.data()));
    BITMAPFILEHEADER file{0x4d42,DWORD(data.size()+54),0,0,54};
    BITMAPINFOHEADER info{40,LONG(W),-LONG(H),1,32,BI_RGB,DWORD(data.size())};
    ofstream f(name+".bmp",ios::binary);f.write((char*)&file,14);f.write((char*)&info,40);
    f.write((char*)data.data(),data.size());g.release();
}
// Render every stop into one small review sheet per world. Reuse the
// render target and its textures throughout the sweep.
void captureRoute(Front& g,const string& name){
    constexpr int w=320,h=180,cols=5,width=w*cols;
    int first=g.firstStop(),n=daysPerWorld[g.world],height=h*((n+cols-1)/cols);
    g.release();g.size(w,h);
    ComPtr<IWICImagingFactory> factory;ComPtr<IWICBitmap> bitmap;
    check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
    check(factory->CreateBitmap(w,h,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bitmap));
    auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
    check(g.factory->CreateWicBitmapRenderTarget(bitmap.Get(),props,&g.rt));
    vector<BYTE> pixels(size_t(width)*height*4);
    g.mx=g.my=-1;
    for(int i=0;i<n;i++){
        g.focusMap(first+i);g.elapsed+=.37;g.draw();
        if(g.world&&i==n-1){g.elapsed+=g.duration("hologram/open")+.25;g.draw();}
        size_t offset=4*((i%cols)*w+(i/cols)*h*width);
        check(bitmap->CopyPixels(nullptr,width*4,UINT(pixels.size()-offset),pixels.data()+offset));
    }
    BITMAPFILEHEADER file{0x4d42,DWORD(pixels.size()+54),0,0,54};
    BITMAPINFOHEADER info{40,width,-height,1,32,BI_RGB,DWORD(pixels.size())};
    ofstream f("route-"+name+".bmp",ios::binary);f.write((char*)&file,14);f.write((char*)&info,40);
    f.write((char*)pixels.data(),pixels.size());g.release();g.focusMap(first);
}
void testGame(Front& g,HWND window){
    ofstream log("native-check.txt");log<<unitbuf;
    auto expect=[](bool ok,const char* msg){if(!ok)throw runtime_error(msg);};
    auto click=[&](double x,double y){g.mx=x;g.my=y;g.click();};
    expect(g.mapDay(7,2)==L"Night 2"&&g.mapDay(1,1)==L"Day 1","Wrong cross-world requirement");
    auto awaitReward=[&](){
        for(int n=0;n<240&&g.payout>0;++n){
            g.tick();
            if(g.rewardWaiting()&&g.rewardAge>=victory.drop)click(g.rewardLeft(),g.rewardTop());
        }
        expect(g.payout==0,"Stuck reward");
    };
    auto lawn=[&](double x,double y){click(1195+(x-1195)*g.fieldZoom,672+(y-672)*g.fieldZoom);};
    g.rng.seed(410);g.attackRng.seed(411);g.quickEntry=true;
    log<<"Images "<<g.tiles.size()<<" tracks "<<g.tracks.size()<<" WAVs "<<g.audio.clips.size()<<" engine "<<bool(g.audio.engine)<<"\n";
    expect(g.audio.clips.size()>=81&&g.tracks.size()>=424&&g.garden,"Missing content");
    {
        auto before=g.rng;
        for(int i=0;i<10;++i)g.fx("egyptGroan",10);
        expect(g.rng==before,"Sound changed gameplay random sequence");
        for(auto cue:{"Play_Plant_BonkChoy_Impact_Nitro","Play_Plant_BonkChoy_Impact_Final","Play_Plant_BonkChoy_Nitro",
                      "Play_Plant_SnapDragon_Nitro_Start","Play_Plant_SnapDragon_Nitro_Flap","Play_Plant_SnapDragon_Nitro_Fire",
                      "Play_ConveyorBelt_LP","Play_UI_Game_Conveyor_Arrive",
                      "Play_SnapDragon","Play_IcebergLettuce_Freeze","Play_IcebergLettuce_Freeze_PF",
                      "Play_Plant_Potato_Nitro_End","Play_Plant_Bloomerang_Nitro","Play_Plant_Bloomerange_Nitro_LP_End",
                      "Play_UI_LOD_Zombie_Pinata_Drop","Play_UI_LOD_Zombie_Pinata_Break_Basic","Play_PrizePickup"})
            expect(g.audio.clips.contains(cue),"Missing plant or prize sound");
        log<<"Sound variations preserve the gameplay random sequence. Plant and prize events loaded.\n";
    }
    for(auto cue:{"Play_RaZombie_WandActivate","Play_RaZombie_SunSuck","Play_RaZombie_Death",
                  "Play_Zomb_Egypt_Pharaoh_Impact_Hit","Play_Zomb_Egypt_Pharaoh_Impact_Break",
                  "Play_Zomb_Egypt_TombRaiser_Grave_Rise","Play_Zomb_Egypt_Explorer_Mvmt_Burn"})
        expect(g.audio.clips.contains(cue),"Missing Egyptian sound");
    for(auto cue:{"Play_RaZombie_WandActivate","Play_Zomb_Egypt_Pharaoh_Impact_Hit"}){
        auto& layers=g.audio.clips.at(cue).layers;
        expect(layers.size()==1&&g.audio.clips.at(layers.front()).takes.size()>=2,"Missing or duplicate voice layer");
    }
    {
        auto& a=g.audio;
        auto saved=a.soundRng;
        a.soundRng.seed(1363);
        int vocal=0;
        for(int n=0;n<10000;++n)vocal+=a.coffinVocal();
        expect(vocal>=420&&vocal<=580,"Coffin voice probability");
        if(a.engine){
            auto before=a.voices.size();
            for(int i=0;i<256;++i)a.play("Play_Zomb_Egypt_Pharaoh_Impact_Hit");
            auto voice=a.coffin[7];
            expect(voice&&a.voices.size()==before+5,"Coffin knock or voice overlap");
            for(int i=0;i<256;++i)a.play("Play_Zomb_Egypt_Pharaoh_Impact_Hit");
            for(int i=0;i<8;++i)a.play("Play_Zomb_Egypt_Pharaoh_Impact_Break");
            expect(voice==a.coffin[7]&&a.voices.size()==before+8,"Coffin speech restarted or masked a break");
            for(auto& slot:a.coffin)a.stopCue(slot);
        }
        log<<"Pharaoh vocal rolls "<<vocal<<"/10000. Rapid hits, one voice and separate breaks passed.\n";
        a.soundRng=saved;
    }
    for(auto& [id,b]:breeds){
        for(auto event:{b.idleCue,b.damageCue,b.ashCue,b.shockCue})
            if(*event)expect(g.audio.clips.contains(event),"Unresolved zombie property sound");
    }
    for(auto clip:{"Play_Imp_Vox","Play_Captain_Parrot","Play_Parrot_WingFlap","Play_Seagull_DeathSquawk_VO",
                   "Play_BarrelHit","Play_BarrelBreak","Play_CamelPanel_Break","Play_Swashbucklers_Swing",
                   "Play_TombRaiser_Puke","Play_TombRaiser_Throw","Play_Zomb_Global_Nitro_Mvmt_Glow"})
        expect(g.audio.clips.contains(clip),"Missing special zombie sound");
    expect(g.audio.clips.at("Play_Imp_Vox").takes.size()==6&&
           g.audio.clips.at("Play_Zomb_WildWest_Gargantuar_Mvmt_Attack_Throw").layers.size()==2,"Imp and giant layers");
    int pools=0,alternates=0;
    minstd_rand testAudio(13);
    for(auto& [key,clip]:g.audio.clips)if(!clip.takes.empty()){
        ++pools;alternates+=int(clip.takes.size())-1;
        for(int n=0;n<16;++n){
            auto before=clip.recent;
            auto* take=&clip.pick(testAudio);
            expect(!take->pcm.empty()&&find(before.begin(),before.end(),take)==before.end(),"Invalid sound variation");
        }
        clip.recent.clear();
    }
    expect(pools&&g.audio.clips.contains("Play_SpikeWeed_PF"),"Missing Adventure recordings");
    log<<"Sound variations "<<alternates<<" in "<<pools<<" pools passed.\n";
    for(auto cue:{"fastOn","fastOff","foodDrop","foodPickup","foodArm","foodDisarm","Play_Plant_MelonPult_Attack","Play_Plant_MelonPult_Impact","melonFood","twinFood"})
        expect(g.audio.clips.contains(cue),"Missing speed or Plant Food sound");
#ifdef PVZ_JOINED
    expect(g.images.count("opening")&&!g.images.count("castL")&&!g.images.count("castR"),"Original title artwork");
#endif
    capture(g,"title");
    std::wstring requestedUrl;
    g.captureLink=&requestedUrl;
    click(1255,137);
    expect(requestedUrl==L"https://github.com/DeadHaven-dev/PVZ2_WindowPort"&&g.page==Page::Title,"GitHub shortcut");
    g.captureLink=nullptr;
    click(65,50);expect(g.page==Page::News&&g.news==0,"Changelog");
    capture(g,"newest");click(995,660);expect(g.news==1,"Changelog paging");capture(g,"older");
    for(int j=2;j<int(std::size(updates));j++){click(990,652);expect(g.news==j,"Earlier notes");}
    g.escape();click(682,627);
    expect(g.page==Page::Play&&g.level==0,"First Play starts the tutorial");
    click(1090,40);
    expect(g.page==Page::Worlds&&g.skippedTutorial&&g.done.empty(),"Skip without fake clears");
    g.escape();click(682,627);expect(g.page==Page::Worlds,"Play after Skip");
    g.skippedTutorial=false;
    g.done.insert(stages[0].id);
    g.escape();click(682,627);
    expect(g.page==Page::Play&&g.level==1,"Resume next lesson from Play");
    g.pauseGame();click(664,510);
    expect(g.page==Page::Worlds&&g.skippedTutorial&&g.done.size()==1,"Pause skip preserves clears");
    g.skippedTutorial=false;g.done.clear();
    g.done.insert(stages[5].id);
    g.escape();click(682,627);expect(g.page==Page::Worlds,"Existing world player");
    g.done.clear();g.elapsed+=1;capture(g,"worlds");
    g.mx=683;g.my=340;expect(g.holdMap(),"Island drag starts");g.mx-=280;g.moveMap();g.dropMap();
    expect(g.world==2&&!g.mapHeld&&g.page==Page::Worlds,"Island drag release");
    click(930,704);expect(g.world==3,"World paging");
    click(683,704);expect(g.world==6,"World dots");g.elapsed+=1;capture(g,"worlds-middle");
    click(683,624);expect(g.selector.preview==6,"World preview");capture(g,"worlds-detail");
    g.escape();expect(g.page==Page::Worlds&&!g.selector.preview,"Dismiss world preview");
    for(int id=1;id<=worldCount;id++){
        expect(canEnterWorld(id,g.done)==(id==1),"Fresh garden world lock");
        g.focusWorld(id);g.elapsed+=1;
        g.keyDown('I');expect(g.selector.preview==id&&g.done.empty(),"Preview cannot unlock days");
        g.escape();
    }
    click(848,704);expect(g.world==11,"Final world");g.elapsed+=1;capture(g,"worlds-last");
    click(518,704);g.elapsed+=1;click(683,300);expect(g.world==1&&g.page==Page::Days,"Egypt map");
    capture(g,"islands");click(913,709);expect(g.focusDay==6,"Next day");
    click(681,700);g.playFocused();g.start(6);
    expect(g.page==Page::Days&&g.unlocked(5)&&!g.unlocked(6),"Locked Egypt day launched");
    capture(g,"locked-day");
    g.done={"egypt25","pirate1"};
    expect(g.unlocked(29)&&g.unlocked(30)&&!g.unlocked(31),"Sparse clears skipped a day");
    g.done.clear();
    for(int i=5;i<int(std::size(itinerary));++i){
        if(itinerary[i].stage<0)break;
        expect(g.unlocked(i)&&!g.unlocked(i+1),"Adventure frontier");
        g.done.insert(itinerary[i].id);
        expect(g.unlocked(i)&&canEnterWorld(itinerary[i].wi,g.done),"Cleared replay");
        if(i+1<int(std::size(itinerary))&&itinerary[i+1].wi!=itinerary[i].wi)
            expect(canEnterWorld(itinerary[i+1].wi,g.done),"World portal unlock after boss");
    }
    log<<"Progression, replay and sparse saves passed through "<<g.done.size()<<" Adventure days.\n";
    g.done.clear();g.escape();
    click(1070,40);click(243,417);expect(g.page==Page::Play&&g.level==0,"Day selection");
    for(int i=0;i<120;i++)g.tick();
    click(61,109);
    g.mx=1195+(cx(0)-1195)*g.fieldZoom;g.my=672+(cy(2)-672)*g.fieldZoom;
    capture(g,"preview");
    lawn(cx(0),cy(2));expect(g.plants.size()==1&&g.sun==0,"Planting");
    for(int i=0;i<60*200&&g.page==Page::Play;i++){
        g.tick();
        if(i==910)capture(g,"lawn");
        if(!g.drops.empty())lawn(g.drops.back().x,g.drops.back().y);
        if(g.sun>=100&&g.cooldown[0]<=0&&g.plants.size()<4){g.choose(0);g.use(int(g.plants.size()),2);}
    }
    expect(g.page==Page::Won,"Day one playthrough");log<<"Day 1 cleared via gameplay at "<<g.age<<" sec\n";
    for(int i=0;i<110;i++)g.tick();
    expect(g.rewardWaiting(),"Tutorial packet auto-collected");
    capture(g,"reward-drop");click(15,37);g.escape();
    expect(g.rewardWaiting(),"Off-target click skipped packet");
    click(g.rewardLeft(),g.rewardTop());expect(!g.rewardWaiting()&&g.payout>0,"Tutorial packet click");
    for(int i=0;i<78;++i)g.tick();
    capture(g,"reward-zoom");awaitReward();capture(g,"reward");
    // Full lawn encounters use ordinary packets, cooldowns, sun collection
    // and lawnmowers. No direct damage or extra starting currency.
    for(int i=1;i<5;i++){
        click(631,420);
        expect(g.page==Page::Play&&g.level==i,"Lawn progression");
        for(int frame=0;frame<60*240&&g.page==Page::Play;frame++){
            g.tick();
            if(g.age<0||frame%6||g.page!=Page::Play)continue;
            if(!g.drops.empty()){
                auto d=g.drops.back();lawn(d.x,d.y);continue;
            }
            int flowers=0,lanes[5]={};
            for(auto& p:g.plants)if(p.k==1)++flowers;else if(p.k==0||p.k==4)++lanes[p.r];
            int urgent=-1;double score=-9999;
            for(int r=0;r<5;r++)if(g.row(r)){
                double risk=150-500*lanes[r];
                for(auto& z:g.enemies)if(!z.dead&&z.row==r)risk+=150+(1300-z.x)*.5;
                if(risk>score){score=risk;urgent=r;}
            }
            bool produce=flowers<3&&g.cooldown[1]<=0&&g.sun>=50&&(flowers==0||score<300);
            int slot=produce?1:0;
            if(g.sun<seeds[slot].cost||g.cooldown[slot]>0)continue;
            int r=produce?1+flowers:urgent;
            for(int c=produce?0:1;c<5;c++)if(!g.at(c,r)&&!g.stone(c,r)){
                click(64,120+slot*75);lawn(cx(c),cy(r));break;
            }
        }
        log<<"Day "<<i+1<<" "<<(g.page==Page::Won?"cleared":"failed")<<" via gameplay at "<<g.age<<" sec\n";
        expect(g.page==Page::Won,"Lawn playthrough failed");awaitReward();
    }
    expect(g.story&&g.linesLeft==10,"Tutorial taco sequence");
    click(1170,709);
    capture(g,"tutorial-done");click(625,420);expect(g.page==Page::Worlds,"Last lesson continues to Worlds");
    expect(g.nextLesson()==-1,"Completed tutorials must go to Worlds");
    g.go(Page::Title);click(682,620);expect(g.page==Page::Worlds,"Play after tutorial completion");
    size_t frames=0,tweens=0,visible=0;
    for(auto& [key,t]:g.tracks){
        bool hasLayers=false;
        for(size_t j=0;j<t.frames.size();++j){
            auto& a=t.frames[j];auto& b=t.frames[(j+1)%t.frames.size()];++frames;
            for(size_t k=0;k<a.size();++k){
                auto& l=a[k];hasLayers|=l.opacity>0;
                int pair=t.following.empty()?(a.size()==b.size()?int(k):-1):t.following[j][k];
                expect(pair<0||(size_t(pair)<b.size()&&(t.following.empty()||b[pair].mask==l.mask)),"Layer identity mismatch");
                auto sample=pair>=0?Track::sample(l,b[pair],.5f):l;
                auto& m=sample.mat;
                expect(isfinite(m._11+m._12+m._21+m._22+m._31+m._32+sample.opacity)&&sample.tile<g.tiles.size()
                       &&sample.opacity>=0&&sample.opacity<=1,"Invalid animated layer");
                if(m._31!=l.mat._31||m._32!=l.mat._32)++tweens;
            }
        }
        visible+=hasLayers;
        if(!hasLayers)log<<"Empty clip "<<key<<"\n";
    }
    log<<"Validated "<<visible<<"/"<<g.tracks.size()<<" visible tracks, "<<frames<<" source frames, "<<tweens<<" moving layer midpoints.\n";
    expect(tweens>1000&&visible==g.tracks.size(),"Missing animation motion or artwork");
    int moving=0,delayed=0,alternate=0,spinning=0,wrecks=0,links=0;
    set<int> depths;
    for(size_t k=0;k<std::size(pieces);++k){
        auto& p=pieces[k];depths.insert(p.depth);
        auto a=WorldScenery::position(p,12,41,683,390);
        auto b=WorldScenery::position(p,-388,241,683,390);
        double speed=parallaxSpeeds[p.depth+4];
        expect(abs(b.x-a.x+400*speed)<.005&&abs(b.y-a.y-200*speed)<.005,"Parallax travel");
        spinning+=p.rate!=0;
        if(p.motion<0)continue;
        SceneryPlayer state;state.bind(p,g,unsigned(k));++moving;
        auto& motion=mapMotions[p.motion];
        double at=0;
        if(motion.afterBoss){
            ++wrecks;
            expect(!state.sample(0,false,at)&&state.sample(0,true,at)==state.clips.front()&&
                state.sample(30,true,at)==state.clips.back(),"Pirate wreck state");
            continue;
        }
        delayed+=motion.delayMax>0;
        alternate+=state.clips.size()>1;
        set<const Track*> seen;
        for(size_t j=0;j<=state.clips.size();++j){
            auto clip=state.sample(j?state.next:0,false,at);seen.insert(clip);
            expect(clip&&at>=0&&state.rest>=motion.delayMin&&state.rest<=motion.delayMax,"Scenery clock");
            if(state.rest>0){
                auto frozen=state.sample(state.next-state.rest*.5,false,at);
                expect(frozen==clip&&abs(at-(clip->frames.size()-1.)/clip->fps)<1e-5,"Scenery replay hold");
            }
        }
        expect(seen.size()==state.clips.size(),"Skipped scenery variant");
    }
    for(auto& [id,t]:g.tracks)for(size_t j=0;j<t.following.size();++j)
        if(t.frames[j].size()!=t.frames[(j+1)%t.frames.size()].size())
            for(int pair:t.following[j])links+=pair>=0;
    expect(moving>0&&delayed&&alternate&&spinning&&wrecks==2&&links&&depths.size()==15,"Incomplete map data");
    log<<"Scenery "<<moving<<" animated placements, "<<delayed<<" timed, "<<alternate<<" alternate idles, "
       <<spinning<<" rotating, "<<wrecks<<" wrecks, "<<depths.size()<<" depth layers, "<<links<<" links across particle changes.\n";
    int stops=0,blocked=0,choosers=0;
    for(int w=0;w<=worldCount;++w){
        g.world=w;g.go(Page::Days);
        int first=g.firstStop(),last=g.lastStop();g.focusMap(first);
        if(w){
            g.focusMap(last,true);
            expect(g.panX==g.cameraX&&g.panY==g.cameraY&&g.focusAt==g.elapsed+g.panDuration,"Discontinuous camera");
            g.focusMap(first);
        }
        captureRoute(g,stages[itinerary[first].stage].world);
        if(w){
            auto name=stages[itinerary[first].stage].world;
            g.focusMap(last);g.done.insert(itinerary[last].id);
            capture(g,"cleared-"+name);g.done.erase(itinerary[last].id);
            g.focusMap(first);
        }
        for(int k=first;k<=last;++k){
            auto& d=itinerary[k];++stops;
            expect(g.focusDay==k&&d.wi==w&&d.day==k-first+1,"Missing route marker");
            if(d.stage<0){
                ++blocked;click(681,700);
                expect(g.page==Page::Days&&g.focusDay==k,"Preview started a level");
            }else expect(stageDay[d.stage]==k&&stages[d.stage].id==d.id,"Map linked to the wrong stage");
            if(k==last||k==(first+last)/2){
                g.focusMap(k);
                string name=stages[itinerary[first].stage].world;
                if(w&&k==last){
                    capture(g,"arrive-"+name);
                    g.elapsed+=g.duration("hologram/open")+.25;
                }
                capture(g,(k==last?"end-":"middle-")+name);
            }
            g.turn(1);g.elapsed+=.4;
        }
        expect(g.focusDay==last,"Map crossed world boundary");
        if(w){
            click(683-12*(daysPerWorld[w]-1),628);
            expect(g.focusDay==first,"Map jump");
            g.focusMap(first);g.mx=683;g.my=390;
            expect(g.holdMap(),"Grab island");g.mx-=560;g.moveMap();g.dropMap();
            expect(g.page==Page::Days&&g.focusDay>first&&!g.mapHeld,"Drag started a battle");
        }
    }
    log<<"Maps "<<stops<<" stops, "<<blocked<<" previews, "<<std::size(pieces)<<" pieces, "<<std::size(decorations)<<" decorations.\n";
    expect(stops==317&&blocked==0&&int(std::size(stages))==stops,"Route count");
    {
        // Exercise the real timeline once for every route before fast entry
        // skips it in the isolated combat tests below.
        auto saved=g.rng;g.sceneryRng.seed(917);g.quickEntry=false;
        for(auto id:{"streetPan","viewPress","viewRelease","chooserUp","chooserDown","unseed","letsRock","rockVoice3","warn","siren"})
            expect(g.audio.clips.contains(id),"Missing intro audio");
        for(auto key:{"basic","egypt","pirate","cowboy","future","lostcity","dark","beach","dino"})
            expect(g.audio.clips.at("street"+string(key)).takes.size()>=5,"Missing crowd voices");
        auto step=[&](int n){while(n--)g.tick();};
        using Cam=Game::Pan;
        for(int j=1;j<=5;++j)expect(g.lookup("streetEye/idle"+to_string(j))&&
            g.lookup("streetEye/eyemove"+to_string(j)),"Missing street button");
        int visits=0,previewCount=0;
        for(int i=0;i<int(size(stages));++i){
            if(stages[i].exercise=="Cannon")continue;
            g.loadStage(i,true);
            auto& s=g.stage();
            expect(g.pan==Cam::Out&&g.page==Page::Chooser&&g.wave==0,"Camera skipped");
            expect(g.crowd.size()==s.street.lineup.size(),"Wrong crowd");
            for(auto& z:g.crowd){
                if(!g.lookup(z.key))throw runtime_error("Street animation missing "+s.id+" "+z.key);
                ++previewCount;
            }
            auto startRng=g.rng;
            int planted=int(g.plants.size()),live=int(g.enemies.size()),bank=g.sun;
            if(s.id=="egypt2"){
                expect(planted==17&&g.crowd.size()==7&&live==0,"Egypt preview duplicated actors");
                capture(g,"street-start");
            }
            step(71);expect(!g.streetCalls,"Early crowd audio");step(1);
            expect(g.streetCalls==1&&!g.wave&&!g.age,"Missing camera cue");
            step(18);
            if(s.id=="egypt14"||s.id=="modern10"||s.id=="beach30"||s.id=="pirate5")capture(g,s.id+"-street");
            if(s.choose){
                step(108);expect(g.pan==Cam::Picking&&g.streetCalls==6&&g.deck.empty(),"Chooser arrival");
                auto savedCrowd=g.crowd.size();
                for(int j=0;j<g.traySize();++j)g.pickSeed(g.available[j]);
                auto team=g.deck;
                if(s.id=="egypt2"){
                    click(1316,123);step(90);expect(g.pan==Cam::Inspect&&g.crowd.size()==savedCrowd,"View street");
                    capture(g,"street-view");g.keyDown(VK_TAB);step(90);
                    expect(g.pan==Cam::Picking&&team==g.deck,"Restored tray");
                }
                expect(g.sun==bank&&g.rng==startRng&&int(g.plants.size())==planted&&
                       int(g.enemies.size())==live&&!g.wave&&!g.age,"Street advanced battle");
                g.keyDown(VK_RETURN);step(119);
                expect(g.pan==Cam::Back&&!g.wave&&!g.age,"Early wave during camera return");
                step(1);
            }else if(!s.street.skip)step(102);
            expect(g.page==Page::Play&&g.pan==Cam::Off&&g.crowd.empty()&&!g.wave,"Camera handoff");
            ++visits;g.audio.gc();
        }
        g.loadStage(6,true);click(260,40);
        expect(g.pan==Cam::Picking&&g.deck.empty(),"Click through to tray");
        for(int j=0;j<g.traySize();++j)g.pickSeed(g.available[j]);
        g.beginBattle();g.keyDown(VK_RETURN);
        expect(g.page==Page::Play&&!g.wave&&g.age<0&&g.plants.size()==17,"Skip pan");
        step(109);expect(g.age<0&&!g.wave,"Early countdown");step(1);
        expect(g.wave==1&&g.enemies.size()==3,"Countdown release");
        g.rng=saved;g.quickEntry=true;
        log<<"Street introductions "<<visits<<" with "<<previewCount<<" previews, manual tray, camera timing and wave gate passed.\n";
    }
    auto playStage=[&](int index,bool dialogue=false){
        if(g.unlocked(stageDay[index]))g.start(index);
        else g.loadStage(index); // Test isolated imported stages beyond a map preview.
        if(g.lesson!=Game::Lesson::Off)click(1170,709);
        auto scene=g.done.contains(g.stage().id)?g.stage().replayIntro:g.stage().firstIntro;
        expect(g.linesLeft==scene.count&&(!scene.count||g.story==conversations+scene.offset),"Wrong day introduction");
        if(g.story&&dialogue)return;
        if(g.story)click(1170,709);
        if(g.inLesson())click(1170,709);
        if(g.stage().choose){
            expect(g.page==Page::Chooser&&g.deck.empty()&&g.selected==-1,"Automatic pick");
            expect(g.audio.music==g.preGameMusic(),"Wrong seed selection music");
            g.tick();click(260,40);expect(g.page==Page::Chooser&&g.age==0,"Started an empty tray");
            click(g.seedX(1)+22,g.seedY(1)+24);click(g.seedX(0)+22,g.seedY(0)+24);
            click(76,g.slotY(0)+30);expect(g.deck==vector<int>{g.available[0]},"Remove tray slot");
            click(g.seedX(0)+22,g.seedY(0)+24);
            expect(g.deck.empty(),"Remove via packet");
            vector<int> expected;
            for(int j=g.traySize()-1;j>=0;--j){
                click(g.seedX(j)+22,g.seedY(j)+24);expected.push_back(g.available[j]);
            }
            click(260,40);
            expect(g.deck==expected&&g.cooldown.size()==expected.size()&&g.selected==-1,"Plant order");
        }
        expect(g.page==Page::Play&&!g.story,"Enter battle");
    };
    {
        auto saved=g.rng;auto wins=g.done;auto bank=g.host.wallet;
        for(auto key:{"silverCoin/animation","goldCoin/animation"})
            expect(g.lookup(key)&&g.lookup(key)->loop,"Coin spin");
        for(auto cue:{"Play_MoneyFalls","Play_UI_Game_Reward_Coin"})
            expect(g.audio.clips.contains(cue),"Coin audio");
        expect(g.images.contains("coinBank"),"Coin counter");
        g.host.wallet={73,0,83};
        playStage(6);
        expect(g.coinSlots.empty()&&!g.host.wallet.thirds,"Loot on Egypt 2");
        playStage(5);
        auto rolls=g.coinSlots;
        auto laneRng=g.rng;
        g.reserveCoins();
        expect(rolls.size()==5&&g.host.wallet.thirds==7&&laneRng==g.rng,"Duplicate loot interval");
        int silver=0;
        for(auto& wave:rolls)for(auto k:wave)if(k==1)++silver;
        expect(silver>=1&&silver<=6,"Silver interval");
        g.host.wallet.thirds=0;playStage(5);
        expect(rolls==g.coinSlots,"Changed roll on reload");
        g.age=4;g.coinSlots[0]={1,2};g.sendWave();
        expect(g.enemies.size()==2&&g.enemies[0].coin==1&&g.enemies[1].coin==2&&g.enemies[0].food,"Carrier overlap");
        for(auto& e:g.enemies){e.x=cx(e.coin*2);g.hurt(e,50000);g.hurt(e,50000);}
        expect(g.coins.size()==2&&g.drops.size()==1&&g.host.wallet.balance==73,"Duplicate loot");
        for(int i=0;i<80;++i)g.tickCoins();
        expect(!g.coins[0].z&&!g.coins[1].z,"Coin landing");
        capture(g,"coin-drop");g.open(window);
        lawn(g.coins[1].x,g.coins[1].top());
        expect(g.host.wallet.balance==173,"Gold collection");
        g.keyDown('C');g.keyDown('C');g.keyDown('C');
        expect(g.food==1&&g.host.wallet.balance==183,"Keyboard pickup or repeated credit");
        for(int i=0;i<65;++i)g.tickCoins();
        expect(g.coins.empty()&&g.visibleCoins()==183,"Bank flight");
        g.dropCoin(g.enemies[0]);g.coins[0].age=7.49;g.tickCoins();
        expect(g.coins.empty()&&g.host.wallet.balance==183,"Expired coin");
        g.enemies.clear();g.mower[2]=1400;
        g.coins.push_back({2,700,450,0});g.finish(true);
        expect(g.host.wallet.balance==323&&g.payout>0,"Victory collection and four ready mowers");
        for(int i=0;i<180;++i)g.tick();
        expect(g.rewardWaiting()&&g.mower[0]==371&&g.visibleCoins()==183,"Reward wait, mower or coin display");
        capture(g,"egypt1-drop");g.open(window);
        g.keyDown(VK_SPACE);
        expect(!g.rewardWaiting()&&g.payout>0,"Keyboard reward");
        click(3,3);g.keyDown(VK_RETURN);
        for(int i=0;i<64;++i)g.tick();
        expect(g.mower[0]==1400&&g.mower[4]==371,"Mower order");
        capture(g,"mower-poof");g.open(window);
        for(int i=0;i<18;++i)g.tick();
        expect(count(g.mower.begin(),g.mower.end(),1400.)==5,"Remaining mowers not cleared");
        capture(g,"coin-shower");g.open(window);
        awaitReward();g.settleCoins(true);
        expect(g.coins.empty()&&g.host.wallet.balance==323,"Victory payout duplicated");
        playStage(5);
        g.coins.push_back({2,700,450,0});g.finish(false);
        expect(g.coins.empty()&&g.host.wallet.balance==323,"Loss credited uncollected loot");
        g.host.wallet=bank;g.rng=saved;g.done=wins;
        log<<"Adventure loot intervals, Plant Food overlap, gold and silver pickups, expiry, mower rewards and losses passed.\n";
    }
    {
        using Step=Game::Lesson;
        g.start(5);
        expect(g.stage().foodIntro&&g.lesson==Step::Intro&&g.food==3&&g.plants.size()==1&&g.at(2,2),"Plant Food introduction");
        expect(g.story==conversations+foodWelcome.offset&&g.linesLeft==9,"Day 1 first visit dialogue");
        for(int i=0;i<180;++i)g.tick();
        expect(g.enemies.empty()&&!g.age,"Day 1 dialogue advanced the wave");
        capture(g,"egypt1-penny");
        for(int j=0;j<foodWelcome.count;++j){
            auto& line=conversations[foodWelcome.offset+j];
            expect(g.story==&line&&g.audio.clips.contains(line.voice),"Day 1 voice");
            for(int i=0;i<3;++i)g.tick();
            g.keyDown(VK_RETURN);
        }
        for(int i=0;i<180;++i)g.tick();
        expect(g.lesson==Step::Feed&&g.enemies.size()==4&&g.enemies.back().food&&!g.wave,"Demo wave");
        capture(g,"egypt1-feed");
        g.mx=42;g.my=721;expect(g.pressFood(),"Pick up Plant Food");
        g.mx=1195+(cx(2)-1195)*g.fieldZoom;g.my=672+(cy(2)-672)*g.fieldZoom;
        capture(g,"egypt1-target");g.releaseFood();g.keyDown('E');g.use(2,2);
        expect(g.lesson==Step::Volley&&g.food==2&&g.selected==-1,"Demo drag or double spend");
        for(int i=0;i<480&&g.drops.empty();++i)g.tick();
        expect(g.lesson==Step::Pickup&&g.drops.size()==1&&!g.wave,"Demo carrier drop");
        for(int i=0;i<780;++i)g.tick();
        expect(g.enemies.empty()&&g.drops.size()==1&&!g.wave,"Expired tutorial leaf or premature normal wave");
        auto leaf=g.lookup("food/idle");
        expect(leaf&&leaf->pivotX==225&&leaf->pivotY==225&&abs(leaf->scale-.64)<.001,
               "Plant Food must use the PAM pivot, not the trails' bounding box");
        capture(g,"egypt1-pickup");lawn(g.drops.front().x,g.drops.front().y);
        expect(g.lesson==Step::Next&&g.food==3,"Demo collection");
        for(int i=0;i<21;++i)g.tick();
        expect(!g.story&&!g.collecting.empty(),"Dialogue covered first leaf flight");
        capture(g,"plant-food-collect");g.open(window);
        for(int i=21;i<60;++i)g.tick();
        expect(g.collecting.empty()&&g.story&&g.story->words==foodQuestion,"Plant Food follow up");
        click(1170,710);expect(g.page==Page::Chooser&&g.deck.empty(),"Demo chooser handoff");
        for(int i=0;i<g.traySize();++i)g.pickSeed(g.available[i]);
        g.beginBattle();
        expect(g.page==Page::Play&&g.plants.size()==3&&g.at(2,2)&&g.at(2,2)->k==0&&g.at(5,1)&&g.at(5,3)&&
               !g.at(6,2)&&g.food==3&&!g.wave&&g.enemies.empty(),"Demo lawn handoff");
        g.age=0;capture(g,"egypt1-handoff");
        log<<"Egypt Day 1 Plant Food lesson, drag, carrier, pickup, chooser and handoff passed.\n";
    }
    {
        auto saved=g.rng;
        playStage(6,true);
        expect(g.story==conversations+g.stage().firstIntro.offset&&g.stage().unlimitedPowers,"Day 2 power intro");
        auto ticks=[&](int count){for(int i=0;i<count;++i)g.tick();};
        ticks(190);expect(!g.wave&&g.enemies.empty(),"Spawn during power intro");
        click(600,400);ticks(126);capture(g,"egypt2-dave");
        expect(g.story==conversations+g.stage().firstIntro.offset+1&&g.audio.clips.contains(g.story->voice),"Day 2 Dave voice");
        g.keyDown(VK_RETURN);
        expect(g.page==Page::Chooser&&g.deck.empty()&&g.plants.size()==17,"Day 2 dialogue must precede seed selection");
        for(int i=0;i<g.traySize();++i)g.pickSeed(g.available[i]);
        g.beginBattle();ticks(110);
        expect(g.plants.size()==17,"Day 2 duplicated opening plants");
        expect(g.wave==1&&g.enemies.size()==3,"Day 2 opening mummies");
        g.plants.clear();g.enemies.clear();g.waveTimer=45;g.threshold=-1;
        g.spawn("mummy_armor2",2,cx(6));g.spawn("mummy",1,cx(5));
        click(975,729);lawn(cx(0),cy(4));ticks(6);
        expect(g.power.left==0&&g.iceShots.empty(),"Snow spent on empty space");
        g.powerMove(cx(6),cy(2));ticks(12);
        expect(g.iceShots.size()==2&&abs(g.power.left-3.8)<.001,"Snow burst cadence");
        g.releasePower();ticks(34);
        expect(g.enemies[0].chill>9||g.enemies[0].dead,"Snowball missed mummy");
        expect(!g.enemies[1].chill&&!g.enemies[1].dead,"Snowball struck a different lane");
        ticks(194);expect(g.power.kind<0&&!g.power.held,"Snow timer");
        g.enemies.clear();g.spawn("mummy_armor2",0,cx(6));
        click(1070,720);lawn(cx(6)-35,cy(0)-40);g.powerMove(cx(6)+35,cy(0)-40,true);
        expect(g.enemies.front().flick.time>0&&g.power.left==3.5,"Flick first toss");
        ticks(26);capture(g,"egypt2-flick");
        auto& target=g.enemies.front();
        double y=g.viewY(g.targetY(target));
        expect(y<topY,"Flick did not clear the first row");
        lawn(target.x-36,y);g.powerMove(target.x+36,y,true);
        expect(target.flick.off,"Flick follow-up");
        ticks(184);expect(g.power.kind<0&&g.enemies.empty(),"Flick off and expiry");
        g.spawn("mummy_armor2",1,cx(5));g.spawn("mummy",2,cx(5));
        click(1165,720);click(1165,720);expect(g.power.kind<0,"Cancel power");
        click(1165,720);lawn(cx(5),cy(1));ticks(12);capture(g,"egypt2-zap");
        auto& z=g.enemies.front();double heldHP=z.armor;
        expect(heldHP<z.b->armor&&g.enemies.back().hp==g.enemies.back().b->hp,"Zap touched two lanes");
        g.releasePower();ticks(30);
        expect(z.armor==heldHP&&!g.audio.wizard,"Released zap still active");
        lawn(cx(5),cy(2));ticks(11);expect(g.enemies.back().dead,"Zap reacquire");
        g.pauseGame();double left=g.power.left;ticks(30);g.pauseGame();
        expect(left==g.power.left&&!g.power.held,"Paused gesture");
        ticks(67);expect(g.power.kind<0&&!g.audio.wizard,"Zap timer");
        g.done.insert("egypt2");playStage(6,true);
        expect(g.story==conversations+g.stage().replayIntro.offset&&g.linesLeft==1,"Power replay");
        g.done.erase("egypt2");g.rng=saved;
        log<<"Egypt Day 2 voiced intro, spawn gate, snowballs, two-swipe toss, zap and expiry passed.\n";
    }
    {
        auto saved=g.rng;auto wins=g.done;auto bank=g.host.wallet;
        auto ticks=[&](int n){while(n-->0)g.tick();};
        auto choose=[&](){
            expect(g.page==Page::Chooser&&g.deck.empty(),"Assist preset a plant");
            for(int j=0;j<g.traySize();++j)g.pickSeed(g.available[j]);
            g.beginBattle();
        };
        for(auto key:{"foodBuy","Play_UI_Game_Give_Coins","powerFlameLoop","powerFlameStop","flameTorch0","flameTorch1","flameTorch2"})
            expect(g.audio.clips.contains(key),"Missing Assist recording");
        for(auto key:{"powerFire/animation","powerFire/animation2","fireCell/animation2"})
            expect(g.lookup(key)&&g.lookup(key)->loop,"Power Flame loop");
        g.done={"egypt1","egypt2","egypt3"};
        g.host.wallet={42};playStage(7);g.age=1;g.keyDown('B');
        expect(!g.foodOffer&&!g.showPowers(),"Disabled Assist");
        g.host.assist=true;g.done.clear();playStage(5);g.age=1;
        expect(!g.showPowers()&&!g.offerLeaf(),"Assist before the unlock");
        g.done={"egypt1","egypt2"};g.loadStage(7);
        ticks(61);
        expect(g.story&&g.linesLeft==3&&!g.wave&&!g.entered&&g.deck.empty(),"Day 3 lesson order");
        g.nextLine(true);expect(g.coins.size()==5&&g.host.wallet.balance==42,"Gift before collection");
        ticks(35);g.keyDown('C');ticks(80);
        expect(g.host.wallet.balance==4042&&g.host.wallet.introPaid&&g.coins.empty(),"Day 3 coin grant");
        click(g.foodWidth()+20,719);
        expect(g.foodOffer&&!g.food,"Day 3 offer");capture(g,"assist-food");g.open(window);
        click(g.foodWidth()+20,605);
        expect(g.food==1&&g.host.wallet.balance==4042&&!g.foodOffer,"Day 3 free Plant Food");
        ticks(299);expect(g.inAssist()&&!g.wave,"Day 3 confirmation timer");ticks(1);choose();
        ticks(110);
        expect(g.food==1&&!g.offerLeaf()&&g.showPowers(),"Premature Plant Food store");
        g.loadStage(7,true);ticks(61);g.nextLine(true);
        expect(g.coins.empty()&&g.offerLeaf()&&g.host.wallet.balance==4042,"Retry paid twice");
        g.done.insert("egypt3");playStage(7);ticks(110);
        g.keyDown('B');g.keyDown(VK_ESCAPE);
        expect(!g.foodOffer&&!g.food&&g.host.wallet.balance==4042,"Cancelled leaf purchase");
        g.keyDown('B');g.keyDown(VK_RETURN);
        expect(g.food==1&&g.host.wallet.balance==3042,"Paid leaf purchase");
        g.food=g.foodSlots;g.keyDown('B');expect(!g.foodOffer,"Full meter");
        g.loadStage(9);choose();
        expect(g.story&&g.showPowers()&&g.linesLeft==2&&g.entered&&!g.wave,"Day 5 power intro");
        ticks(180);expect(!g.wave,"Day 5 spawn while reading");g.nextLine(true);
        expect(g.age<0&&!g.story&&!g.inAssist(),"Day 5 return from tutorial");
        g.done.insert("egypt5");playStage(9);ticks(110);g.waveTimer=45;
        g.enemies.clear();g.spawn("mummy_armor2",2,cx(6));
        click(1160,728);lawn(cx(0),cy(4));ticks(6);
        expect(!g.power.left&&g.host.wallet.balance==3042,"Charged on miss");
        g.powerMove(cx(6),cy(2));ticks(9);g.releasePower();
        expect(g.host.wallet.balance==2242&&g.power.left>0,"Charged per frame");
        g.endPower();g.host.transact=[](int,Wallet&){return false;};
        click(1070,720);lawn(cx(6)-35,cy(2)-40);g.powerMove(cx(6)+35,cy(2)-40,true);
        expect(g.host.wallet.balance==2242&&!g.enemies.front().flick.time&&g.power.kind<0,"Unpaid toss");
        g.host.transact={};
        playStage(80);ticks(110);g.waveTimer=45;
        g.plants.clear();g.enemies.clear();g.plant(4,2,0);g.freezePlant(4,2,true);g.at(4,2)->ice=100;
        g.spawn("mummy_armor2",2,cx(5));
        click(975,729);lawn(cx(4),cy(2));ticks(31);
        expect(g.power.kind==Game::Flame&&g.power.burning&&g.fires.size()==1&&g.host.wallet.balance==1042,"Power Flame activation");
        expect(!g.at(4,2)->ice&&g.enemies.front().armor<g.enemies.front().b->armor,"Power Flame heat");
        for(int c:{5,6,7}){g.powerMove(cx(c),cy(2));ticks(8);}
        capture(g,"assist-flame");g.open(window);
        g.releasePower();expect(!g.power.burning&&!g.audio.wizard,"Torch release");
        double hp=g.enemies.front().armor+g.enemies.front().hp;
        ticks(6);expect(hp>g.enemies.front().armor+g.enemies.front().hp,"Burning tile");
        ticks(70);click(975,729);
        expect(g.power.kind<0&&g.denied>0&&g.host.wallet.balance==1042,"Insufficient coins");
        ticks(252);expect(g.fires.empty(),"Ground fire expiry");
        g.host.assist=false;g.host.wallet=bank;g.done=wins;g.rng=saved;
        log<<"Assist progression, gift, free and paid Plant Food, wallet failures, Power Flame and ground fire passed.\n";
    }
    for(auto& line:conversations){
        expect(g.audio.clips.contains(line.voice),"Missing dialogue recording");
        if(line.speaker!=2){
            DWRITE_TEXT_METRICS m{};
            check(g.speechLayout(line.words,line.speaker==1)->GetMetrics(&m));
            expect(m.height<=156.1f&&m.width<=331.1f,"Story text overflows");
        }
    }
    expect(g.audio.clips.at("Play_VO_CrazyDave_Emote_Shout").takes.size()==2,"Dave Shout variation");
    {
        auto saved=g.rng;
        auto wins=g.done;
        g.done.insert("egypt1");
        playStage(6);
        g.finish(true);awaitReward();click(680,420);
        if(g.page==Page::Won)click(680,420);
        expect(g.page==Page::Days&&g.world==1&&g.focusDay==7,"Egypt Day 2 map handoff");
        playStage(7);
        g.finish(true);awaitReward();
        expect(g.story&&g.linesLeft==3&&g.firstClear&&g.done.contains("egypt3"),"Day 3 outro");
        for(int j=0;j<180;++j)g.tick();
        capture(g,"egypt3-outro");
        click(680,420);expect(g.linesLeft==2&&g.page==Page::Won,"Conversation skipped reward");
        g.keyDown(VK_RETURN);expect(g.linesLeft==2,"Double advance");
        auto advance=[&](){for(int i=0;i<3;++i)g.tick();g.keyDown(VK_RETURN);};
        advance();advance();
        expect(!g.story&&g.page==Page::Won&&g.advanceDay(),"Day 3 unlock");
        click(680,420);
        expect(g.level==8&&g.story&&g.linesLeft==2&&g.stage().belt,"Egypt 3 to 4 dialogue");
        click(1170,709);g.finish(false);click(680,420);
        expect(!g.story&&g.page==Page::Play&&g.level==8&&g.age<0,"Retry repeated the intro");
        g.pinatas.clear();
        g.finish(true);awaitReward();
        expect(g.showingPrize&&g.pinatas.at("egypt4").coins==5000&&g.pinatas.at("egypt4").packets.empty()&&
               stampSets[0].owned(g.pinatas)==1&&!g.pinatas.at("egypt4").setBonus,"Egypt Day 4 prize");
        capture(g,"egypt4-pinata");click(680,420);
        for(int i=0;i<180;++i){
            g.tick();
            if(i==19)capture(g,"egypt4-burst");
        }
        expect(g.prizesReady(),"Day 4 reveal");capture(g,"egypt4-packets");
        click(680,650);
        expect(g.page==Page::Days&&g.focusDay==9,"Day 4 map handoff");
        click(1140,704);
        expect(g.packetPage==0&&g.lastPacketPage()==11,"World stamps");
        capture(g,"egypt4-collection");g.escape();
        expect(g.page==Page::Days&&g.packetPage<0,"Packet inventory exit");
        playStage(8);g.finish(true);
        expect(!g.showingPrize&&stampSets[0].owned(g.pinatas)==1,"Replay duplicated a pinata");
        playStage(7);g.finish(true);
        expect(!g.story&&!g.firstClear&&g.advanceDay(),"Forced replay link");
        g.done.insert("egypt5");g.done.insert("egypt6");
        playStage(11);g.finish(true);expect(g.advanceDay(),"Main route first win");
        playStage(11);g.finish(true);expect(!g.advanceDay(),"Replay advanced the route");
        awaitReward();click(680,420);expect(g.page==Page::Days&&g.focusDay==11,"Replay map focus");
        playStage(29,true);
        expect(g.story&&g.linesLeft==5&&g.speakersMask==3,"Egypt boss story");
        for(int i=0;i<3;++i)advance();
        expect(g.speakersMask==4&&g.leaving==3&&g.story->speaker==2,"Boss speaker transition");
        for(int i=0;i<210;++i)g.tick();
        expect(!g.boss.t&&!g.wave&&g.lineAge>0,"Boss started during dialogue");
        capture(g,"egypt25-zomboss");
        click(1170,709);g.tick();
        expect(!g.story&&g.boss.t>0,"Boss stuck after dialogue");
        g.finish(true);awaitReward();expect(g.linesLeft==4,"Boss outro");
        click(1170,709);click(680,420);
        expect(g.page==Page::Days&&g.world==1&&g.focusDay==29,"Boss map handoff");
        g.rng=saved;g.done=wins;
        log<<std::size(conversations)<<" story lines, voice clips, first visits, restarts, rewards and map handoffs passed.\n";
    }
    {
        auto saved=g.rng;
        auto wins=g.done;
        using Mode=Game::Lesson;
        using State=Game::Phase;
        auto ticks=[&](int n){while(n-->0)g.tick();};
        auto point=[&](int c,int r){
            g.mx=1195+(cx(c)-1195)*g.fieldZoom;g.my=672+(cy(r)-672)*g.fieldZoom;
        };
        auto practice=[&](const string& id,Mode want){
            auto stage=find_if(begin(stages),end(stages),[&](const Stage& s){return s.id==id;});
            expect(stage!=end(stages),"Missing lesson level");
            int index=int(stage-begin(stages));
            g.done.insert(id);g.loadStage(index);
            if(g.story)g.nextLine(true);
            expect(g.lesson==Mode::Off&&g.plants.size()==(stage->choose?stage->init.size():5),"Lesson on replay");
            g.done.erase(id);g.loadStage(index);
            expect(g.story&&g.enemies.empty()&&!g.wave,"Lesson dialogue");
            g.nextLine(true);
            expect(!g.story&&g.lesson==want&&!g.wave&&g.deck.empty(),"Exercise handoff");
        };
        auto handoff=[&](int plants){
            for(int j=0;j<3900&&g.page==Page::Play&&!g.story;++j)g.tick();
            expect(g.page==Page::Chooser&&!g.story&&g.deck.empty()&&int(g.plants.size())==plants&&
                   g.enemies.empty()&&!g.wave&&!g.food&&g.sun==g.savedSun,"Lesson to chooser");
            for(int j=0;j<g.traySize();++j)g.pickSeed(g.available[j]);
            g.beginBattle();
            expect(g.page==Page::Play&&!g.story&&g.age<0&&g.waveTimer==g.stage().first&&
                   int(g.plants.size())==plants&&g.enemies.empty(),"Lesson leaked into wave one");
        };
        practice("pirate12",Mode::Cannon);
        expect(!g.gallery&&g.plants.size()==1&&g.at(1,2)&&g.enemies.size()==1&&g.enemies[0].row==2,"Test gull");
        for(int j=0;j<2400&&!g.story;++j)g.tick();
        expect(g.story==conversations+cannonRetry.offset&&!g.wave&&g.page==Page::Play,"Trial gull retry");
        g.nextLine(true);
        expect(g.story==conversations+cannonWelcome.offset&&g.plants.size()==1,"Trial cannon restart");
        g.nextLine(true);ticks(508);
        capture(g,"pirate12-lesson");
        lawn(cx(1),cy(2));
        for(int j=0;j<420&&!g.gallery;++j)g.tick();
        expect(g.gallery&&g.plants.size()==5&&g.waveTimer==2&&!g.cannonScore&&!g.cannonShots&&!g.wave,"Trial cannon scoring");
        ticks(119);expect(!g.wave,"Early gallery");g.tick();expect(g.wave==1,"Missing gallery wave");
        log<<"Cannon lesson, retry, scoring and live wave passed.\n";
        practice("cowboy1",Mode::Cart);
        ticks(800);expect(g.at(2,2)&&!g.wave&&g.enemies.empty(),"Cart lesson advanced early");
        point(2,2);expect(g.holdCell(),"Cart hold");point(3,4);g.moveCell(false);g.moveCell(true);
        expect(g.at(2,3)&&g.enemies.size()==1&&g.enemies[0].row==3,"Cart drag or cowboy");
        ticks(516);capture(g,"cowboy1-lesson");handoff(1);
        expect(g.at(2,3)&&g.stage().waves[0].spawn[0].row==2,"Cart handoff or first cowboy");
        log<<"Mine cart drag and first cowboy passed.\n";
        practice("future1",Mode::Tile);
        ticks(74);expect(g.plants.empty(),"Early tile plant");
        g.tick();expect(g.at(1,2)&&g.plants.size()==1,"First tile plant");
        ticks(30);expect(g.at(1,0)&&g.plants.size()==2&&!g.food,"Second tile plant");
        ticks(15);expect(g.food==1&&!g.wave,"Power Tile leaf");
        g.keyDown('E');lawn(cx(1),cy(2));ticks(14);
        expect(g.at(1,0)->burst>0&&!g.food&&g.phase==State::Volley,"Power Tile transfer");
        ticks(345);expect(g.enemies.empty(),"Early bucketheads");g.tick();
        expect(g.enemies.size()==2&&g.enemies[0].row==0&&g.enemies[1].row==2&&g.food==1,"Power Tile targets");
        ticks(410);capture(g,"future1-lesson");
        g.at(1,0)->hp=0;
        g.tick();expect(g.story==conversations+tileRetry.offset&&!g.wave,"Tile failure");
        g.nextLine(true);ticks(120);g.keyDown('E');lawn(cx(1),cy(2));ticks(770);
        g.keyDown('E');lawn(cx(1),cy(0));handoff(2);
        log<<"Linked tile volley and bucketheads passed.\n";
        practice("future17",Mode::Grass);
        for(int j=0;j<4100&&!g.story;++j)g.tick();
        expect(g.story==conversations+grassRetry.offset&&!g.wave,"Magnifying Grass failure");
        g.nextLine(true);
        lawn(cx(1),cy(2));ticks(119);
        expect(g.enemies.empty()&&g.shots.empty(),"Early Magnifying Grass");
        g.tick();expect(g.sun==100&&g.enemies.size()==1&&g.enemies[0].armor==370,"Grass conehead");
        ticks(490);capture(g,"future17-lesson");
        lawn(cx(1),cy(2));expect(g.sun==50,"Grass price");ticks(95);
        lawn(cx(1),cy(2));handoff(1);
        log<<"Magnifying Grass, sun and conehead passed.\n";
        practice("beach23",Mode::Banana);
        ticks(800);expect(g.plants.size()==8&&g.enemies.size()==1&&g.enemies[0].x==cx(6)&&!g.wave,"Banana target");
        lawn(cx(1),cy(1));expect(g.at(1,1)->anim!="ready_idle","Unauthorized launcher");
        point(1,2);expect(g.holdCell(),"Arm Banana");point(5,1);g.moveCell(true);
        expect(g.shots.empty()&&g.at(1,2)->anim=="ready_idle","Spent Banana on an empty tile");
        capture(g,"beach23-lesson");
        lawn(cx(1),cy(2));point(1,2);expect(g.holdCell(),"Banana hold");point(6,3);g.moveCell(true);
        expect(g.shots.size()==1&&g.shots[0].x==cx(6)&&g.shots[0].r==3,"Banana drag");
        ticks(49);expect(g.at(1,2)->cool<=0,"Early Banana reload");
        ticks(2);expect(g.at(1,2)->cool>19.9,"Banana reload duration");
        handoff(8);
        expect(g.at(1,2)->cool>0&&g.stage().waves[0].spawn[0].id=="beach_fisherman","Banana handoff");
        g.age=1;g.waveTimer=100;lawn(cx(1),cy(2));
        expect(g.bananaNotice>g.age&&g.shots.empty(),"Banana recharge hint");
        ticks(int(ceil(g.at(1,2)->cool/dt)));
        lawn(cx(1),cy(2));expect(g.at(1,2)->anim=="ready_idle","Delayed Banana rearm");
        lawn(cx(1),cy(2));
        for(int r=0;r<4;++r)g.spawn("beach",r,cx(6));
        g.feed(*g.at(1,2));
        set<int> marked;
        for(auto& q:g.shots){
            expect(q.boost&&q.wait==bananaQuick*(marked.size()+1),"Banana salvo timing");marked.insert(q.r);
        }
        expect(marked.size()==4,"Duplicate Banana targets");
        g.done=wins;g.rng=saved;
        log<<"Banana drag, invalid target, recharge, four Plant Food strikes and first fisherman passed.\n";
    }
    int waveCount=0,actors=0,seen=-1,bossIndex=-1;
    bool capturedBelt=false;int jamChanges=0,dinoCalls=0,tides=0,ambushes=0;
    for(int index=0;index<int(std::size(stages));++index){
        if(stages[index].choose)++choosers;
        playStage(index);
        auto& stage=g.stage();
        if(stage.id=="dino4")expect(!count(g.available.begin(),g.available.end(),68),"Early Primal Wall-nut");
        if(stage.id=="dark3"||stage.id=="dark5"||stage.id=="dark17"){
            auto& actions=stage.waves[stage.day==3?2:7].night;
            auto a=find_if(actions.begin(),actions.end(),[](auto& x){return !x.zombies.empty();});
            expect(a!=actions.end()&&a->wait==(stage.day==5?0:1)&&a->suppressIfEmpty==(stage.day!=17),"Grave ambush properties");
            g.graves.clear();g.announce(-1);g.nightWave(*a,0);
            expect((g.notice==7)==(stage.day==17),"Grave warning without graves");
            if(stage.day!=17){g.graves.push_back({5,1});g.nightWave(*a,0);}
            g.waveAge=a->wait;g.nightTick();
            expect(g.enemies.empty()&&g.pendingRises.size()==1,"Early grave spawn");
            g.graves={{6,3}};g.waveAge+=dt;g.nightTick();
            expect(g.pendingRises.empty()&&g.enemies.size()==1&&g.enemies[0].row==3&&g.enemies[0].x==cx(6),"Grave spawn ignored surviving tile");
            playStage(index);
        }
        if(stage.id=="dino6")expect(count(g.available.begin(),g.available.end(),68),"Missing earned Primal Wall-nut");
        if(stage.id=="dark14"||stage.id=="dark15"){
            expect(count(g.available.begin(),g.available.end(),47)==int(stage.day==14),"Only explicit Sun Bean loan");
            expect(!count(g.available.begin(),g.available.end(),44),"Sun producer excluded from chooser");
        }
        if(stage.id=="egypt1"||stage.id=="dino8")
            expect(g.plants.empty()&&stage.init.empty(),"Inactive plant placement reached the lawn");
        if(stage.id=="egypt1"){
            expect(g.foodSlots==3&&g.foodPixels()==158&&g.foodWidth()==190&&g.upgrades.empty(),"Early Adventure bonuses");
            g.age=2;g.waveTimer=30;g.spawn("mummy",2,cx(5));g.spawn("mummy",2,cx(5)+52);
            g.enemies.front().food=true;
            capture(g,"egypt-carrier");g.open(window);
            g.hurt(g.enemies.front(),50000);
            expect(g.drops.size()==1&&!g.drops[0].value,"Carrier drop");
            auto leaf=g.drops.front();
            Pickup normal{cx(3),cy(3),cy(3),0,sunValue};
            expect(leaf.radius()==normal.radius()&&g.leafZoom==normal.sunRule().scale,"Sun-size Plant Food");
            g.drops={normal,{cx(5),cy(3),cy(3),0,0}};
            capture(g,"plant-food-size");g.open(window);
            g.drops={leaf};
            for(int i=0;i<18;++i)g.tick();
            auto airborne=g.drops.front();
            expect(airborne.y<leaf.y&&abs(airborne.x-leaf.x)>40,"Carrier toss");
            capture(g,"plant-food-bounce");g.open(window);
            lawn(airborne.x,airborne.y);
            expect(g.food==1&&g.drops.empty()&&!g.collecting.empty(),"Midair leaf collection");
            g.food=0;g.collecting.clear();
            for(int r=0;r<5;++r)for(double x:{185.,cx(4),1470.}){
                g.dropFood(x,cy(r),r%2?54:30);
                auto& d=g.drops.back();
                int hops=0;
                for(int i=0;i<150;++i){
                    double speed=d.vz;
                    d.fall();
                    hops+=speed<0&&d.vz>0;
                    expect(d.x>=Pickup::left&&d.x<=Pickup::right&&d.y>=topY&&d.y<=d.end,"Bounce outside lawn");
                }
                expect(hops>=1&&d.y==d.end&&!d.vx&&!d.vz,"Leaf failed to bounce and settle");
            }
            g.drops={{normal.x+25,normal.y,normal.y,0,0},normal};
            lawn(normal.x+25,normal.y);
            expect(g.food==1&&g.drops.size()==1&&g.drops.front().value==sunValue,"Overlapping sun swallowed leaf click");
            g.food=0;g.collecting.clear();
            log<<"Plant Food matched normal sun size and radius. All rows, both edges, bounce, landing, midair and overlapping pickups passed.\n";
            g.drops={leaf};
            g.drops[0].age=sunLifetime+.1;g.tick();
            expect(g.drops.size()==1&&g.collectDrop(0),"Leaf expired on sun timer");
            g.drops.assign(3,{820,408,408,0,0});
            expect(g.collectDrop(0)&&g.collectDrop(0)&&!g.collectDrop(0)&&g.food==3,"Three-slot cap");
            click(g.foodWidth()+5,689);expect(g.selected==-1,"Phantom Plant Food slot");
            g.plants.clear();g.plant(1,2,0);g.plants.front().ice=100;
            g.keyDown('E');g.use(1,2);
            expect(g.food==3&&g.selected==-3,"Frozen target consumed Plant Food");
            g.plants.front().ice=0;g.use(1,2);
            expect(g.food==2&&g.collectDrop(0)&&g.food==3,"Spend and refill");
            playStage(index);
        }
        if(stage.id=="egypt1"){
            expect(stage.first==2&&stage.waves.size()==5,"Ancient Egypt opener");
            expect(stage.unlimitedMowers&&stage.low==.55&&stage.high==.70,"Egypt wave override");
            g.age=0;g.launchMower(0);
            for(int j=0;j<119;++j)g.tick();
            expect(!g.wave&&g.mower[0]==371,"Tutorial mower return or premature first wave");
            g.tick();expect(g.wave==1&&g.enemies.size()==2,"Opening wave deadline");
            auto& first=g.enemies.front();
            expect(first.food&&!g.enemies.back().food&&first.row==2&&first.x>1260&&first.x<1302,"First mummy position and leaf");
            for(auto& h:g.lanes)expect(!h.last&&!h.previous,"Scripted row advanced random history");
            for(auto& e:g.enemies)g.hurt(e,50000);
            for(int j=0;j<239;++j)g.tick();
            expect(g.wave==1,"Wave advanced before four seconds");
            g.tick();expect(g.wave==2,"Wave failed to advance on damage");
            playStage(index);
            g.age=1;g.wave=4;g.waveAge=5;g.waveTimer=dt;g.tick();
            expect(g.waveWarning&&g.wave==4&&g.notice==0&&stage.markers==1,"Missing advance flag warning");
            for(int j=0;j<60;++j)g.tick();
            capture(g,"egypt1-warning");
            // A missing private family silently substitutes a much wider system face.
            DWRITE_TEXT_METRICS metrics{};
            check(g.layouts.at(Paint::Caption{-34,W,144.f,waveAdvice[0],false})->GetMetrics(&metrics));
            expect(metrics.width>640&&metrics.width<710,"Wrong warning font");
            for(int j=60;j<299;++j)g.tick();
            expect(g.wave==4&&g.enemies.empty(),"Early flag wave");
            g.tick();expect(g.wave==5&&!g.waveWarning&&g.notice==1&&g.enemies.size()==6,"Delayed flag wave");
            expect(g.enemies.front().food&&g.enemies.back().b->id=="mummy_flag","Flag carrier order");
            for(int j=0;j<36;++j)g.tick();
            capture(g,"egypt1-final");
            playStage(index);
            g.age=1;g.wave=3;g.sendWave();
            for(int j=0;j<60;++j)g.tick();
            for(auto& e:g.enemies)g.hurt(e,50000);
            for(int j=60;j<240;++j)g.tick();
            expect(g.waveWarning&&abs(g.waveTimer-(2+dt))<1e-6,"Early clear moved the huge wave deadline");
            for(int j=0;j<120;++j)g.tick();
            expect(g.wave==4,"Flag arrived before the deadline");
            g.tick();expect(g.wave==5,"Flag not sent after an early clear");
            playStage(index);
        }
        if(stage.id=="egypt19"){
            g.age=1;g.wave=6;g.sendWave();
            expect(g.waveHealth==380&&g.enemies.front().armor==1100,"Bucket counted toward wave progress");
            g.hurt(g.enemies.back(),50000);
            for(int j=0;j<239;++j)g.tick();
            expect(g.wave==7&&g.wavePercent==72&&g.enemies.front().armor==1100,"Partial wave progress");
            g.tick();expect(g.wave==8,"Bucket stalled reinforcement");
            playStage(index);
        }
        if(stage.id=="future10"){
            auto saved=g.rng;
            for(int j=0;j<100;++j){
                int r=g.pickLane(breeds.at("disco_mech"));
                expect(r>0&&r<4,"Random Disco-tron on an edge");
            }
            g.rng=saved;g.lanes={};
        }
        expect(stage.unlimitedPowers==(stage.id=="egypt2"),"Leaked trial powers");
        if(stage.id=="egypt2"){
            expect(stage.first==0,"Egypt Day 2 immediate wave");
            expect(g.plants.size()==17&&g.at(0,0)&&g.at(0,0)->k==1&&g.at(4,2)&&g.at(4,2)->k==3,"Egypt Day 2 starting defenses");
        }
        if(stage.id=="egypt14"){
            expect(stage.low==.70&&stage.high==.85&&g.graves.size()==11&&stage.waves.size()==10&&stage.waves[4].flag&&stage.waves[9].flag&&
                   g.foodSlots==3&&g.deck.size()==6,"Egypt Day 14 walkthrough layout");
            auto saved=g.rng;
            g.rng.seed(522);
            double lo=1,hi=1;
            for(int n=0;n<256;++n){
                g.spawn("mummy",2,1215);
                double speed=g.enemies.back().rate;
                lo=min(lo,speed);hi=max(hi,speed);
            }
            expect(lo>=.9&&lo<.92&&hi>1.08&&hi<=1.1,"Zombie speed variation");
            for(auto id:{"camel_onehump","camel_segment"}){
                g.spawn(id,2,1215);expect(g.enemies.back().rate==1,"Camel broke formation");
            }
            g.rng=saved;g.enemies.clear();
            log<<"Zombie speed range and camel formation passed.\n";
            g.age=1;capture(g,"egypt14-opening");
            playStage(index);
            g.age=1;g.wave=6;g.sendWave();
            auto it=find_if(g.enemies.begin(),g.enemies.end(),[](auto& e){return e.stormGoal>0&&!e.delay;});
            expect(it!=g.enemies.end()&&abs(it->x-it->stormGoal-600*cw/64)<1e-6,"Sandstorm starting distance");
            auto z=*it;
            g.enemies={z};g.graves.clear();g.plants.clear();g.waveTimer=100;
            auto& rider=g.enemies.front();
            vector<pair<int,double>> parrots;
            for(int i=0;i<105;++i)g.walk(rider,parrots);
            expect(abs(rider.x-z.stormGoal-600*cw/64*(1-.06561279296875))<1e-6,"Storm easing at quarter travel");
            for(int i=105;i<210;++i)g.walk(rider,parrots);
            expect(abs(rider.x-z.stormGoal-300*cw/64)<1e-6,"Storm midpoint");
            for(int i=210;i<360;++i)g.walk(rider,parrots);
            auto pea=g.makePlant(0,rider.row,0);
            expect(g.target(pea)==rider.x&&rider.stormGoal>0,"Storm target on lawn");
            g.shots.clear();g.fire(pea);
            auto& shot=g.shots.back();
            shot.x=g.hitX(rider)-2;
            expect(g.travel(shot)&&rider.hp==z.hp-seeds[0].damage,"Storm blocked a pea");
            g.shots.clear();
            for(int i=360;i<419;++i)g.walk(rider,parrots);
            expect(rider.stormGoal>0,"Storm ended early");
            g.walk(rider,parrots);
            expect(!rider.stormGoal&&rider.targetable()&&rider.x==z.stormGoal&&!rider.time,"Storm did not land on tick 420");
            for(auto id:{"Play_UI_Game_Sandstorm","Play_UI_Game_Icestorm","Play_Zomb_Egypt_Sandstorm_Start",
                        "Play_Zomb_Egypt_Sandstorm_End","Play_Zomb_IceAge_IceStorm_Start","Play_Zomb_IceAge_IceStorm_End"})
                expect(g.audio.clips.contains(id),"Missing storm cue");
            log<<"Storm easing, on-lawn pea contact, seven-second landing and six storm cues passed.\n";
            playStage(index);
        }
        if(stage.id=="egypt7")expect(stage.choose&&!stage.belt&&g.sun==500&&g.plants.empty(),"Inactive Egypt conveyor");
        if(stage.id=="egypt13"||stage.id=="egypt19"||stage.id=="egypt22"){
            int firstFree=stage.day==22?1:2;
            expect(!g.openTile(firstFree-1,2,0)&&g.openTile(firstFree,2,0),"Egypt mold boundary");
        }
        if(stage.id=="egypt15"||stage.id=="egypt20"){
            expect(g.plants.size()==(stage.day==15?3:4)&&all_of(g.plants.begin(),g.plants.end(),
                   [](auto& p){return p.k==1&&p.guarded;}),"Egypt protected Sunflowers");
        }
        if(stage.id=="egypt17"||stage.id=="egypt19"||stage.id=="egypt22")
            expect(stage.plantLimit==(stage.day==17?14:stage.day==19?16:18),"Egypt plant cap");
        if(stage.belt&&!stage.boss)expect(stage.first==5,"Conveyor opening delay");
        if(stage.id=="egypt17")expect(g.foodSlots==3,"Fourth slot before first clear");
        if(stage.id=="egypt18"){
            expect(g.foodSlots==4&&g.foodPixels()==182&&g.foodWidth()==218&&g.food==2,"Fourth slot or Last Stand allocation");
            capture(g,"egypt-four-slots");g.open(window);
        }
        if(stage.id=="pirate21")expect(g.traySize()==6,"Early seventh seed slot");
        if(stage.id=="pirate22")expect(g.traySize()==7,"Missing seventh seed slot");
        if(stage.id=="cowboy20")expect(!g.upgrades.contains("upgrade_pf_refresh"),"Early Plant Food refresh");
        if(stage.id=="future21"){
            expect(g.upgrades.size()==8&&g.upgrades.contains("upgrade_manual_mowers_1"),"Missing map upgrade");
            log<<"All eight Adventure upgrades, carrier drop, collect, spend and refill passed.\n";
        }
        if(stage.graveCount){
            set<pair<int,int>> positions;
            for(auto stone:g.graves)
                expect(stone.c>=stage.graveLo&&stone.c<=stage.graveHi&&positions.emplace(stone.c,stone.r).second,"Invalid random grave");
            expect(int(positions.size())==stage.graveCount,"Missing graves");
        }
        if(stage.id=="pirate4"||stage.id=="cowboy3"||stage.id=="iceage20")
            expect(stage.reward=="dangerroom_"+stage.world&&g.images.contains("reward"+stage.reward),"Danger Room key");
        if(stage.id=="egypt21"){
            expect(g.sun==100&&g.graves.size()==11,"Day 21 setup");
            g.start(index);
            for(int k:{16,6,17})g.pickSeed(k);
            expect(g.deck==vector<int>{16,6,17},"Egypt Day 21 loan plants must be selectable");
            g.pickSeed(1);g.pickSeed(4);
            capture(g,"egypt21-chooser");playStage(index);
        }
        if(stage.id=="egypt22")for(int k:{6,16,17})
            expect(!count(g.available.begin(),g.available.end(),k),"Egypt loan carried into the next day");
        if(stage.wi==11&&stage.boss){
            int fights=0;
            for(auto& f:rematches)if(f.level.day==stage.day){
                for(int j=0;j<120&&g.rematch!=&f;++j)g.loadStage(index);
                if(g.story)click(1170,709);
                expect(g.rematch==&f&&g.boss.script==f.script&&g.world==f.arena,"Rematch selection");
                for(int n=0;n<1100&&!g.boss.vulnerable();++n)g.tick();
                if(f.arena==1||f.arena==9){
                    auto saved=g.boss;auto power=g.power;
                    g.power.burning=true;g.power.x=g.boardX(saved.x);g.power.y=g.boardY(cy(int(saved.row)));
                    g.heatLawn();
                    expect(abs(saved.hp-g.boss.hp-fireRule.dps*dt*(f.arena==9?.20:.25))<1e-6,"Boss power-up scale");
                    g.power=power;g.fires.clear();g.boss=saved;
                    Enemy ally{0,int(saved.row),&breeds.at("mummy"),saved.x,100,0,0,1};
                    ally.hypnotized=ally.reverse=true;
                    double bite=g.zombieBiteDamage(ally);
                    expect(g.fightAlly(ally)&&abs(saved.hp-g.boss.hp-bite)<1e-6&&
                           abs(100-ally.hp-bite*.5)<1e-6,"Hypnotized bite and mech retaliation");
                    g.boss=saved;
                }
                if(f.arena==2){
                    auto saved=g.boss;auto random=g.rng;
                    expect(g.boss.rule().imps.repeatMax==2&&f.script->phases[1].imps.count==15,"Rematch imp rules");
                    for(int n=0;n<128&&!g.boss.repeat;++n){g.boss=saved;g.bossAction();}
                    expect(g.boss.repeat==1&&g.boss.clip=="missile_start","Rematch double volley selection");
                    for(int n=0;n<720&&g.enemies.size()<12;++n)g.tickBoss();
                    expect(g.enemies.size()==12&&!g.boss.repeat,"Rematch double volley");
                    g.enemies.clear();g.boss=saved;g.rng=random;
                }
                for(int n=0;n<120;++n)g.tick();
                expect(!g.deck.empty()&&g.audio.clips.contains(g.audio.music),"Rematch conveyor and music");
                capture(g,"modern-"+f.level.world);
                for(int n=0;n<2800&&!g.boss.dying&&g.page==Page::Play;++n){
                    if(n%180==0)g.hitBoss(1e6);
                    g.tick();
                }
                for(int n=0;n<1050&&g.page==Page::Play;++n)g.tick();
                expect(g.page==Page::Won&&g.firstClear==(!fights++)&&g.hasNextDay()==(stage.day<34),"Rematch clear");
                awaitReward();
                if(g.firstClear){
                    expect(!g.prizeTitle().empty(),"Rematch reward");
                    if(g.story)click(1170,709);
                    capture(g,"modern-win"+to_string(stage.day));
                }
            }
            log<<"Modern Day "<<stage.day<<" cleared "<<fights<<" rematches.\n";
            if(stage.day==34){
                click(680,420);expect(g.page==Page::Days&&g.world==11,"Return to Modern Day");
            }
            continue;
        }
        if(g.match){
            g.age=1;
            expect(!g.markMatches(g.matchBoard())&&g.plants.size()==g.matchSize,"Initial Beghouled board");
            if(stage.day==8){
                auto saved=g.rng;
                g.waveTimer=1e5;
                auto line=[&](int n,int combo,bool charged=false){
                    g.plants.clear();g.drops.clear();g.cascade=combo;
                    for(int c=0;c<n;++c){
                        g.plant(c,4,0);if(charged)g.plants.back().burst=1;
                    }
                    g.matchDirty=true;g.slideTime=0;g.tickMatch();
                    return int(g.drops.size());
                };
                expect(line(3,0)==1&&g.sun==0&&g.collectDrop(0)&&g.sun==50,"Beghouled sun collection");
                expect(line(4,1)==3&&g.at(0,4)->burst>0,"Four-match cascade");
                expect(line(5,0)==5&&line(3,8)==5,"Beghouled sun cap");
                expect(line(3,0,true)==5&&!g.at(0,4)->burst,"Powered line did not clear");
                g.plants.clear();g.drops.clear();g.slideTime=0;g.cascade=0;g.matchDirty=false;
                for(int c=0;c<4;++c)g.plant(c,4,c==2?2:0);
                g.plant(2,3,0);g.matchCell(2,3);g.matchCell(2,4);
                for(int n=0;n<10;++n)g.tickMatch();
                expect(g.drops.size()==2&&g.at(2,4)->burst>0,"Swap boost went to wrong plant");
                g.plants.clear();g.drops.clear();g.slideTime=0;g.cascade=0;g.matches=0;
                for(int c=0;c<3;++c)g.plant(c,4,0);
                g.plant(1,2,0);g.plant(1,3,0);g.tickMatch();
                expect(g.matches==2&&g.drops.size()==3&&g.at(1,4)->burst>0,"Cross and bonus");
                g.rng=saved;playStage(index);g.age=1;
                log<<"Beghouled sun, score, cascade, swap and cross boosts passed.\n";
            }
            int bankSize=stage.day==8?8:stage.day==13?7:stage.day==22?5:6;
            expect(g.deck.size()==bankSize&&count(g.deck.begin(),g.deck.end(),29)==int(stage.day==8),"Beghouled seed bank");
            for(auto& wave:g.match->rounds){
                g.matches=wave.threshold;
                g.waveTimer=wave.delay;
                for(int i=1;i<int(round(wave.delay/dt));++i)g.tickMatch();
                expect(g.enemies.empty(),"Early Beghouled wave");
                g.tickMatch();
                expect(g.enemies.size()==1&&g.waveTimer==wave.delay&&
                    any_of(wave.pool.begin(),wave.pool.end(),[&](auto& id){return &breeds.at(id)==g.enemies[0].b;}),
                    "Beghouled threshold or zombie pool");
                g.enemies.clear();
            }
            g.waveTimer=1e5;g.matches=0;
            auto settleMatch=[&](){
                for(int n=0;n<800&&(g.slideTime>0||g.matchDirty||g.power.kind>=0);++n)g.tick();
                expect(g.matchFull()&&!g.matchDirty&&g.power.kind<0&&!g.slideTime,"Beghouled refill");
            };
            auto bank=g.host.wallet;
            expect(!g.showPowers()&&g.lookup("crater/idle")&&g.audio.clips.contains("Play_UI_MiniGame_Beghouled_CraterRemove"),
                "Assist or crater assets");
            g.host.assist=true;g.host.wallet={50};
            click(972,716);expect(g.denied>0&&!g.slideTime&&g.host.wallet.balance==50,"Unaffordable shuffle");
            g.host.wallet={2000};g.sun=125;
            g.at(3,2)->hp=0;g.tick();
            expect(g.craters[19]&&!g.at(3,2)&&g.plants.size()==39,"Missing crater on plant loss");
            g.use(3,2);expect(g.held<0,"Selected a crater");
            click(972,716);
            expect(g.sun==125&&g.slideTime>0&&g.host.wallet.balance==1800,"Beghouled Shuffle cost");
            settleMatch();
            expect(!g.at(3,2)&&g.craters[19],"Shuffle filled a crater");
            click(1068,716);g.escape();
            expect(g.power.kind<0&&g.host.wallet.balance==1800,"Cancelled shovel cost");
            click(1068,716);
            if(stage.day==8){g.mx=g.my=-1;capture(g,"modern-crater");g.open(window);}
            auto above=g.at(3,1)->k;
            lawn(cx(3),cy(3));g.tick();
            expect(g.host.wallet.balance==1700&&g.at(3,3)&&g.at(3,3)->k==above&&g.driftY[27]==-2*rh&&
                   !g.at(3,2)&&g.slideTime==.5,"Plant did not fall through a crater");
            settleMatch();
            click(1068,716);lawn(cx(3),cy(2));settleMatch();
            expect(g.host.wallet.balance==1600&&!g.craters[19]&&g.at(3,2)&&g.plants.size()==40,"Crater removal");
            g.spawn("beghouled",2,cx(7));
            double hp=g.enemies.back().hp;
            click(1164,716);lawn(cx(7),cy(2));g.tickPower();
            expect(g.host.wallet.balance==800&&g.power.left>1.9&&g.enemies.back().hp<hp,"Beghouled Zap");
            g.releasePower();g.enemies.clear();settleMatch();
            g.host.wallet=bank;g.host.assist=false;g.matches=0;g.countTime=2;
            g.sun=g.cost(g.deck[0]);g.choose(0);
            expect(g.sun==0&&count(g.deck.begin(),g.deck.end(),14)==int(stage.day==13),"Beghouled upgrade");
            if(stage.day==8){g.mx=g.my=-1;capture(g,"modern-match");g.open(window);}
            for(int i=0;i<g.match->goal&&g.page==Page::Play;++i){
                auto [a,b]=g.hint(g.matchBoard());expect(a>=0,"Beghouled deadlock");
                g.use(a%g.matchCols,a/g.matchCols);g.use(b%g.matchCols,b/g.matchCols);
                expect(g.slideTime>0,"Beghouled swap");
                for(int n=0;n<800&&g.slideTime>0&&g.page==Page::Play;++n)g.tick();
            }
            expect(g.firstClear&&g.page==Page::Won&&g.hasNextDay(),"Beghouled progression");
            log<<"Modern Day "<<stage.day<<" Beghouled target "<<g.match->goal<<" passed.\n";
            continue;
        }
        if(stage.wi==11){
            if(stage.sunGoal)g.drop(500,300,stage.sunGoal);
            if(stage.buried){
                g.age=1;g.tick();capture(g,"modern-carrot");
                auto p=stage.init.front();g.choose(0);g.use(p.c,p.r);
                for(int n=0;n<120;++n)g.tick();
                expect(g.at(p.c,p.r)&&g.at(p.c,p.r)->k==p.k,"Intensive Carrot revival");
            }
        }
        if(stage.boss){
            if(stage.wi==6)bossIndex=index;
            bool pirate=stage.wi==2,west=stage.wi==3,ice=stage.wi==4,city=stage.wi==5,future=stage.wi==6,dark=stage.wi==7,concert=stage.wi==8,rex=stage.wi==9,shark=stage.wi==10;
            string tag=shark?"shark":rex?"rex":concert?"concert":dark?"dragon":future?"tomorrow":city?"gondola":ice?"mammoth":west?"warwagon":pirate?"plank":"sphinx";
            expect(stage.waves.empty()&&stage.belt&&g.boss.hp==(shark?10000:rex?5000:concert?2500:dark?7000:future?13000:city?6000:ice?5000:west?6500:pirate?5500:4000),"Boss start");
            if(west){
                expect(stage.deck==vector<int>{23,25,17,24,22,27,26}&&stage.terrain.size()==2,"War Wagon conveyor and rails");
                expect(g.audio.music=="cowboyBossMusic"&&g.audio.clips.contains("cowboyBossMusicIntro"),"War Wagon score");
                for(auto& cue:g.boss.script->cues)expect(g.audio.clips.contains(cue.event),"War Wagon cue");
            }
            for(auto key:{"bossMusic","bossMusic2","bossMusic3","bossWin","cannonFire","pirateBossMusic","Play_CherryBomb",
                          "pirateBossMusicIntro","bossMusicIntro","bossMusic3Intro","cowboyWin"})
                expect(g.audio.clips.contains(key),"Boss or cannon recording");
            if(g.audio.engine){
                XAUDIO2_VOICE_STATE state{};
                expect(g.audio.song!=nullptr,"Boss music voice");
                g.audio.song->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
                expect(concert?state.BuffersQueued>0:state.BuffersQueued==2,"Missing music introduction");
            }
            for(int n=0;n<800&&!g.boss.vulnerable();++n)g.tick();
            expect(g.boss.vulnerable()&&g.deck.size()==1,"Intro or conveyor timing");
            g.choose(0);expect(!g.canPlant(7,1),"Reserved boss tile");g.selected=-1;
            capture(g,tag);
            if(shark){
                expect(g.audio.music=="bossMusic"&&stage.deck==vector<int>{15,75,76,37,77,78},"Sharktronic entrance");
                expect(stage.packets[0].boosted,"Boosted Lily Pad");
                g.deck.push_back(15);g.cooldown.push_back(0);g.choose(int(g.deck.size())-1);g.use(3,0);
                expect(g.pad(3,0)&&g.at(3,0,true)->burst>0,"Lily Pad automatic Plant Food");
                g.sharkAction(1);for(int n=0;n<100;n++)g.tick();
                expect(g.boss.volley==1&&!g.enemies.empty(),"Sharktronic summon");
                g.enemies.clear();g.sharkAction(3);for(int n=0;n<100;n++)g.tick();
                expect(g.fins.size()==5,"Shark targets");capture(g,"shark-fin");
                g.fins.clear();g.sharkAction(2);g.plant(4,3,75);
                for(int n=0;n<132;n++)g.tick();capture(g,"shark-fan");
                for(int n=0;n<35;n++)g.tick();
                expect(g.boss.stunned(),"Kelp fan interrupt");
                g.sharkAction(2);g.hitBoss(99,true);expect(!g.boss.stunned(),"Early fan interrupt");
                g.hitBoss(1,true);expect(g.boss.stunned(),"Plant Food fan interrupt");
            }else if(rex){
                expect(g.audio.music=="dinoBossMusic"&&stage.deck==vector<int>{8,30,69,14,71,68},"Mechasaur entrance");
                for(auto& cue:g.boss.script->cues)expect(g.audio.clips.contains(cue.event),"Mechasaur sound");
                g.rexMove(rexMoves[0][3]);
                for(int n=0;n<100;++n)g.tick();
                expect(g.boss.volley==1&&!g.enemies.empty()&&g.dinos.size()==1,"Mechasaur summon");
                g.rexMove(rexMoves[0][2]);
                expect(g.boss.targets.size()==2,"Mechasaur rocket locks");
                for(int n=0;n<185;++n)g.tick();
                expect(g.boss.falling>0,"Mechasaur rocket timing");
                capture(g,"rex-rocket");
                for(int n=0;n<48;++n)g.tick();
                expect(g.boss.targets.empty(),"Mechasaur rocket impact");
            }else if(concert){
                expect(g.graves.size()==5&&g.jam=="jam_punk"&&g.audio.genre==g.jam,"Stage entrance");
                g.concertMove(concertSets[0].moves[0]);
                for(int n=0;n<125;n++)g.tick();
                expect(g.graves.size()==6,"Speaker landing");
                g.concertMove(concertSets[0].moves[1]);
                for(int n=0;n<196;n++)g.tick();
                expect(!g.rays.empty(),"Speaker blast");
                capture(g,"concert-ray");
                g.summonWave(concertSets[0].moves.back());
                expect(!g.enemies.empty()&&g.enemies.back().b->id=="eighties_punk","Punk entrance");
            }else if(dark){
                expect(g.graves.empty()&&g.audio.music=="darkBossMusic","Dragon entrance");
                g.boss.play("summoning");
                for(int n=0;n<100;++n)g.tick();
                expect(g.boss.volley==1&&!g.enemies.empty(),"Dragon summon");
                g.enemies.clear();g.dragonBreath();
                for(int n=0;n<300&&g.flames.empty();++n)g.tick();
                expect(!g.flames.empty()&&!g.openTile(g.flames.front().c,g.fireLane,0),"Fire lane");
                g.hitBoss(110,true);expect(g.boss.stunned(),"Dragon breath interruption");
                g.dragonLob();g.hitBoss(99,true);
                expect(!g.boss.stunned()&&!g.boss.targets.empty(),"Dragon volley interrupted early");
                g.hitBoss(1,true);
                expect(g.boss.stunned()&&g.boss.targets.empty(),"Dragon volley interruption");
                g.dragonLob();
                for(int n=0;n<300&&g.fireballs.empty();++n)g.tick();
                expect(!g.fireballs.empty(),"Dragon projectile");
                for(int n=0;n<64;++n)g.tick();
                capture(g,"dragon-fire");
                for(int n=0;n<320&&none_of(g.enemies.begin(),g.enemies.end(),[](auto& e){return e.b->id=="dark_imp_dragon";});++n)g.tick();
                expect(!g.enemies.empty(),"Dragon Imp landing");
            }else if(pirate){
                expect(stage.planks.size()==5&&stage.deck==vector<int>{6,12,20,10,19,21},"Pirate conveyor");
                g.boss.play("missile_start");
                for(int n=0;n<360&&g.enemies.empty();++n)g.tick();
                expect(g.enemies.size()==6,"Imp volley");
                for(auto& e:g.enemies)expect(e.action=="fly"&&e.impTo>=cx(3)-15&&e.impTo<=cx(4)+15,"Imp target");
                for(int n=0;n<40;++n)g.tick();
                capture(g,"plank-imps");
                g.boss.play("rocket_launch_loop",1);g.hitBoss(100);
                expect(g.boss.stunned(),"Imp launch interruption");
                g.enemies.clear();g.plant(3,2,21);g.spawn("pirate",2,cx(3));
                for(int n=0;n<46;++n)g.tick();
                expect(!g.at(3,2)&&(g.enemies.empty()||!g.enemies.front().targetable()),"Cherry Bomb");
                capture(g,"plank-cherry");
            }else if(city){
                expect(g.audio.music=="lostcityBossMusic"&&stage.terrain.size()==8,"Gondola music or traps");
                expect(g.boss.damageState()==1,"Undamaged Gondola basket");
                g.boss.x=cx(7);g.boss.row=3;
                g.plant(5,3,8);
                expect(g.target(g.plants.back())==g.boss.x,"Bonk Choy reach at the basket");
                g.fire(g.plants.back());g.plants.clear();
                expect(g.boss.hp==5985,"Gondola contact");
                g.plant(5,1,8);g.feed(g.plants.back());g.plants.back().interval=0;
                g.earlyFood(g.plants.back());g.plants.clear();
                expect(g.boss.hp<5985,"Powered punch missed the upper basket");
                for(auto& a:gondolaActions[0]){
                    g.boss.action=&a;g.boss.play(a.clip);
                    if(a.clip=="zombie_drop"){
                        for(int n=0;n<151;++n)g.tick();
                        expect(!g.enemies.empty()&&g.enemies.front().lift>0,"Gondola zombie drop");
                        capture(g,"gondola-drop");g.enemies.clear();
                    }else if(a.clip=="air_strike"){
                        for(int n=0;n<388;++n)g.tick();
                        expect(g.enemies.size()==3&&g.enemies.front().action=="hang_drop","Pilot air strike");
                        capture(g,"gondola-pilots");g.enemies.clear();
                    }else{
                        g.boss.x=cx(7);g.boss.row=3;g.boss.dropRow=3;
                        g.plant(5,3,42);
                        for(int n=0;n<380;++n)g.tick();
                        expect(!g.at(5,3),"Sandbag flame spread");
                    }
                }
            }else if(ice){
                expect(g.audio.music=="iceageBossMusic"&&g.boss.crust==crustHP,"Tuskmaster intro");
                g.boss.play("glacier_column_4");
                for(int n=0;n<150;++n)g.tick();
                expect(g.canThaw(2,4)&&!g.canThaw(2,0),"Glacier jet starts at bottom of fourth column from mech");
                for(int n=150;n<249;++n)g.tick();
                expect(g.graves.size()+g.enemies.size()==5&&g.canThaw(2,0),"Glacier jet reaches top");
                capture(g,"mammoth-glacier");
                g.boss.play("wind_2");
                for(int n=0;n<55;++n)g.tick();
                expect(g.winds.size()==2&&g.winds.front().row==1,"Tuskmaster wind");
                g.aimRocket();auto target=g.boss.targets.at(0);g.plant(target.c,target.r,0);
                for(int n=0;n<160;++n)g.tick();
                expect(g.boss.targets.empty()&&g.at(target.c,target.r)->ice>0,"Slingshot impact");
                capture(g,"mammoth-ice");
                g.hitBoss(crustHP);
                for(int n=0;n<610;++n){
                    g.tick();
                    if(n==60)capture(g,"mammoth-reveal");
                }
                expect(g.boss.crust==crustHP&&g.boss.hp==5000,"Regrowing ice armor");
            }else{
                if(future){
                    expect(g.audio.music=="futureBossMusic"&&stage.deck[0]==56&&stage.deck[1]==57,"Future boss setup");
                    g.placeLink(2,2,56);g.plant(2,2,50);
                }
                g.aimRocket();
                if(future)expect(g.boss.clip=="linktile1_start","Linked rocket targeting");
                set<pair<int,int>> targets;
                for(auto cell:g.boss.targets)targets.emplace(cell.c,cell.r);
                expect(targets.size()==(west?3:1),"Distinct rocket targets");
                for(int n=0;n<340;++n){g.tick();if(n==(west?272:265))capture(g,tag+"-rocket");}
                expect(g.graves.size()==(west||future?0:5)&&g.boss.targets.empty(),"Missile arrival");
            }
            if(!ice&&!city&&!dark&&!concert&&!rex&&!shark){
                g.boss.play("zombie_portal_start");
                for(int n=0;n<181;++n)g.tick();
                expect(g.boss.volley==1&&!g.enemies.empty(),"Portal summon");
                capture(g,tag+"-portal");
            }
            for(int i=0;i<(concert?5:3);++i){
                if(concert){
                    expect(g.jam==concertSets[i].jam&&g.audio.genre==g.jam,"Boss genre switch");
                    if(i==4)capture(g,"concert-metal");
                }
                expect(g.boss.phase==i&&g.boss.vulnerable(),"Boss transition");
                expect(g.audio.music==g.boss.music(),"Boss music phase");
                if(rex&&i==1){
                    g.rexMove(rexMoves[1][2]);
                    for(int n=0;n<127;++n)g.tick();
                    expect(!g.flames.empty()&&g.boss.laser>0,"Mechasaur laser sweep");
                    capture(g,"rex-laser");
                    g.hitBoss(999,true);expect(!g.boss.stunned(),"Early laser interrupt");
                    g.hitBoss(1,true);expect(g.boss.stunned(),"Plant Food interrupt");
                }
                if(ice){
                    g.hitBoss(crustHP);
                    expect(g.boss.clip=="reveal"&&!g.boss.crust,"Break armor");
                    for(int n=0;n<150&&!g.boss.stunned();++n)g.tick();
                    expect(g.boss.stunned(),"Tuskmaster stun");
                }else if(i==1&&!city&&!dark&&!concert&&!rex&&!shark){
                    g.boss.rushing=true;g.hitBoss(100);
                    expect(g.boss.stunned(),"Rush interruption");
                }
                g.hitBoss(g.boss.hp);
                for(int n=0;n<(shark?195:city?170:110);++n)g.tick();
            }
            expect(g.boss.dying&&!g.done.contains(stage.id),"Premature key");
            for(int n=0;n<950&&g.page==Page::Play;++n){
                g.tick();
                if(g.boss.clip=="die_exit"&&g.boss.t>=1.5&&g.boss.t<1.5+dt)capture(g,tag+"-exit");
            }
            expect(g.page==Page::Won&&g.firstClear&&g.nextWorld()&&stage.reward=="worldkey_"+stages[g.level+1].world&&
                   g.images.contains("reward"+stage.reward),"Next world key");
            awaitReward();if(g.story)click(1170,709);
            capture(g,tag+"-win");
            expect(g.enemies.empty()&&g.shots.empty(),"Lingering attacks after Zomboss");
            click(680,520);
            expect(g.page==Page::Days&&g.world==stage.wi+1&&itinerary[g.focusDay].day==1,"Next map after key");
            g.playFocused();
            if(g.story)click(1170,709);
            if(!g.stage().exercise.empty()){
                expect(g.inLesson()&&g.deck.empty()&&!g.wave,"New world lesson after key");
                click(1170,709);
            }
            expect(g.page==Page::Chooser&&g.deck.empty(),"Manual selection after boss");
            if(future){
                expect(g.stage().id=="dark1"&&count(g.available.begin(),g.available.end(),54),"Tile Turnip handoff");
                capture(g,"future-unlocks");
            }
            if(west)expect(g.stage().id=="iceage1"&&count(g.available.begin(),g.available.end(),26),"Winter Melon carried into Frostbite Caves");
            if(city){
                expect(g.stage().id=="future1"&&count(g.available.begin(),g.available.end(),44),"Far Future handoff");
                log<<"Gondola drops, air strike, traps, three phases, key and Far Future handoff passed.\n";
            }else if(ice){
                expect(g.stage().id=="lostcity1","Lost City handoff");
                log<<"Tuskmaster glacier, wind, slingshot, armor, stun, three phases, key and Lost City handoff passed.\n";
            }else if(dark){
                expect(g.stage().id=="eighties1","Neon Mixtape Tour handoff");
                log<<"Dark Dragon entrance, summons, fire, Plant Food interrupt, Dragon Imps, phases, key and Neon Mixtape Tour passed.\n";
            }else if(shark){
                expect(g.stage().id=="modern1"&&count(g.available.begin(),g.available.end(),78)&&!count(g.available.begin(),g.available.end(),15),"Modern Day handoff");
                log<<"Sharktronic Sub summons, fins, Kelp and Plant Food interrupts, three phases, key and Modern Day handoff passed.\n";
            }else if(rex){
                expect(g.stage().id=="beach1"&&count(g.available.begin(),g.available.end(),71)&&!count(g.available.begin(),g.available.end(),69),"Beach handoff");
                log<<"Jurassic Marsh Day 32 summons, rockets, lasers, Plant Food interrupt, three phases, key and Big Wave Beach passed.\n";
            }else if(concert){
                expect(g.stage().id=="dino1"&&count(g.available.begin(),g.available.end(),65),"Jurassic Marsh handoff");
                log<<"Neon Mixtape Tour Day 32 speakers, jams, five phases, key and Jurassic Marsh handoff passed.\n";
            }else log<<tag<<" entrance, conveyor, attacks, portal, rush interrupt, phase changes, key and world handoff passed.\n";
            continue;
        }
        if(g.cannonMode()){
            expect(stage.id=="pirate12"&&g.deck.empty()&&g.plants.size()==5&&g.mower[0]==1400&&
                   !g.objectivesMet()&&cannonGoal==3000,"Pirate cannon layout");
            for(auto& b:cannonBonuses)expect(g.audio.clips.contains(b.cue),"Missing combo voice");
            for(int j=0;j<27000&&g.page==Page::Play;++j)g.tick();
            expect(g.page==Page::Lost&&g.wave==12&&g.cannonScore==0&&!g.done.contains(stage.id),"Cannon loss");
            playStage(index);
            bool picture=false;
            for(int j=0;j<27000&&g.page==Page::Play;++j){
                g.tick();
                if(j%6||g.page!=Page::Play)continue;
                for(auto& e:g.enemies)if(!e.dead&&e.x<1040&&e.x>cx(1)+80){
                    int r=int(floor((g.flyY(e)-topY)/rh));
                    if(r<0||r>=5||g.at(1,r)->cool>1e-7||abs(cy(r)-g.flyY(e))>rh*.32)continue;
                    int before=g.cannonShots;
                    lawn(cx(1),cy(r));
                    expect(g.cannonShots==before+1&&!g.shootCannon(r),"Cannon click or reload");
                    break;
                }
                if(!picture&&g.comboAge>.8&&g.comboKills>=3){capture(g,"pirate12-volley");picture=true;}
            }
            log<<"Pirate Seas Day 12: "<<g.cannonScore<<" points, "<<g.cannonShots<<" shots, "<<g.wave<<" waves.\n";
            expect(g.page==Page::Won&&g.cannonScore>=cannonGoal&&g.wave==12&&g.drops.empty()&&picture,"Cannon clear");
            waveCount+=g.wave;actors+=g.serial;
            continue;
        }
        if(stage.id=="pirate8")expect(stage.saveMowers&&g.mower[2]==1400,"Pirate mower challenge");
        if(stage.id=="pirate13"||stage.id=="pirate19"||stage.id=="pirate20"){
            int target=stage.day==13?2000:stage.day==19?1750:1000;
            expect(stage.sunGoal==target&&!g.objectivesMet(),"Pirate sun target");
            g.drop(500,300,target);expect(g.objectivesMet(),"Pirate sun credit");
        }
        if(stage.id=="pirate15"||stage.id=="pirate19"||stage.id=="pirate23")
            expect(stage.flowers==(stage.day==15?1:stage.day==19?3:3.5),"Pirate flower line");
        if(stage.id=="pirate23")expect(stage.killCount==8&&stage.killSeconds==10,"Pirate timed objective");
        if(stage.id=="pirate10"){
            g.age=1;g.spawn("cannon",0,1215);
            for(int j=0;j<480;++j)g.tick();
            expect(g.enemies.size()==2&&g.enemies[0].shotsFired==1&&g.enemies[1].action=="fly","Imp Cannon shot");
            capture(g,"imp-cannon");
            g.enemies.resize(1);auto& gun=g.enemies.front();
            gun.perform("idle");gun.shotsFired=cannonAmmo;gun.skill=0;
            for(int j=0;j<60;++j)g.tick();
            expect(g.enemies.size()==cannonExplosionImpSpawnCount,"Imp Cannon empty burst");
            playStage(index);
        }
        if(stage.id=="pirate16"||stage.id=="pirate24"){
            expect(g.plants.size()==2&&g.plants[0].guarded&&g.plants[1].guarded,"Protected beans");
            g.age=1;int r=g.plants[0].r;
            g.selected=-2;g.use(4,r);expect(g.at(4,r)!=nullptr,"Protected shovel");
            g.spawn("pirate",r,cx(4)+25);
            for(int j=0;j<110;++j)g.tick();
            capture(g,stage.id);
            g.plants[0].hp=0;g.tick();expect(g.page==Page::Lost,"Protected loss");
            playStage(index);
        }
        if(stage.wi==3){
            string track="cowboy"+stage.musicType;
            expect(g.audio.music==track&&g.audio.clips.contains(track)&&g.audio.clips.contains(track+"Win"),"West music switch");
            if(stage.day==8){
                expect(stage.waves.size()==18&&stage.deck==vector<int>{23,24,2,22}&&stage.packets.back().fromWave==8&&
                       !stage.waves[10].budget&&!stage.waves[16].budget&&g.mower[0]==1400,"West conveyor");
                g.age=1;g.deck.assign(6,24);g.cooldown.assign(6,0);
                for(int i=0;i<5;++i){g.choose(0);g.use(2,2);}
                g.choose(0);expect(g.at(2,2)&&g.at(2,2)->growth==4&&!g.canPlant(2,2),"Pea Pod stack limit");
                g.selected=-1;g.use(2,1);expect(g.at(2,1)&&g.at(2,1)->growth==4,"Pod on cart");
                g.spawn("cowboy_gargantuar",1,1000);g.enemies[0].hp*=.45;
                for(int j=0;j<74;++j)g.tick();
                expect(g.enemies.size()==2&&g.enemies[1].b->id=="west_bullrider","Gargantuar throw");
                capture(g,"west-eight");playStage(index);
            }
            if(stage.day==11||stage.day==13){
                g.age=1;g.deck={0};g.cooldown={0};g.sun=100;
                g.choose(0);g.use(3,2);expect(g.sun==0,"Shovel purchase");
                g.selected=-2;g.use(3,2);
                expect(g.sun==(stage.day==11?25:50),"Shovel upgrade");
                g.plant(3,1,0);g.selected=-2;g.use(3,1);
                expect(g.sun==(stage.day==11?25:50),"Free plant refund");
                if(stage.day==11){
                    g.sun=100;g.sunSpent=stage.sunLimit;g.cooldown[0]=0;
                    g.choose(0);g.use(3,3);expect(g.page==Page::Lost,"Sun limit");
                }
                playStage(index);
            }
            if(stage.day==21){
                g.food=1;g.selected=-3;g.cooldown[0]=12;g.choose(0);
                expect(g.food==0&&g.cooldown[0]==0&&g.selected==-1,"Plant Food packet refresh");
            }
            if(stage.day==9||stage.day==22){
                g.start(index);if(g.story)click(1170,709);
                expect(g.deck.empty()&&find(stage.deck.begin(),stage.deck.end(),26)!=stage.deck.end(),"West featured seeds");
                capture(g,stage.id+"-chooser");playStage(index);
            }
            if(stage.day==10){
                g.age=1;g.plant(0,2,25);g.spawn("chicken_farmer",2,890);g.hurt(g.enemies.front(),60);
                for(int j=0;j<48;++j)g.tick();
                expect(g.enemies.size()>1&&g.enemies[1].b->id=="chicken","Chicken release");
                capture(g,"west-flock");playStage(index);
            }
            if(stage.day==13){
                g.age=1;g.plant(5,2,2);g.spawn("west_bull",2,1160);
                for(int j=0;j<620&&g.enemies.size()==1;++j)g.tick();
                expect(g.enemies.size()==2&&g.enemies[1].action=="fly","Bull rider launch");
                capture(g,"west-bull");playStage(index);
            }
            if(stage.day==16||stage.day==24){
                expect(g.plants.size()==(stage.day==16?1:3)&&g.plants[0].guarded,"West protected Wall-nuts");
                g.age=1;capture(g,stage.id);g.plants[0].hp=0;g.tick();
                expect(g.page==Page::Lost,"Missing protected defeat");playStage(index);
            }
            if(stage.lossLimit>=0){
                g.age=1;
                for(int j=0;j<3;++j){g.plant(0,2,1);g.plants.back().hp=0;g.tick();
                    expect(g.page==(j<2?Page::Play:Page::Lost),"Plant loss threshold");}
                playStage(index);
            }
            if(stage.flowers){
                g.age=1;capture(g,stage.id);g.spawn("cowboy",1,leftX+cw*stage.flowers);g.tick();
                expect(g.page==Page::Lost,"Flower crossing");playStage(index);
            }
        }
        if(stage.wi==4){
            int stop=stageDay[index];
            expect(g.nextStop(4)==stop&&g.unlocked(stop)&&!g.unlocked(stop+1),"Caves skipped a day");
            expect(g.audio.music=="iceage"&&g.audio.clips.contains("iceageWin"),"Caves music");
            for(auto& t:stage.terrain)if(t.id=="ice")
                expect(g.at(t.c,t.r)&&g.at(t.c,t.r)->ice==iceHP,"Missing frozen plant");
            expect(g.enemies.size()==stage.frozen.size(),"Frozen zombie count");
            for(auto& e:g.enemies)expect(e.cube==iceHP&&e.action=="iceblock","Missing zombie ice");
            auto advance=[&](int n){while(n--)g.tick();};
            if(stage.day==1){
                for(auto cue:{"iceageFlagIntro","iceageFlag2Intro","iceageFlag2","iceageFinalIntro",
                              "Play_Amb_IceAge_ChillWind","Play_Amb_IceAge_TileSlider_Start","Play_Amb_IceAge_TileSlider_Stop",
                              "Play_Plant_HotPotato_Attack","Play_Plant_IceBlock_Freeze","Play_Zomb_IceAge_Hunter_Impact"})
                    expect(g.audio.clips.contains(cue),"Missing Caves audio");
                expect(!g.openTile(6,0,0)&&!g.openTile(6,4,0)&&g.openTile(5,0,0),"Planting on ice sliders");
                g.spawn("iceage_dodo",2,cx(8));
                auto& dodo=g.enemies.back();
                auto stepDodo=[&](double x){dodo.x=x;dodo.skill-=dt;return g.iceDodo(dodo);};
                expect(!stepDodo(cx(8))&&dodo.dodoRollX==744,"Early Dodo roll");
                expect(!stepDodo(cx(8)-1)&&dodo.dodoRollX==680&&
                       abs(dodo.skill-iceAddRandomChanceForJumpPerGridWalked)<1e-6,"First Dodo roll");
                dodo.skill=1;
                expect(!stepDodo(cx(7))&&stepDodo(cx(7)-1)&&dodo.action=="fly_start","Dodo grid interval");
                g.enemies.clear();g.spawn("iceage_dodo",0,cx(6)+cw/2);
                expect(g.iceDodo(g.enemies.back())&&g.enemies.back().action=="fly_start","Dodo ignored slider");
                g.enemies.clear();
                g.age=1;g.spawn("iceage",0,cx(6)+14*cw/64);g.spawn("iceage",4,cx(6)-13*cw/64);advance(8);
                expect(g.enemies[0].row==1&&g.enemies[1].row==3&&g.enemies[0].slide<0&&g.enemies[1].slide>0,"Slider direction");
                capture(g,"ice-slider");advance(20);
                expect(!g.enemies[0].slide&&!g.enemies[1].slide,"Slider landing");playStage(index);
            }else if(stage.day==2){
                expect(count(stage.deck.begin(),stage.deck.end(),28)&&g.plants.size()==6,"Hot Potato unlock");
                g.age=1;g.deck={28};g.cooldown={0};g.choose(0);
                expect(g.canPlant(5,2)&&!g.canPlant(1,2),"Hot Potato target");capture(g,"ice-frozen");
                g.use(5,2);advance(18);capture(g,"ice-thaw");advance(45);
                expect(!g.at(5,2)->ice&&g.at(5,0)->ice>0,"Hot Potato radius");
                g.plant(1,2,29);advance(60);expect(!g.at(0,2)->ice,"Pepper-pult thaw");
                g.startWind({2});advance(120);
                expect(g.at(5,2)->frost&&!g.at(1,2)->frost,"First chill and heat immunity");
                g.startWind({2});advance(120);
                expect(g.at(5,2)->ice>0&&!g.at(1,2)->ice,"Second chill");playStage(index);
            }else if(stage.day==3){
                expect(g.enemies.size()==2&&stage.belt,"Caves conveyor setup");
                g.age=1;advance(1);capture(g,"ice-blocks");
                int c=int(round((g.enemies.front().x-cx(0))/cw)),r=g.enemies.front().row;
                expect(!g.openTile(c,r,0)&&g.openTile(c,r,28),"Frozen cell occupancy");
                double startX=g.enemies.front().x;
                g.plant(0,r,33);advance(140);
                expect(g.enemies.front().x==startX&&g.enemies.front().targetable(),"Wind moved a frozen block");
                auto& e=g.enemies.front();double hp=e.hp,armor=e.armor;
                g.hurt(e,e.cube);
                expect(!e.cube&&e.action.empty()&&e.hp==hp&&e.armor==armor,"Ice damage overflow");playStage(index);
            }else if(stage.day==12||stage.day==28){
                expect(g.planning&&g.food==stage.standFood,"Frostbite Last Stand");
            }else if(stage.day==13){
                g.age=1;g.spawn("iceage",2,leftX+stage.flowers*cw);g.tick();
                expect(stage.flowers&&g.page==Page::Lost,"Frostbite flower line");playStage(index);
            }else if(stage.day==16){
                expect(stage.saveMowers&&g.mower[2]==1400,"Frostbite mower restriction");
            }else if(stage.day==23||stage.day==27){
                int n=stage.day==23?5:3;
                expect(count_if(g.plants.begin(),g.plants.end(),[](auto& p){return p.guarded;})==n,"Frostbite protected count");
            }else if(stage.day==15){
                expect(g.plants.size()==2&&g.plants[0].guarded&&g.plants[1].guarded,"Protected Pepper-pults");
                g.age=1;g.plants.front().hp=0;g.tick();
                expect(g.page==Page::Lost&&!g.unlocked(stop+1),"Protected plant defeat");playStage(index);
            }else if(stage.day==17){
                g.age=1;g.spawn("iceage_troglobite",0,cx(8));advance(2);
                expect(g.enemies.size()==4&&g.enemies[0].action=="push"&&g.enemies[1].cube==impCubeHP,"Troglobite ice train");
                advance(25);capture(g,"ice-troglobite");playStage(index);
            }else if(stage.day==22){
                g.age=1;g.spawn("iceage_weaselhoarder",4,cx(7));g.enemies.back().hp*=.5;
                double release=g.lookup("iceage_weaselhoarder/weasel_attack")->release();
                advance(int(release/dt));
                expect(g.enemies.size()==1,"Early weasel release");
                advance(30);
                expect(g.enemies.size()>1&&g.enemies[1].b->id=="iceage_weasel","Weasel release");
                capture(g,"ice-weasels");playStage(index);
            }else if(stage.day==24){
                expect(stage.sunGoal==2500&&!g.objectivesMet(),"Caves sun goal");
                g.drop(500,300,2499);g.finish(true);
                expect(g.page==Page::Lost&&!g.unlocked(stop+1),"Sun goal shortfall");playStage(index);
                g.drop(500,300,2500);expect(g.objectivesMet(),"Sun production credit");
            }
        }
        if(stage.wi==5){
            int stop=stageDay[index];
            expect(g.nextStop(5)==stop&&g.unlocked(stop)&&!g.unlocked(stop+1),"Lost City skipped a day");
            expect(g.audio.music=="lostcity"&&g.audio.clips.contains("lostcityWin"),"Lost City score");
            g.age=1;
            if(stage.day==1){
                auto& t=g.tilesOnBoard.front();
                g.plant(t.c,t.r,1);g.lostTick();
                expect(g.drops.size()==1&&g.drops.back().value==50,"Initial Gold Tile sun");
                g.lostTick();expect(g.drops.size()==1,"Duplicate Gold Tile payout");
                t.offset=dt;g.tick();expect(g.drops.size()==2,"Periodic Gold Tile payout");
                playStage(index);
            }else if(stage.day==8||stage.day==24){
                expect(stage.flowers==(stage.day==8?3:2),"Lost City flowers");
                g.spawn("lostcity",2,leftX+stage.flowers*cw);g.tick();
                expect(g.page==Page::Lost,"Lost City flower crossing");playStage(index);
            }else if(stage.day==12){
                expect(stage.sunGoal==5000,"Lost City sun objective");
                g.drop(500,300,4999);g.finish(true);
                expect(g.page==Page::Lost&&!g.unlocked(stop+1),"Sun production shortfall");playStage(index);
                g.drop(500,300,5000);
            }else if(stage.day==15){
                expect(g.plants.size()==2&&g.plants[0].guarded&&g.plants[1].guarded,"Guard both A.K.E.E.s");
                g.plants.front().hp=0;g.tick();expect(g.page==Page::Lost,"Protect A.K.E.E.");playStage(index);
            }else if(stage.day==16)expect(stage.saveMowers&&g.mower[0]==1400,"Lost City mower restriction");
            else if(stage.day==22){
                g.plant(4,0,2);g.plant(4,2,2);g.plant(4,4,2);g.plant(3,0,2);
                for(int i=0;i<32;++i)g.tick();
                expect(!g.at(3,0)&&g.hazards.size()==3,"Fire spread and boulder trigger");
                capture(g,"lost-traps");
                for(int i=0;i<250;++i)g.tick();
                expect(!g.at(4,2),"Rolling boulder impact");playStage(index);
            }else if(stage.day==30){
                for(int r=0;r<5;++r)for(int c=0;c<9;++c)
                    expect(g.openTile(c,r,0)==(c>=3),"Mold planting restriction");
                capture(g,"lost-mold");
            }
        }
        if(stage.wi==6){
            int stop=stageDay[index];
            expect(g.nextStop(6)==stop&&g.unlocked(stop)&&!g.unlocked(stop+1),"Far Future sequence");
            expect(g.audio.music=="future"&&g.audio.clips.contains("futureWin"),"Far Future music");
            if(stage.day==2){
                g.start(index);
                expect(count(g.available.begin(),g.available.end(),50)&&!count(g.available.begin(),g.available.end(),51),"Laser Bean before Blover");
                g.keyDown(VK_DOWN);g.keyDown(VK_SPACE);expect(g.deck.size()==1,"Keyboard pick");
                g.keyDown(VK_BACK);expect(g.deck.empty(),"Keyboard undo");
                for(int n=0;n<g.traySize();++n)g.keyDown(VK_NUMPAD1+n);
                g.keyDown(VK_RETURN);expect(g.page==Page::Play,"Keyboard confirm");
                g.age=1;g.keyDown('Q');expect(g.selected==-2,"Shovel key");
                g.food=1;g.keyDown('E');expect(g.selected==-3,"Food key");
                auto& a=stage.terrain.front();
                auto t=find_if(stage.terrain.begin()+1,stage.terrain.end(),[&](auto& b){return b.id==a.id;});
                expect(t!=stage.terrain.end(),"Missing linked tile");
                g.plant(a.c,a.r,50);g.plant(t->c,t->r,50);g.use(a.c,a.r);
                expect(!g.food&&!g.pulses.empty()&&!g.plants.back().burst,"Power Tile delay");
                for(int j=0;j<int(ceil(t->delay/dt))+1;++j)g.tick();
                expect(g.plants.back().burst>0,"Power Tile transfer");
                capture(g,"future-link");playStage(index);
            }
            if(stage.bomb.zombieDamage){
                g.age=1;g.sunTimer=0;g.tick();expect(g.drops.back().bomb,"Sun bomb sky");
                auto& d=g.drops.back();d.x=cx(3);d.y=cy(1);d.end=cy(3);
                g.plant(3,3,0);g.spawn("future",3,cx(3));
                if(stage.day==4){
                    int before=g.sun;g.drop(cx(4),cy(2),50);g.keyDown('C');g.keyDown('C');
                    expect(g.sun==before+50&&g.drops.size()==1&&g.drops.front().bomb,"Collect key triggered sun bomb");
                    capture(g,"future-bombs");
                }
                lawn(cx(3),cy(1));expect(g.plants.back().hp<=0&&g.enemies.back().dead,"Sun bomb damage");
                playStage(index);
            }
            if(stage.plantLimit>=0){
                g.age=1;g.deck={0};g.cooldown={0};g.sun=500;
                for(int i=0;i<stage.plantLimit;++i)g.plant(i%5,i/5,0);
                g.choose(0);g.use(6,4);expect(g.page==Page::Lost,"Simultaneous plant cap");playStage(index);
            }
            if(stage.sunGoal)g.drop(500,300,stage.sunGoal);
            if(stage.day==15||stage.day==20){
                expect(g.plants.size()==(stage.day==15?3:5)&&g.plants.front().guarded,"Far Future protected plants");
                g.plants.front().hp=0;g.tick();expect(g.page==Page::Lost,"Far Future protect failure");playStage(index);
            }
            if(stage.day==21){g.age=1;lawn(371,cy(2));expect(g.mower[2]>371,"Manual mower reward");}
        }
        if(stage.wi==7){
            expect(g.audio.music==g.battleMusic()&&g.audio.clips.contains(g.battleMusic()),"Night music");
            if(stage.day==1){
                expect(g.graves.size()==10&&g.stone(2,0)&&g.stone(2,0)->kind==1,"Sun grave layout");
                g.age=1;g.stone(2,0)->hp=0;g.tick();
                expect(g.drops.size()==2&&g.drops.front().value*2==graveSun,"Grave sun");
                playStage(index);
                g.age=1;g.plant(1,0,3);auto& mine=g.plants.back();
                mine.age=seeds[3].arm+1;mine.anim="";mine.cool=0;mine.growth=1;
                g.spawn("dark",0,cx(1)+41*cw/64);
                expect(g.target(mine)==1500,"Mine triggered before overlap");
                g.enemies.front().x-=cw/64;
                expect(g.target(mine)<1500,"Mine trigger at bite contact");
                g.enemies.clear();g.feed(mine);for(int i=0;i<110;++i)g.tick();
                expect(g.plants.size()==3&&g.plants.back().growth==1,"Plant Food mine duplication");
                playStage(index);
            }
            if(stage.potions.initial){
                expect(int(g.potions.size())==stage.potions.initial,"Potion count");
                auto p=g.potions.front();g.spawn("dark",p.r,cx(p.c));g.age=1;g.tick();
                auto& e=g.enemies.front();expect(p.speed?e.speedPotions:e.powerPotions,"Potion effect");
                playStage(index);
            }
            if(stage.day==12||stage.day==19){
                expect(g.plants.front().guarded,"Protected mushrooms");
                g.age=1;g.plants.front().hp=0;g.tick();expect(g.page==Page::Lost,"Night protection failure");
                playStage(index);
            }
            if(stage.sunGoal){
                expect(stage.sunGoal==5000&&!g.objectivesMet(),"Night sun goal");
                g.spawn("dark_armor2",1,cx(7));auto& z=g.enemies.back();z.beanSunLeft=int(beanLimit);
                g.payBean(z,1000);expect(g.sunProduced>0,"Sun Bean payment");g.enemies.clear();
                g.drop(500,300,stage.sunGoal-g.sunProduced);
            }
        }
        if(stage.wi==8){
            expect(g.audio.music=="eighties"&&g.jam.empty(),"Tour entry");
            if(stage.day==2)expect(g.at(5,1)&&g.at(5,1)->k==60,"Phat Beet placement");
            if(stage.day==9){
                expect(g.plants.size()==10&&stage.sunGoal==2000&&!g.objectivesMet(),"Sunflower challenge");
                g.drop(500,300,stage.sunGoal);
            }
            if(stage.day==13||stage.day==24)expect(g.planning&&g.sun==2000&&g.food==2,"Tour Last Stand");
            if(stage.day==21){
                expect(stage.flowers==3,"Tour flower line");
                double line=leftX+stage.flowers*cw;
                g.spawn("eighties_imp",2,line);
                auto& imp=g.enemies.back();imp.perform("fly");
                g.checkMower(imp);expect(g.page==Page::Play,"Airborne Imp crossed flowers");
                imp.perform("land");g.checkMower(imp);
                expect(g.page==Page::Lost,"Grounded Imp trampled flowers");playStage(index);
            }
            if(stage.day==30)expect(stage.plantLimit==15,"Tour plant limit");
            if(stage.day==5||stage.day==15||stage.day==26){
                expect(g.plants.size()==(stage.day==15?5:4)&&g.plants.front().guarded,"Tour protected plants");
                g.plants.front().hp=0;g.tick();expect(g.page==Page::Lost,"Tour protect failure");playStage(index);
            }
        }
        if(stage.wi==9){
            expect(g.nextStop(9)==stageDay[index]&&!g.unlocked(stageDay[index]+1),"Jurassic Marsh skipped a day");
            expect(g.audio.music==g.battleMusic()&&g.audio.clips.contains(g.audio.music),"Jurassic Marsh music");
            if(stage.day==1){
                g.sendDino("raptor",2,2);g.spawn("dino",2,cx(2));
                auto& d=g.dinos.front();d.x=cx(raptorActivationGridX);
                g.raptorTick(d,false,false);
                expect(d.clip=="idle_left"&&d.x==cx(raptorActivationGridX),"Raptor chased a landed zombie");
                g.charmDinos(2);expect(d.charmed&&!g.hasDino(2),"Perfume-shroom");
                playStage(index);
            }
            if(stage.day==7||stage.day==19)expect(stage.flowers==5.5,"Half-tile flower line");
            if(stage.day==12)expect(stage.lossLimit==6,"Jurassic Marsh plant loss");
            if(stage.day==15)expect(g.plants.size()==2&&g.plants.front().guarded,"Protect Primal Wall-nuts");
            if(stage.day==16)expect(stage.saveMowers,"Jurassic Marsh mower challenge");
            if(stage.day==20){expect(stage.sunGoal==2000&&!g.objectivesMet(),"Jurassic Marsh sun");g.drop(500,300,2000);}
            if(stage.day==22||stage.day==27)expect(g.planning&&g.sun==3000&&g.food==(stage.day==22?3:4),"Jurassic Marsh Last Stand");
            if(stage.day==26)expect(!g.openTile(0,2,14)&&!g.openTile(1,2,14)&&g.openTile(2,2,14),"Jurassic Marsh mold");
            if(stage.choose&&!stage.preset)for(int k:{14,68,69,70,71,72,73})
                expect(bool(count(g.available.begin(),g.available.end(),k))==(count(stage.deck.begin(),stage.deck.end(),k)&&
                       (g.done.contains(unlockDay[k])||count(stage.loans.begin(),stage.loans.end(),k))),"Jurassic Marsh loan or reward");
        }
        if(stage.wi==10){
            expect(g.nextStop(10)==stageDay[index]&&!g.unlocked(stageDay[index]+1),"Beach skipped a day");
            expect(g.audio.music=="beach","Beach track");
            if(stage.day==1)expect(g.openTile(5,1,32)&&g.openTile(5,1,37)&&g.openTile(5,1,75),"Water-capable plant blocked");
            if(stage.day==1)expect(g.water(4)&&!g.water(3)&&g.pad(4,0)&&g.openTile(4,0,0)&&!g.openTile(4,0,3)&&!g.openTile(5,1,0)&&g.openTile(5,1,15),"Beach planting");
            if(stage.day==8){
                g.age=1;g.waveTimer=100;
                for(int r=0;r<5;r++){
                    g.spawn("beach_fem",r,cx(7));g.deck.push_back(79+r%4);g.cooldown.push_back(0);
                    g.choose(0);g.use(1,r);
                }
                expect(g.shots.size()==5&&g.plants.empty(),"Bowling cards must launch projectiles");
                for(int n=0;n<18;n++)g.tick();
                capture(g,"beach-bowling");
                g.deck.clear();g.cooldown.clear();g.beltPositions.clear();
                for(int j=0;j<5;++j){
                    int k=79+j;
                    g.deliverPacket(k);
                    g.beltPositions[j]=g.beltStart+g.beltStep*j;
                    auto& a=packetArt.at("seed"+seeds[k].id);
                    auto& tile=g.tiles[g.images.at("seed"+seeds[k].id)];
                    expect(a.x+tile.w*.25f==59.5f&&a.y+tile.h*.25f==37.5f,"Bowling packet centering");
                    g.mx=64;g.my=g.packetY(j)+g.beltStep*.5f;
                    expect(g.packetAt()==j,"Bowling conveyor hit test");
                }
                g.mx=g.my=-1;capture(g,"beach-packets");
                log<<"Five Bowling Bulb packet centers and conveyor hit targets passed.\n";
                playStage(index);
            }
            if(stage.day==5||stage.day==16||stage.day==18||stage.day==26){
                int drops=0;for(auto& w:stage.waves)drops+=w.food;
                expect(drops==(stage.day==16?6:5),"Beach conveyor Plant Food");
            }
            if(stage.day==13){expect(stage.sunGoal==2000&&stage.plantLimit==35,"Beach sun challenge");g.drop(500,300,2000);}
            if(stage.day==8||stage.day==24)expect(stage.foul==2&&g.openTile(1,0,79)&&!g.openTile(2,0,79),"Bowling line");
        }
        if(stage.id=="modern30"){
            expect(stage.flowers==5.5,"Modern Day flower line");
            g.spawn("modern_superfanimp",2,leftX+stage.flowers*cw);
            auto& imp=g.enemies.back();
            imp.perform("fly");g.checkMower(imp);
            expect(g.page==Page::Play,"Kicked Super-Fan Imp trampled flowers in flight");
            imp.perform("land");g.checkMower(imp);
            expect(g.page==Page::Lost,"Landed Super-Fan Imp missed flowers");
            log<<"Modern Day 30 airborne and grounded flower collisions passed.\n";
            playStage(index);
        }
        if(stage.wi>=2&&g.planning){expect(g.sun==stage.sun,"Last Stand budget");g.startHorde();}
        if(stage.corral){
            expect(wstring_view(corralAdvice[stage.corralPrompt])==(stage.day==12?L"Plant the Bloomerang to begin":L"Plant the Peashooter to begin")&&
                   stage.corralTutorial==(stage.day==4),"Corral starter prompt");
            g.age=1;g.choose(0);
            if(stage.day==4)capture(g,"corral-hint");
            int r=g.tilesOnBoard.front().r,to=g.tilesOnBoard.front().hi;
            expect(!g.canPlant(0,to),"Corral track restriction");
            for(int k:{15,45,78,90})expect(!g.openTile(0,r,k),"Unsupported plant on minecart");
            g.use(0,r);expect(g.at(0,r),"Corral starter");
            g.use(0,to);expect(g.at(0,to)&&!g.at(0,r),"Move occupied cart");
            g.selected=-2;g.use(0,to);g.tick();
            expect(g.deck==stage.deck&&g.plants.empty()&&!g.wave,"Corral shovel recovery");
            g.choose(0);g.use(0,to);
            capture(g,stage.day==4?"corral":stage.id);
            g.waveTimer=0;g.tick();
            expect(g.wave==1&&!g.enemies.empty()&&g.deck.empty(),"Corral starter wave");
            g.waveAge=6;g.threshold=1e6;
            for(int i=0;i<130;++i)g.tick();
            expect(g.wave==1,"Corral overlapping rounds");
            for(auto& z:g.enemies)g.hurt(z,900000);
            for(int i=0;i<119;++i)g.tick();
            expect(g.wave==1,"Corral intermission");
            for(int i=0;i<200&&g.wave==1;++i)g.tick();
            expect(g.wave==2&&g.corralWaiting&&g.deck.size()==1&&
                   g.deck.front()==(stage.day==4?0:stage.day==12?25:2),"Second corral packet");
            auto x=g.enemies.at(0).x;
            for(int i=0;i<90;++i)g.tick();
            expect(g.enemies.at(0).x==x,"Corral preview moved");
            playStage(index);g.age=1;g.choose(0);g.use(0,r);
        }
        if(stage.killCount){
            g.age=1;
            auto kill=[&](){g.spawn("pirate",2,900);g.hurt(g.enemies.back(),10000);};
            kill();g.age+=stage.killSeconds+1;expect(!g.killProgress(),"Expired kill");
            for(int j=0;j<stage.killCount;++j)kill();
            if(stage.sunGoal){expect(!g.objectivesMet(),"Sun goal");g.drop(500,300,stage.sunGoal);}
            expect(g.objectivesMet(),"Timed objective");
            g.enemies.clear();
        }
        if(stage.id=="egypt18"||stage.id=="egypt24"){
            bool early=stage.day==18;
            expect(g.planning&&g.sun==(early?2200:2450)&&g.food==(early?2:3),"Last Stand budget");
            for(int k:stage.deck)expect(k!=1&&k!=13&&k!=16&&k!=11,"Last Stand excluded seed");
            int budget=g.sun;
            for(int r=0;r<5;++r){g.choose(int(g.deck.size())-1);g.use(0,r);}
            for(int j=0;j<1200;++j)g.tick();
            expect(!g.wave&&g.drops.empty()&&g.sun==budget-500,"Last Stand advanced before launch");
            capture(g,stage.id);
            for(int r=0;r<5;++r){click(1300,706);g.use(0,r);}
            expect(g.sun==budget,"Last Stand shovel refund");
            click(681,47);expect(!g.planning&&g.age<0,"Last Stand launch");
            for(int j=0;j<360;++j)g.tick();
            expect(g.drops.empty(),"Last Stand sky sun");
        }
        g.age=1;
        expect(g.audio.clips.count(g.stage().world)&&g.images.count(g.stage().world),"Missing world content");
        if(!capturedBelt&&g.stage().belt){
            for(int i=0;i<380;i++)g.tick();
            capture(g,"conveyor");capturedBelt=true;playStage(index);g.age=1;
        }
        if(seen!=g.world){
            seen=g.world;
            g.go(Page::Days);g.focusMap(stageDay[index]);
            capture(g,"map-"+g.stage().world);
            if(g.stage().choose&&g.unlocked(g.focusDay)){
                g.playFocused();
                if(stage.foodIntro){
                    expect(g.lesson==Game::Lesson::Intro,"Map to Plant Food intro");
                    click(1170,709);
                }
                if(g.story)click(1170,709);
                if(g.inLesson())click(1170,709);
                expect(g.page==Page::Chooser,"Map to plant selection");
                g.mx=-1;g.my=-1;capture(g,"choose-"+g.stage().world);
                click(g.seedX(1)+50,g.seedY(1)+36);click(g.seedX(4)+45,g.seedY(4)+36);
                if(g.world==1){
                    capture(g,"choose-order");
                    auto saved=g.available;
                    g.available.clear();
                    set<string> frames;
                    for(int k=0;k<std::size(seeds);++k){
                        auto& info=packetArt.at("seed"+seeds[k].id);
                        expect(g.images.contains(info.frame),"Missing original seed packet frame");
                        frames.insert(info.frame);
                        g.available.push_back(k);
                        g.showSeed(k);
                        float x=g.seedX(k),y=g.seedY(k);
                        expect(x>=158&&x+119<=836&&y>=344&&y+75<=738,"Seed packet outside chooser");
                        g.mx=x+59;g.my=y+37;
                        expect(g.hoveredSeed()==k,"Overlapping packet targets");
                    }
                    g.turn(-100);expect(g.seedScroll==0,"Seed scroll top");
                    g.mx=211;g.my=512;expect(g.holdSeeds(),"Chooser drag start");
                    g.my-=88;g.slideSeeds(true);
                    expect(g.seedScroll==88&&g.deck.size()==2,"Dragging picked a packet");
                    g.keyDown(VK_NEXT);expect(g.seedScroll==440,"Page down");
                    g.keyDown('1');expect(g.seedScroll==0&&g.seedFocus==0,"Reveal keyboard selection");
                    g.pickSeed(0);g.seedFocus=-1;
                    g.turn(5);
                    expect(frames.size()==13&&packetArt.at("seedspikeweed").y==28&&
                           packetArt.at("seedgravebuster").y==-2,"Home world or trimmed packet placement");
                    g.mx=g.my=-1;capture(g,"seed-frames");
                    g.deck.push_back(33);expect(packetArt.at("seed"+seeds[33].id).premium,"Premium packet");
                    capture(g,"seed-chosen-premium");g.deck.pop_back();
                    log<<g.available.size()<<" packets, 11 home worlds, starter and premium frames, chooser bounds and pointer positions passed.\n";
                    g.available=saved;g.seedScroll=0;
                }
                g.escape();expect(g.page==Page::Days&&g.focusDay==stageDay[index],"Chooser back");
            }
            playStage(index);g.age=1;
            for(int r=0;r<5;r++)if(g.row(r)){
                g.spawn(g.stage().waves.front().spawn.empty()?"tutorial":g.stage().waves.front().spawn.front().id,r,cx(7));
                if(!g.at(1,r))g.plant(1,r,r%2);
            }
            for(int i=0;i<105;i++)g.tick();
            g.mx=-1;g.my=-1;
            capture(g,g.stage().id);
            if(g.world==1){
                g.pauseGame();capture(g,"paused");g.pauseGame();
                if(g.enemies.size()>3){
                    g.enemies[1].food=true;
                    g.enemies[2].freeze=4;
                    g.enemies[3].freeze=4;g.enemies[3].buttered=true;
                    capture(g,"effects");
                }
                g.finish(false);capture(g,"lost");
            }
            playStage(index);g.age=1;
        }
        // Exercise every imported wave independently of the player's strategy.
        while(g.wave<g.stage().waves.size()){
            size_t winds=g.winds.size(),prior=g.enemies.size();
            int leaves=stage.waves[g.wave].food;
            g.sendWave();++waveCount;
            if(g.corralWaiting){
                for(auto& t:g.tilesOnBoard)if(t.id=="cart"&&!g.at(t.c,t.r)){
                    g.choose(0);g.use(t.c,t.r);break;
                }
                expect(!g.corralWaiting,"Corral packet release");
            }
            // A Dodo's exit outlasts the four-second wave floor. This loop
            // drives each wave explicitly so a long animation cannot skip one.
            g.waveTimer=1e6;g.threshold=-1;
            if(stage.wi==7){
                for(int j=0;j<62&&!g.pendingRises.empty();++j)g.tick();
                expect(g.pendingRises.empty(),"Grave ambush missed its deadline");
            }
            if(stage.id=="future12"&&g.wave==7)
                expect(any_of(g.enemies.begin()+prior,g.enemies.end(),[](auto& e){return e.b->id=="disco_mech"&&e.row==4;}),
                       "Scripted Disco-tron moved from the bottom row");
            if(stage.id=="pirate8"&&g.wave==10){
                int raiders=0;
                for(size_t j=prior;j<g.enemies.size();++j)if(g.enemies[j].b->id=="swashbuckler"){
                    expect(g.enemies[j].delay==max(0,raiders-2),"Boarding party spacing");++raiders;
                }
                expect(raiders==6,"Boarding party size");
            }
            for(size_t j=prior;j<g.enemies.size();++j)if(g.enemies[j].food){
                expect(g.enemies[j].b->canCarryFood,"Ineligible Plant Food carrier");
                --leaves;
            }
            expect(leaves==0,"Wave leaf accounting");
            if(stage.wi==2&&!stage.planks.empty()&&!stage.boss){
                auto& batch=stage.waves[g.wave-1].spawn;
                for(size_t j=0;j<batch.size();++j)if(batch[j].row<0){
                    auto& z=g.enemies[prior+j];
                    bool gap=z.b->id=="swashbuckler"||z.b->id=="seagull"||z.b->id=="cannon";
                    expect(g.plank(z.row)!=gap,"Pirate entrance lane");
                }
            }
            if(stage.wi==11){
                auto& wave=stage.waves[g.wave-1];
                if(wave.flag)expect(g.audio.music==(g.wave==stage.waves.size()?"modernFinal":"modernFlag"),"Modern Day flag");
                if(g.wave==1&&(stage.day==4||stage.day==7||stage.day==9))
                    expect(g.jam==(stage.day==4?"jam_pop":stage.day==7?"jam_rap":"jam_punk")&&g.audio.music=="modern","Modern Day jam or soundtrack");
                for(auto& gate:g.portals)expect(!gate.ids.empty(),"Empty rift");
                for(int t=0;t<7200&&!g.portals.empty();++t)g.tickRifts();
                expect(g.portals.empty(),"Rift failed to close");
            }
            if(stage.wi==10){
                auto& w=stage.waves[g.wave-1];
                if(w.tide>=0){++tides;expect(g.seaTo==w.tide,"Tide target");}
                expect(g.enemies.size()>=prior+w.spawn.size(),"Beach wave contents");
                for(size_t j=0;j<w.spawn.size();j++)if(w.spawn[j].ambush){
                    ++ambushes;expect(g.enemies[prior+j].emerge>0,"Low tide ambush");
                }
            }
            if(stage.wi==9)for(auto& arrival:stage.waves[g.wave-1].dinosaurs){
                ++dinoCalls;
                expect(any_of(g.dinos.begin(),g.dinos.end(),[&](auto& d){
                    return d.id==arrival.species&&d.row==arrival.row&&g.lookup(d.key());
                }),"Missing dinosaur or wrong lane");
            }
            if(stage.wi==8){
                auto id=stage.waves[g.wave-1].genre;
                if(*id){
                    ++jamChanges;
                    expect(g.scheduledJam==id&&g.audio.genre==g.jam&&g.audio.clips.contains(id),"Tour music switch");
                    if(g.ballad<=0)expect(g.jam==id,"Incorrect jam");
                }
                if(stage.day==1&&g.wave==1){
                    g.setBallad(.1);expect(g.audio.genre=="jam_ballad","Power Ballad");
                    for(int n=0;n<8;n++)g.tick();
                    expect(g.jam=="jam_rap"&&g.audio.genre==g.jam,"Resume interrupted song");
                }
            }
            if(stage.wi==4){
                auto& wave=stage.waves[g.wave-1];
                expect(g.enemies.size()>=prior+wave.spawn.size()&&g.winds.size()==winds+wave.winds.size(),"Caves wave contents");
                for(size_t i=0;i<wave.winds.size();++i)
                    expect(g.winds[winds+i].row==wave.winds[i],"Caves wind lane");
                for(size_t i=0;i<wave.spawn.size();++i)if(wave.spawn[i].storm){
                    auto& z=g.enemies[prior+i];
                    expect(z.stormGoal>0&&!z.targetable(),"Snowstorm collision");
                }
                if(wave.flag){
                    string key=g.wave==stage.waves.size()?"iceageFinal":"iceageFlag";
                    expect(g.audio.music==key&&g.audio.clips.contains(key),"Caves wave music");
                }
                if(stage.day==5&&(g.wave==3||g.wave==6)){
                    int frames=g.wave==3?53:330;
                    for(int j=0;j<frames;++j)g.tick();
                    capture(g,frames==53?"ice-wind":"ice-snowstorm");
                }
            }
            if(stage.wi==5){
                auto& wave=stage.waves[g.wave-1];
                expect(g.enemies.size()>=prior+wave.spawn.size(),"Lost City wave contents");
                if(wave.flag)expect(g.audio.music==(g.wave==stage.waves.size()?"lostcityFinal":"lostcityFlag"),"Lost City flag music");
                for(size_t i=0;i<wave.spawn.size();++i)if(wave.spawn[i].id=="lostcity_lostpilot"){
                    auto& z=g.enemies[prior+i];
                    expect(z.action=="hang_drop"&&z.x>=cx(wave.spawn[i].lo)-10*cw/64&&z.x<=cx(wave.spawn[i].hi)-10*cw/64,"Pilot placement");
                }
            }
            if(stage.wi==7&&stage.waves[g.wave-1].flag&&g.battleMusic()=="dark")
                expect(g.audio.music==(g.wave==stage.waves.size()?"darkFinal":"darkFlag"),"Dark Ages flag music");
            if((stage.wi==1||stage.wi==2)&&stage.waves[g.wave-1].flag){
                string key=stage.world+(g.wave==stage.waves.size()?"Final":"Flag");
                expect(g.audio.music==key&&g.audio.clips.contains(key),"Early world flag music");
            }
            if(stage.wi==3&&stage.waves[g.wave-1].flag){
                string key=!stage.musicType.empty()?"cowboy"+stage.musicType:
                    g.wave==stage.waves.size()?"cowboyFinal":"cowboyFlag";
                expect(g.audio.music==key&&g.audio.clips.contains(key),"West wave music");
            }
            if(stage.id=="egypt18"&&g.wave==1){
                for(int j=0;j<54;++j)g.tick();
                int storms=0,waiting=0;
                for(auto& e:g.enemies)if(e.stormGoal>0){++storms;waiting+=e.delay>0;expect(!e.targetable(),"Storm collision");}
                expect(storms==10&&waiting==8,"Sandstorm groups");
                for(int j=54;j<330;++j)g.tick();
                capture(g,"sandstorm");
            }
            for(auto& e:g.enemies){
                expect(g.row(e.row)&&g.lookup(e.key()),"Unknown enemy or lane");
                ++actors;e.delay=0;
            }
            for(int i=0;i<15;i++)g.tick();
            for(auto& e:g.enemies)g.hurt(e,900000);
            // Let the final death animation finish, including the 5.7 s Dodo exit.
            int settle=stage.wi==11?600:270;
            if(g.wave==stage.waves.size())for(auto& e:g.enemies)
                settle=max(settle,int(ceil(g.duration(e.key())/dt))+2);
            for(int i=0;i<settle&&!g.enemies.empty();i++){
                g.tick();
                if(stage.wi==11)for(auto& e:g.enemies)if(!e.dead)g.hurt(e,900000);
            }
        }
        if(g.page!=Page::Won)log<<g.stage().id<<" remaining "<<g.enemies.size()<<"\n";
        expect(g.page==Page::Won,"Stage did not finish");
        awaitReward();expect(g.linesLeft==(g.firstClear?stage.firstOutro:stage.replayOutro).count,"Incorrect victory conversation");
        if(g.story)click(1170,709);
        if(stage.wi==4){
            expect(g.firstClear&&g.hasNextDay()&&g.nextStop(4)==stageDay[index]+1,"Caves next-day unlock");
            expect(g.unlocked(stageDay[index])&&!g.unlocked(stageDay[index]+2),"Caves replay and frontier");
            if(stage.day==29)log<<"Frostbite Caves Days 1-29: sequential unlocks, ice, heat, wind, snowstorms, sliders, Troglobites, weasels, objectives and music passed.\n";
        }
        if(stage.wi==6){
            expect(g.firstClear&&g.hasNextDay()&&g.nextStop(6)==stageDay[index]+1,"Far Future unlock");
            if(stage.day==24)log<<"Far Future Days 1-24 passed progression, controls, reward locks, linked food, bombs, plant caps, protection and mowers.\n";
        }
        if(stage.wi==5){
            expect(g.firstClear&&g.hasNextDay()&&g.nextStop(5)==stageDay[index]+1,"Lost City unlock");
            if(stage.day==31)log<<"Lost City Days 1-31: Gold Tiles, pilots, flowers, protected plants, sun goal, traps, mold, wave music and progression passed.\n";
        }
        if(stage.wi==7){
            expect(g.firstClear&&g.hasNextDay()&&g.nextStop(7)==stageDay[index]+1,"Night unlock");
            if(stage.day==19)log<<"Dark Ages Nights 1-19 passed grave, potion, objective, music and progression checks.\n";
        }
        if(stage.wi==8){
            expect(g.firstClear&&g.hasNextDay()&&g.nextStop(8)==stageDay[index]+1,"Tour sequential unlock");
            if(stage.day==31){
                expect(jamChanges==137,"Missing jam cues");
                log<<"Neon Mixtape Tour Days 1-31, 137 jam cues, Ballad return, objectives and progression passed.\n";
            }
        }
        if(stage.wi==10){
            expect(g.firstClear&&g.hasNextDay()&&g.nextStop(10)==stageDay[index]+1,"Beach sequential unlock");
            if(stage.day==31)expect(tides==187&&ambushes==290,"Beach tide or ambush totals");
            if(stage.day==31)log<<"Big Wave Beach Days 1-31, "<<tides<<" tide commands, "<<ambushes<<" ambush zombies, sequential clears passed.\n";
        }
        if(stage.wi==9){
            expect(g.firstClear&&g.hasNextDay()&&g.nextStop(9)==stageDay[index]+1,"Jurassic Marsh sequential unlock");
            if(stage.day==31){
                expect(dinoCalls==242,"Missing dinosaur waves");
                log<<"Jurassic Marsh Days 1-31, "<<dinoCalls<<" dinosaur arrivals, objectives, music, loans and progression passed.\n";
            }
        }
        awaitReward();
        if(stage.wi==11)expect(g.firstClear&&g.hasNextDay(),"Modern Day sequential unlock");
        auto& prize=g.stage().reward;
        if(g.firstClear&&!prize.empty()){
            expect(!g.prizeTitle().empty(),"Unnamed first-clear reward");
            if(prize=="upgrade_starting_sun_lvl1")capture(g,"sun-upgrade");
            if(prize.starts_with("pinata_")||prize=="mapgadget"||stage.wi==3||stage.wi==4||stage.wi==5||stage.wi==6||stage.wi==7||stage.wi==8||stage.wi==9||stage.wi==10||prize=="upgrade_starting_sun_lvl1"){
                expect(g.images.contains("seed"+prize)||g.images.contains("reward"+prize)||g.lookup(prize+"/idle"),"Missing prize artwork");
                if(g.stage().day<=5)capture(g,"reward-"+prize);
            }
        }
    }
    log<<"Active Egypt and Jurassic opening placements, Egypt chooser and challenges, Pirate sun, flowers, mowers and timed objectives passed.\n";
    log<<"Wild West conveyor, stacked pods, Gargantuar and bull launches, chicken flock, flowers, sun limit, shovel upgrades, Plant Food refresh, plant loss, protected nuts and music switches passed.\n";
    log<<"Play, resume, skip, completed tutorial, 12 maps and lawn captures passed.\n";
    log<<"Manual selections "<<choosers<<" plus scripted lessons and conveyors.\n";
    size_t scripted=0;
    for(auto& s:stages)scripted+=s.waves.size();
    expect(scripted==waveCount,"Wave omitted by campaign check");
    log<<"Stage checks "<<std::size(stages)<<" waves "<<waveCount<<" actors "<<actors<<"\n";
    g.host.gardenUpgrades=false;playStage(5);g.age=1;
    expect(g.sun==g.stage().sun&&g.foodSlots==3&&g.traySize()==7&&g.plants.empty()&&!g.food,"Replayed Egypt opening with bonuses off");
    g.sun=100;g.deck={0};g.cooldown={0};g.choose(0);g.use(2,2);g.selected=-2;g.use(2,2);
    expect(!g.sun,"Disabled shovel bonus");
    g.cooldown={2*dt};g.sun=100;
    click(g.packetX()+35,g.packetY(0)+31);
    expect(g.selected==0&&!g.canPlant(3,2),"Cannot preselect recharging packet");
    lawn(cx(3),cy(2));g.tick();
    expect(g.selected==0&&!g.at(3,2)&&g.sun==100&&g.cooldown[0]>0,"Early click spent or deselected packet");
    g.keyDown('1');expect(g.selected==-1,"Recharge selection cancel");
    g.keyDown('1');expect(g.selected==0,"Hotkey preselection");
    g.tick();
    expect(g.canPlant(3,2)&&!g.at(3,2),"Recharge did not arm or planted automatically");
    lawn(cx(3),cy(2));
    expect(g.at(3,2)&&!g.sun&&g.selected==-1&&g.cooldown[0]>0,"Ready packet failed to plant");
    g.keyDown('1');expect(g.selected==-1,"Unaffordable preselection");
    log<<"Mouse and keyboard packet preselection, cooldown, cancel and cost passed.\n";
    g.host.gardenUpgrades=true;
    log<<"Action-specific leaves, Pirate lane rules, earned packets and optional garden upgrades passed.\n";
    playStage(5);g.age=1;
    expect(g.sun==g.stage().sun+25,"Starting sun upgrade");
    expect(g.foodSlots==4,"Egypt Plant Food slot did not carry over");
    g.food=3;g.drops={{800,420,420,0,0},{800,420,420,0,0}};
    lawn(800,420);lawn(800,420);
    expect(g.food==4&&g.drops.size()==1,"Plant Food pickup limit");
    g.plants.clear();g.plant(0,2,0);click(37,724);g.use(0,2);click(37,724);g.use(0,2);
    expect(g.food==3&&g.plants.front().burst>0,"Duplicate Plant Food spend");
    g.escape();click(1230,40);expect(g.fast,"Fast forward on");
    click(1230,40);expect(!g.fast,"Fast forward off");
    {
        auto before=g.rng;
        for(int k:{0,1,4,5,6,7,8,9,10}){
            g.enemies.clear();g.shots.clear();g.plants.clear();g.drops.clear();g.graves.clear();
            for(auto cell:{Cell{4,2},Cell{2,2},Cell{3,1},Cell{3,3},Cell{8,2}})g.spawn("mummy",cell.r,cx(cell.c));
            for(auto& e:g.enemies)e.hp=5000;
            g.plant(3,2,k);g.food=1;g.selected=-3;g.use(3,2);
            auto& p=g.plants.front();
            expect(!g.food&&p.burst>0,"Powered attack failed to start");
            for(int f=0;f<360&&p.burst>0&&p.hp>0;++f)g.grow(p);
            if(k==0)expect(g.shots.size()==60,"Peashooter volley");
            if(k==1)expect(g.drops.size()==3,"Sunflower burst");
            if(k==7)expect(g.shots.size()==91&&g.shots.back().damage==600,"Repeater finisher");
            for(auto& q:g.shots){
                int ticks=0;
                while(!g.travel(q))expect(++ticks<600,"Powered shot stalled");
            }
            if(k==4||k==5||k==6||k==9)for(auto& e:g.enemies)
                expect(k==9?e.freeze>0:e.hp<5000,"Missed powered target");
            if(k==8||k==10)expect(g.enemies.front().hp==3200&&g.enemies.back().hp==5000,"Powered melee range");
        }
        #include "modern_plant_checks.h"
        g.rng=before;log<<"Nine Plant Food attacks passed through lawn input.\n";
    }
    g.finish(true);expect(!g.firstClear&&g.prizeTitle().empty(),"Repeated first-clear reward");
    g.start(4);g.age=1;g.plants.clear();g.graves.clear();
    g.plant(2,2,20);g.use(2,2);
    for(int i=0;i<25;++i)g.grow(g.plants.front());
    expect(g.shots.size()==1&&g.shots[0].k==20,"Coconut manual shot");
    g.plant(2,1,19);g.fire(g.plants.back());
    expect(g.shots.size()==4,"Threepeater lanes");
    g.plants.clear();g.shots.clear();
    g.plant(0,2,16);g.fire(g.plants.front());expect(g.drops.size()==2,"Twin Sunflower production");
    g.feed(g.plants.front());for(int i=0;i<90;++i)g.grow(g.plants.front());
    expect(g.drops.size()==7,"Twin Sunflower Plant Food");
    g.plant(1,2,17);
    for(int r=1;r<=4;++r)g.spawn("mummy",r,cx(6));
    g.enemies[1].eating=true;
    double mummyHp=g.enemies.front().hp;
    g.fire(g.plants.back());
    for(int i=0;i<65;i++)expect(!g.travel(g.shots.front()),"Early melon impact");
    expect(g.travel(g.shots.front())&&g.enemies[1].hp==mummyHp-80&&g.enemies[0].hp==mummyHp-40&&g.enemies[3].hp==mummyHp,"Melon splash");
    g.shots.clear();g.feed(g.plants.back());
    for(int i=0;i<160;i++)g.grow(g.plants.back());
    expect(g.shots.size()==4&&g.shots.front().damage==200,"Melon Plant Food volley");
    log<<"Last Stand planning, refunds, sandstorm groups, sun upgrade, Twin Sunflower and Melon-pult passed.\n";
    g.start(4);g.age=1;g.plants.clear();g.graves.clear();g.plant(2,2,2);
    g.spawn("tutorial",2,cx(2)+21*cw/64);
    vector<pair<int,double>> parrots;
    {
        auto& z=g.enemies.front();auto& nut=g.plants.front();
        g.walk(z,parrots);
        expect(!z.eating&&nut.hp==seeds[2].hp,"Bite before overlap");
        z.x=cx(2)+20*cw/64;
        for(int i=0;i<180;++i){
            g.walk(z,parrots);
            expect(z.eating&&abs(nut.hp-(seeds[2].hp-100*(i+1)*dt))<1e-6,"Continuous bite damage");
            expect((z.bite==1)==(i%60==0),"Chew audio cadence");
            if(i==42)capture(g,"first-bite");
        }
        z.freeze=.5;
        for(int i=0;i<25;++i)g.walk(z,parrots);
        expect(abs(nut.hp-seeds[2].hp+300)<1e-6,"Frozen zombie kept chewing");
        z.freeze=0;z.reverse=true;z.x=cx(2)-20*cw/64;
        expect(!g.zone(z,true).overlaps(g.plantZone(nut)),"Reversed bite early");
        z.x+=cw/64;
        expect(g.zone(z,true).overlaps(g.plantZone(nut)),"Reversed bite late");
        z.reverse=false;z.x=cx(2)+5*cw/64;
        expect(!g.zone(z,true).overlaps(g.plantZone(Plant{2,2,3,300})),"Mine too wide");
        z.x=cx(2);
        expect(g.zone(z,true).overlaps(g.plantZone(Plant{2,2,3,300})),"Missed small mine");
    }
    g.enemies.clear();g.spawn("seagull",2,cx(2));g.plant(2,2,12);
    auto hp=g.enemies.front().hp;g.fire(g.plants.back());
    expect(g.enemies.front().hp==hp,"Ground trap hit a flyer");
    Shot returning{5,2,601,350,600,350,900,-300,20,0};
    expect(g.travel(returning)&&returning.x==600,"Bloomerang passed its plant");
    g.enemies.clear();g.spawn("mummy",2,800);
    auto& contact=g.enemies.front();
    double health=contact.hp;
    auto box=g.zone(contact);
    expect(box.x==485&&box.w==32&&box.y==289&&box.h==95,"Mummy board coordinates");
    Shot high{0,2,740,g.viewY(273),740,g.viewY(273),1200,9000,20,0};
    expect(!g.travel(high)&&contact.hp==health,"Shot passed above head");
    Shot pea{0,2,763,400,763,400,1200,360,20,0};
    expect(!g.travel(pea)&&contact.hp==health,"Pea hit before contact");
    expect(g.travel(pea)&&contact.hp==health-20,"Pea leading edge missed");
    Shot reverse{22,2,850,400,850,400,0,-6000,20,0};
    expect(g.travel(reverse)&&contact.hp==health-40,"Reverse projectile skipped target");
    contact.eating=true;
    auto kernelPult=g.makePlant(1,2,6);kernelPult.anim="attack2";
    g.fire(kernelPult);auto butter=g.shots.back();g.shots.pop_back();
    for(int i=0;i<64;++i){
        expect(!g.travel(butter),"Early butter impact");
        if(i==35)expect(abs(g.boardY(butter.y)-185.5476)<.001&&abs(g.boardX(butter.x)-406)<.001,"Butter arc midpoint");
    }
    expect(g.travel(butter)&&contact.buttered&&contact.freeze==8,"Butter flight or stun duration");
    Shot bloom{5,2,1238,400,600,400,0,420,20,0};
    expect(!g.travel(bloom)&&bloom.speed<0&&bloom.wait==.25,"Bloomerang turnaround");
    {
        auto rng=g.rng;
        for(auto key:{"Play_Chomp","Play_Chomp_Soft","Play_Zomb_Eighties_8Bit_Chomp"})
            expect(g.audio.clips.contains(key),"Missing chew sound");
        for(auto& [key,b]:breeds){
            if(!b.eatSound.empty())expect(g.audio.clips.contains(b.eatSound),"Missing special chew");
            for(int dir:{1,-1}){
                g.enemies.assign(1,Enemy{1,2,&b,800,5000,0,0,1});
                auto& z=g.enemies.front();z.reverse=dir<0;
                auto rect=g.zone(z);
                expect(rect.x==491-b.hit.w/2+dir*b.hit.x&&rect.w==b.hit.w,"Facing changed width");
                double x=800-dir*140.,y=g.viewY(rect.midY());
                Shot shot{dir>0?0:22,2,x,y,x,y,0,dir*16800.,20,0};
                if(!g.travel(shot))throw runtime_error("Swept contact "+key);
            }
        }
        log<<2*breeds.size()<<" swept contacts across "<<breeds.size()<<" enemy IDs, continuous bites and chew audio passed.\n";
        g.rng=rng;
    }
    log<<"Projectile edges, reverse flight, Kernel-pult and Bloomerang timing passed.\n";
    log<<"Reward, Plant Food, speed, bite and projectile checks passed.\n";
    g.start(4);g.age=1;g.waveTimer=120;g.plants.clear();g.graves.clear();
    g.spawn("tomb_raiser",1,911);g.enemies.front().skill=0;
    g.spawn("swashbuckler",2,860);g.spawn("future_jetpack",3,911);
    g.plant(0,0,13);g.plants.back().age=29.99;
    g.plant(2,2,3);g.plants.back().age=seeds[3].arm-.7;g.plants.back().anim.clear();
    g.tick();
    expect(g.enemies.front().key()=="tomb_raiser/power"&&!g.enemies[1].targetable()&&!g.enemies[2].targetable(),"Special entrances");
    expect(g.plants[0].key()=="sunshroom/growth_stage1"&&g.plants[1].key()=="potatomine/recover","Growth transition");
    auto tomb=g.lookup("tomb_raiser/power");
    expect(tomb&&tomb->trigger==59&&g.lookup("bonkchoy/attack")->trigger==4&&g.lookup("iceburg/attack")->trigger==17,"Source event markers");
    for(int i=0;i<117;i++){g.tick();if(i==75)capture(g,"entrances");}
    expect(g.graves.empty(),"Premature tomb throw");
    g.tick();g.tick();expect(g.graves.size()==1,"Missing tomb throw");
    for(int i=0;i<90;i++)g.tick();
    expect(g.enemies[1].targetable()&&g.enemies[2].targetable()&&g.graves.size()==1,"Arrival did not finish or duplicate throw");
    log<<"Arrival, growth, freeze, punch and tomb marker checks passed.\n";
    {
        auto state=g.rng;
        auto reset=[&]{
            g.start(4);g.age=1;g.waveTimer=g.sunTimer=120;
            g.plants.clear();g.graves.clear();g.enemies.clear();g.drops.clear();
        };
        auto step=[&](int n){while(n--)g.tick();};
        reset();g.spawn("egypt_imp",2,cx(7),1);g.zombieSounds();
        expect(!g.impWait,"Imp heard before spawn");
        g.enemies.front().delay=0;g.enemies.front().food=true;g.zombieSounds();
        expect(g.impWait>=1&&g.impWait<=12&&g.glowing,"Imp voice or Plant Food loop");
        g.enemies.clear();g.zombieSounds();
        expect(!g.impWait&&!g.glowing&&!g.audio.imp&&!g.audio.glow,"Orphaned zombie audio");
        for(auto id:{"future_jetpack","future_jetpack_disco"}){
            reset();g.plant(6,2,2);g.spawn(id,2,cx(6)+10);
            auto& e=g.enemies.back();e.origin=6;e.perform("");
            int seen=0;
            for(int i=0;i<540;++i){
                step(1);
                if(e.action=="fly_up")seen|=1;
                if(e.action=="up_idle")seen|=2;
                if(e.action=="fly_down")seen|=4;
            }
            expect(seen==7&&g.at(6,2)&&g.at(6,2)->hp==seeds[2].hp,"Jetpack flight over Wall-nut");
            reset();g.plant(6,2,27);g.spawn(id,2,cx(6)+10);
            g.enemies.back().origin=6;g.enemies.back().perform("");step(30);
            expect(g.enemies.back().eating&&g.at(6,2)->hp<seeds[27].hp,"Tall-nut failed to stop Jetpack");
        }
        log<<"Special zombie ambient channels and both Jetpack flights passed.\n";
        for(auto id:{"egypt_gargantuar","pirate_gargantuar"}){
            reset();g.plant(5,2,2);g.spawn(id,2,cx(5)+30);
            auto rule=g.enemies.front().earlyGiant();
            double initial=g.plants.front().hp;
            step(36);
            expect(rule&&g.enemies[0].action=="eat"&&g.plants[0].hp==initial,"Gargantuar premature smash");
            step(24);
            expect(g.plants[0].hp==initial-rule->smashDamage,"Gargantuar impact");
            g.hurt(g.enemies[0],g.enemies[0].hp*.5);
            step(120);
            expect(g.enemies.size()==2&&g.enemies[0].released&&g.enemies[1].b->id==rule->imp&&
                g.enemies[1].action=="fly"&&g.enemies[1].impTo==cx(rule->target),"Gargantuar Imp release");
        }
        auto egyptBoard=[&]{
            g.loadStage(18,true);
            for(int j=0;j<g.traySize();++j)g.pickSeed(g.available[j]);
            g.beginBattle();g.age=1;g.waveTimer=g.sunTimer=120;
            g.plants.clear();g.graves.clear();g.enemies.clear();g.drops.clear();
        };
        egyptBoard();g.spawn("ra",2,1000);g.drops.push_back({640,551,551,0,50});
        expect(g.lookup("drop/animation")->loop&&g.lookup("drop/red")&&g.lookup("drop/red")->loop&&
               g.lookup("drop/transition_red")&&g.lookup("drop/transition_red")->frames.size()==16,"Sun animation tracks");
        step(60);expect(!g.drops[0].claimant,"Premature sun theft");
        step(1);expect(g.drops[0].claimant==g.enemies[0].number&&g.enemies[0].action=="power_up","No staff lift");
        step(18);capture(g,"ra-first");
        double last=g.drops[0].x;
        expect(last>640&&g.drops[0].y<551,"First tug");
        step(28);expect(last==g.drops[0].x,"No gap between tugs");
        step(12);expect(g.drops[0].x>last&&g.enemies[0].stolenSun==0,"Second tug");
        capture(g,"ra-pull");last=g.drops[0].x;
        step(23);expect(last==g.drops[0].x,"Missing third pause");
        step(12);expect(g.drops[0].x>last,"Third tug");
        last=g.drops[0].x;g.enemies[0].freeze=.6;step(32);
        expect(last==g.drops[0].x,"Frozen staff pulled sun");
        g.enemies[0].freeze=0;step(39);
        expect(!g.drops.empty()&&g.drops[0].x>last&&g.enemies[0].action=="power","Ra stopped before absorption");
        capture(g,"ra-stream");step(12);capture(g,"ra-staff");step(33);
        expect(g.enemies[0].stolenSun==50&&g.drops.empty(),"Ra did not claim sun");
        g.hurt(g.enemies[0],1000);
        expect(g.drops.size()==1&&g.drops.front().value==50&&g.drops.front().vz>0,"Ra lost stolen sun");
        reset();g.spawn("ra",0,1010);g.spawn("ra",3,840);
        for(int i=0;i<6;++i)g.drops.push_back({620.+34*i,475,560,0,50});
        g.drops.push_back({730,490,550,0,0});g.drops.push_back({835,240,670,0,50,true});
        step(65);
        expect(g.enemies[0].claimedSun==50&&g.enemies[1].claimedSun==250&&
               !g.drops[6].claimant&&!g.drops[7].claimant,"Nearest staff, capacity or collectible filter");
        int previousSun=g.sun;
        expect(g.collectDrop(0)&&g.sun==previousSun+50,"Collect during theft");
        step(1);expect(g.enemies[1].claimedSun==200&&g.bankSuns.size()==1,"Stale sun reservation");
        g.hurt(g.enemies[1],1000);
        expect(g.drops.size()==7&&!g.drops.front().claimant&&g.drops.back().bomb,"Interrupted theft duplicated a drop");
        step(30);expect(g.bankSuns.empty(),"Stale sun collection");
        log<<"Ra red transition, three pulls, staff tracking, freeze, cap, competing casters, click and refund passed.\n";
        expect(g.lookup("gravebuster/attack1")->loop&&graveEatTime==4,"Grave Buster chew track");
        for(int area:{1,7,11}){
            auto level=find_if(begin(stages),end(stages),[&](auto& s){return s.wi==area&&s.day==1;});
            expect(level!=end(stages),"Grave test lawn");
            if(area==1)egyptBoard();
            else playStage(int(level-stages));
            g.age=1;g.waveTimer=g.sunTimer=120;
            g.plants.clear();g.graves.clear();g.enemies.clear();g.drops.clear();
            g.graves.push_back({4,2,graveHP,0,0,3});
            expect(!g.openTile(4,2,11),"Grave Buster allowed on timed spawner");g.graves.clear();
            for(int kind=0;kind<=(area==7?2:0);++kind){
                g.graves.push_back({4+kind,2,area==7?double(darkGraveHP):graveHP,0,0,kind});
                g.plant(4+kind,2,11);
            }
            string prefix=area==1?"grave":area==7?"grave-night":"grave-modern";
            step(30);capture(g,prefix+"-start");
            step(31);if(area==1)capture(g,"grave-first-bite");
            step(119);
            expect(g.at(4,2)&&g.at(4,2)->anim=="attack1"&&abs(g.at(4,2)->time-2)<1e-6,"Grave Buster halfway");
            capture(g,prefix+"-chew");
            step(90);if(area==1)capture(g,"grave-deep");
            step(29);expect(g.stone(4,2)&&g.at(4,2),"Grave Buster ended early");
            capture(g,prefix+"-sink");
            step(1);expect(!g.stone(4,2)&&!g.at(4,2),"Grave Buster finish");
            if(area==1){step(3);capture(g,"grave-soil");step(24);capture(g,"grave-fade");}
            if(area==7){
                g.drops.clear();
                for(int r:{1,2}){
                    g.graves.push_back({4,r,double(darkGraveHP),0,0,r});
                    g.plant(4,r,11);
                    expect(!g.openTile(4,r,11)&&!g.openTile(4,r,0),"Occupied grave allowed a second plant");
                }
                step(61);
                for(int r:{1,2})g.spawn("dark",r,cx(4)+20*cw/64);
                step(179);
                expect(seeds[11].hp==300&&g.at(4,2)&&abs(g.at(4,2)->hp-100*dt)<1e-6,"Grave Buster bite rate");
                step(1);g.enemies.clear();step(61);
                expect(g.drops.empty(),"Interrupted Grave Buster paid out early");
                for(int r:{1,2}){
                    auto grave=g.stone(4,r);
                    expect(!g.at(4,r)&&grave&&grave->hp==darkGraveHP&&grave->kind==r&&!grave->eaten&&
                           g.openTile(4,r,11)&&!g.openTile(4,r,0),"Interrupted Grave Buster lost its grave");
                    g.plant(4,r,11);
                }
                step(300);
                expect(g.graves.empty()&&g.drops.size()==3&&count_if(g.drops.begin(),g.drops.end(),
                    [](auto& d){return !d.value;})==1,"Retry should yield two suns and one Plant Food");
            }
        }
        g.loadStage(18,true);
        expect(g.stage().id=="egypt14","Camel day");
        for(int j=0;j<g.traySize();++j)g.pickSeed(g.available[j]);
        g.beginBattle();g.wave=6;g.sendWave();
        expect(g.enemies.size()>=8&&g.enemies[0].gear()==1&&g.enemies[1].gear()==4&&
               g.enemies[2].gear()==4&&g.enemies[3].gear()==7&&g.enemies[4].gear()==1,"Camel panels");
        for(int j=0;j<8;++j)g.enemies[j].x=685+(j%4)*camelSpacing*cw/64;
        g.age=1;g.spawn("pharaoh",2,990);capture(g,"egypt14-camels");
        g.hurt(g.enemies[0],1000);expect(g.enemies[1].gear()==1&&g.enemies[2].gear()==4,"Next sign");
        egyptBoard();g.spawn("pharaoh",2,990);double rate=g.enemies[0].rate;
        g.hurt(g.enemies[0],g.enemies[0].armor);
        expect(g.enemies[0].action=="break_power"&&g.enemies[0].rate>rate,"Pharaoh armor break");
        step(12);capture(g,"pharaoh-break");step(75);capture(g,"pharaoh-emerge");
        step(35);expect(g.enemies[0].key()=="pharaoh/walk_norm","Pharaoh still in shell");
        egyptBoard();g.plant(3,2,9);g.spawn("explorer",2,cx(3)+105);
        for(int i=0;i<360&&!g.enemies[0].freeze;++i)step(1);
        expect(g.enemies[0].freeze>9.9&&g.enemies[0].gear()==0&&g.at(3,2),"Explorer burned Iceberg before it could freeze him");
        step(12);capture(g,"explorer-frozen");
        step(600);
        expect(!g.at(3,2)&&g.enemies[0].freeze<=0&&g.enemies[0].gear()==0,"Explorer relit or Iceberg persisted after thaw");
        g.plant(3,2,2);step(65);
        expect(g.at(3,2)&&g.at(3,2)->hp<seeds[2].hp,"Extinguished Explorer failed to bite");
        egyptBoard();g.plant(3,2,9);g.spawn("explorer",2,cx(3)+80);g.spawn("explorer",1,cx(6));
        g.feed(g.plants[0]);step(45);
        for(auto& e:g.enemies)expect(e.doused&&e.freeze>14,"Powered Iceberg missed an Explorer");
        egyptBoard();g.spawn("explorer",2,cx(3)+74);g.plant(3,2,2);step(5);
        expect(!g.at(3,2)&&!g.enemies[0].doused,"Lit Explorer failed to burn Wall-nut");
        log<<"Explorer torch, Iceberg contact, Plant Food, thaw and bite passed.\n";
        reset();g.spawn("explorer",2,cx(3)+32);g.plant(3,2,2);
        g.enemies[0].freeze=dt;step(20);
        expect(g.enemies[0].doused&&abs(g.plants[0].hp-seeds[2].hp+19*dt*100)<1e-6,"Doused Explorer torch");
        reset();g.plant(3,2,2);g.spawn("pirate_captain_parrot",2,cx(3));step(175);
        expect(g.enemies[0].action=="carry"&&!g.plants[0].parrotHeight,"Premature parrot lift");
        step(18);expect(g.plants[0].parrotHeight>0,"Parrot never lifted plant");
        g.hurt(g.enemies[0],1000);expect(!g.plants[0].parrotHeight,"Parrot did not release plant");
        reset();g.spawn("barrelroller",2,cx(6));g.hurt(g.enemies[0],pirate_barrelHitpoints);
        step(1);expect(!g.enemies[0].armor&&g.enemies[0].key()=="barrelroller/walk2"&&
            g.enemies.size()==3&&g.enemies[1].row==1&&g.enemies[2].row==3,"Barrel break and flank Imps");
        reset();g.shots.clear();
        expect(abs(cy(2)+plantBase-g.viewY(364))<.001&&abs(cy(2)+zombieBase-g.viewY(374))<.001,
               "Lawn pivots drifted off the native rows");
        expect(seeds[3].art.y==105&&seeds[6].art.y==111&&seeds[29].art.x==110&&
               breeds.at("mummy").art.y==125&&breeds.at("beach_fisherman").art.x==110,"Actor pivots");
        for(int r=0;r<5;++r){
            g.plant(0,r,1);g.plant(1,r,0);g.plant(2,r,4);g.plant(3,r,6);g.plant(4,r,29);
            g.plant(5,r,r==2?24:r==1?3:2);
            g.spawn(r==4?"egypt_gargantuar":r==1?"egypt_imp":"mummy",r,cx(7));
        }
        g.at(5,1)->time=.5;
        auto& pod=*g.at(5,2);
        pod.growth=4;pod.anim="attack5";
        for(int n=1;n<=45;++n){pod.time=n*dt;g.podVolley(pod);}
        expect(g.shots.size()==5&&abs(g.shots.front().x-cx(5)-25*lawnScale)<.001&&
               abs(g.shots.front().y-cy(2)-plantBase+87*lawnScale)<.001&&
               abs(g.shots.back().x-cx(5)-60*lawnScale)<.001,"Pea Pod muzzle alignment");
        g.shots.clear();capture(g,"lawn-anchors");
        g.rng=state;
        log<<"Lawn pivots and a five-head Pea Pod volley passed.\n";
        log<<"Egypt and Pirate smash, Imp launches, Ra, Pharaoh, Explorer, parrot rescue and barrel checks passed.\n";
    }
    // A clean board isolates each sprite from the tutorial's preplanted peas.
    g.start(4);g.age=20;g.plants.clear();g.graves={{3,2}};
    for(auto key:{"iceFront/freeze_idle","iceBack/idle","iceEnemy/idle","iceBehind/idle"}){
        auto ice=g.lookup(key);expect(ice&&!ice->frames.empty(),"Missing freeze art");
        for(unsigned state=1;state<=6;state++)
            expect(any_of(ice->frames[0].begin(),ice->frames[0].end(),
                [state](const Layer& layer){return layer.mask==state;}),"Missing ice damage state");
    }
    for(int k=0;k<int(std::size(seeds));k++){
        if(k>=79&&k<=83){
            expect(g.lookup("bowl"+to_string(k==83?3:k-78)+"/animation"),"Missing bowling projectile");
            continue;
        }
        if(k==56||k==57||k==91){
            expect(g.lookup(string(g.toolLink(k))+"/animation"),"Missing Power Tile tool animation");
            continue;
        }
        if(k&&k%25==0){
            capture(g,"lineup-"+to_string(k/25));g.plants.clear();
        }
        g.plant(k%5,(k%25)/5,k);auto& p=g.plants.back();p.age=55;p.time=.4;if(k==3)p.anim.clear();
        if(!g.lookup(p.key()))throw runtime_error("Missing plant pose "+p.key());
    }
    capture(g,"lineup-future");g.plants.clear();
    for(int k=0;k<25;k++){
        g.plant(k%5,k/5,k);g.plants.back().age=55;
        if(k==3)g.plants.back().anim.clear();
    }
    for(int r=0;r<5;r++){
        g.spawn("tutorial",r,cx(5));g.spawn("tutorial_armor1",r,cx(6));g.spawn("tutorial_armor2",r,cx(7));
        for(int i=0;i<3;i++){
            auto& z=g.enemies[g.enemies.size()-1-i];z.time=r*.27;z.armor*=1-r*.23;
        }
    }
    capture(g,"lineup");
    for(auto& p:g.plants){
        if(p.k==2)p.hp=8000;
        if(p.k==13){p.age=95;p.growth=2;}
        if(p.k==0||p.k==1)p.ice=p.k?145:500;
    }
    capture(g,"lineup-upgraded");
    g.start(4);g.age=1;g.waveTimer=120;
    for(int r=0;r<5;r++){
        for(int c=0;c<5;c++)if(!g.at(c,r))g.plant(c,r,c%2);
        for(int j=0;j<6;j++)g.spawn(j%2?"tutorial_armor1":"tutorial",r,880+j*53);
    }
    g.food=2;g.selected=-3;g.use(0,0);expect(g.food==1,"Plant Food");
    g.open(window);
    vector<double> samples;
    for(int i=0;i<340;i++){
        auto st=Clock::now();g.tick();g.draw();g.audio.gc();
        if(i>=40)samples.push_back(chrono::duration<double,milli>(Clock::now()-st).count());
    }
    sort(samples.begin(),samples.end());
    log<<"Hidden HWND "<<g.rt->GetPixelSize().width<<"x"<<g.rt->GetPixelSize().height<<" 300 update + draw frames in ms"
       <<" median "<<samples[150]<<" p95 "<<samples[285]<<" p99 "<<samples[297]<<" max "<<samples.back()
       <<" above 16.67ms "<<count_if(samples.begin(),samples.end(),[](double d){return d>1000./60;})<<"\n";
    capture(g,"stress");
    // Time the boss and its first summons separately from the crowded lawn.
    g.loadStage(bossIndex);
    if(g.story)click(1170,709);
    expect(g.stage().boss,"Boss benchmark stage");
    for(int n=0;n<480&&!g.boss.vulnerable();++n)g.tick();
    g.boss.play("zombie_portal_start");
    for(int n=0;n<110;++n)g.tick();
    g.open(window);
    FramePacer pacer;
    auto step=chrono::duration_cast<Clock::duration>(chrono::duration<double>(dt));
    // Rendering within budget can still miss a frame if the OS wakes us late.
    // Count both separately. The hidden target cannot measure monitor scanout.
    vector<double> wakeDelays;
    unsigned deadlineMisses=0;
    auto benchmark=[&](int count,auto&& update){
        samples.clear();
        auto start=Clock::now();
        for(int i=0;i<count;++i){
            auto due=start+i*step;
            pacer.sleepTo(due);
            auto st=Clock::now();
            update(i);g.audio.gc();g.draw();
            auto end=Clock::now();
            samples.push_back(chrono::duration<double,milli>(end-st).count());
            wakeDelays.push_back(chrono::duration<double,milli>(st-due).count());
            if(end>due+step)++deadlineMisses;
        }
        pacer.sleepTo(start+count*step);
        auto seconds=chrono::duration<double>(Clock::now()-start).count();
        sort(samples.begin(),samples.end());
        return seconds;
    };
    auto battleTick=[&](int){g.elapsed+=dt;g.tick();};
    for(int i=0;i<12;++i)g.draw();
    auto seconds=benchmark(180,battleTick);
    log<<"Paced 1080p boss battle "<<180/seconds<<" fps, 180 frames, p95 "<<samples[171]<<" p99 "<<samples[178]
       <<" max "<<samples.back()<<" ms, above 16.67ms "<<count_if(samples.begin(),samples.end(),[](double d){return d>1000./60;})<<"\n";
    g.release();
    g.open(window);
    playStage(64);g.age=1;g.waveTimer=20;
    expect(g.stage().id=="cowboy10","West benchmark stage");
    for(int r=0;r<5;r++){
        g.plant(0,r,24);g.plants.back().growth=r;
        g.plant(4,r,25);g.plant(5,r,23);
        g.spawn("chicken_farmer",r,1060);g.hurt(g.enemies.back(),60);
    }
    g.spawn("cowboy_gargantuar",1,1160);g.spawn("west_bull",3,1140);
    g.feed(*g.at(4,2));
    auto timeLawn=[&](const char* label,const char* image){
        for(int i=0;i<12;++i)g.draw();
        seconds=benchmark(240,battleTick);
        log<<"Paced 1080p "<<label<<" "<<240/seconds<<" fps, 240 frames, p95 "<<samples[228]<<" p99 "<<samples[237]
           <<" max "<<samples.back()<<" ms, above 16.67ms "<<count_if(samples.begin(),samples.end(),[](double d){return d>1000./60;})<<"\n";
        expect(g.page==Page::Play||(g.page==Page::Chooser&&g.pan==Game::Pan::Picking),"Benchmark ended early");
        capture(g,image);g.open(window);
    };
    timeLawn("Wild West","west-stress");
    g.quickEntry=false;
    g.world=11;int modernFirst=itinerary[g.firstStop()].stage;
    g.loadStage(modernFirst+9,true);
    timeLawn("Street and seed chooser","street-stress");
    expect(g.pan==Game::Pan::Picking&&g.crowd.size()==17,"Modern street timing");
    g.quickEntry=true;
    playStage(6);g.age=1;g.waveTimer=40;
    for(int i=0;i<20;++i)g.spawn("mummy_armor2",i%5,cx(7)+i*5);
    click(975,729);lawn(cx(7),cy(2));
    timeLawn("Egypt free powers","egypt2-snow");
    {
        auto wins=g.done;auto bank=g.host.wallet;auto saved=g.rng;
        g.done.insert("egypt1");g.done.insert("egypt3");
        g.host.assist=true;g.host.wallet={4000};playStage(80);g.age=1;g.waveTimer=45;
        for(int i=0;i<20;++i)g.spawn("iceage_armor2",i%5,cx(7)+i*5);
        click(975,729);lawn(cx(0),cy(1));
        for(int i=0;i<15;++i){g.powerMove(cx(i%7),cy(1+i/7));g.tick();}
        expect(count_if(g.fires.begin(),g.fires.end(),[&](auto& f){return f.expires>g.age;})==fireRule.limit,"Flame trail limit");
        timeLawn("Power Flame","flame-stress");
        expect(!g.power.burning&&g.host.wallet.balance==2800,"Torch expiry or repeat spend");
        g.host.assist=false;g.host.wallet=bank;g.rng=saved;g.done=wins;
    }
    for(int w:{1,2}){
        g.world=w;playStage(itinerary[g.firstStop()].stage);
        g.age=1;g.waveTimer=30;g.graves.clear();
        for(int r=0;r<5;r++){
            g.plant(0,r,5);g.plant(1,r,25);g.plant(3,r,10);
            for(int c=4;c<9;c++)g.spawn(w==1?"mummy":"pirate",r,cx(c));
        }
        g.hurt(g.enemies.front(),50000,Game::DeathFx::Shock);
        g.hurt(g.enemies.back(),50000,Game::DeathFx::Ash);
        g.feed(*g.at(3,2));
        for(int i=0;i<17;i++)g.tick();
        for(auto& e:g.effects)expect(g.lookup(e.id)!=nullptr,"Unresolved battle effect");
        capture(g,w==1?"egypt-effects":"pirate-effects");g.open(window);
        timeLawn(w==1?"Ancient Egypt":"Pirate Seas",w==1?"egypt-stress":"pirate-stress");
        expect(none_of(g.effects.begin(),g.effects.end(),[](auto& e){return e.id=="mowerSpawn/animation"||e.id=="glow/plantfood";}),"Stale one-shot effect");
    }
    g.world=2;playStage(itinerary[g.firstStop()].stage);g.age=1;g.waveTimer=20;
    g.plant(2,2,12);g.spawn("pirate",2,cx(7));g.feed(*g.at(2,2));
    for(int i=0;i<32;++i)g.tick();
    expect(!g.enemies.empty()&&g.enemies.front().x<cx(6)&&g.at(2,2)->burst>3,"Spikeweed pull");
    capture(g,"spikeweed-pull");g.open(window);
    g.world=4;playStage(itinerary[g.firstStop()+23].stage);g.age=1;
    expect(g.stage().id=="iceage24","Caves benchmark stage");
    for(int r=0;r<5;++r){
        g.plant(0,r,29);g.plant(1,r,32);g.plant(3,r,30);
        g.freezePlant(3,r,true);
        g.spawn("iceage_hunter",r,cx(7));g.enemies.back().skill=0;
        g.spawn("iceage_armor1",r,cx(6));
        g.spawn(r%2?"iceage_dodo":"iceage_troglobite",r,cx(8));
    }
    g.spawn("iceage_gargantuar",2,1140);
    g.spawn("iceage_weaselhoarder",1,1050);g.enemies.back().hp*=.5;
    g.sendWave();timeLawn("Frostbite Caves","ice-stress");
    g.world=8;playStage(itinerary[g.firstStop()+8].stage);g.age=1;
    for(int r=0;r<3;++r){
        g.spawn("eighties_punk",r,900);g.mower[r]=900;
        auto& z=g.enemies.back();
        if(!r)z.freeze=4;else if(r==1)z.gas=3;else z.chill=2;
    }
    g.tick();
    for(auto& z:g.enemies)expect(z.dead,"Mower missed a disabled zombie");
    g.world=5;playStage(itinerary[g.firstStop()+10].stage);g.age=1;
    for(int r=0;r<2;++r){
        g.spawn("lostcity_bug_armor2",r,cx(8));
        auto& bug=g.enemies.back();
        g.hurt(bug,r?lostDamageAmountWhichAlsoKillsBasic:bug.b->hp);
        expect(bug.dead&&bug.armor==bug.b->armor,"Bug and rider health");
    }
    g.plant(0,3,39);g.spawn("lostcity_excavator",3,cx(1));g.spawn("lostcity_armor2",3,cx(3));
    g.plant(0,4,37);g.feed(g.plants.back());
    int copies=0;
    for(int n=0;n<ceil(guacCopies*g.duration("guacodile/plantfood")/dt)+2;++n){
        g.tick();
        for(auto& q:g.shots)if(q.k==37&&q.boost&&q.flight==dt)++copies;
    }
    int riders=0;
    for(auto& e:g.enemies)if(!e.dead){
        if(e.row<2){
            ++riders;
            expect(!e.row&&e.b==&breeds.at("lostcity_armor2")&&e.armor==e.b->armor,"Rider armor or explosion");
        }
        if(e.row==3)expect((e.armor>0)==(e.b->id=="lostcity_excavator"),"Magnetic gear filter");
    }
    expect(riders==1&&g.at(0,3)&&g.at(0,3)->growth,"Bug release or metal catch");
    expect(g.at(0,4)&&g.at(0,4)->growth==guacCopies&&copies==guacCopies,"Guacodile copies outside Big Wave Beach");
    g.world=5;playStage(itinerary[g.firstStop()+28].stage);g.age=1;
    expect(g.stage().id=="lostcity29","Lost City benchmark stage");
    for(int r=0;r<5;++r){
        g.plant(0,r,40);g.plant(1,r,41);g.plant(4,r,42);
        g.spawn("lostcity_excavator",r,cx(6));g.spawn("lostcity_jane",r,cx(7));
        g.spawn(r%2?"lostcity_bug":"lostcity_impporter",r,cx(8));
    }
    g.spawn("lostcity_crystalskull",2,1150);g.spawn("lostcity_gargantuar",4,1100);
    g.sendWave();timeLawn("Lost City","lost-stress");
    playStage(bossIndex-2);g.age=1;g.waveTimer=20;
    expect(g.stage().id=="future23","Future benchmark stage");
    for(int r=0;r<5;++r){
        g.plant(0,r,50);g.plant(2,r,38);g.plant(4,r,52);
        g.spawn("future_protector",r,cx(6));g.spawn("future_jetpack",r,cx(7));
        g.spawn(r%2?"disco_mech":"football_mech",r,cx(8));
    }
    g.feed(*g.at(4,2));g.spawn("future_gargantuar",2,1120);
    g.sendWave();timeLawn("Far Future","future-stress");
    g.world=7;playStage(itinerary[g.firstStop()+16].stage);g.age=1;g.waveTimer=20;
    for(int r=0;r<5;++r){
        for(int c=0;c<4;++c)if(g.openTile(c,r,0))g.plant(c,r,c==0?13:c==1?39:c==2?35:46);
        g.spawn("dark_armor3",r,cx(6));g.spawn("dark_juggler",r,cx(7));g.spawn("dark_wizard",r,cx(8));
    }
    g.spawn("dark_gargantuar",2,1100);g.sendWave();timeLawn("Dark Ages","dark-stress");
    playStage(itinerary[g.firstStop()+19].stage);
    for(int n=0;n<800&&!g.boss.vulnerable();++n)g.tick();
    g.dragonBreath();timeLawn("Dark Dragon","dragon-stress");
    g.world=8;playStage(itinerary[g.firstStop()+28].stage);g.age=1;g.waveTimer=20;
    for(int r=0;r<5;++r){
        for(int c=0;c<5;c++)g.plant(c,r,c==0?1:c==1?64:c==2?66:c==3?60:61);
        for(auto id:{"eighties_punk","eighties_breakdancer","eighties_mc","eighties_glitter","eighties_armor2"})
            g.spawn(id,r,g.roll(cx(5),cx(8)));
    }
    g.setJam("jam_rap");timeLawn("Neon Mixtape Tour","neon-stress");
    playStage(itinerary[g.firstStop()+31].stage);
    for(int n=0;n<800&&!g.boss.vulnerable();++n)g.tick();
    g.concertMove(concertSets[0].moves[1]);timeLawn("Mixtape boss","concert-stress");
    g.world=9;playStage(itinerary[g.firstStop()+29].stage);g.age=1;g.waveTimer=20;
    const char* species[]={"ptero","raptor","stego","ankylo","tyranno"};
    for(int r=0;r<5;++r){
        for(int c=0;c<5;++c)g.plant(c,r,c==0?70:c==3?71:c==4?68:14);
        g.sendDino(species[r],r);
        for(auto id:{"dino","dino_bully","dino_armor2","dino_imp","dino_armor3"})
            g.spawn(id,r,g.roll(cx(5),cx(8)));
    }
    g.spawn("dino_gargantuar",2,cx(8));timeLawn("Jurassic Marsh","jurassic-stress");
    playStage(itinerary[g.firstStop()+31].stage);
    for(int n=0;n<800&&!g.boss.vulnerable();++n)g.tick();
    g.hitBoss(g.boss.hp);g.rexMove(rexMoves[1][2]);
    timeLawn("Mechasaur","rex-stress");
    g.world=10;playStage(itinerary[g.firstStop()+30].stage);g.age=1;g.waveTimer=100;
    for(int r=0;r<5;r++){
        g.plant(1,r,76);
        for(int c=2;c<=4;c++){if(!g.pad(c,r))g.plant(c,r,15);g.plant(c,r,c==2?77:c==3?76:68);}
        for(auto id:{"beach","beach_imp","beach_snorkel","beach_fem_armor2","beach_surfer"})g.spawn(id,r,g.roll(cx(6),cx(8)));
    }
    g.spawn("beach_gargantuar",3,cx(8));g.spawn("beach_fisherman",1,cx(8));g.spawn("beach_octopus",0,cx(7));
    {
        auto& fisher=g.enemies[g.enemies.size()-2];
        auto original=fisher;
        expect(fisher.b->id=="beach_fisherman","Missing rod");
        fisher.x=cx(9);fisher.smashColumn=3;fisher.perform("cast_loop");
        fisher.time=g.hookCastTime(fisher)*.6;
        capture(g,"beach-cast");g.open(window);fisher=original;
    }
    timeLawn("Big Wave Beach","beach-stress");
    playStage(itinerary[g.firstStop()+31].stage);
    for(int n=0;n<800&&!g.boss.vulnerable();++n)g.tick();
    g.sharkAction(3);timeLawn("Sharktronic Sub","shark-stress");
    g.world=11;
    playStage(modernFirst+7);g.age=1;
    timeLawn("Beghouled","beghouled-stress");
    playStage(modernFirst);g.age=1;
    for(int r=0;r<5;++r){
        for(int k:{87,84,85,86,88})g.plant(int(g.plants.size()%5),r,k);
        for(auto id:{"modern_newspaper","modern_allstar","modern_superfanimp","modern_balloon","tutorial_gargantuar"})
            g.spawn(id,r,g.roll(cx(6),cx(8)));
    }
    timeLawn("Modern Day","modern-stress");
    {
        auto saved=g.done;
        for(auto& stage:stages)if(stage.exercise=="Tile"||stage.exercise=="Banana"){
            g.done.erase(stage.id);g.loadStage(int(&stage-stages));g.nextLine(true);
            if(g.lesson==Game::Lesson::Tile){
                for(int i=0;i<120;++i)g.tick();
                g.keyDown('E');lawn(cx(1),cy(2));
                timeLawn("Power Tile volley","future1-volley");
            }else{
                expect(g.lesson==Game::Lesson::Banana,"Banana exercise benchmark");
                g.leaveLesson(true);
                for(int j=0;j<g.traySize();++j)g.pickSeed(g.available[j]);
                g.beginBattle();g.age=0;
                for(int r=0;r<5;++r)g.spawn("beach",r,cx(6));
                g.feed(*g.at(1,2));
                timeLawn("Banana volley","beach23-volley");
            }
        }
        g.done=saved;
    }
    unsigned slow=0;
    double total=0;
    for(int w=1;w<=worldCount;++w){
        g.world=w;g.go(Page::Days);g.mx=g.my=-1;
        int first=g.firstStop(),last=g.lastStop();
        // Exercise both ends of every route and upload that world's textures.
        for(int j=first;j<=last;++j){g.focusMap(j);g.elapsed+=.24;g.draw();}
        g.focusMap(first);g.draw();
        seconds=benchmark(120,[&](int i){
            if(i%24==0)g.focusMap(first+(last-first)*(i/24+1)/5,true);
            g.elapsed+=dt;
        });
        total+=seconds;
        auto misses=count_if(samples.begin(),samples.end(),[](double d){return d>1000./60;});slow+=unsigned(misses);
        log<<"Map "<<w<<" "<<stages[itinerary[first].stage].world<<" "<<120/seconds<<" fps, p95 "
           <<samples[113]<<" p99 "<<samples[118]<<" max "<<samples.back()<<" ms, above 16.67ms "<<misses<<"\n";
    }
    log<<"Paced 1080p maps "<<120*worldCount/total<<" fps, "<<120*worldCount<<" frames, above 16.67ms "<<slow<<"\n";
    sort(wakeDelays.begin(),wakeDelays.end());
    log<<"Scheduler wake delay p95 "<<wakeDelays[wakeDelays.size()*95/100]<<" ms, max "<<wakeDelays.back()
       <<" ms, missed update + draw deadlines including wake delay "<<deadlineMisses<<"/"<<wakeDelays.size()<<"\n";
    {
        expect(pinataDays.size()==73&&std::size(stampSets)==12&&pinataNames.size()==94,"Reward data");
        for(auto& [id,name]:pinataNames)expect(!name.empty()&&g.images.contains("seed"+id),"Missing packet");
        for(auto& s:stages){
            bool pinata=s.reward.starts_with("pinata_");
            expect(pinataDays.contains(s.id)==pinata,"Pinata day mismatch");
            if(pinata)for(auto cut:{"/idle","/explode","/idle_pile","/tap_pile"})
                expect(g.lookup(s.reward+cut)!=nullptr,"Missing pinata animation");
        }
        PrizeBook receipts;
        Clears wins,plants;
        int credit=0;
        for(auto& album:stampSets){
            expect(album.members.size()>=2&&album.members.size()<=10,"Stamp set size");
            for(auto& m:album.members){
                expect(stampSet(m.day)==&album&&pinataDays.contains(m.day)&&pinataDays.at(m.day)>0,"Stamp day");
                expect(plants.insert(m.plant).second&&pinataNames.contains(m.plant),"Stamp portrait");
                expect(any_of(begin(stages),end(stages),[&](auto& s){return s.id==m.day&&s.wi==album.world;}),"Stamp world");
                wins.insert(m.day);
                receipts.emplace(m.day,PinataPrize{pinataDays.at(m.day)});
                credit+=payStampSets(receipts,m.day);
            }
            expect(album.owned(receipts)==int(album.members.size())&&!payStampSets(receipts),"Stamp set paid twice");
        }
        expect(wins.size()==pinataDays.size()&&plants.size()==74&&credit==7400,"Stamp coverage");
        PrizeBook reloaded;
        istringstream stream(prizesText(receipts));
        for(string line;getline(stream,line);)readPrize(line,wins,reloaded);
        expect(reloaded==receipts&&!payStampSets(reloaded),"Stamp persistence");
        PrizeBook legacy;
        for(auto& id:wins)readPrize("PVZ2-P1 "+id+" 100 peashooter 5",wins,legacy);
        expect(payStampSets(legacy)==credit&&!payStampSets(legacy)&&!legacy.at("egypt4").packets.empty(),"Legacy stamp credit");
        g.pinatas.clear();g.world=1;g.go(Page::Days);
        g.showCollection();g.turn(1);
        expect(g.packetPage==1,"Collection paging");capture(g,"packet-collection");
        g.pinatas=receipts;g.packetPage=4;capture(g,"stamp-collection");g.escape();g.pinatas.clear();
        log<<"73 first-clear pinatas, 74 stamps in 12 sets, 7400 bonus coins, reload and legacy rewards passed.\n";
    }
    #include "modern_conveyor_checks.h"
    #include "modern_play_checks.h"
    #include "modern_zone_checks.h"
    log<<"PASS\n";
}
bool pump(Front& g,HWND window,bool embedded){
    FramePacer pacer;
    auto frame=chrono::duration_cast<Clock::duration>(chrono::duration<double>(dt));
    Clock::time_point next{};
    while(true){
        MSG msg{};
        for(int count=0;count<64&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE);++count){
            if(msg.message==WM_QUIT)return false;
            TranslateMessage(&msg);DispatchMessageW(&msg);
            if(embedded&&g.page==Page::Title)return true;
        }
        if(IsIconic(window)){
            MsgWaitForMultipleObjectsEx(0,nullptr,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            next={};continue;
        }
        if(!g.rt){g.open(window);next={};}
        // The first upload and font setup can take multiple frames. Start the
        // clock after the first pose is on screen, including after device loss.
        if(next==Clock::time_point{}){
            g.draw();next=Clock::now()+frame;continue;
        }
        auto now=Clock::now();
        if(now<next){pacer.sleepTo(next,true);continue;}
        if(now-next>frame*5)next=now;
        do{
            if(g.page!=Page::Paused)g.elapsed+=dt;
            g.tick();if(g.fast)g.tick();next+=frame;
        }while(next<=now);
        g.audio.gc();g.draw();
    }
}

int launch(HINSTANCE inst,int show,bool testing){
    Front g;g.audio.testing=testing;
    WNDCLASSW wc{};wc.lpfnWndProc=handler;wc.hInstance=inst;wc.lpszClassName=L"PVZ2Windows13";
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));RegisterClassW(&wc);
    RECT area{};SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    int width=testing?1920:min(1440,int(min((area.right-area.left)*.94,(area.bottom-area.top-50)*1.7)));
    DWORD style=testing?WS_POPUP:WS_OVERLAPPEDWINDOW;
    RECT rc{0,0,width,width*9/16};AdjustWindowRect(&rc,style,FALSE);
    HWND window=CreateWindowW(wc.lpszClassName,L"Plants vs. Zombies 2   \u2022   13.6.3",style,
        CW_USEDEFAULT,CW_USEDEFAULT,rc.right-rc.left,rc.bottom-rc.top,nullptr,nullptr,inst,nullptr);
    if(!window)throw runtime_error("Cannot create game window");
    g.init();g.audio.load();g.profile();g.audio.track("title");
    if(testing){testGame(g,window);DestroyWindow(window);return 0;}
    SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)&g);g.open(window);
    ShowWindow(window,show);UpdateWindow(window);
    pump(g,window,false);
    return 0;
}

#ifdef PVZ_JOINED
int checks(HINSTANCE inst){return launch(inst,SW_HIDE,true);}

// Keep one top-level HWND. The campaign owns its lifetime and retains its
// scene, camera, resources and player while we visit the newer islands.
bool visit(HWND window,const Progress& progress,Host host,bool music,bool effects,int destination,bool testing){
    if(destination<0 || destination>worldCount)throw runtime_error("Invalid world");
    Front g;
    g.audio.testing=testing;g.audio.musicEnabled=music;g.audio.effectsEnabled=effects;
    g.embedded=true;g.done=progress.wins;g.pinatas=progress.pinatas;g.zones=progress.zones;g.host=std::move(host);
    g.init();g.audio.load();g.open(window);
    g.world=destination;g.go(Page::Days);
    struct WindowBinding {
        HWND hwnd;
        LONG_PTR data,proc;
        explicit WindowBinding(HWND w):hwnd(w),data(GetWindowLongPtrW(w,GWLP_USERDATA)),
            proc(GetWindowLongPtrW(w,GWLP_WNDPROC)){}
        ~WindowBinding(){
            if(IsWindow(hwnd)){
                SetWindowLongPtrW(hwnd,GWLP_WNDPROC,proc);
                SetWindowLongPtrW(hwnd,GWLP_USERDATA,data);
            }
        }
    } restore(window);
    SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)&g);
    SetLastError(0);
    if(!SetWindowLongPtrW(window,GWLP_WNDPROC,(LONG_PTR)handler)&&GetLastError())
        throw runtime_error("Cannot open the world map");
    if(testing){
        g.quickEntry=true;
        if(g.page!=Page::Days || itinerary[g.focusDay].wi!=destination || itinerary[g.focusDay].stage<0)throw runtime_error("Wrong world map");
        capture(g,"joined-"+stages[itinerary[g.focusDay].stage].world);
        g.open(window);g.draw();
        if(g.host.record){
            for(int i=daysPerWorld[0];i<g.focusDay;++i)g.done.insert(itinerary[i].id);
            g.playFocused();
            if(g.lesson!=Game::Lesson::Off)g.leaveLesson(true);
            if(g.story)g.nextLine(true);
            if(g.inLesson())g.leaveLesson(true);
            if(g.page==Page::Chooser){
                if(!g.deck.empty())throw runtime_error("Joined tray was preselected");
                for(int j=0;j<g.traySize();++j)g.pickSeed(g.available[j]);
                g.beginBattle();
            }
            if(g.page!=Page::Play)throw runtime_error("Joined battle selection");
            g.finish(true);
            g.go(Page::Days);
            if(!g.done.contains(g.stage().id))throw runtime_error("Battle clear");
        }
        PostMessageW(window,WM_KEYDOWN,VK_ESCAPE,0);
    }
    return pump(g,window,true);
}
#endif
} // namespace adventure

#ifndef PVZ_JOINED
using namespace adventure;
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR args,int show){
    bool test=wstring(args)==L"--test";
    SetProcessDPIAware();CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    int result=1;
    try{
        wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);fs::current_path(fs::path(path).parent_path());
        result=launch(instance,show,test);
    }catch(const exception& ex){
        if(test)ofstream("native-check.txt",ios::app)<<"FAIL "<<ex.what()<<"\n";
        else MessageBoxA(nullptr,ex.what(),"pvz2-windows - Check the content folder or rebuild",MB_ICONERROR);
    }
    CoUninitialize();return result;
}
#endif
