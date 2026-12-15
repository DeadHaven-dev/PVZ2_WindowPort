// Member functions of View. The same transform positions the rendered nodes,
// mouse targets, animated scenery and camera at both map scales.
    struct AtlasView {
        int world=0, preview=0, pressed=-1, selected=-1, tab=0;
        Scene parent=Scene::title, under=Scene::map;
        bool overview=false, moving=false, fromLevel=false, worldsFirst=false;
        float panX=0,panY=0,startX=0,startY=0,originX=0,originY=0;
        int width=0,height=0,newGate=-1,newSprout=-1;
        double gateTime=0,sproutTime=0,unlockTime=-1,travelTime=-1;
    } atlas;
    struct TerrainImage : ScaledPicture {
        int id=-1;
        bool labeled=false;
        void build(int key,Bitmap& image,float scaleFactor){
            int w=std::max(1L,std::lround(image.GetWidth()*scaleFactor));
            int h=std::max(1L,std::lround(image.GetHeight()*scaleFactor));
            if(id==key && width==w && height==h)return;
            if(id!=key)width=0;
            scale(image,w,h);
            id=key;labeled=false;
        }
    };
    // The two zoom levels are immutable except for the first label pass.
    struct TerrainCache { TerrainImage full,overview; } land;
    struct AtlasImages {
        std::map<int,Picture> pictures;
        ScaledPicture sky,bookBase,pyramidBase;
        std::map<int,ScaledPicture> cards;
        TerrainCache terrain;
    };
    std::future<AtlasImages> preparingAtlas;
    void prepareAtlas(int width,int height){
        if(preparingAtlas.valid() || pictures.contains(worlds[0].terrain) || width<1 || height<1)return;
        const float margin=std::min(viewport.x,278*viewport.scale);
        int w=std::min(long(width),std::lround(width-viewport.x+margin))-std::max(0L,std::lround(viewport.x-margin));
        int h=std::min(long(height),std::lround(height-viewport.y))-std::max(0L,std::lround(viewport.y));
        if(w<1 || h<1)return;
        // Keep all GDI handles, shared fonts and clip decoders on the UI thread.
        // Only private bitmap copies and plain pixel buffers cross this boundary.
        preparingAtlas=std::async(std::launch::async,[w,h,width,height,s=viewport.scale,edge=fieldShift()]{
            AtlasImages ready;
            auto load=[&](int id)->Bitmap& {return *ready.pictures.try_emplace(id,id).first->second.image;};
            const int id=worlds[0].terrain;
            auto& image=load(id);
            ready.terrain.full.build(id,image,s);
            float z=std::min((996+2*edge)/image.GetWidth(),640.f/image.GetHeight());
            ready.terrain.overview.build(id,image,s*z);
            ready.sky.scale(load(worldSpace),w,h);
            constexpr int ui[]={mapTopBarFade,mapMenu,mapKeyBank,mapIconKeyEgypt,mapStarBank,mapStar,
                mapCoinBankMap,mapCoin,mapWorldnavButton,bookButton,mapZoomIn,mapZoomOut,mapNavbarLeft,
                mapNavbarMid,mapNavbarRight,mapWorldSelected,mapGrassDark,mapGrassLight,
                bookPlantCard,bookZombieCard,bookUpgradesCard,bookShelf,bookTabsPlantsActive,bookTabsZombiesActive,
                bookTabsUpgradesActive,bookTabsPlantsDown,bookTabsZombiesDown,bookTabsUpgradesDown,bookTabsCloseTab,
                bookPacketsZombiesSelected,bookPacketsZombiesReady,bookPlantSelectPkt};
            for(int resource:ui)load(resource);
            for(auto& world:worlds)load(world.icon);
            for(auto& entry:bookZombies)load(entry.packet);
            for(auto& entry:bookPlants)for(int j=0;j<entry.count;++j)load(entry.stats[j].image);
            for(auto& entry:bookZombies)for(int j=0;j<entry.count;++j)load(entry.stats[j].image);
            for(int id:portraits)load(id);
            load(packetReady);load(plantShadow);load(foodCursor);
            constexpr int backgrounds[]={bookPlantCard,bookZombieCard,bookUpgradesCard};
            for(int id:backgrounds)
                ready.cards[id].scale(load(id),std::max(1L,std::lround(s*948)),std::max(1L,std::lround(s*355)));
            makeBookBase(ready.bookBase,width,height);
            makePyramidBase(ready.pyramidBase,width,height);
            for(int i=doomActiveState;i<=doomTreasureChest;++i)load(i);
            load(pyramidActivator);load(lostBrain);
            for(int id:{doomCardBack,doomCardFace})
                ready.cards[id].scale(load(id),std::max(1L,std::lround(174*s)),std::max(1L,std::lround(275*s)));
            return ready;
        });
    }
    void acceptAtlas(){
        if(!preparingAtlas.valid())return;
        auto ready=preparingAtlas.get();
        pictures.merge(ready.pictures);
        art[worldSpace]=std::move(ready.sky);
        art.merge(ready.cards);
        bookBase=std::move(ready.bookBase);
        pyramidBase=std::move(ready.pyramidBase);
        land=std::move(ready.terrain);
    }
    enum MapTarget { nothing=-1, mapExit, mapNav, mapZoom, mapClose, inspect, accept, advanceSpeech, buyGate,
                     cannonMap, previousWorlds, nextWorlds, adventureMap, tabBase=16, nodeBase=32 };
    const WorldInfo& region() const {return worlds[atlas.world];}
    int dayNode(int day) const {
        for(int i=0;i<region().count;++i){
            const auto& n=region().nodes[i];
            if(n.kind==NodeKind::level && n.value==day)return i;
        }
        return -1;
    }
    float mapScale() const {
        if(!atlas.overview)return 1.f;
        return std::min((996+2*fieldShift())/atlas.width,640.f/atlas.height);
    }
    PointF mapPosition(int x,int y) const {
        float z=mapScale();
        if(atlas.overview)return {512+(x-atlas.width*.5f)*z,374+(y-atlas.height*.5f)*z};
        return {512+x-atlas.panX,384+y-atlas.panY};
    }
    void limitCamera(){
        if(!atlas.width)return;
        float half=512+fieldShift();
        atlas.panX=std::clamp(atlas.panX,half,atlas.width-half);
        atlas.panY=std::clamp(atlas.panY,384.f,atlas.height-384.f);
    }
    int nextIsland() const {return std::min(Game::pirateCount,game.profile.pirateCleared+1);}
    void focusWorld(int index,bool overview,bool remember=true){
        game.harbor=index==1;
        if(index)game.mapRevealAt=-1;
        atlas.world=atlas.tab=index;atlas.overview=overview;atlas.selected=nothing;
#ifdef PVZ_JOINED
        if(remember && game.scene==Scene::map)game.profile.adventure.lastWorld=index+1;
#endif
        atlas.moving=false;atlas.pressed=nothing;atlas.newGate=atlas.newSprout=-1;
        atlas.unlockTime=atlas.travelTime=-1;book.visible=false;
        if(!index)acceptAtlas();
        auto art=get(region().terrain);
        atlas.width=int(art->GetWidth());atlas.height=int(art->GetHeight());
        const auto& n=region().nodes[dayNode(index==1?nextIsland():!index && game.profile.mapUnlocked?std::min(Game::lastDay,game.profile.progress()+1):1)];
        atlas.panX=n.x+110.f;atlas.panY=n.y-47.f;
        limitCamera();
    }
    void openAtlas(Scene parent,bool universe=false){
        atlas.parent=parent;atlas.fromLevel=false;atlas.worldsFirst=universe;
        if(game.scene!=Scene::map)game.enterMap();
        focusWorld(game.pirateDay() && !universe?1:0,false,!universe);
        if((game.sideGame() || game.pyramidDay() || game.cannonChallenge()) && !universe){
            for(int i=0;i<region().count;++i)if(region().nodes[i].sideStage==game.stage){
                atlas.panX=float(region().nodes[i].x);atlas.panY=float(region().nodes[i].y);limitCamera();break;
            }
        }
        if(universe){
            game.scene=Scene::universe;
#ifdef PVZ_JOINED
            atlas.tab=game.profile.adventure.lastWorld-1;
            selector.reset();selector.select(atlas.tab+1,game.time,false);
#endif
        }
    }
    void changeZoom(bool overview,float x=512,float y=384){
        if(game.scene!=Scene::map || game.mapLine>=0 || atlas.selected>=0 || overview==atlas.overview)return;
        if(!overview && (x!=512 || y!=384)){
            atlas.panX=atlas.width*.5f+(x-512)/mapScale();
            atlas.panY=atlas.height*.5f+(y-374)/mapScale();
        }
        atlas.overview=overview;atlas.moving=false;
        limitCamera();
        game.cues.push_back(Cue::zoomUp);
    }
