#pragma once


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
        if(arg&(1<<30))return 0;
        if(key==VK_ESCAPE)g.escape();
        if(key==VK_LEFT||key==VK_RIGHT)g.turn(key==VK_LEFT?-1:1);
        if(g.page==Page::Chooser){
            if(key==VK_RETURN)g.beginBattle();
            else if(key==VK_BACK&&!g.deck.empty())g.pickSeed(g.deck.back());
            else{
                int idx=key>='1'&&key<='9'?int(key-'1'):key=='0'?9:key>=VK_F1&&key<=VK_F12?10+int(key-VK_F1):
                    key==VK_OEM_MINUS?22:key==VK_OEM_PLUS?23:-1;
                if(idx>=0&&idx<int(g.stage().deck.size()))g.pickSeed(g.stage().deck[idx]);
            }
        }else if(g.page==Page::Play&&g.planning&&key==VK_RETURN)g.startHorde();
        else if(g.page==Page::Days){
            if(key==VK_RETURN)g.playFocused();
            if(key==VK_HOME||key==VK_END)g.focusMap(key==VK_HOME?g.firstStop():g.lastStop(),true);
        }
        if(key=='M'){
            g.audio.toggle();
            if(g.page==Page::Days)g.mapAudio(true);
        }
        if(key==VK_SPACE)g.pauseGame();
        if(g.page==Page::Play){
            if(key=='F')g.speed();
            if(key>='1'&&key<='9')g.choose(int(key-'1'));
        }
        return 0;
    case WM_CAPTURECHANGED:g.dropMap(true);return 0;
    case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_LBUTTONUP:
        g.mx=(GET_X_LPARAM(arg)-g.ox)/g.zoom;g.my=(GET_Y_LPARAM(arg)-g.oy)/g.zoom;
        if(msg==WM_LBUTTONDOWN){
            if(g.holdMap())SetCapture(window);else g.click();
        }else if(msg==WM_MOUSEMOVE)g.moveMap();
        else if(g.mapHeld){
            g.moveMap();g.dropMap();
            if(GetCapture()==window)ReleaseCapture();
        }
        return 0;
    case WM_MOUSEWHEEL:g.turn(GET_WHEEL_DELTA_WPARAM(key)>0?-1:1);return 0;
    case WM_RBUTTONDOWN:g.selected=-1;return 0;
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
    auto lawn=[&](double x,double y){click(1195+(x-1195)*g.fieldZoom,672+(y-672)*g.fieldZoom);};
    g.rng.seed(410);
    log<<"Images "<<g.tiles.size()<<" tracks "<<g.tracks.size()<<" WAVs "<<g.audio.clips.size()<<" engine "<<bool(g.audio.engine)<<"\n";
    expect(g.audio.clips.size()>=81&&g.tracks.size()>=424&&g.garden,"Missing content");
    for(auto cue:{"fastOn","fastOff","foodDrop","foodPickup","foodArm","foodDisarm","melon0","melonHit0","melonFood","twinFood"})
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
    g.done.clear();capture(g,"worlds");
    click(850,714);expect(g.spread==1,"World paging");g.mx=524;g.my=331;capture(g,"worlds-middle");
    g.turn(1);capture(g,"worlds-last");g.turn(-1);click(522,714);
    click(525,300);expect(g.world==1&&g.page==Page::Days,"Egypt map");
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
        expect(g.unlocked(i),"Cleared replay");
    }
    log<<"Progression, replay and sparse saves passed through "<<g.done.size()<<" Adventure days.\n";
    g.done.clear();g.escape();
    click(160,171);click(243,417);expect(g.page==Page::Play&&g.level==0,"Day selection");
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
    capture(g,"reward");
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
        expect(g.page==Page::Won,"Lawn playthrough failed");
    }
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
                expect(isfinite(m._11+m._12+m._21+m._22+m._31+m._32+sample.opacity)&&sample.tile<g.tiles.size(),"Invalid animated layer");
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
    expect(stops==317&&blocked+int(std::size(stages))==stops,"Route count");
    auto playStage=[&](int index){
        if(g.unlocked(stageDay[index]))g.start(index);
        else g.loadStage(index); // Test isolated imported stages beyond a map preview.
        if(g.stage().choose){
            expect(g.page==Page::Chooser&&g.deck.empty()&&g.selected==-1,"Automatic pick");
            g.tick();click(550,651);expect(g.page==Page::Chooser&&g.age==0,"Started an empty tray");
            click(g.seedX(1)+22,g.seedY(1)+24);click(g.seedX(0)+22,g.seedY(0)+24);
            click(76,g.slotY(0)+30);expect(g.deck==vector<int>{g.stage().deck[0]},"Remove tray slot");
            click(g.seedX(0)+22,g.seedY(0)+24);
            expect(g.deck.empty(),"Remove via packet");
            vector<int> expected;
            for(int j=g.traySize()-1;j>=0;--j){
                click(g.seedX(j)+22,g.seedY(j)+24);expected.push_back(g.stage().deck[j]);
            }
            click(550,651);
            expect(g.deck==expected&&g.cooldown.size()==expected.size()&&g.selected==-1,"Plant order");
        }
        expect(g.page==Page::Play,"Enter battle");
    };
    int waveCount=0,actors=0,seen=-1,bossIndex=-1;
    bool capturedBelt=false;
    for(int index=0;index<int(std::size(stages));++index){
        if(stages[index].choose)++choosers;
        playStage(index);
        auto& stage=g.stage();
        if(stage.graveCount){
            set<pair<int,int>> positions;
            for(auto stone:g.graves)
                expect(stone.c>=stage.graveLo&&stone.c<=stage.graveHi&&positions.emplace(stone.c,stone.r).second,"Invalid random grave");
            expect(int(positions.size())==stage.graveCount,"Missing graves");
        }
        if(stage.id=="egypt21"){
            expect(g.sun==100&&g.graves.size()==11,"Day 21 setup");
            g.start(index);g.pickSeed(16);g.pickSeed(17);
            expect(g.deck==vector<int>{16,17},"Day 21 seed choices");
            capture(g,"egypt21-chooser");playStage(index);
        }
        if(stage.boss){
            bossIndex=index;
            bool pirate=stage.wi==2,west=stage.wi==3;
            string tag=west?"warwagon":pirate?"plank":"sphinx";
            expect(stage.waves.empty()&&stage.belt&&g.boss.hp==(west?6500:pirate?5500:4000),"Boss start");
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
                expect(state.BuffersQueued==2,"Missing music introduction");
            }
            for(int n=0;n<480&&!g.boss.vulnerable();++n)g.tick();
            expect(g.boss.vulnerable()&&g.deck.size()==1,"Intro or conveyor timing");
            g.choose(0);expect(!g.canPlant(7,1),"Reserved boss tile");g.selected=-1;
            capture(g,tag);
            if(pirate){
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
            }else{
                g.aimRocket();
                set<pair<int,int>> targets;
                for(auto cell:g.boss.targets)targets.emplace(cell.c,cell.r);
                expect(targets.size()==(west?3:1),"Distinct rocket targets");
                for(int n=0;n<340;++n){g.tick();if(n==(west?272:265))capture(g,tag+"-rocket");}
                expect(g.graves.size()==(west?0:5)&&g.boss.targets.empty(),"Missile arrival");
            }
            g.boss.play("zombie_portal_start");
            for(int n=0;n<181;++n)g.tick();
            expect(g.boss.volley==1&&!g.enemies.empty(),"Portal summon");
            capture(g,tag+"-portal");
            for(int i=0;i<3;++i){
                expect(g.boss.phase==i&&g.boss.vulnerable(),"Boss transition");
                expect(g.audio.music==g.boss.music(),"Boss music phase");
                if(i==1){
                    g.boss.rushing=true;g.hitBoss(100);
                    expect(g.boss.stunned(),"Rush interruption");
                }
                g.hitBoss(g.boss.hp);
                for(int n=0;n<110;++n)g.tick();
            }
            expect(g.boss.dying&&!g.done.contains(stage.id),"Premature trophy");
            for(int n=0;n<950&&g.page==Page::Play;++n)g.tick();
            expect(g.page==Page::Won&&g.firstClear&&g.images.contains("reward"+stage.reward),"World trophy");
            capture(g,tag+"-win");
            expect(g.enemies.empty()&&g.shots.empty(),"Lingering attacks after Zomboss");
            click(680,420);
            expect(g.page==Page::Days&&g.world==stage.wi+1&&itinerary[g.focusDay].day==1,"Next map after trophy");
            g.playFocused();
            expect(g.page==Page::Chooser&&g.deck.empty(),"Manual selection after boss");
            if(west)expect(g.stage().id=="iceage1"&&count(g.stage().deck.begin(),g.stage().deck.end(),26),"Winter Melon carried into Frostbite Caves");
            log<<tag<<" entrance, conveyor, attacks, portal, rush interrupt, phase changes, trophy and world handoff passed.\n";
            continue;
        }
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
                g.start(index);expect(g.deck.empty()&&find(stage.deck.begin(),stage.deck.end(),26)!=stage.deck.end(),"West featured seeds");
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
        if(stage.wi>=2&&g.planning){expect(g.sun==stage.sun,"Last Stand budget");g.startHorde();}
        if(stage.corral){
            g.age=1;g.choose(0);
            int r=g.tilesOnBoard.front().r,to=g.tilesOnBoard.front().hi;
            expect(!g.canPlant(0,to),"Corral track restriction");
            g.use(0,r);expect(g.at(0,r),"Corral starter");
            g.use(0,to);expect(g.at(0,to)&&!g.at(0,r),"Move occupied cart");
            g.selected=-2;g.use(0,to);g.tick();
            expect(g.deck==stage.deck&&g.plants.empty()&&!g.wave,"Corral shovel recovery");
            g.choose(0);g.use(0,to);
            capture(g,stage.day==4?"corral":stage.id);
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
                g.playFocused();expect(g.page==Page::Chooser,"Map to plant selection");
                g.mx=-1;g.my=-1;capture(g,"choose-"+g.stage().world);
                click(g.seedX(1)+50,g.seedY(1)+36);click(g.seedX(4)+45,g.seedY(4)+36);
                if(g.world==1)capture(g,"choose-order");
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
            g.sendWave();++waveCount;
            if(stage.wi==3&&stage.waves[g.wave-1].flag){
                string key=!stage.musicType.empty()?"cowboy"+stage.musicType:
                    g.wave==stage.waves.size()?"cowboyFinal":"cowboyFlag";
                expect(g.audio.music==key&&g.audio.clips.contains(key),"West wave music");
            }
            if(stage.id=="egypt18"&&g.wave==1){
                for(int j=0;j<54;++j)g.tick();
                capture(g,"sandstorm");
                int storms=0,waiting=0;
                for(auto& e:g.enemies)if(e.stormGoal>0){++storms;waiting+=e.delay>0;expect(!e.targetable(),"Storm collision");}
                expect(storms==10&&waiting==8,"Sandstorm groups");
            }
            for(auto& e:g.enemies){
                expect(g.row(e.row)&&g.lookup(e.key()),"Unknown enemy or lane");
                ++actors;e.delay=0;
            }
            for(int i=0;i<15;i++)g.tick();
            for(auto& e:g.enemies)g.hurt(e,900000);
            for(int i=0;i<270&&!g.enemies.empty();i++)g.tick();
        }
        if(g.page!=Page::Won)log<<g.stage().id<<" remaining "<<g.enemies.size()<<"\n";
        expect(g.page==Page::Won,"Stage did not finish");
        auto& prize=g.stage().reward;
        if(g.firstClear&&!prize.empty()){
            expect(!g.prizeTitle().empty(),"Unnamed first-clear reward");
            if(prize=="upgrade_starting_sun_lvl1")capture(g,"sun-upgrade");
            if(prize.starts_with("pinata_")||prize=="mapgadget"||stage.wi==3||prize=="upgrade_starting_sun_lvl1"){
                expect(g.lookup(prize+"/idle")||g.images.contains("seed"+prize)||g.images.contains("reward"+prize),"Missing prize artwork");
                if(g.stage().day<=5)capture(g,"reward-"+prize);
            }
        }
    }
    log<<"Wild West conveyor, stacked pods, Gargantuar and bull launches, chicken flock, flowers, sun limit, shovel upgrades, Plant Food refresh, plant loss, protected nuts and music switches passed.\n";
    log<<"Play, resume, skip, completed tutorial, 12 maps and lawn captures passed.\n";
    log<<"Manual selections "<<choosers<<" plus scripted lessons and conveyors.\n";
    log<<"Stage checks "<<std::size(stages)<<" waves "<<waveCount<<" actors "<<actors<<"\n";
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
    g.finish(true);expect(!g.firstClear&&g.prizeTitle().empty(),"Repeated first-clear reward");
    g.start(4);g.age=1;g.plants.clear();g.graves.clear();
    g.plant(2,2,20);g.use(2,2);
    for(int i=0;i<25;++i)g.grow(g.plants.front());
    expect(g.shots.size()==1&&g.shots[0].k==20,"Coconut manual shot");
    g.plant(2,1,19);g.fire(g.plants.back());
    expect(g.shots.size()==4,"Threepeater lanes");
    g.plants.clear();g.shots.clear();
    g.plant(0,2,16);g.fire(g.plants.front());expect(g.drops.size()==2,"Twin Sunflower production");
    g.feed(g.plants.front());for(int i=0;i<60;++i)g.grow(g.plants.front());
    expect(g.drops.size()==7,"Twin Sunflower Plant Food");
    g.plant(1,2,17);
    for(int r=1;r<=4;++r)g.spawn("mummy",r,cx(6));
    double mummyHp=g.enemies.front().hp;
    g.fire(g.plants.back());
    for(int i=0;i<71;i++)expect(!g.travel(g.shots.front()),"Early melon impact");
    expect(g.travel(g.shots.front())&&g.enemies[1].hp==mummyHp-80&&g.enemies[0].hp==mummyHp-40&&g.enemies[3].hp==mummyHp,"Melon splash");
    g.shots.clear();g.feed(g.plants.back());
    for(int i=0;i<160;i++)g.grow(g.plants.back());
    expect(g.shots.size()==4&&g.shots.front().damage==200,"Melon Plant Food volley");
    log<<"Last Stand planning, refunds, sandstorm groups, sun upgrade, Twin Sunflower and Melon-pult passed.\n";
    g.start(4);g.age=1;g.plants.clear();g.graves.clear();g.plant(2,2,2);
    g.spawn("tutorial",2,cx(2)+36);
    vector<pair<int,double>> parrots;
    int lastBite=-1,bites=0;
    for(int i=0;i<110;i++){
        auto hp=g.plants.front().hp;
        g.walk(g.enemies.front(),parrots);
        if(g.plants.front().hp<hp){
            expect(lastBite<0||i-lastBite==30,"Bite cadence");
            lastBite=i;++bites;
        }
    }
    expect(bites==4,"Missing bites");
    g.enemies.clear();g.spawn("seagull",2,cx(2));g.plant(2,2,12);
    auto hp=g.enemies.front().hp;g.fire(g.plants.back());
    expect(g.enemies.front().hp==hp,"Ground trap hit a flyer");
    Shot lob{4,2,799,350,650,350,800,300,40,0};
    expect(g.travel(lob)&&lob.x==800,"Lob passed its landing point");
    Shot returning{5,2,601,350,600,350,900,-300,20,0};
    expect(g.travel(returning)&&returning.x==600,"Bloomerang passed its plant");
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
    // A clean board isolates each sprite from the tutorial's preplanted peas.
    g.start(4);g.age=20;g.plants.clear();g.graves={{3,2}};
    for(auto key:{"iceFront/freeze_idle","iceBack/idle","iceEnemy/idle","iceBehind/idle"}){
        auto ice=g.lookup(key);expect(ice&&!ice->frames.empty(),"Missing freeze art");
        for(unsigned state=1;state<=6;state++)
            expect(any_of(ice->frames[0].begin(),ice->frames[0].end(),
                [state](const Layer& layer){return layer.mask==state;}),"Missing ice damage state");
    }
    for(int k=0;k<int(std::size(seeds));k++){
        g.plant(k%5,k/5,k);auto& p=g.plants.back();p.age=55;p.time=.4;if(k==3)p.anim.clear();
        expect(g.lookup(p.key()),"Missing plant pose");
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
        if(p.k==13)p.age=65;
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
    expect(g.stage().boss,"Boss benchmark stage");
    for(int n=0;n<480&&!g.boss.vulnerable();++n)g.tick();
    g.boss.play("zombie_portal_start");
    g.open(window);
    bool timed=timeBeginPeriod(1)==TIMERR_NOERROR;
    auto step=chrono::duration_cast<Clock::duration>(chrono::duration<double>(dt));
    for(int i=0;i<12;++i)g.draw();
    auto start=Clock::now();
    samples.clear();
    for(int i=0;i<180;++i){
        this_thread::sleep_until(start+i*step);
        auto st=Clock::now();g.elapsed+=dt;g.tick();g.draw();g.audio.gc();
        samples.push_back(chrono::duration<double,milli>(Clock::now()-st).count());
    }
    this_thread::sleep_until(start+180*step);
    auto seconds=chrono::duration<double>(Clock::now()-start).count();
    if(timed)timeEndPeriod(1);
    sort(samples.begin(),samples.end());
    log<<"Paced 1080p boss battle "<<180/seconds<<" fps, 180 frames, p95 "<<samples[171]<<" p99 "<<samples[178]
       <<" max "<<samples.back()<<" ms, above 16.67ms "<<count_if(samples.begin(),samples.end(),[](double d){return d>1000./60;})<<"\n";
    g.release();
    g.open(window);
    timed=timeBeginPeriod(1)==TIMERR_NOERROR;
    playStage(64);g.age=1;g.waveTimer=20;
    expect(g.stage().id=="cowboy10","West benchmark stage");
    for(int r=0;r<5;r++){
        g.plant(0,r,24);g.plants.back().growth=r;
        g.plant(4,r,25);g.plant(5,r,23);
        g.spawn("chicken_farmer",r,1060);g.hurt(g.enemies.back(),60);
    }
    g.spawn("cowboy_gargantuar",1,1160);g.spawn("west_bull",3,1140);
    g.feed(*g.at(4,2));
    for(int i=0;i<12;++i)g.draw();
    samples.clear();start=Clock::now();
    for(int i=0;i<240;++i){
        this_thread::sleep_until(start+i*step);
        auto st=Clock::now();g.elapsed+=dt;g.tick();g.draw();g.audio.gc();
        samples.push_back(chrono::duration<double,milli>(Clock::now()-st).count());
    }
    this_thread::sleep_until(start+240*step);
    seconds=chrono::duration<double>(Clock::now()-start).count();
    sort(samples.begin(),samples.end());
    log<<"Paced 1080p Wild West "<<240/seconds<<" fps, 240 frames, p95 "<<samples[228]<<" p99 "<<samples[237]
       <<" max "<<samples.back()<<" ms, above 16.67ms "<<count_if(samples.begin(),samples.end(),[](double d){return d>1000./60;})<<"\n";
    capture(g,"west-stress");
    g.open(window);
    unsigned slow=0;
    double total=0;
    for(int w=1;w<=worldCount;++w){
        g.world=w;g.go(Page::Days);g.mx=g.my=-1;
        int first=g.firstStop(),last=g.lastStop();
        // Exercise both ends of every route and upload that world's textures.
        for(int j=first;j<=last;++j){g.focusMap(j);g.elapsed+=.24;g.draw();}
        g.focusMap(first);g.draw();
        samples.clear();
        start=Clock::now();
        for(int i=0;i<120;++i){
            this_thread::sleep_until(start+i*step);
            auto st=Clock::now();
            if(i%24==0)g.focusMap(first+(last-first)*(i/24+1)/5,true);
            g.elapsed+=dt;g.draw();
            samples.push_back(chrono::duration<double,milli>(Clock::now()-st).count());
        }
        this_thread::sleep_until(start+120*step);
        seconds=chrono::duration<double>(Clock::now()-start).count();total+=seconds;
        sort(samples.begin(),samples.end());
        auto misses=count_if(samples.begin(),samples.end(),[](double d){return d>1000./60;});slow+=unsigned(misses);
        log<<"Map "<<w<<" "<<stages[itinerary[first].stage].world<<" "<<120/seconds<<" fps, p95 "
           <<samples[113]<<" p99 "<<samples[118]<<" max "<<samples.back()<<" ms, above 16.67ms "<<misses<<"\n";
    }
    if(timed)timeEndPeriod(1);
    log<<"Paced 1080p maps "<<120*worldCount/total<<" fps, "<<120*worldCount<<" frames, above 16.67ms "<<slow<<"\n";
    log<<"PASS\n";
}
bool pump(Front& g,HWND window,bool embedded){
    struct ClockResolution {
        bool changed=timeBeginPeriod(1)==TIMERR_NOERROR;
        ~ClockResolution(){if(changed)timeEndPeriod(1);}
    } resolution;
    auto frame=chrono::duration_cast<Clock::duration>(chrono::duration<double>(dt));
    auto next=Clock::now();
    while(true){
        MSG msg{};
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT)return false;
            TranslateMessage(&msg);DispatchMessageW(&msg);
            if(embedded&&g.page==Page::Title)return true;
        }
        if(IsIconic(window)){WaitMessage();next=Clock::now();continue;}
        if(!g.rt)g.open(window);
        auto now=Clock::now();
        if(now<next){this_thread::sleep_until(next);continue;}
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
    g.embedded=true;g.done=progress.wins;g.host=std::move(host);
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
        if(g.page!=Page::Days || itinerary[g.focusDay].wi!=destination || itinerary[g.focusDay].stage<0)throw runtime_error("Wrong world map");
        capture(g,"joined-"+stages[itinerary[g.focusDay].stage].world);
        g.open(window);g.draw();
        if(g.host.record){
            for(int i=daysPerWorld[0];i<g.focusDay;++i)g.done.insert(itinerary[i].id);
            g.playFocused();
            if(g.page==Page::Chooser){
                if(!g.deck.empty())throw runtime_error("Joined tray was preselected");
                for(int j=0;j<g.traySize();++j)g.pickSeed(g.stage().deck[j]);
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