#ifdef PVZ_JOINED
    static constexpr int worldCount=adventure::worldCount;
    adventure::WorldSelect selector;
    int pendingReveal=-1;
    static constexpr int infoWorld=13,closeInfo=14,dotBase=300;
    float worldPitch()const{return adventure::WorldSelect::pitch(1024+fieldShift()*2);}
    RectF pageBox(int dir) const {return {478.f+248*dir,670,68,68};}
    void centerWorld(int index){
        int w=(index+worldCount)%worldCount;
        if(w!=atlas.tab)sound.worldPage(game);
        selector.select(w+1,game.time);
        atlas.tab=w;
    }
    RectF adventureBox() const {return {424+fieldShift(),7,222,54};}
    RectF previewAdventure() const {return {594,558,206,65};}
#else
    static constexpr int worldCount=4;
    int pageStart() const {return 0;}
    int pageEnd() const {return std::min(worldCount,pageStart()+4);}
#endif
    RectF islandBox(int index) const {
#ifdef PVZ_JOINED
        float pos=selector.focus<0?float(atlas.tab):selector.position(game.time)-1;
        float x=512+(index-pos)*worldPitch();
        float scale=std::max(.4f,.9f-std::max(0.f,std::abs(x-512)-12.8f)/(.75f*(1024+fieldShift()*2)));
        float w=std::min(worldPitch()*.49f,162*scale);
        return {x-w,398-272*scale,2*w,544*scale};
#else
        float pitch=std::min(321.f,(1004+fieldShift()*2)/4);
        float center=(pageEnd()-pageStart())*.5f;
        return {512+(index-pageStart()-center)*pitch,82,pitch,590};
#endif
    }
    RectF menuRect() const {
#ifdef PVZ_JOINED
        if(game.scene==Scene::universe)return {15-fieldShift(),7,83,70};
#endif
        return {16-fieldShift(),10,113,48};
    }
    RectF zoomRect() const {return {934+fieldShift(),683,68,65};}
    RectF navRect() const {return {22-fieldShift(),683,68,65};}
    RectF cannonBox() const {return {730+fieldShift(),686,184,59};}
    bool hasCannons() const {return atlas.world==1 && game.available(Game::cannonStage);}
    int medals() const {return int(game.profile.medal(0))+game.profile.medal(1)+game.profile.medal(2);}
    RectF tabRect(int i) const {return {512+(i-2)*86.f+5,676,76,78};}
    #include "almanac.h"
    int worldHit(float x,float y) const {
        if(book.visible)return bookHit(x,y);
        if(game.scene==Scene::worldPreview){
            if(RectF(802,67,68,68).Contains(x,y))return mapClose;
            if(purchasePanel() && buyGateBox().Contains(x,y))return buyGate;
#ifdef PVZ_JOINED
            if(atlas.preview==1 && previewAdventure().Contains(x,y))return adventureMap;
#endif
            if(inspectBox().Contains(x,y))return inspect;
            return nothing;
        }
        if(game.mapLine>=0)return advanceSpeech;
        if(atlas.selected>=0){
            if(RectF(684,247,64,63).Contains(x,y))return mapClose;
            if(RectF(383,422,258,67).Contains(x,y))return accept;
            return nothing;
        }
#ifdef PVZ_JOINED
        if(game.scene==Scene::universe&&selector.preview)
            return adventure::WorldSelect::dismiss(x+171,y)?closeInfo:nothing;
#endif
        if(menuRect().Contains(x,y))return mapExit;
        if(game.scene==Scene::universe){
#ifdef PVZ_JOINED
            if(pageBox(-1).Contains(x,y))return previousWorlds;
            if(pageBox(1).Contains(x,y))return nextWorlds;
            int dot=adventure::WorldSelect::dot(x+171,y,worldCount);
            if(dot>=0)return dotBase+dot;
            if(y>=655)return nothing;
            if(std::abs(selector.position(game.time)-atlas.tab-1)<.15f&&adventure::WorldSelect::info(x+171,y))return infoWorld;
            for(int i=0;i<worldCount;++i)if(islandBox(i).Contains(x,y))return tabBase+i;
#else
            for(int i=pageStart();i<pageEnd();++i)if(islandBox(i).Contains(x,y))return tabBase+i;
#endif
            return nothing;
        }
#ifdef PVZ_JOINED
        if(adventureBox().Contains(x,y))return adventureMap;
#endif
        if(hasBook() && bookBox().Contains(x,y))return bookOpen;
        if(navRect().Contains(x,y))return mapNav;
        if(zoomRect().Contains(x,y))return mapZoom;
        if(hasCannons() && cannonBox().Contains(x,y))return cannonMap;
        for(int i=0;i<4;++i)if(tabRect(i).Contains(x,y))return tabBase+i;
        float best=1.f;
        int hit=nothing;
        for(int i=0;i<region().count;++i){
            auto& n=region().nodes[i];
            auto p=mapPosition(n.x,n.y);
            float z=mapScale();
            float h=n.kind==NodeKind::star_gate?90.f:n.kind==NodeKind::key_gate?63.f:n.sideStage==Game::pyramidStage?60.f:42.f;
            float dx=(x-p.X)/std::max(15.f,(h>50?58:43)*z);
            float dy=(y-p.Y+(h-18)*z)/std::max(14.f,h*z);
            if(dx*dx+dy*dy<best){best=dx*dx+dy*dy;hit=nodeBase+i;}
        }
        return hit;
    }
    static bool crossing(int world,const MapNode& node){
        return node.kind==NodeKind::star_gate && ((world==0 && node.value>0) || (world==1 && node.value<0));
    }
    const MapNode& crossingNode() const {
        auto& w=region();
        for(int i=0;i<w.count;++i)if(crossing(atlas.world,w.nodes[i]))return w.nodes[i];
        throw std::runtime_error("Missing Star Gate");
    }
    bool purchasePanel() const {
        return atlas.preview==1 && game.profile.progress()>=Game::lastDay && !game.profile.pirateUnlocked;
    }
    RectF buyGateBox() const {return {398,558,164,65};}
    RectF inspectBox() const {return purchasePanel()?RectF(227,558,161,65):RectF(266,558,254,65);}
    void focusGate(int world,bool unlocking){
        game.scene=Scene::map;focusWorld(world,false);
        auto& n=crossingNode();
        atlas.panX=n.x+(world?177.f:-177.f);atlas.panY=n.y-37.f;limitCamera();
        if(unlocking)atlas.unlockTime=game.time;
        else atlas.travelTime=game.time;
    }
    void buyPassage(){
        if(game.scene!=Scene::worldPreview || !purchasePanel() || !game.profile.canCross()){
            game.cues.push_back(Cue::deny);return;
        }
        game.profile.pirateUnlocked=true;
        game.cues.push_back(Cue::starPurchaseUp);game.cues.push_back(Cue::gate);
        focusGate(atlas.under==Scene::map && atlas.world==1?1:0,true);
    }
    void drawCrossing(Graphics& g,float scale){
        if(atlas.world>1)return;
        auto& n=crossingNode();
        auto q=mapPosition(n.x,n.y);
        if(q.X<-fieldShift()-307 || q.X>1331+fieldShift() || q.Y< -95 || q.Y>1024)return;
        bool left=atlas.world==0;
        auto pose=[&](int a,int b,double t,bool loop=false){
            actor(left?a:b,t,q.X,q.Y+26*scale,false,scale,loop);
        };
        if(game.profile.pirateUnlocked){
            double t=game.time-atlas.unlockTime;
            if(atlas.unlockTime>=0 && t<portalLeftUnlockDuration)
                pose(portalLeftUnlock,portalRightUnlock,t);
            else if(atlas.travelTime>=0 && game.time-atlas.travelTime<portalLeftOpenStartDuration)
                pose(portalLeftOpenStart,portalRightOpenStart,game.time-atlas.travelTime);
            else{
                double origin=atlas.travelTime>=0?atlas.travelTime+portalLeftOpenStartDuration:
                    atlas.unlockTime>=0?atlas.unlockTime+portalLeftUnlockDuration:0.;
                pose(portalLeftOpen,portalRightOpen,game.time-origin,true);
            }
            return;
        }
        double activation=game.time-game.gateActivatedAt;
        if(game.profile.progress()<Game::lastDay || game.gateTalk)pose(portalLeftInactive,portalRightInactive,game.time,true);
        else if(game.gateActivatedAt>=0 && activation<portalLeftActivatedDuration)pose(portalLeftActivated,portalRightActivated,activation);
        else{
            double t=std::fmod(game.gateActivatedAt<0?game.time:activation-portalLeftActivatedDuration,11.);
            if(t<portalLeftLockedAltDuration)pose(portalLeftLockedAlt,portalRightLockedAlt,t);
            else if(t>=7 && t<7+portalLeftLockedAlt2Duration)pose(portalLeftLockedAlt2,portalRightLockedAlt2,t-7);
            else pose(portalLeftLocked,portalRightLocked,t,true);
        }
        overlay(mapStar,{q.X-31*scale,q.Y-15*scale,36*scale,36*scale});
        auto saved=g.Save();g.TranslateTransform(q.X,q.Y);g.ScaleTransform(scale,scale);
        outlined(g,std::to_wstring(Profile::passageCost),{-3,-22,38,46},27,Color::White);
        g.Restore(saved);
        if(game.profile.canCross() && game.mapLine<0)actor(nodeArrow,game.time,q.X,q.Y-144*scale,false,scale);
    }
    void showWorld(int index,bool gate=false){
        if(index==1 && game.profile.pirateUnlocked){
            game.scene=Scene::map;focusWorld(1,false);game.cues.push_back(Cue::dissolve);return;
        }
        if(index==0){
            game.scene=Scene::map;focusWorld(0,false);
            game.cues.push_back(Cue::dissolve);
        }else{
            atlas.under=game.scene;atlas.preview=index;game.scene=Scene::worldPreview;
            game.cues.push_back(gate?Cue::starGateUp:Cue::mapPrize);
        }
    }
    void closeWorld(){
        if(game.scene==Scene::worldPreview){game.scene=atlas.under;return;}
        if(atlas.selected>=0){atlas.selected=nothing;return;}
        if(game.scene==Scene::universe && !atlas.worldsFirst){game.scene=Scene::map;return;}
        if(game.scene==Scene::map && (atlas.world || atlas.worldsFirst)){
            game.scene=Scene::universe;atlas.tab=atlas.world;return;
        }
        if(atlas.parent==Scene::days)game.scene=Scene::days;
        else game.goHome();
    }
    bool canClaim(const MapNode& n) const {
        return !atlas.world && n.branch>=0 && game.profile.gate(n.branch) && !game.profile.prize(n.branch) &&
               (n.kind==NodeKind::plant || n.kind==NodeKind::upgrade);
    }
    bool canUnlock(const MapNode& n) const {
        return n.kind==NodeKind::key_gate && !atlas.world && game.canOpenGate(n.branch);
    }
    void confirmMapChoice(){
        if(atlas.selected<0)return;
        auto& n=region().nodes[atlas.selected];
        if(atlas.world==1 && n.sideStage && playable(n)){
            atlas.selected=nothing;atlas.fromLevel=true;
            game.loadDay(n.sideStage);game.cues.push_back(Cue::mapLevel);
            return;
        }
        if(canUnlock(n)){
            game.profile.gateMask|=1<<n.branch;atlas.newGate=n.branch;atlas.gateTime=game.time;
            game.cues.push_back(Cue::gateUp);game.cues.push_back(Cue::gateOpen);
        }else if(canClaim(n)){
            game.profile.prizes|=1<<n.branch;atlas.newSprout=n.branch;atlas.sproutTime=game.time;
            game.cues.push_back(Cue::prize);game.cues.push_back(Cue::revealPath);
        }else game.cues.push_back(Cue::click);
        closeWorld();
    }
    void sideNodes(Graphics& g,float z){
        auto& w=region();auto& profile=game.profile;
        for(int i=0;i<w.count;++i){
            const auto& n=w.nodes[i];int path=n.branch;
            if(n.sideStage==Game::pyramidStage){
                auto pos=mapPosition(n.x,n.y);
                bool open=game.available(n.sideStage) && !game.gateTalk;
                double age=game.gateActivatedAt>=0?game.time-game.gateActivatedAt:pyramidRevealTime;
                bool revealing=open && age<pyramidRevealTime;
                actor(!open?pyramidShut:revealing?pyramidReveal:pyramidOpen,revealing?age:game.time,
                      pos.X,pos.Y+19*z,false,z,!revealing);
                continue;
            }
            if(path<0)continue;
            auto q=mapPosition(n.x,n.y);
            if(q.X< -fieldShift()-220 || q.X>1244+fieldShift() || q.Y< -160 || q.Y>990)continue;
            bool unlocked=profile.gate(path),claimed=profile.prize(path);
            double elapsed=atlas.newGate==path?game.time-atlas.gateTime:30;
            bool left=leftGates[path];
            double duration=left?gateLeftAnimationDuration:gateRightAnimationDuration;
            if(n.kind==NodeKind::key_gate){
                int id=left?(!unlocked?gateLeftLocked:elapsed<duration?gateLeftAnimation:gateLeftUnlocked):
                            (!unlocked?gateRightLocked:elapsed<duration?gateRightAnimation:gateRightUnlocked);
                actor(id,elapsed,q.X,q.Y+29*z,false,z,false);
                if(!unlocked){
                    overlay(mapIconKeyEgypt,{q.X-31*z,q.Y-15*z,36*z,36*z});
                    auto saved=g.Save();g.TranslateTransform(q.X,q.Y);g.ScaleTransform(z,z);
                    outlined(g,std::to_wstring(n.cost),{-3,-22,38,46},27,Color::White);
                    g.Restore(saved);
                    if(game.canOpenGate(path) && profile.progress()==3 && game.mapLine<0)
                        actor(nodeArrow,game.time,q.X,q.Y-111*z,false,z);
                }
            }else if(n.kind==NodeKind::plant || n.kind==NodeKind::upgrade){
                if(!claimed){
                    if(n.kind==NodeKind::upgrade && unlocked)actor(path==3?extraFoodFlag:bonusSunFlag,game.time,q.X,q.Y+11*z,false,z);
                    else if(n.kind==NodeKind::upgrade)overlay(upgradeFlag,{q.X-35*z,q.Y-76*z,70*z,89*z});
                    else overlay(cabbageSprout,{q.X-38*z,q.Y-63*z,76*z,80*z});
                    if(unlocked && elapsed>=duration && game.mapLine<0)actor(nodeArrow,game.time,q.X,q.Y-82*z,false,z);
                }else if(n.kind==NodeKind::upgrade && atlas.newSprout==path && game.time-atlas.sproutTime<claimUpgradeDuration){
                    actor(claimUpgrade,game.time-atlas.sproutTime,q.X,q.Y+17*z,false,z,false);
                }else if(atlas.newSprout==path && game.time-atlas.sproutTime<1.25){
                    actor(sproutPop,game.time-atlas.sproutTime,q.X,q.Y+8*z,false,z,false);
                }
            }else if(n.sideStage){
                bool won=profile.sideWon(n.sideStage),ready=game.available(n.sideStage);
                int id=won?nodeFinished:ready?nodeLight:nodeLocked;
                actor(id,game.time,q.X,q.Y,false,z);
                if(ready)overlay(won?earnedStar:emptyStar,{q.X-23*z,q.Y-40*z,46*z,45*z});
            }
        }
    }
    bool playable(const MapNode& n) const {
        if(atlas.world==1 && n.sideStage)return game.available(n.sideStage);
        if(atlas.world==1)return n.kind==NodeKind::level && n.value>0 && n.value<=Game::pirateCount && game.available(Game::pirateStage+n.value-1);
        if(n.sideStage)return !atlas.world && game.available(n.sideStage);
        return !atlas.world && n.kind==NodeKind::level && n.value>=1 && game.available(n.value+3);
    }
    void visitNode(int i){
        auto& n=region().nodes[i];
        if(atlas.overview){
            atlas.panX=float(n.x);atlas.panY=float(n.y);
            changeZoom(false);return;
        }
        if(atlas.world==1 && n.branch==5){
            atlas.selected=i;game.cues.push_back(n.sideStage && !playable(n)?Cue::deny:Cue::mapPrize);
        }else if(playable(n)){
            atlas.fromLevel=true;atlas.selected=nothing;
            if(n.sideStage==Game::pyramidStage)game.openPyramid();
            else game.loadDay(atlas.world==1?Game::pirateStage+n.value-1:n.sideStage?n.sideStage:n.value+3);
            game.cues.push_back(Cue::mapLevel);
        }else if(n.kind==NodeKind::star_gate){
            if(crossing(atlas.world,n) && game.profile.pirateUnlocked){
                if(atlas.unlockTime>=0 && game.time-atlas.unlockTime<portalLeftUnlockDuration)return;
                focusGate(1-atlas.world,false);game.cues.push_back(Cue::starGateUp);
            }else if(n.value<0 && !atlas.world){
                game.scene=Scene::universe;game.cues.push_back(Cue::universeUp);
            }else showWorld(n.value<0?atlas.world:atlas.world+1,true);
        }else{
            atlas.selected=i;
            game.cues.push_back(canUnlock(n) || n.art || n.kind==NodeKind::upgrade?Cue::mapPrize:Cue::deny);
        }
    }
    void worldAction(int target){
#ifdef PVZ_JOINED
        if(target==previousWorlds || target==nextWorlds){
            centerWorld(atlas.tab+(target==nextWorlds?1:-1));return;
        }
        if(target>=dotBase&&target<dotBase+worldCount){centerWorld(target-dotBase);return;}
        if(target==infoWorld||target==closeInfo){
            selector.preview=target==infoWorld?atlas.tab+1:0;
            game.cues.push_back(Cue::click);return;
        }
        if(target==adventureMap){
            destination=(game.scene==Scene::worldPreview?atlas.preview:atlas.world)+1;
            game.profile.adventure.lastWorld=destination;
            return;
        }
        // All eleven main cards share the 13.6.3 route. Inside a classic
        // story the first two quick tabs still connect its original maps.
        if(target>=tabBase && target<tabBase+worldCount &&
           (game.scene==Scene::universe || target>=tabBase+2)){
            // The four quick tabs on the story map predate Frostbite and Lost City.
            int index=target-tabBase;
            if(game.scene==Scene::universe&&index!=atlas.tab){centerWorld(index);return;}
            if(game.scene==Scene::map && index==3)index=5;
            sound.worldDissolve(game);
            atlas.tab=index;game.scene=Scene::universe;
            game.profile.adventure.lastWorld=destination=index+1;
            return;
        }
#endif
        if(target>=bookOpen)bookAction(target);
        else if(target>=nodeBase)visitNode(target-nodeBase);
        else if(target>=tabBase)showWorld(target-tabBase);
        else switch(target){
        case advanceSpeech:game.advanceMap();break;
        case mapExit:closeWorld();game.cues.push_back(Cue::mapMenuUp);break;
        case accept:confirmMapChoice();break;
        case buyGate:buyPassage();break;
        case mapClose:closeWorld();game.cues.push_back(Cue::click);break;
        case mapNav:
            atlas.tab=atlas.world;game.scene=Scene::universe;game.cues.push_back(Cue::universeUp);break;
        case mapZoom:changeZoom(!atlas.overview);break;
        case cannonMap:
            if(hasCannons()){
                int target=Game::cannonStage+std::min(2,medals());
                atlas.overview=false;
                for(int i=0;i<region().count;++i){
                    const auto& n=region().nodes[i];
                    if(n.sideStage!=target)continue;
                    atlas.panX=float(n.x);atlas.panY=float(n.y)+75;limitCamera();
                    visitNode(i);break;
                }
            }
            break;
        case inspect:
            if(worlds[atlas.preview].terrain){
                game.scene=Scene::map;focusWorld(atlas.preview,true);game.cues.push_back(Cue::dissolve);
            }else {closeWorld();game.cues.push_back(Cue::click);}
            break;
        }
        focus=0;sync();
    }
    void worldDown(float x,float y){
        atlas.startX=x;atlas.startY=y;
        atlas.originX=atlas.panX;atlas.originY=atlas.panY;
        atlas.moving=false;atlas.pressed=worldHit(x,y);
#ifdef PVZ_JOINED
        if(game.scene==Scene::universe&&atlas.pressed>=tabBase&&atlas.pressed<tabBase+worldCount)sound.worldPress(game);
#endif
        if(atlas.pressed==bookOpen)game.cues.push_back(Cue::bookDown);
        if(atlas.pressed==bookClose)game.cues.push_back(Cue::bookCloseDown);
        if(atlas.pressed==buyGate && game.profile.canCross())game.cues.push_back(Cue::starPurchaseDown);
        if(atlas.pressed==accept && atlas.selected>=0 && canUnlock(region().nodes[atlas.selected]))game.cues.push_back(Cue::gateDown);
        if(atlas.pressed==mapExit)game.cues.push_back(Cue::mapMenuDown);
        if(atlas.pressed==mapNav)game.cues.push_back(Cue::universeDown);
        if(atlas.pressed==mapZoom)game.cues.push_back(Cue::zoomDown);
        sync();
    }
    void worldMove(float x,float y){
#ifdef PVZ_JOINED
        if(down&&game.scene==Scene::universe&&!selector.preview&&atlas.startY>90&&atlas.startY<650&&atlas.pressed!=infoWorld){
            float dx=x-atlas.startX;
            if(std::abs(dx)>8)atlas.moving=true;
            if(atlas.moving)selector.drag=std::clamp(-dx/worldPitch(),float(-atlas.tab),float(worldCount-1-atlas.tab));
            return;
        }
#endif
        if(book.visible || !down || game.scene!=Scene::map || game.mapLine>=0 || atlas.selected>=0 ||
           (atlas.pressed>=0 && atlas.pressed<nodeBase))return;
        float dx=x-atlas.startX,dy=y-atlas.startY;
        if(dx*dx+dy*dy>36)atlas.moving=true;
        if(atlas.moving && !atlas.overview){
            atlas.panX=atlas.originX-dx;atlas.panY=atlas.originY-dy;
            limitCamera();
        }
    }
    void worldUp(float x,float y){
        int target=atlas.pressed;atlas.pressed=nothing;
#ifdef PVZ_JOINED
        if(atlas.moving&&game.scene==Scene::universe){
            centerWorld(int(std::lround(atlas.tab+selector.drag)));
            atlas.moving=false;return;
        }
#endif
        if(!atlas.moving && target==worldHit(x,y)){
            if(!book.visible && target==nothing && game.scene==Scene::map && atlas.overview && atlas.selected<0){
                changeZoom(false,x,y);sync();
            }else worldAction(target);
        }
        atlas.moving=false;
    }
    void worldKey(WPARAM key){
        if(book.visible){bookKey(key);return;}
        if(key=='A' && hasBook() && game.scene==Scene::map && game.mapLine<0 && atlas.selected<0){
            worldAction(bookOpen);return;
        }
        bool enter=key==VK_RETURN || key==VK_SPACE;
#ifdef PVZ_JOINED
        if(game.scene==Scene::universe&&selector.preview){
            if(enter||key==VK_ESCAPE)worldAction(closeInfo);
            return;
        }
#endif
        if(game.mapLine>=0){
            if(enter || key==VK_ESCAPE)worldAction(advanceSpeech);
        }else if(key==VK_ESCAPE)worldAction(mapExit);
        else if(game.scene==Scene::worldPreview){
            if(enter)worldAction(inspect);
            if(key=='U' && purchasePanel())worldAction(buyGate);
#ifdef PVZ_JOINED
            if(key=='B' && atlas.preview==1)worldAction(adventureMap);
#endif
        }
        else if(atlas.selected>=0){if(enter)worldAction(accept);}
        else if(game.scene==Scene::universe){
#ifdef PVZ_JOINED
            if(key=='C' && atlas.tab<2){showWorld(atlas.tab);focus=0;sync();return;}
            if(key=='I')worldAction(infoWorld);
            if(key==VK_HOME||key==VK_END)centerWorld(key==VK_HOME?0:worldCount-1);
            if(key==VK_PRIOR||key==VK_LEFT)worldAction(previousWorlds);
            if(key==VK_NEXT||key==VK_RIGHT||key==VK_TAB)worldAction(nextWorlds);
            if(enter)sound.worldPress(game);
#else
            if(key==VK_LEFT)atlas.tab=(atlas.tab+worldCount-1)%worldCount;
            if(key==VK_RIGHT || key==VK_TAB)atlas.tab=(atlas.tab+1)%worldCount;
#endif
            if(enter)worldAction(tabBase+atlas.tab);
        }else{
            if(key==VK_TAB)worldAction(mapNav);
#ifdef PVZ_JOINED
            if(key=='B')worldAction(adventureMap);
#endif
            if(key=='C' && hasCannons())worldAction(cannonMap);
            if(key=='P' && !atlas.world){
                atlas.overview=false;
                for(int i=0;i<region().count;++i)if(region().nodes[i].sideStage==Game::pyramidStage){
                    worldAction(nodeBase+i);break;
                }
            }
            if(key=='Z' || key==VK_ADD || key==VK_SUBTRACT)worldAction(mapZoom);
            if(enter)worldAction(nodeBase+dayNode(atlas.world==1?nextIsland():atlas.world?1:std::min(Game::lastDay,game.profile.progress()+1)));
            if(key>=VK_LEFT && key<=VK_DOWN){
                if(atlas.overview)changeZoom(false);
                atlas.panX+=85.f*((key==VK_RIGHT)-(key==VK_LEFT));
                atlas.panY+=65.f*((key==VK_DOWN)-(key==VK_UP));limitCamera();
            }
        }
    }

    void worldBackdrop(){
        if(actorClip.left || actorClip.top || actorClip.right<framebuffer.width || actorClip.bottom<framebuffer.height)
            std::memset(framebuffer.bits,0,size_t(framebuffer.width)*framebuffer.height*4);
        int w=actorClip.right-actorClip.left,h=actorClip.bottom-actorClip.top;
        if(w<1 || h<1)return;
        auto& sky=art[worldSpace];
        sky.scale(*pictures.try_emplace(worldSpace,worldSpace).first->second.image,w,h);
        for(int y=0;y<h;++y)
            std::memcpy(static_cast<uint32_t*>(framebuffer.bits)+(actorClip.top+y)*framebuffer.width+actorClip.left,
                        sky.data.data()+size_t(y)*w,size_t(w)*4);
    }
    // Cache terrain, bridges and labels together. Pan the transparent layer
    // over a fixed sky and keep the original PAM effects moving independently.
    void terrain(Graphics& screen){
        limitCamera();
        auto& w=region();
        float z=mapScale(),s=viewport.scale*z;
        auto& panorama=atlas.overview?land.overview:land.full;
        panorama.build(w.terrain,*pictures.at(w.terrain).image,s);
        int width=panorama.width,height=panorama.height;
        if(!panorama.labeled){
            Bitmap canvas(width,height,width*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(panorama.data.data()));
            Graphics g(&canvas);quality(g);
            g.ScaleTransform(s,s);
            for(int i=0;i<w.count;++i){
                auto& n=w.nodes[i];float x=float(n.x),y=float(n.y);
                if(n.kind==NodeKind::level && n.value){
                    bool open=(!atlas.world && n.value<=Game::dynamicDays) || (atlas.world==1 && n.value<=Game::pirateCount);
                    if(!open && !atlas.overview)
                        outlined(g,std::to_wstring(n.value),{x-37,y-56,74,47},26,Color(255,222,225,201));
                }
                if(atlas.world!=1 && !crossing(atlas.world,n) && n.branch<0 && n.cost>0 && (n.kind==NodeKind::key_gate || n.kind==NodeKind::star_gate)){
                    int keys[]={mapIconKeyEgypt,mapIconKeyPirate,mapIconKeyCowboy};
                    fit(g,n.kind==NodeKind::star_gate?mapStar:keys[atlas.world],{x-31,y-15,36,36});
                    outlined(g,std::to_wstring(n.cost),{x-3,y-22,38,46},27,Color::White);
                }
            }
            panorama.labeled=true;
        }
        auto p=mapPosition(0,0);
        int x=std::lround(viewport.x+p.X*viewport.scale),y=std::lround(viewport.y+p.Y*viewport.scale);
        int l=std::max(int(actorClip.left),x),r=std::min(int(actorClip.right),x+width);
        int t=std::max(int(actorClip.top),y),b=std::min(int(actorClip.bottom),y+height);
        worldBackdrop();
        if(r<=l || b<=t)return;
        for(int row=t;row<b;++row)
            SpritePixels::over(static_cast<uint32_t*>(framebuffer.bits)+row*framebuffer.width+l,
                               panorama.data.data()+(row-y)*width+l-x,r-l);
        for(int i=0;i<w.effects;++i){
            auto& a=w.decor[i];auto q=mapPosition(a.x,a.y);
            if(q.X< -fieldShift()-100 || q.X>1124+fieldShift() || q.Y< -120 || q.Y>888)continue;
            double phase=std::fmod(game.time+i*.631,a.seconds+a.delay);
            if(phase<a.seconds)actor(a.clip,phase,q.X,q.Y,false,z,false);
        }
        if(!atlas.world){firstPathNodes(screen,z);sideNodes(screen,z);}
        if(atlas.world==1)for(int i=0;i<w.count;++i){
            auto& n=w.nodes[i];if(n.branch!=5)continue;
            auto q=mapPosition(n.x,n.y);
            if(n.kind==NodeKind::key_gate)actor(hasCannons()?seaGateUnlocked:seaGateLocked,game.time,q.X,q.Y+29*z,false,z,false);
            else if(n.kind==NodeKind::upgrade){
                if(game.profile.medal(2))overlay(earnedStar,{q.X-27*z,q.Y-46*z,54*z,54*z});
                else overlay(seaFlag,{q.X-35*z,q.Y-76*z,70*z,89*z});
            }else{
                int index=n.sideStage-Game::cannonStage;
                bool won=game.profile.medal(index);
                actor(won?nodeFinished:playable(n)?nodeLight:nodeLocked,game.time,q.X,q.Y,false,z);
                auto save=screen.Save();
                screen.TranslateTransform(q.X,q.Y);screen.ScaleTransform(z,z);
                outlined(screen,index==0?L"I":index==1?L"II":L"III",{-37,playable(n)?-26.f:-56.f,74,45},26,Color::White);
                screen.Restore(save);
                if(won)overlay(earnedStar,{q.X-20*z,q.Y-63*z,40*z,40*z});
            }
        }
        if(atlas.world==1)for(int day=1;day<=Game::pirateCount;++day){
            auto& n=w.nodes[dayNode(day)];
            auto q=mapPosition(n.x,n.y);
            int id=game.profile.pirateCleared>=day?nodeFinished:playable(n)?nodeLight:nodeLocked;
            actor(id,game.time,q.X,q.Y,false,z);
            if(id==nodeLight)actor(nodeArrow,game.time,q.X,q.Y-83*z,false,z);
            auto saved=screen.Save();
            screen.TranslateTransform(q.X,q.Y);screen.ScaleTransform(z,z);
            outlined(screen,std::to_wstring(day),{-37,id==nodeLocked?-56.f:-28.f,74,47},id==nodeLocked?26.f:32.f,Color::White);
            screen.Restore(saved);
        }
        drawCrossing(screen,z);
    }
    void firstPathNodes(Graphics& g,float z){
        int won=std::min(Game::dynamicDays,game.profile.progress());
        if(game.mapLine>=0 && !game.starTalk && !game.gateTalk)won=std::max(0,won-1);
        bool revealing=won && game.mapRevealAt>=0;
        double elapsed=game.time-game.mapRevealAt;
        double pathAge=elapsed-nodeWinDuration;
        for(int d=1;d<=won && d<Game::dynamicDays;++d){
            const auto& trail=trails[d-1];
            for(int i=0;i<trail.count;++i){
                float amount=revealing && d==won?std::clamp(float(pathAge*10)-i,0.f,1.f):1.f;
                if(amount<=0)break;
                auto& point=road[trail.first+i];
                auto q=mapPosition(point[0],point[1]);
                float w=69*z*amount,h=41*z*amount;
                overlay(i%2?mapGrassDark:mapGrassLight,{q.X-w/2,q.Y-h/2,w,h},false);
            }
        }
        for(int j=0;j<region().count;++j){
            auto& seed=region().nodes[j];
            int earned=seed.art==worldSeedegyptCABBAGEPULT?2:seed.art==worldSeedegyptICEBURG?5:
                       seed.art==worldSeedegyptBONKCHOY?8:seed.art==worldSeedegyptREPEATER?9:0;
            if(!earned)continue;
            auto q=mapPosition(seed.x,seed.y);
            if(won<earned)overlay(cabbageSprout,{q.X-38*z,q.Y-63*z,76*z,80*z});
        }
        for(int day=1;day<=Game::dynamicDays;++day){
            auto& n=region().nodes[dayNode(day)];
            auto q=mapPosition(n.x,n.y);
            if(q.X< -fieldShift()-150 || q.X>1174+fieldShift() || q.Y< -110 || q.Y>1100)continue;
            int id=nodeLocked;
            double t=game.time;
            if(day<=won){
                id=day==won && revealing && elapsed<nodeWinDuration?nodeWin:nodeFinished;
                if(id==nodeWin)t=elapsed;
            }else if(day==won+1 && game.canVisitEgypt()){
                if(!revealing)id=nodeLight;
                else if(pathAge>=game.nextPathDuration()){id=nodeOpening;t=pathAge-game.nextPathDuration();}
            }
            actor(id,t,q.X,q.Y,false,z,id!=nodeWin && id!=nodeOpening);
            auto spec=starDays[day-1];
            if((spec.always && day<=won) || won==Game::lastDay){
                int stars=game.profile.dayStars(day);
                float size=(spec.always?36.f:31.f)*z;
                for(int i=0;i<spec.stars;++i){
                    float dx=spec.always?0.f:(i-1)*27.f*z;
                    float dy=spec.always?49.f:i==1?57.f:46.f;
                    overlay(i<stars?earnedStar:emptyStar,{q.X+dx-size/2,q.Y-dy*z-size/2,size,size});
                }
            }
            if(id==nodeLight && game.mapLine<0)actor(nodeArrow,game.time,q.X,q.Y-83*z,false,z);
            // A single foreground number stays readable through the glow.
            if(id==nodeOpening && t<nodeOpeningDuration*.45)continue;
            auto saved=g.Save();
            g.TranslateTransform(q.X,q.Y);g.ScaleTransform(z,z);
            bool locked=id==nodeLocked;
            outlined(g,std::to_wstring(day),{-37,locked?-56.f:-28.f,74,47},locked?26.f:32.f,
                     locked?Color(255,222,225,201):Color::White);
            g.Restore(saved);
        }
    }

    Surface mapDialog;
#ifndef PVZ_JOINED
    Surface islandLabels;
    int labeledStars=-1,labeledIslands=-1;
#endif
    using DialogKey=std::tuple<Scene,int,int,int,int,bool,bool,int,int,int,int,int,int,bool,int,std::array<int,3>,bool>;
    std::optional<DialogKey> dialogKey;

    void compositeMapLayer(const Surface& layer,float top=0,float bottom=768){
        int first=std::max(actorClip.top,std::lround(viewport.y+top*viewport.scale));
        int last=std::min(actorClip.bottom,std::lround(viewport.y+bottom*viewport.scale));
        int width=actorClip.right-actorClip.left;
        if(width<=0)return;
        for(int y=first;y<last;++y){
            size_t offset=size_t(y)*framebuffer.width+actorClip.left;
            SpritePixels::over(static_cast<uint32_t*>(framebuffer.bits)+offset,
                               static_cast<const uint32_t*>(layer.bits)+offset,width);
        }
    }
    void universe(HWND window=nullptr,int width=0,int height=0){
#ifdef PVZ_JOINED
        if(pendingReveal>0){
            atlas.tab=pendingReveal-1;selector.reveal=pendingReveal;
            selector.revealed=game.time;pendingReveal=-1;
            selector.select(atlas.tab+1,game.time,false);
        }
        auto button=[](int id){
            return id==infoWorld?-2:id==previousWorlds?-3:id==nextWorlds?-4:
                   id>=tabBase&&id<tabBase+worldCount?id-tabBase+1:-1;
        };
        int hover=keyboard?atlas.tab+1:button(worldHit(mouseX,mouseY));
        adventure::drawSelector(selector,window,framebuffer.dc,window?width:framebuffer.width,
            window?height:framebuffer.height,viewport.scale,game.profile.adventure.wins,game.time,
            atlas.tab+1,hover,button(atlas.pressed),name(),game.profile.balance(),game.profile.coins);
#else
        worldBackdrop();
        int hover=keyboard?tabBase+atlas.tab:worldHit(mouseX,mouseY);
        for(int i=0;i<4;++i){
            const auto& info=worlds[i];auto box=islandBox(i);
            bool hot=hover==tabBase+i;
            float shift=float(6*std::sin(game.time*1.63+i*1.5))-(hot?12:0);
            float x=box.X+box.Width/2;
            float width=std::min(box.Width,289.f);
            if(hot)overlay(mapWorldSelected,{x-width*.62f,252-width*.62f,width*1.24f,width*1.24f});
            overlay(info.art,{x-width/2,105+shift,width,535});
            if(i && (i!=1 || !game.profile.pirateUnlocked))overlay(worldLockLarge,{x-26,360+shift,52,69});
        }
        if(labeledStars!=game.profile.starCount() || labeledIslands!=game.profile.pirateCleared ||
           islandLabels.width!=framebuffer.width || islandLabels.height!=framebuffer.height){
            labeledStars=game.profile.starCount();
            labeledIslands=game.profile.pirateCleared;
            islandLabels.resize(framebuffer.width,framebuffer.height);
            Graphics g(islandLabels.bitmap.get());quality(g);g.Clear(Color(0,0,0,0));position(g,viewport);
            for(int i=0;i<4;++i){
                const auto& info=worlds[i];auto box=islandBox(i);
                float x=box.X+box.Width/2;
                outlined(g,info.name,{box.X-7,75,box.Width+14,65},box.Width<260?31.f:36.f,Color(255,255,242,182));
                if(i>=2)title(g,L"Coming Soon",{x-116,633,232,57},30);
                else if(i==1){
                    overlayOn(islandLabels,mapStarBank,{x-93,644,186,48},false);
                    label(g,std::to_wstring(labeledIslands)+L" / "+std::to_wstring(Game::pirateCount)+L" days",{x-90,638,180,58},27);
                }
                else{
                    overlayOn(islandLabels,mapStarBank,{x-72,644,144,48},false);
                    overlayOn(islandLabels,mapStar,{x-87,637,60,60});
                    label(g,std::to_wstring(i?0:labeledStars)+L" / "+std::to_wstring(info.stars),{x-37,638,103,58},31);
                }
            }
        }
        compositeMapLayer(islandLabels,70,145);
        compositeMapLayer(islandLabels,625,704);
#endif
    }
    void worldBar(Graphics& g,bool wide){
        float edge=fieldShift();
        overlay(mapTopBarFade,{-edge,0,1024+edge*2,78},false);
        auto menu=menuRect();
        overlay(atlas.pressed==mapExit?mapMenuDown:mapMenu,menu);
        label(g,wide || atlas.world || atlas.worldsFirst?L"Back":L"Menu",menu,25,Color(255,35,49,42));
#ifdef PVZ_JOINED
        if(wide){
            title(g,L"Worlds",{285,1,454,64},39);
            label(g,name(),{143-edge,3,145+edge,60},23);
        }else{
            title(g,region().name,{138-edge,1,276+2*edge,64},32);
            if(game.mapLine<0){
                auto box=adventureBox();
                buttonSkin(g,atlas.pressed==adventureMap?buttonPurpleDown:buttonPurple,box);
                label(g,L"Adventure",box,26);
            }
        }
#else
        if(!wide && atlas.world==1 && game.profile.pirateUnlocked){
            int day=nextIsland();
            std::wstring route=game.profile.pirateCleared>=Game::pirateCount?L"All 10 days complete":
                L"Day "+std::to_wstring(day)+L"  \u00b7  "+(day==5?L"Cannons Away!":day==10?L"Final battle":L"Pirate Seas");
            title(g,route,{157-edge,1,505+edge,64},32);
        }else title(g,wide?L"Worlds":region().name,{157-edge,1,505+edge,64},36);
#endif
        float right=1024+edge;
        if(!wide){
            static constexpr int key[]={mapIconKeyEgypt,mapIconKeyPirate,mapIconKeyCowboy};
            overlay(mapKeyBank,{right-339,13,84,43},false);
            overlay(key[atlas.world],{right-356,6,47,54});
            label(g,std::to_wstring(!atlas.world?game.profile.keys():atlas.world==1?game.profile.pirateKeys:0),{right-314,6,61,55},27);
        }
        overlay(mapStarBank,{right-238,13,79,43},false);
        overlay(mapStar,{right-254,5,56,55});
        label(g,std::to_wstring(game.profile.balance()),{right-203,6,44,55},27);
        overlay(mapCoinBankMap,{right-142,13,130,43},false);
        overlay(mapCoin,{right-158,5,58,56});
        label(g,std::to_wstring(game.profile.coins),{right-108,6,91,55},game.profile.coins>=100000?19.f:26.f);
        if(wide || game.mapLine>=0)return;
        overlay(atlas.pressed==mapNav?mapWorldnavButtonDown:mapWorldnavButton,navRect());
        if(hasBook())overlay(atlas.pressed==bookOpen?bookButtonDown:bookButton,bookBox());
        if(hasCannons()){
            auto box=cannonBox();
            buttonSkin(g,atlas.pressed==cannonMap?buttonGreenDown:buttonGreen,box);
            outlined(g,L"Cannons  "+std::to_wstring(medals())+L"/3",box,23,Color::White);
        }
        overlay(atlas.overview?(atlas.pressed==mapZoom?mapZoomInDown:mapZoomIn):
            (atlas.pressed==mapZoom?mapZoomOutDown:mapZoomOut),zoomRect());
        overlay(mapNavbarLeft,{307,683,40,65},false);
        overlay(mapNavbarMid,{347,683,330,65},false);
        overlay(mapNavbarRight,{677,683,40,65},false);
        int hot=worldHit(mouseX,mouseY);
        for(int i=0;i<4;++i){
            auto r=tabRect(i);
            overlay(i==1 && game.profile.pirateUnlocked?pirateAvailable:worlds[i].icon,r);
            if(i==atlas.world || hot==tabBase+i)overlay(mapWorldSelected,{r.X-12,r.Y-12,100,100});
        }
    }
    void mapButton(Graphics& g,RectF box,const wchar_t* text,int action){
        buttonSkin(g,atlas.pressed==action?buttonGreenDown:buttonGreen,box);
        outlined(g,text,box,28,Color::White);
    }
    void previewWindow(Graphics& g){
        auto& w=worlds[atlas.preview];
        shade(g,170);
        panel(g,{171,92,682,591},Color(255,178,118,65),Color(255,110,67,41),Color(255,46,27,19),38,6);
        overlayOn(mapDialog,worldDialogtexture,{192,118,640,532},false);
        overlayOn(mapDialog,w.preview,{195,118,634,539},false);
        overlayOn(mapDialog,worldDialogborder,{164,84,696,606},false);
        overlayOn(mapDialog,atlas.pressed==mapClose?worldCloseDown:worldCloseBtn,{802,67,68,68});
        panel(g,{211,221,369,417},Color(190,24,19,28),Color(224,22,18,28),Color(156,240,197,123),17);
        outlined(g,w.name,{199,210,392,79},43,Color(255,255,230,145));
        label(g,w.description,{228,279,335,163},23,Color::White,true,StringAlignmentCenter,true);
        if(atlas.preview==1){
            overlayOn(mapDialog,previewStar,{316,446,57,55});
            title(g,std::to_wstring(Profile::passageCost)+L" Stars",{370,446,133,56},30);
        }else title(g,L"Coming Soon",{223,446,345,55},30);
        if(purchasePanel()){
            bool enough=game.profile.canCross();
            title(g,std::wstring(balanceLabel)+std::to_wstring(game.profile.balance()),{222,498,344,45},24);
            if(enough)mapButton(g,buyGateBox(),unlockLabel,buyGate);
            else{
                panel(g,buyGateBox(),Color(255,103,113,111),Color(255,54,60,60),Color(255,33,26,25),12);
                outlined(g,unlockLabel,buyGateBox(),26,Color(255,196,197,185));
            }
        }else label(g,atlas.preview==1?L"Finish Ancient Egypt Day 11":w.locked,{222,498,344,45},20,Color(255,255,211,133));
        mapButton(g,inspectBox(),w.terrain?L"View Map":L"Back",inspect);
#ifdef PVZ_JOINED
        if(atlas.preview==1){
            auto box=previewAdventure();
            buttonSkin(g,atlas.pressed==adventureMap?buttonPurpleDown:buttonPurple,box);
            label(g,L"Adventure",box,26);
        }
#endif
    }
    void mapPopup(Graphics& g){
        auto& n=region().nodes[atlas.selected];
        shade(g,130);card(g,{276,257,472,251});
        overlayOn(mapDialog,atlas.pressed==mapClose?worldCloseDown:worldCloseBtn,{684,247,64,63});
        std::wstring name=n.label;
        if(atlas.world==1 && n.branch==5 && n.kind==NodeKind::key_gate)name=L"Cannons Away";
        if(n.sideStage>=16 && n.sideStage<=18)name=protectNames[n.sideStage-16];
        if(n.sideStage>=19 && n.sideStage<=21)name=presetNames[n.sideStage-19];
        if(n.sideStage>=22 && n.sideStage<=24)name=matchNames[n.sideStage-22];
        if(n.sideStage>=25 && n.sideStage<=27)name=standNames[n.sideStage-25];
        if(n.sideStage==15)name=deliveryText[0];
        if(canUnlock(n))name=deliveryText[3];
        if(canClaim(n))name=n.kind==NodeKind::upgrade?matchText[2]:deliveryText[6];
        if(n.kind==NodeKind::level && n.value)name=std::wstring(region().name)+L" - Day "+std::to_wstring(n.value);
        title(g,name,{295,271,393,65},31);
        static constexpr int pathArt[]={worldSeedegyptBLOOMERANG,worldSeedegyptGRAVEBUSTER,worldSeedegyptSUNFLOWER_TWIN,extraFoodIcon,bonusSunIcon};
        if(atlas.world==1 && n.branch==5)
            overlayOn(mapDialog,game.profile.medal(n.sideStage?n.sideStage-Game::cannonStage:2)?earnedStar:emptyStar,{309,326,90,90});
        else if(n.branch>=3 && (canUnlock(n) || n.kind==NodeKind::upgrade))
            overlayOn(mapDialog,pathArt[n.branch],{310,316,94,98});
        else if(canUnlock(n))overlayOn(mapDialog,pathArt[n.branch],{300,331,121,79});
        else if(n.art)overlayOn(mapDialog,n.art,{300,331,121,79});
        else overlayOn(mapDialog,worldLockLarge,{324,330,67,81});
        std::wstring text;
        if(atlas.world==1 && n.branch==5){
            if(!hasCannons())text=L"Clear Pirate Seas Day 5 to open this optional path.";
            else if(n.kind==NodeKind::upgrade)text=game.profile.medal(2)?
                (game.profile.gardenUpgrades?L"Dig up a plant to recover 25% of its sun cost.":L"Shovel Bonus earned. Turn on Garden upgrades to use it."):
                L"Earn all three cannon medals to unlock a 25% sun refund.";
            else if(n.kind==NodeKind::key_gate)text=L"Free to enter! Try the three challenges above the gate.";
            else if(!playable(n))text=L"Earn the previous cannon medal to play this challenge.";
            else {
                int i=n.sideStage-Game::cannonStage;
                text=L"Target  "+std::to_wstring(courses[i+1].target)+L"\nBest  "+std::to_wstring(game.profile.cannonBest[i]);
            }
        }
        else if(n.sideStage==Game::pyramidStage)text=L"Complete Ancient Egypt - Day 11 to unlock the Pyramid of Doom.";
        else if(canUnlock(n) && n.branch==4)text=L"Spend 5 Egyptian Keys to unlock the Sun Bonus and Last Stand?";
        else if(n.kind==NodeKind::upgrade && n.branch==4 && game.profile.gate(4))text=std::wstring(bonusSunText[1]).substr(0,std::wstring(bonusSunText[1]).find(L'\n'));
        else if(n.sideStage>=25 && n.sideStage<=27 && game.profile.gate(4))text=game.profile.prize(4)?L"Earn a star on the previous level.":L"Collect the Sun Bonus first.";
        else if(canUnlock(n) && n.branch==3)text=L"Spend 4 Egyptian Keys to unlock a Plant Food slot and Mummy Memory?";
        else if(n.kind==NodeKind::upgrade && n.branch==3 && game.profile.gate(3))text=std::wstring(extraFoodText[1]).substr(0,std::wstring(extraFoodText[1]).find(L'\n'));
        else if(n.sideStage>=22 && n.sideStage<=24 && game.profile.gate(3))text=game.profile.prize(3)?L"Earn a star on the previous level.":L"Collect the Plant Food Bonus first.";
        else if(canUnlock(n) && n.branch==2)text=L"Spend 4 Egyptian Keys to unlock Twin Sunflower and Locked and Loaded?";
        else if(n.art==worldSeedegyptSUNFLOWER_TWIN && game.profile.gate(2))text=infoDoubleSun[1];
        else if(n.sideStage>=19 && n.sideStage<=21 && game.profile.gate(2))text=game.profile.prize(2)?L"Earn a star on the previous level.":L"Collect Twin Sunflower first.";
        else if(canUnlock(n) && n.branch==1)text=L"Spend 3 Egyptian Keys to unlock Grave Buster and Save Our Seeds?";
        else if(canUnlock(n))text=L"Spend 1 Egyptian Key to unlock Bloomerang and Special Delivery?";
        else if(n.art==worldSeedegyptGRAVEBUSTER && game.profile.gate(1))text=busterInfo[1];
        else if(n.sideStage>=16 && n.sideStage<=18 && game.profile.gate(1))text=game.profile.prize(1)?L"Earn a star on the previous level.":L"Collect Grave Buster first.";
        else if(canClaim(n) || n.art==worldSeedegyptBLOOMERANG && game.profile.prize(0))text=bloomInfo[1];
        else if(n.kind==NodeKind::key_gate && game.profile.gate(n.branch))text=L"Gate unlocked.";
        else if(!atlas.world && n.branch>=0 && n.branch<int(std::size(Profile::gateDay)) && !game.profile.gate(n.branch)){
            int day=Profile::gateDay[n.branch],needed=gateCosts[n.branch]-game.profile.keys();
            if(game.profile.progress()<day)text=L"Clear Day "+std::to_wstring(day)+L" to reach this gate.";
            else if(needed>0)text=L"Need "+std::to_wstring(needed)+(needed==1?L" more key.":L" more keys.")+L" Win a new day or side level.";
            else text=L"Open the key gate on this path first.";
        }
        else if(atlas.world==1 && (n.kind!=NodeKind::level || !n.value))
            text=L"Side path coming soon. No keys needed for the main route.";
        else if(n.kind==NodeKind::key_gate)text=std::to_wstring(n.cost)+(n.cost==1?L" key required":L" keys required");
        else if(n.sideStage==15 && game.profile.gate(0))text=L"Collect Bloomerang first.";
        else if(atlas.world==1 && game.profile.pirateUnlocked)text=L"Finish Day "+std::to_wstring(nextIsland())+L" to advance along the docks.";
        else if(atlas.world==1)text=L"Finish Ancient Egypt Day 11 and open the gate with 3 stars.";
        else if(atlas.world)text=region().locked;
        else if(!game.canVisitEgypt())text=L"Finish the tutorial first.";
        else if(n.kind==NodeKind::level && n.value>Game::lastDay && n.value<=game.profile.progress()+1)text=L"This day isn't playable in this build yet.";
        else if(n.art==worldSeedegyptCABBAGEPULT && game.profile.progress()>=2)text=cabbageInfo[0];
        else if(n.art==worldSeedegyptICEBURG && game.profile.progress()>=5)text=iceInfo[2];
        else if(n.art==worldSeedegyptBONKCHOY && game.profile.progress()>=8)text=bonkInfo[2];
        else if(n.art==worldSeedegyptREPEATER && game.profile.progress()>=9)text=twinInfo[2];
        else if(n.art || n.kind==NodeKind::upgrade)text=L"Clear the path to earn this reward.";
        else text=L"Clear the previous path first.";
        label(g,text,{425,323,294,89},23,Color::White,true,StringAlignmentCenter,true);
        mapButton(g,{383,422,258,67},atlas.world==1 && playable(n)?L"PLAY":canUnlock(n)?L"UNLOCK":canClaim(n)?L"COLLECT":L"OK",accept);
    }
    void worldDialog(){
        DialogKey state{game.scene,atlas.world,atlas.preview,atlas.selected,atlas.pressed,
                        game.canVisitEgypt(),game.profile.mapUnlocked,game.profile.progress(),game.profile.keys(),game.profile.gateMask,game.profile.prizes,game.profile.sideStars,
                        game.profile.balance(),game.profile.pirateUnlocked,game.profile.pirateCleared,game.profile.cannonBest,game.profile.gardenUpgrades};
        if(dialogKey!=state || mapDialog.width!=framebuffer.width || mapDialog.height!=framebuffer.height){
            mapDialog.resize(framebuffer.width,framebuffer.height);
            Graphics g(mapDialog.bitmap.get());quality(g);g.Clear(Color(0,0,0,0));position(g,viewport);
            if(game.scene==Scene::worldPreview)previewWindow(g);
            else mapPopup(g);
            dialogKey=state;
        }
        compositeMapLayer(mapDialog);
    }
    void mapDialogue(Graphics& g){
        narrator(g);
    }
    void narrator(Graphics& g){
        auto line=game.portraitLine();
        if(!line)return;
        bool dave=line->speaker==1;
        auto text=line->text;
        panel(g,{146,518,732,139},Color(255,255,250,222),Color(255,244,229,193),Color(255,66,43,29),24,5);
        overlay(dave?daveMapIcon:winnieMapIcon,{dave?74.f:812.f,522,140,140});
        label(g,dave?L"Crazy Dave":L"Penny",{dave?217.f:172.f,521,625,38},23,Color(255,129,71,35));
        label(g,text,{dave?222.f:168.f,550,628,89},26,Color(255,47,36,24),true,StringAlignmentCenter,true);
        title(g,L"Click to continue",{343,658,338,64},25);
    }
    void worldScreen(Graphics& g){
        bool wide=(game.scene==Scene::worldPreview?atlas.under:game.scene)==Scene::universe;
        if(wide)universe();
        else{
            terrain(g);
            int hit=worldHit(mouseX,mouseY);
            if(hit>=nodeBase && hit<bookOpen && !atlas.moving){
                auto& n=region().nodes[hit-nodeBase];auto p=mapPosition(n.x,n.y);
                float size=std::max(46.f,111*mapScale());
                overlay(mapWorldSelected,{p.X-size*.5f,p.Y-size*.71f,size,size});
            }
        }
#ifdef PVZ_JOINED
        if(wide&&game.scene==Scene::universe)return;
#endif
#ifdef PVZ_JOINED
        if(!wide)
#endif
        worldBar(g,wide);
        if(hasBook() && !book.visible && !wide)warmPacket();
        if(book.visible)drawBook();
        else if(game.scene==Scene::worldPreview || atlas.selected>=0)worldDialog();
        else if(game.mapLine>=0)mapDialogue(g);
    }

