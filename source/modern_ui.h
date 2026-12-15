#pragma once
#include "modern_scenery.h"
constexpr const wchar_t* worlds[]={L"Player\u2019s House",L"Ancient Egypt",L"Pirate Seas",L"Wild West",L"Frostbite Caves",L"Lost City",L"Far Future",L"Dark Ages",L"Neon Mixtape Tour",L"Jurassic Marsh",L"Big Wave Beach",L"Modern Day"};
static_assert(std::size(worlds)==worldCount+1);
const wchar_t* worldName(int world){return worlds[world];}
// Keep every trimmed layer in the same 119 x 75 coordinate system, even
// when the entire card is scaled for a conveyor, map, or prize animation.
static void packetFace(Paint& p,const string& key,float x,float y,float scale=1,bool chosen=false){
    auto& a=packetArt.at(key);
    const char* frame=chosen?(a.premium?"chosenPremium":"chosen"):a.frame;
    p.pic(frame,x,y+(chosen?0:a.frameY)*scale,119*scale,75*scale);
    auto& tile=p.tiles[p.images.at(key)];
    p.pic(key,x+a.x*scale,y+a.y*scale,tile.w*.5f*scale,tile.h*.5f*scale);
}
#include "modern_universe.h"
constexpr const wchar_t* names[]={L"Peashooter",L"Sunflower",L"Wall-nut",L"Potato Mine",L"Cabbage-pult",L"Bloomerang",L"Kernel-pult",L"Repeater",L"Bonk Choy",L"Iceberg Lettuce",L"Snapdragon",L"Grave Buster",L"Spikeweed",L"Sun-shroom",L"Primal Peashooter",L"Lily Pad",L"Twin Sunflower",L"Melon-pult",L"Spring Bean",L"Threepeater",L"Coconut Cannon",L"Cherry Bomb",L"Split Pea",L"Chili Bean",L"Pea Pod",L"Lightning Reed",L"Winter Melon",L"Tall-nut",
    L"Hot Potato",L"Pepper-pult",L"Chard Guard",L"Stunion",L"Rotobaga",L"Hurrikale",L"Fire Peashooter",L"Fume-shroom",L"Spikerock",L"Guacodile",L"Citron",L"Magnet-shroom",
    L"Red Stinger",L"A.K.E.E.",L"Endurian",L"Stallia",L"Gold Leaf",L"Lava Guava",L"Puff-shroom",L"Sun Bean",L"Toadstool",L"Magnifying Grass",
    L"Laser Bean",L"Blover",L"Infi-nut",L"E.M.Peach",L"Tile Turnip",L"Starfruit",L"Green Power Tile",L"Red Power Tile",
    L"Hypno-shroom",L"Pea-nut",
    L"Phat Beet",L"Celery Stalker",L"Thyme Warp",L"Garlic",L"Spore-shroom",L"Intensive Carrot",L"Cactus",L"Electric Blueberry",
    L"Primal Wall-nut",L"Perfume-shroom",L"Primal Sunflower",L"Primal Potato Mine",L"Grapeshot",L"Cold Snapdragon",
    L"Chomper",L"Tangle Kelp",L"Bowling Bulb",L"Homing Thistle",L"Banana Launcher",
    L"Aqua Bulb",L"Blue Bulb",L"Orange Bulb",L"Explosive Bulb",L"Mega Bulb",
    L"Moonflower",L"Nightshade",L"Shadow-shroom",L"Dusk Lobber",L"Grimrose",L"Shrinking Violet",L"Escape Root",L"Blue Power Tile"};
static_assert(std::size(names)==std::size(seeds));
constexpr const wchar_t* tips[]={L"Choose a Peashooter, then click the grass. Collect falling sun to grow more.",
    L"Plant Sunflowers in the back. Cover all three rows with Peashooters.",
    L"Place Wall-nuts in front of your shooters to slow the Coneheads.",
    L"Potato Mines take time to arm. Plant them well ahead of a zombie.",
    L"Cabbage-pults can lob shots over obstacles. Protect all five rows."};
struct Front:Game {
    bool embedded=false;
    std::wstring* captureLink=nullptr;
    bool practice()const{return embedded && !world;}
    wstring mapDay(int area,int day)const{
        return (embedded&&!area?L"Lesson ":area==7?L"Night ":L"Day ")+to_wstring(day);
    }
    wstring stageName(int day)const{return mapDay(rematch?stage().wi:world,day);}
    wstring battleName()const{
        if(inZone)return wstring(zoneNames[world])+L" - Level "+to_wstring(stage().day);
        return wstring(worlds[stage().wi])+L" - "+stageName(stage().day);
    }
    wstring player;
    double mx=-1,my=-1;
    bool inside(float x,float y,float w,float h)const{return mx>=x&&mx<x+w&&my>=y&&my<y+h;}
    static constexpr float fieldZoom=foodScale;
    // Beghouled uses this space for the bottom of its eighth upgrade card.
    bool overFood()const{return !match&&(world||food)&&inside(0,foodTop,foodWidth(),768-foodTop);}
    static float fieldX(double x){return float((x-1195)/fieldZoom+1195);}
    static float fieldY(double y){return float((y-672)/fieldZoom+672);}
    int col()const{return int(floor((fieldX(mx)-leftX)/cw));}
    int lane()const{return int(floor((fieldY(my)-topY)/rh));}
    void btn(float x,float y,float w,float h,wstring label,string color="green",int sz=26){
        strip(color,x,y,w,h);
        if(inside(x,y,w,h))box(x+5,y+4,w-10,h-10,0xffffff,12,.16f);
        text(label,x+4,y-3,w-8,h,sz);
    }
    void panel(float x,float y,float w,float h){
        box(x+9,y+9,w-18,h-18,0x4a382b,35);
        frame("border",x,y,w,h,58);
    }
    void topper(bool bad=false){
        pic("grassBack",606,78,155,71);
        pic(bad?"boss":"daveFlower",621,52,124,103);
        pic("grassTop",407.5f,102,551,108);
    }
    void worldBar(const wstring& title){
        shadeHeader();
        text(title,283,5,800,67,41,0xffedb5);
    }
    void backdrop(){pic("title",0,-128,W,1024);}
    WorldSelect selector;
    int focusDay=0;
    WorldScenery scenery;
    double focusAt=-100,bossAt=-1,unlockAt=-1;
    string newWin;
    int revealCue=-1,dangerFrame=-1,hologramFrame=-1;
    string hologramClip;
    void dangerSound(double age){
        // Play_UI_Map_Danger_Reveal_%s. Lost City splits its reveal into
        // cloud and lightning markers, 86 frames apart at 30 fps.
        static constexpr const char* names[]={"","Egypt","Pirate","Cowboy","IceAge","LostCity_Cloud",
                                               "Future","DarkAges","Eighties","Dino","Beach","Modern"};
        int frame=int(age*30);
        int start=(world==6||world==8||world==9)?1:0;
        if(dangerFrame<start&&frame>=start)audio.play(string("Play_UI_Map_Danger_Reveal_")+names[world]);
        if(world==5&&dangerFrame<86&&frame>=86)audio.play("Play_UI_Map_Danger_Reveal_LostCity_Lightning");
        dangerFrame=frame;
    }
    void hologramSound(const string& clip,double time){
        // Cross each 30 fps PAM marker once, including when a draw skips it.
        int frame=int(time*30);
        if(clip!=hologramClip||frame<hologramFrame){hologramClip=clip;hologramFrame=-1;}
        auto at=[&](int f,const char* name){
            if(hologramFrame<f&&frame>=f)audio.play(string("Play_UI_Map_Zomboss_Hologram_")+name);
        };
        if(clip=="hologram/open")at(1,"On");
        else if(clip=="hologram/laugh")at(0,"Laughing");
        else if(clip=="hologram/idle3"){at(29,"Idle_Indiv_Glitch_Short");at(95,"Idle_Indiv_Glitch_Med");}
        else if(clip=="hologram/idle4")at(0,"BrushTeeth");
        hologramFrame=frame;
    }
    void nodeSound(int i,bool complete){
        string_view b=itinerary[i].badge;
        if(b.starts_with("boss"))return;
        audio.play(string("Play_UI_Map_")+(b=="mini"?"Minigame":b=="giant"?"Gargantuar":"Level")+
                   "_Node_"+(complete?"Complete":"Reveal"));
    }
    int firstStop()const{
        int n=0;for(int i=0;i<world;++i)n+=daysPerWorld[i];
        return n;
    }
    int lastStop()const{return firstStop()+daysPerWorld[world]-1;}
    void playFocused(){
        if(unlocked(focusDay))start(itinerary[focusDay].stage);
        else{focusAt=elapsed;audio.play("click");}
    }
    float cameraX=0,cameraY=0,panX=0,panY=0;
    double panAt=-1,panDuration=.35;
    bool mapHeld=false,dragging=false;
    double downX=0,downY=0;
    float dragX=0,dragY=0;
    bool holdMap(){
        if(packetPage>=0||!world||!inside(0,92,W,515))return false;
        if(page==Page::Worlds){if(selector.preview||WorldSelect::info(mx,my))return false;}
        else if(page!=Page::Days)return false;
        downX=mx;downY=my;dragX=cameraX;dragY=cameraY;dragging=false;
        return mapHeld=true;
    }
    void moveMap(){
        if(!mapHeld)return;
        if(page==Page::Worlds){
            if(abs(mx-downX)>8)dragging=true;
            if(dragging)selector.drag=clamp(float(downX-mx)/WorldSelect::pitch(W),float(1-world),float(worldCount-world));
            return;
        }
        if(page!=Page::Days)return;
        if(!dragging&&hypot(mx-downX,my-downY)<8)return;
        if(!dragging){dragX=cameraX;dragY=cameraY;}
        dragging=true;panAt=-1;
        int first=firstStop(),last=lastStop();
        cameraX=clamp(dragX+float(mx-downX),centerX-itinerary[last].pos.c,centerX-itinerary[first].pos.c);
        cameraY=clamp(dragY+float(my-downY),-270.f,385.f);
        float nearest=1.e9f;
        for(int i=first;i<=last;++i){
            float d=hypotf(dayX(i)-centerX,(dayY(i)-centerY)*.60f);
            if(d<nearest){focusDay=i;nearest=d;}
        }
    }
    void dropMap(bool cancel=false){
        if(!mapHeld)return;
        bool moved=dragging;dragging=mapHeld=false;
        if(page==Page::Worlds){
            if(cancel)selector.drag=0;
            else if(moved)focusWorld(int(round(world+selector.drag)));
            else click();
            return;
        }
        if(page!=Page::Days)return;
        if(moved)focusMap(focusDay,true);
        else if(!cancel)click();
    }
    static constexpr float centerX=683,centerY=390;
    void focusMap(int id,bool animate=false){
        revealCue=-1;
        panX=cameraX;panY=cameraY;panAt=animate&&world?elapsed:-1;
        focusAt=animate?elapsed:-100;
        focusDay=id;
        auto pos=itinerary[id].pos;
        float distance=hypotf(centerX-pos.c-panX,centerY-pos.r-panY);
        // Start at the displayed camera even when a second pan interrupts this one.
        panDuration=clamp(sqrt(distance/1800.),.20,1.15);
        if(panAt>=0)focusAt=elapsed+panDuration;
        if(panAt<0){cameraX=centerX-pos.c;cameraY=centerY-pos.r;}
    }
    void enterMap(){
        if(scenery.id!=world)scenery.load(world,elapsed,*this);
        newWin=firstClear&&page==Page::Won&&stage().wi==world?stage().id:"";
        unlockAt=elapsed;bossAt=-1;dangerFrame=-1;hologramClip.clear();
        int first=firstStop(),pending=nextStop(world);
        if(pending>=first&&pending<=lastStop()&&itinerary[pending].stage>=0)first=pending;
        else for(int i=first;i<=lastStop();++i)
            if(unlocked(i,pending)){first=i;break;}
        if((page==Page::Chooser||page>=Page::Play)&&stage().wi==world)first=stageDay[level];
        focusMap(first);
        if(world&&!newWin.empty())nodeSound(first,true);
        if(page==Page::Won&&firstClear&&world==stage().wi+1&&stage().reward.starts_with("worldkey_"))
            audio.play("Play_UI_Map_Key_World_Unlock");
        if(world&&!newWin.empty()&&first<lastStop()&&first+1==pending&&itinerary[pending].stage>=0){
            auto a=itinerary[first].pos,b=itinerary[first+1].pos;
            focusMap(first+1,true);
            revealCue=first+1;
            panDuration=max(.01,hypot(double(a.c-b.c),double(a.r-b.r))/pathUnlockSpeed);
            focusAt=elapsed+panDuration;
        }
    }
    void turn(int dir){
        if(page==Page::Chooser&&pan==Pan::Picking){
            seedFocus=-1;
            seedScroll=clamp(seedScroll+dir*seedPitch,0.f,seedLimit());return;
        }
        if(page==Page::Zone){zoneScroll(dir);return;}
        if(packetPage>=0){packetPage=clamp(packetPage+dir,0,lastPacketPage());return;}
        if(mapHeld)return;
        if(page==Page::Worlds){
            if(!selector.preview)focusWorld(1+(world-1+dir+worldCount)%worldCount);
            return;
        }
        else if(page==Page::Days){
            int i=focusDay+dir;
            if(i<firstStop()||i>lastStop())return;
            focusMap(i,true);
        }else return;
        audio.play("click");
    }
    int worldUnderCursor(){
        if(WorldSelect::info(mx,my))return -2;
        float pos=selector.position(elapsed),pitch=WorldSelect::pitch(W);
        int id=int(round(pos+(mx-683)/pitch));
        if(id<1||id>worldCount)return -1;
        float x=(id-pos)*pitch,scale=max(.4f,.9f-max(0.f,abs(x)-12.8f)/(.75f*W));
        return abs(mx-683-x)<min(.49f*pitch,162*scale)&&abs(my-398)<272*scale?id:-1;
    }
    void focusWorld(int id){
        if(id!=world)audio.play("worldPage");
        world=id;selector.select(world,elapsed);
    }
    void worldScreen(){
        Universe scene{*this,selector,done,elapsed,W,1,world,worldUnderCursor(),-1};
        scene.draw();scene.header(player,-1,host.wallet.balance);
        if(!selector.preview)btn(982,13,192,51,L"Lawn practice","green",20);
    }
    float dayX(int i)const{return world?itinerary[i].pos.c+cameraX:243.f+220*i;}
    float dayY(int i)const{return world?itinerary[i].pos.r+cameraY:417.f-43*(i%2);}
    void dayScreen(){
        if(panAt>=0){
            double t=clamp((elapsed-panAt)/panDuration,0.,1.);
            float f=float(t*t*(3-2*t));
            cameraX=panX+(centerX-itinerary[focusDay].pos.c-panX)*f;
            cameraY=panY+(centerY-itinerary[focusDay].pos.r-panY)*f;
            if(t>=1){
                panAt=-1;
                if(revealCue==focusDay)nodeSound(focusDay,false);
                revealCue=-1;
            }
        }
        if(!world){
            pic("tutorial_LEFT",OX-278,0,278,768);pic("tutorial",OX,0,1024,768);pic("tutorial_RIGHT",OX+1024,0,673,768);
            pic("grass5",OX+230,197,791,498);
            box(0,0,W,H,0x132028,0,.25f);
            for(int j=0;j<4;j++)for(int n=3;n<=7;++n){
                float x=dayX(j)+22*n,y=dayY(j)+(dayY(j+1)-dayY(j))*n*.1f;
                disk(x,y+3,8,7,0x192912,.62f);disk(x,y,6,6,0xffefb8);
            }
        }
        int first=firstStop(),last=lastStop(),wins=0,count=daysPerWorld[world],pending=nextStop(world);
        scenery.draw(*this,elapsed,cameraX,cameraY,centerX,centerY,done.contains(itinerary[last].id),
                     newWin==itinerary[last].id?elapsed-unlockAt:-1.);
        for(auto& d:decorations)if(d.world==world){
            float x=float(d.x+cameraX),y=float(d.y+cameraY);
            if(x<-320||x>W+320||y<-340||y>H+340)continue;
            string key=d.key;
            bool earned=*d.parent&&done.contains(d.parent);
            if(key.starts_with("danger")){
                // Pirate Seas is underwater until its unlock animation.
                if(!earned&&world==2)continue;
                double age=elapsed-unlockAt;
                bool opening=earned&&newWin==d.parent&&age<duration(key+"/unlocked_animation");
                if(opening)dangerSound(age);
                pose(key+(opening?"/unlocked_animation":earned?"/unlocked_idle":"/locked_idle"),
                     opening?age:elapsed,x,y,.85f);
            }else{
                float bob=float(4*sin(elapsed*2.5+d.x*.07));
                disk(x,y+4,36,10,0x23132d,.40f);
                if(key.starts_with("seed")){
                    packetFace(*this,key,x-45,y-54+bob,90.f/119);
                }else if(key=="gift")pose(earned?"gift/open_idle":"gift/idle",elapsed,x,y-31+bob,.78f);
                else pic(key,x-44,y-75+bob,88,82);
            }
        }
        bool showingBoss=false;
        // The three Modern Day finale encounters share a single island.
        // Draw scenery below every number so none of its stops are hidden.
        for(int i=first;i<=last;++i){
            auto& day=itinerary[i];string badge=day.badge;
            if(!badge.starts_with("boss")||(world==11&&day.day!=33))continue;
            float x=dayX(i),y=dayY(i);
            if(x<-500||x>W+500||y<-420||y>H+500)continue;
            bool won=done.contains(itinerary[last].id);
            string state=won?"/defeated":"/active";
            // The stage in Neon Mixtape Tour is offset inside its 839x1215 canvas.
            float dx=world==8?116:world==11?82:0,dy=world==8?213:world==11?-22:0;
            pose(badge+state,elapsed,x+dx,y+dy,world==11?.83f:.92f);
            if(!won&&x>=-90&&x<W+90&&(i!=focusDay||elapsed>=focusAt)){
                showingBoss=true;
                if(bossAt<0)bossAt=elapsed;
                double time=elapsed-bossAt,opening=duration("hologram/open");
                string clip="hologram/open";
                if(time>=opening){
                    static constexpr const char* cycle[]={"hologram/idle","hologram/idle2","hologram/laugh","hologram/idle3","hologram/idle4"};
                    double length=0;
                    for(auto id:cycle)length+=duration(id);
                    time=fmod(time-opening,length);
                    for(auto id:cycle){
                        clip=id;
                        if(time<duration(id))break;
                        time-=duration(id);
                    }
                }
                hologramSound(clip,time);
                pose(clip,time,x,y-44,.65f);
            }
        }
        if(!showingBoss&&bossAt>=0){
            if(hologramClip!="hologram/open"||hologramFrame>=1)audio.play("Play_UI_Map_Zomboss_Hologram_Off");
            bossAt=-1;hologramClip.clear();
        }
        for(int i=first;i<=last;++i){
            auto& day=itinerary[i];
            bool won=done.count(day.id)>0,locked=!unlocked(i,pending);wins+=won;
            float x=dayX(i),y=dayY(i);
            if(x<-160||x>W+160||y<-120||y>H+170)continue;
            bool hot=inside(x-51,y-65,102,110);
            float scale=hot?1.19f:1.07f;
            if(hot||i==focusDay)pic("glow",x-103,y-117,206,206,.67f);
            string badge=day.badge;
            bool boss=badge.starts_with("boss");
            if(boss){
                disk(x,y+23,31,22,locked?0x8092a3:0xffbf48);
                disk(x,y+23,28,19,0x37152e);
            }else{
                double time=elapsed-focusAt;
                string cue=badge+(locked?"/locked_animation":"/unlocked_animation");
                bool transition=i==focusDay&&!dragging&&!won&&time>=0&&time<duration(cue);
                string idle=badge+(won?"/finished":locked?"/locked_idle":"/unlocked");
                pose(transition?cue:idle,transition?time:elapsed,x,y,scale);
            }
            text(to_wstring(day.day),x-32,y+(boss?0:-32),64,49,boss?25:30,locked?0xffefd4:0xffffff);
            if(won)pic("star",x+15,y-57,46,46);
            if(i==focusDay&&!dragging&&elapsed>=focusAt){
                float dy=6*float(sin(elapsed*4))-(boss?163:0);
                rt->SetTransform(D2D1::Matrix3x2F::Rotation(90,D2D1::Point2F(x,y-80+dy))*screen);
                pic("next",x-31,y-111+dy,62,62);
                rt->SetTransform(screen);
            }
        }
        worldBar(practice()?L"Lawn practice":worlds[world]);
        if(world)coinBank(903,host.wallet.balance);
        strip("counter",1118,15,225,49);pic("star",1097,6,68,65);
        text(to_wstring(wins)+L" / "+to_wstring(count)+(practice()?L" won":world==7?L" nights":L" days"),1160,14,169,50,25);
        if(world){
            float left=683-12.f*(count-1);
            box(left-20,609,24.f*(count-1)+40,38,0x070e1a,18,.76f);
            for(int i=first;i<=last;++i){
                float x=left+24*(i-first);
                float r=inside(x-12,609,24,38)?9:6;
                if(i==focusDay)disk(x,628,11,11,0xffffcc);
                auto& day=itinerary[i];
                disk(x,628,r,r,done.count(day.id)?0xffbc34:unlocked(i,pending)?0x92d62a:0x8092a3);
            }
        }
        if(zoneParent()>=0)btn(34,670,301,74,L"Endless Zone","purple",28);
        if(focusDay>first)pic("prev",414,669,82,78);
        if(focusDay<last)pic("next",870,669,82,78);
        auto& current=itinerary[focusDay];
        if(unlocked(focusDay,pending))btn(509,666,348,82,L"Play "+stageName(current.day),"green",34);
        else{
            strip("brown",509,666,348,82);
            if(current.stage<0)text(stageName(current.day)+L"  -  Preview",509,662,348,82,30,0xffedb5);
            else{
                auto& required=itinerary[pending];
                text(stageName(current.day)+L" locked",509,671,348,38,26,0xffedb5);
                wstring area=required.wi==world?L"":wstring(worlds[required.wi])+L" ";
                auto target=area+mapDay(required.wi,required.day);
                text(required.stage<0?target+L" in preview":L"Clear "+target,515,707,336,32,19);
            }
        }
        if(world)btn(1042,672,286,70,L"World stamps","purple",26);
        if(packetPage>=0)packetScreen();
    }
    void menu(){
        if(page!=Page::Worlds)backdrop();
        if(page==Page::Title){
            auto& t=tiles[images.at("opening")];
            float h=W*t.h/t.w;
            pic("opening",0,(H-h)*.30f,W,h);
            btn(582,596,202,74,L"Play","purple",35);
            btn(33,28,85,71,L"","brown");
            rt->SetTransform(D2D1::Matrix3x2F::Rotation(-38,D2D1::Point2F(77,62))*screen);
            box(72,50,10,37,0xffbc53,4);box(55,42,43,16,0xdfe2df,4);box(87,40,11,20,0x9bacc4,3);
            rt->SetTransform(screen);
            if(inside(33,28,85,71))text(L"Changelog",119,30,159,62,22);
            btn(1175,28,159,65,audio.mute?L"Muted":L"Sound","brown",23);
            btn(1175,105,159,65,L"GitHub","brown",23);
            text(L"13.6.3   \u2022   Windows",480,695,406,54,19,0xbbe5ef);
        }else if(page==Page::News){
            auto& entry=updates[news];panel(214,46,938,677);
            text(L"Changelog",276,63,815,70,40,0xffde65);text(entry.title,254,134,858,56,29);
            for(int j=0;j<3;j++){
                int y=204+j*134;
                text(entry.notes[j].heading,255,y,856,36,24,0xbbec6d);
                text(entry.notes[j].text,264,y+36,838,85,21);
            }
            if(news)btn(261,624,179,62,L"Newer","purple");
            text(to_wstring(news+1)+L" / "+to_wstring(std::size(updates)),458,624,450,62,23);
            if(news+1<std::size(updates))btn(926,624,179,62,L"Older","purple");
        }else if(page==Page::Worlds)worldScreen();
        else dayScreen();
        if(page!=Page::Title&&page!=Page::Worlds&&packetPage<0)pic("return",21,9,84,76);
    }
    void surf(float line,double sceneTime){
        // Use overlapping animated water cells to form the scalloped shoreline.
        float sway=float(sin(sceneTime*1.52)*5);
        float edge=page==Page::Chooser?OX+1024+673:1366;
        box(line+3,topY,edge-line,rh*5,0x20b8ce,0,.35f);
        for(int r=0;r<5;r++){
            float y=cy(r)+6;
            for(int c=0;line+82*c<edge-11;c++)
                pose("water/Water",sceneTime+r*.27+c*.19,line+41+82*c+sway,y,.84f,0,.55f);
        }
        pose("foam/water_foam_right",sceneTime,line-75+sway,421,.48f,0,.93f);
        if(sea!=seaTo&&seaFrom<seaTo)pose("breakers/wave_crash",seaTime,line+54,441);
        if(stage().foul){
            float foul=float(leftX+cw*stage().foul);
            box(foul-3,topY,6,rh*5,0xad1818,2,.84f);
        }else{
            pose("tide/idle",sceneTime,line,682);
            pic("shore",float(leftX+(9-highTide)*cw-24),173,48,86);
        }
    }
    void ground(double sceneTime){
        auto& s=stage();auto& w=s.world;
        // Some landscape strips carry padding or a few extra pixels. Fill their
        // exact adjoining board rectangles without scaling the actors.
        pic(w+"_LEFT",OX-278,0,278,768,1,false);
        pic(w,OX,0,1024,768,1,false);pic(w+"_RIGHT",OX+1024,0,673,768,1,false);
        if(w=="tutorial"||w=="modern"){
            if(s.lanes==1)pic("grass1",OX+216,382,779,213);
            if(s.lanes==3)pic("grass3",OX+254,283,748,322);
            if(s.lanes==5)pic("grass5",OX+230,197,791,498);
        }
        if(w=="eighties"&&(lights||previousLights)){
            double t=age-jamAt;
            auto stageLights=[&](int layer,bool outro){
                if(!layer||layer==6||(outro&&t>=1))return;
                for(string part:{"stageTop/","stageBase/"})
                    pose(part+(t<1?"transition":"animation_loop"),t<1?t:t-1,210,part=="stageTop/"?207:236,1,layer+(outro?8:0));
            };
            stageLights(previousLights,true);stageLights(lights,false);
        }
        if(w=="dark"){
            pose("flameTop/animation",sceneTime,1068,165,.76f);
            pose("flameBase/animation",sceneTime,1170,747,.84f);
        }
        if(w=="pirate"){
            pose("breaker/water_breaker_right",sceneTime,729,444);
            pose("breaker/water_breaker_left",sceneTime+.67,1245,444);
        }
        for(int r:s.planks)pic("plankShade",839,cy(r)+10,263,88,.75f);
        for(int r:s.planks)pic((r%2)?"plank2":"plank",809,cy(r)-78,370,156);
        for(auto& t:tilesOnBoard){
            float x=cx(t.c),y=cy(t.r);
            if(t.id=="cart"){
                for(int i=t.lo;i<=t.hi;i++)pic(i==t.lo?"railTOP":i==t.hi?"railBOTTOM":"railMID",x-40,cy(i)-48,80,96,1,false);
                pic("railMINING_CART",x-46,y-43+float(t.offset),92,96);
            }else if(t.id=="goldtile"){
                double pulse=goldPeriod-t.offset;
                bool active=at(t.c,t.r)&&t.hi;
                if(active&&pulse<duration("goldtile/active"))pose("goldtile/active",pulse,x,y+47);
                else pose(active?"goldtile/active_idle":t.lo?"goldtile/inactive_used":"goldtile/inactive_unused",sceneTime,x,y+47);
            }else if(world==5&&t.id!="mold"){
                string tile=t.id=="flame_spreader_trap"?"firetile":"bouldertile";
                pose(tile+"/"+tile+(t.offset>0?"_down":"_up"),0,x,y+47);
            }
            else if(t.id.starts_with("link")){
                auto p=at(t.c,t.r);
                pose(t.id+(p&&p->burst>0?"/animation3":"/animation"),sceneTime,x,y,.89f);
            }
            else if(t.id.starts_with("slider")&&t.offset>0){
                double endTime=duration(t.id+"/active_end"),hold=endTime+.25;
                auto clip=t.offset>hold?"/active_start":t.offset>endTime?"/active_idle":"/active_end";
                double start=t.offset>hold?hold+duration(t.id+clip):t.offset>endTime?hold:endTime;
                pose(t.id+clip,start-t.offset,x,y+46);
            }else if(t.id!="ice")pose(t.id+"/idle",sceneTime,x,y+46);
        }
        if(s.flowers){
            string clip=page==Page::Lost?"fail_idle":page==Page::Won?"win_idle":"idle";
            for(int i=0;i<20;i++)pose("flowers/"+clip,sceneTime+i*.13,leftX+s.flowers*cw,topY+24+i*rh/4);
        }
        if(world==10)surf(float(leftX+cw*(9-sea)),sceneTime);
        drawRifts(sceneTime);
        if(match)for(int i=0;i<matchSize;++i)if(craters[i])
            pose("crater/idle",0,cx(i%matchCols),cy(i/matchCols));
        if(match&&power.kind==PowerShovel&&power.left<=0&&col()>=0&&col()<matchCols&&row(lane()))
            box(cx(col())-41,cy(lane())-48,82,96,0xffdd44,10,.4f);
        if(match&&held>=0)box(cx(held%matchCols)-41,cy(held/matchCols)-48,82,96,0xffdd44,10,.4f);
        if(page!=Page::Chooser&&(selected!=-1||tileFocus)&&row(lane())&&col()>=0&&col()<9){
            box(cx(col())-41,topY,82,480,0xffffff,0,.2f);box(leftX,cy(lane())-48,738,96,0xffffff,0,.2f);
        }
    }
    static int previewMask(int k){return k>=84?-29:k==76?-7:k==61?1:k==11?-3:0;}
    // The intro grows around the stone. Only the following chew moves it,
    // 80 lawn units over EatTime, independent of the repeating PAM frames.
    static float graveSink(double chewTime){
        return float(80*rh/76.0*clamp(chewTime/graveEatTime,0.,1.));
    }
    static float graveSoil(float y){return y+plantBase+float(graveOffsetY*rh/76);}
    void drawFoodGlow(const Plant& p,float x,float y){
        // The loop follows the powered plant, including carts, pulls and tosses.
        if(p.foodAt<0)return;
        double t=p.age-p.foodAt,start=duration("glow/plantfood_on");
        if(t<start)pose("glow/plantfood_on",t,x,y+55);
        else pose("glow/plantfood",t-start,x,y+55);
    }
    void plantPortrait(int k){
        Plant plant{0,0,k,seeds[k].hp};
        plant.age=seeds[k].arm;
        if(k==11)plant.anim="attack1";
        if(k==13)plant.growth=2;
        auto& framing=seedPortrait[k];
        // At the chooser's 60px cell pitch the same scale applies to both axes.
        // A loose spark or the end of a throwing arm must not resize the body.
        constexpr float pitch=60;
        float size=float(framing.scale*pitch/cw);
        float x=float(267-framing.x*pitch),y=float(243+framing.y*pitch);
        pic("glow",182,156,170,170,.53f);
        if(k!=15&&k!=75)lawnShadow(seeds[k].art,x,y,size);
        lawnPose(seeds[k].art,plant.key(),elapsed,x,y,size,previewMask(k));
    }
    void lawnShadow(const LawnArt& art,float x,float y,float size=1,bool reverse=false){
        auto& tile=tiles[images.at("shadow")];
        // Unlike the PAM canvas, the loose shadow tile is already at 768p.
        float w=float(tile.w*size*art.width),h=float(tile.h*size*art.height);
        x+=float(art.shadowX*cw/64)*(reverse?-size:size);
        y+=float(art.shadowY*rh/76)*size;
        pic("shadow",x-w/2,y-h/2,w,h,.7f,false);
    }
    void actors(){
        const bool cannons=cannonMode();
        for(auto& f:fires){
            double t=age-f.born,lead=duration("fireCell/animation");
            if(age>=f.expires)pose("fireCell/animation3",age-f.expires,cx(f.c),cy(f.r));
            else if(t<lead)pose("fireCell/animation",t,cx(f.c),cy(f.r));
            else pose("fireCell/animation2",t-lead,cx(f.c),cy(f.r));
        }
        if(power.burning)pose("powerFire/animation2",powerRules[Flame].duration-power.left,viewX(power.x),viewY(power.y));
        for(auto& pit:lavaPits)pose(pit.age<duration("lava/spawn")?"lava/spawn":"lava/loop",pit.age,cx(pit.c),cy(pit.r));
        for(auto& p:plants)if(p.k==45&&p.anim=="plantfood")
            for(int i=0;i<9;++i)pose(p.time<1?"crack/mid_spawn_0":p.time>crackTime-1?"crack/mid_end_0":"crack/mid_loop_0",
                p.time,cx(i),cy(p.r));
        for(auto& e:effects)if(e.age>=0&&e.behind())pose(e.id,e.age,e.x,e.y);
        for(int r=0;r<5;r++)if(row(r)){
            float y=cy(r);
            for(auto& f:flames)if(f.r==r){
                bool edge=f.c==0||f.c==8;
                const char* base=world==9?"burnTile/animation":edge?"burnEdge/animation":"burnGround/animation";
                double lead=duration(base);
                if(world==9&&f.time<duration("burnTile/animation3"))
                    pose("burnTile/animation3",duration("burnTile/animation3")-f.time,cx(f.c),y);
                else if(f.age<lead)pose(base,f.age,cx(f.c),y);
                else pose(world==9?"burnTile/animation2":edge?"burnEdge/animation2":"burnGround/animation2",f.age-lead,cx(f.c),y);
            }
            if(world==7){
                for(auto& p:potions)if(p.r==r)
                    pose(p.speed?"pinkPotion/animation":"redPotion/animation",age+p.c,cx(p.c),y+38);
                for(auto& f:flames)if(f.r==r)pose("trapFire/idle",f.age,cx(f.c),y+45,.86f);
            }
            if(world==9||!dinos.empty()){
                for(auto& f:flames)if(f.r==r)pose(f.c%2?"rexFloor/impact":"rexFloor/impact2",f.age,cx(f.c),y+27);
                drawDinos(r,false);
            }
            for(auto& g:graves)if(g.r==r){
                if((world==10||world==11)&&g.kind>=6&&g.kind!=8)continue;
                if(g.kind==5){
                    int wear=1;while(wear<6&&g.hp<=speakerHP*speakerWear[wear-1])++wear;
                    double t=g.age;
                    string id="speakers/idle";
                    if(g.timer>0){
                        auto flash=duration("speakers/flash");id=t<flash?"speakers/flash":"speakers/blast";
                        if(t>=flash)t-=flash;
                    }else if(g.c!=6&&t<duration("speakers/drop"))id="speakers/drop";
                    else if(r%2)id="speakers/idle2";
                    pose(id,t,cx(g.c),y,.91f,wear);continue;
                }
                if((world==8||world==11)&&g.kind==8){drawCabinet(g);continue;}
                if(world==5){
                    double intro=duration("lostTent/intro");
                    int state=clamp(1+int(6*(1-g.hp/lostTentHP)),1,6);
                    pose(g.age<intro?"lostTent/intro":"lostTent/idle",g.age,cx(g.c),y+42,1,state);continue;
                }
                if(world==4){pose("iceWall/idle",age,cx(g.c),y-18,.77f,iceDamage(g.hp));continue;}
                string id=world==7?(g.kind==1?"sunStone/":g.kind==2?"leafStone/":"darkStone/"):
                    world==1?"tomb/":"grave/";
                int d=world==7?clamp(int(5*(1-g.hp/(g.kind==3?timedHP:darkGraveHP))),0,4):g.damageStage();
                auto p=at(g.c,r);
                float sink=p&&p->k==11&&!p->wizard&&p->anim=="attack1"?graveSink(p->time):0.f;
                if(sink>0)rt->PushAxisAlignedClip(D2D1::RectF(0,0,W,graveSoil(y)),D2D1_ANTIALIAS_MODE_ALIASED);
                pose(id+(d?"damage"+to_string(d):"undamaged"),world==7?age:0,cx(g.c),y+43+sink);
                if(sink>0)rt->PopAxisAlignedClip();
            }
            if(mower[r]<1400&&!cannons)pose("mower"+stage().world+(mower[r]==371?"/idle":"/attack"),
                mower[r]==371?age:(mower[r]-372)/540.,mower[r],y+36);
            // A crossing zombie's shadow must stay underneath its neighbors.
            for(auto& p:plants)if(p.r==r&&p.hp>0&&!p.wizard&&p.k!=15&&!water(p.c)){
                auto [px,py]=plantGround(p);
                lawnShadow(seeds[p.k].art,px,py+plantBase);
            }
            if(!cannons)for(auto& z:enemies)if(z.row==r&&z.x<1480&&z.delay<=0&&!z.silhouette&&
                !z.dead&&!z.arriving()&&!z.warp&&!(world==10&&z.x>=leftX+cw*(9-sea)))
                lawnShadow(z.b->art,z.x,y+zombieBase+float(z.slide),zombieSize(z),z.reverse);
            if(world==10)for(auto& p:plants)if(p.r==r&&p.hp>0&&p.k==15){
                auto [px,py]=plantGround(p);
                lawnPose(seeds[p.k].art,p.key(),p.time,px,py+plantBase);
                drawFoodGlow(p,px,py);
            }
            for(auto& p:plants)if(p.r==r&&p.hp>0&&p.k!=15){
                if(p.wizard){drawSheep(p);continue;}
                auto [x,y]=plantGround(p);
                y+=float(p.drown*19-p.parrotHeight);
                if(p.toss>0){
                    double f=p.toss/.6;
                    y-=float(4*f*(1-f)*125);
                }
                if(p.guarded)pose("protected/animation",age,x,y+48);
                int iceState=iceDamage(p.ice);
                if(p.ice>0)pose("iceBack/idle",age,x,y,.95f,iceState);
                string id=p.key();double t=p.time;
                if(p.anim.empty()&&p.idleBegan>0&&t>=p.idleBegan&&id==p.idleBase){
                    p.idleLabel(id);t-=p.idleBegan;
                }
                if(page==Page::Chooser&&p.anim.empty())t+=introTime;
                if(p.anim=="plantfood"&&p.k<28&&p.k!=3){
                    string root=seeds[p.k].id+"/";
                    for(auto suffix:{"plantfood_on","plantfoodON"}){
                        auto a=lookup(root+suffix);
                        if(a){if(t<a->duration())id=root+suffix;else t-=a->duration();break;}
                    }
                    for(auto suffix:{"plantfood_off","plantfoodOFF"}){
                        auto a=lookup(root+suffix);
                        if(a&&p.burst<a->duration()){id=root+suffix;t=a->duration()-p.burst;break;}
                    }
                }
                int armor=0;
                if((p.k==2||p.k==27)&&p.hp>seeds[p.k].hp){
                    double shield=p.k==2?wallShield:tallShield;
                    double left=p.hp-seeds[p.k].hp;
                    armor=1+int(left<shield*2/3)+int(left<shield/3);
                }
                if(p.k==42&&p.hp>seeds[42].hp)armor=1+int(p.hp<seeds[42].hp+durianArmor*2/3)+int(p.hp<seeds[42].hp+durianArmor/3);
                if(p.k==59&&p.hp>seeds[59].hp)armor=1+int(p.hp<seeds[59].hp+peaNutShield*2/3)+int(p.hp<seeds[59].hp+peaNutShield/3);
                if(t<0){id="puffshroom/idle_stage1";t=age;}
                if(p.k==76)armor=-((~p.growth)&7);
                if(p.k==61)armor=1+(p.hp<celeryWear1)+(p.hp<celeryWear2);
                if(p.k==68&&p.hp>seeds[68].hp)armor=1+(p.hp<seeds[68].hp+primalArmor*2/3)+(p.hp<seeds[68].hp+primalArmor/3);
                if(p.k>=60&&(p.anim.empty()||p.anim.starts_with("down_idle")))t=fmod(t,duration(id));
                float alpha=p.drown?float(max(0.,1-p.drown/duration("drown/animation"))):p.revived?float(min(1.,p.age/carrotFade)):1.f;
                if(p.k>=84)armor=todayArmor(p,x,y);
                if(p.k==11&&p.anim=="attack1"){
                    float soil=y+plantBase;
                    rt->PushAxisAlignedClip(D2D1::RectF(0,0,W,soil),D2D1_ANTIALIAS_MODE_ALIASED);
                    lawnPose(seeds[p.k].art,id,t,x,soil+graveSink(t),1,1,alpha);
                    rt->PopAxisAlignedClip();
                    lawnPose(seeds[p.k].art,id,t,x,soil,1,2,alpha);
                }else lawnPose(seeds[p.k].art,id,t,x,y+plantBase,1,armor,alpha);
                drawFoodGlow(p,x,y);
                if(p.k==20&&cannons&&p.cool>0){
                    float ready=float(clamp(1-p.cool/seeds[p.k].lo,0.,1.));
                    box(x-32,y+31,64,9,0x2c190c,4,.9f);
                    if(ready>0)box(x-30,y+33,60*ready,5,0xc2f739,2);
                }
                if(p.k==12&&p.burst>0){
                    double up=duration("buzzSaw/BuzzSaw_Up"),down=duration("buzzSaw/BuzzSaw_Down");
                    if(t<up)pose("buzzSaw/BuzzSaw_Up",t,x,y);
                    else if(p.burst<down)pose("buzzSaw/BuzzSaw_Down",down-p.burst,x,y);
                    else pose("buzzSaw/BuzzSaw_Idle",t-up,x,y);
                }
                if(p.k==84&&p.hp>seeds[84].hp)moonShield(p,x,y);
                if(p.lovestruck)pose("neonLove/animation",age,x,y-20);
                if(p.barrier>0)drawHolo(p);
                if(p.k==40&&p.released&&p.burst>0)pose("stingBeam/laser_beam",t,x+25,y-10);
                if(p.k==39)drawDarkMetal(p,x,y);
                if(p.frost)pose("frost/chill_stage1",p.time,x,y);
                if(p.ice>0){
                    double elapsed=age-p.frozenAt;
                    pose(p.frozenAt>=0&&elapsed<duration("iceFront/freeze_start")?"iceFront/freeze_start":"iceFront/freeze_idle",elapsed,x,y,.95f,iceState);
                }
            }
            if(world==10||world==11)drawBeachObjects(r);
            for(auto& z:enemies)if(z.row==r&&z.x<1480&&z.delay<=0){
                if(z.silhouette)continue;
                if(z.warp&&!z.dead){drawWarp(z,y);continue;}
                float lift=z.b->id=="pirate_captain_parrot"?float(z.landing):0;
                if(z.bounce>0){
                    double f=z.bounce/z.bounceSpan;
                    lift=float(4*f*(1-f)*z.bounceHeight*.64);
                }
                if(z.action=="fly"&&z.landing>0){
                    double f=min(1.,z.time/z.landing);
                    lift=float((1-f)*(z.impY+4*f*z.impHeight));
                }
                if(z.kicked>0){
                    double f=z.kicked/neonTossTime;
                    lift+=float(4*f*(1-f)*neonTossHeight*.64);
                }
                if(z.tossLeft>0){
                    double f=z.tossLeft/z.landing;
                    lift+=float(4*f*(1-f)*z.impHeight+(z.row-z.tossLane)*rh*f);
                }
                if(z.carried)lift+=float(z.impY);
                float x=float(z.x),foot=(cannons?float(flyY(z)):y)+42-lift+float(z.slide-z.lift);
                if(!z.dead&&z.action=="dance loop")foot+=float((z.danceRow-r)*rh*min(1.,z.time/duration(z.key())));
                bool inWater=world==10&&x>=leftX+cw*(9-sea)&&!lift;
                bool frozen=(z.cube>0||(z.freeze>0&&!z.buttered))&&!z.dead;
                bool carrier=z.food&&!z.dead&&!z.arriving();
                float charge=carrier&&!frozen?float((112+50*cos(age*6+z.number))/256):0;
                int iceState=z.cube>0?iceDamage(z.cube):clamp(1+int((10-z.freeze)*.6),1,6);
                if(frozen)pose("iceBehind/idle",age,x,foot-46,1.12f,iceState);
                if(z.trail!=0&&!z.dead)drawGlitter(z,false);
                if(z.stormGoal>0&&!z.dead){
                    double intro=duration(world==4?"snowFront/intro":"stormFront/intro");
                    string clip=z.time<intro?"/intro":"/loop";
                    double t=z.time-(z.time<intro?0:intro);
                    pose((world==4?"snowBack":"stormBack")+clip,t,x,foot);
                    zombiePose(z,x,foot-12,z.gear());
                    pose((world==4?"snowFront":"stormFront")+clip,t,x,foot);
                }else{
                    auto save=screen;
                    if(z.flick.off)screen=D2D1::Matrix3x2F::Rotation(float(-1120*(z.x-z.flick.x)*64/(400*cw)),D2D1::Point2F(x,foot-62))*save;
                    if(z.reverse)screen=D2D1::Matrix3x2F::Scale(-1.f,1.f,D2D1::Point2F(x,foot))*save;
                    if(z.origin==10)drawBeachEnemy(z,x,foot,inWater,charge);
                    else if(z.fromGround&&z.emerge>0){
                        rt->PushAxisAlignedClip(D2D1::RectF(x-125,foot-220,x+125,foot),D2D1_ANTIALIAS_MODE_ALIASED);
                        zombiePose(z,x,foot+float(285*z.emerge),z.gear(),1,false,charge);
                        rt->PopAxisAlignedClip();
                    }else if(cannons)pose(z.key(),z.time,x,foot,1,z.gear(),1,!z.dead&&z.flash>0,charge);
                    else zombiePose(z,x,foot,z.gear(),1,!z.dead&&z.flash>0,charge);
                    if(z.poison>0&&!z.dead)drawPoison(z,x,foot);
                    if(!z.dead&&z.action=="sheep"&&z.acted)drawWizardBolt(z);
                    if(z.reverse||z.flick.off){screen=save;rt->SetTransform(screen);}
                    if(z.hypnotized&&!z.dead){
                        float size=zombieSize(z),unit=2*lawnScale*size;
                        pose("hypno/animation",age,x+float(z.b->hypnoX)*unit*(z.reverse?-1:1),
                            foot-42+zombieBase-float(z.b->hypnoY)*unit,size);
                    }
                }
                // Both spark clips share the collectible's 450-unit canvas.
                if(charge>0&&!inWater){
                    auto arc=lookup((z.number&1)?"food/animation":"food/animation2");
                    if(arc){
                        double offset=(unsigned(z.number)*2654435761u>>8)/16777216.;
                        double t=fmod(max(0.,age)+offset,arc->duration()+.5+1.5*offset);
                        if(t<arc->duration())drawPose(*arc,t,x,foot-55*zombieSize(z),zombieSize(z),0,1,false,false);
                    }
                }
                if(z.trail!=0&&!z.dead)drawGlitter(z,true);
                if(frozen)pose("iceEnemy/idle",age,x,foot-46,1.12f,iceState);
                else if(z.chill>0&&!z.dead)disk(x,foot-4,37,9,0x55dcff,.52f);
                if(z.freeze>0&&z.buttered&&!z.dead)pic("butter",x-38,foot-142,61,40);
                if(z.stalled>0&&!z.dead)pose("stall/idle",age,x,foot,.63f);
                if(z.gas>0&&!z.dead){
                    if(z.chiliGas)pose("chiliStun/animation",z.stunAge,x,foot-79,.61f);
                    else pose("stunStars/stun_fx",z.stunAge,x,foot-(z.b->id.ends_with("_gargantuar")?92:34));
                }
                if(z.beanSunLeft>0&&!z.dead)pose("sunCarrier/animation",z.beanAge,x,foot);
            }
        }
        if(world==6||world==11)drawFutureFoes();
        if(stage().boss&&page!=Page::Chooser){
            auto& b=boss;
            float foot=float(cy(0)+rh*b.row+40);
            // Walking mechs use the lower left square of their footprint, not the clip's center.
            auto& art=b.script->art;
            float sole=foot-40+zombieBase;
            if(b.clip!="intro"&&!b.dying&&!b.ice()&&!b.concert()&&!b.shark()){
                if(art.width)lawnShadow(art,b.x,sole);
                else pic("shadow",b.x-123,foot-79,254,92,.7f);
            }
            if(b.ice()){
                // The tusks, trunk and cockpit are separate from the glacier in the mech rig.
                // Register the six spray centers to the lawn with one uniform rig scale.
                float mechX=float(b.x)+77,mechFoot=foot-23;
                float x=mechX+38,y=mechFoot-138;
                pic("shadow",x-163,mechFoot+5,326,99,.7f);
                bool cracking=b.clip=="reveal",forming=b.clip=="cover_up";
                if(cracking||forming||b.crust>0){
                    const char* wall=cracking?"glacier/animation3":forming?"glacier/animation2":"glacier/animation";
                    double t=cracking||forming?min(b.t,duration(wall)*.999):b.t;
                    pose(wall,t,x,y,1.03f,iceDamage(iceHP*b.crust/crustHP));
                }
                pose("glacierTop/animation",age,x,y-90,.95f);
                pose("glacierBottom/animation",age,x,y+131,.95f);
                auto key=!b.crust&&b.clip=="idle"?"mammoth/stun":b.rig+b.clip;
                pose(key,b.t,mechX,mechFoot,.92f,b.damageState(),1,b.flash>0);
                if((forming||cracking)&&b.t<duration("glacierFog/animation"))
                    pose("glacierFog/animation",b.t,x,y,.92f);
            }else if(b.shark())drawShark(foot);
            else if(b.rex()){
                drawRex(foot);
            }else if(b.concert()){
                bool idle=b.clip.starts_with("idle_");
                string track=idle?"band/idle_zombie_band":"band/"+b.clip;
                double time=idle?age:min(b.t,max(0.,duration(track)-dt));
                int state=b.hp<=b.rule().hp*.5?concertSets[b.phase].half:b.rule().damage;
                pose(track,time,b.x+16,426,.88f,min(5,(state+1)/2));
                pose(b.rig+b.clip,b.dying?min(b.t,max(0.,duration(b.rig+b.clip)-dt)):b.t,b.x+31,419,1.07f,0,1,b.flash>0);
                for(auto& q:rays)pose("neonSonic/animation",q.age,q.x,cy(q.row)+47);
                for(auto [c,r]:b.targets){
                    pose("soundAim/missile_lock_reticle",b.lockTime,cx(c),cy(r));
                    if(actionTime<=speakerHit)pose("speakers/drop",speakerHit-actionTime,cx(c),cy(r),.91f,1);
                }
            }else if(b.dark()){
                // The dragon's neck extends off the right side. Anchor the jaw to the hit column.
                pose(b.rig+b.clip,b.t,b.x+3.55*cw,foot,1,b.damageState(),1,b.flash>0);
            }else if(art.width)lawnPose(art,b.rig+b.clip,b.t,b.x,sole-b.lift,1,b.damageState(),1,b.flash>0);
            else pose(b.rig+b.clip,b.t,b.x,foot-b.lift,1,b.damageState(),1,b.flash>0);
            for(auto& f:fireballs){
                pose("dragonAim/missile_lock_reticle",1.3-f.time,cx(f.c),cy(f.r));
                pose("dragonBall/fall",1.3-f.time,cx(f.c),cy(f.r)-720*f.time);
            }
            if(b.clip=="die_exit"){
                // Shorter exit clips keep the final teleport flash aligned with the cut.
                double end=duration(b.rig+b.clip);
                double time=b.t*duration("bossExit/animation")/end;
                float x=float(b.effectX()),y=b.concert()?294:foot-114;
                if(time<duration("bossOrb/start"))pose("bossOrb/start",time,x,y);
                else if(time<3.5)pose("bossOrb/loop",time-duration("bossOrb/start"),x,y);
                pose("bossExit/animation",time,x,y);
            }
            if(!b.dark()&&!b.concert()&&!b.rex())for(auto [c,r]:b.targets){
                float x=cx(c),y=cy(r);
                pose(b.missileRig()+"missile_lock_reticle",b.lockTime,x,y+43);
                if(b.falling>0)pose(b.missileRig()+"missile",b.rule().hitTime-b.falling,x,y-b.rule().speed*b.falling);
            }
        }
        for(auto& ball:snowballs)ball.draw(*this);
        for(auto& h:hazards){
            if(h.type==HazardType::Fire)continue;
            bool rock=h.type==HazardType::Rock;
            float y=rock?float(cy(0)+(h.next?h.time*rockSpeed:0)):float(cy(h.r));
            float x=float(cx(h.c));
            pic("shadow",x-42,y+16,84,26,.65f);
            pose(rock?"boulder/animation":"sandbag/idle",h.time,x,y+45-float(h.height));
        }
        if(boss.clip=="air_strike_loop")
            pose("planeShadow/animation",boss.t,1330-1090*boss.clock/boss.span,cy(2)+95,1.2f,0,.66f);
        if(!dinos.empty())drawDinos(-1,true);
        for(auto& w:winds)pose("frostWind/animation",(1230-w.x)/465,w.x,cy(w.row)+39);
        for(auto& q:shots)if(q.wait<=0||q.k==5){
            if(q.k==50)continue;
            if(q.k>=84&&q.k<=90){drawTodayShot(q);continue;}
            if((q.k>=76&&q.k<=83)||q.k==37){drawBeachShot(q);continue;}
            if(q.k==-80){pose("neonSonic/animation",q.flight,q.x,q.y+47);continue;}
            if(q.k>=0&&q.k<28)drawShot(q);
            else if(q.k==72)pose(abs(q.vy)>abs(q.speed)?(q.vy>0?"grape/animation_verticle_down":"grape/animation_verticle_up"):
                                 (q.speed>0?"grape/animation_forward":"grape/animation_backward"),q.flight,q.x,q.y);
            else if(q.k>=60)drawNeonShot(q);
            else if(q.k==39)drawThrownMetal(q);
            else if(q.k==55)pose(q.boost?"starBig/animation":"starShot/animation",q.flight,q.x,q.y,q.boost?2.f:1.f);
            else if(q.k>=40)pose(q.k==40?"sting/animation":q.k==41?(q.boost?"akeeBig/animation":"akeeShot/animation"):
                            q.k==46?"puff/animation":"magShot/animation2",q.animAge,q.x,q.y,q.k==40?1.25f:1.f);
            else drawIceShot(q);
        }
        for(auto& c:clouds){
            double start=duration("reedCloud/plant"),end=cloudDuration-duration("reedCloud/die");
            // The PAM already places the cloud about 98 pixels above its strike origin.
            if(c.time<start)pose("reedCloud/plant",c.time,c.x,c.y+85);
            else if(c.time>=end)pose("reedCloud/die",c.time-end,c.x,c.y+85);
            else pose("reedCloud/idle",c.time-start,c.x,c.y+85);
        }
        for(auto& e:effects)if(e.age>=0&&!e.behind()){
            if(e.actor)lawnPose(*e.actor,e.id,e.age,e.x,e.y);
            else if(e.id.starts_with("busterDirt/")){
                // Fade the exact soil layer at its original pivot, including
                // the short idle lead before gravebuster_dirt_fade.
                double left=(e.lifetime>0?e.lifetime:duration(e.id))-e.age;
                lawnPose(seeds[11].art,"gravebuster/attack1",0,e.x,graveSoil(e.y),1,2,float(clamp(left/graveDirtFade,0.,1.)));
            }else if(e.id=="pepperSmall/animation"){
                double f=e.age/e.lifetime;
                pose(e.id,e.age,e.x+f*e.dx,e.y-4*f*(1-f)*rh*.55,.6f);
            }else if(e.id=="flickPower/animation"){
                auto save=screen;
                screen=D2D1::Matrix3x2F::Rotation(float(atan2(e.dy,e.dx)*57.29578),D2D1::Point2F(e.x,e.y))*save;
                pose(e.id,e.age,e.x,e.y);screen=save;rt->SetTransform(screen);
            }else if(e.dx||e.dy){
                // Tile the original bolt along its path without scaling its thickness by distance.
                float len=float(sqrt(e.dx*e.dx+e.dy*e.dy));
                bool tongue=e.id=="tongue/tongue_base",beam=e.id=="magBeam/idle",input=e.id=="magInput/idle";
                if(input)len*=float(clamp(min(e.age,e.lifetime-e.age)/.15,0.,1.));
                float width=tongue?252.f:beam?290.f:input?92.f:90.f;
                int n=max(1,int(round(len/width)));
                auto save=screen;
                auto pivot=D2D1::Point2F(e.x,e.y);
                screen=D2D1::Matrix3x2F::Scale(len/(n*width),1.f,pivot)*
                    D2D1::Matrix3x2F::Rotation(float(atan2(e.dy,e.dx)*57.29578),pivot)*save;
                for(int i=0;i<n;++i)pose(e.id,e.age,e.x+width*(i+.5f-n*.5f),e.y);
                if(tongue||beam||input){
                    screen=D2D1::Matrix3x2F::Rotation(float(atan2(e.dy,e.dx)*57.29578),pivot)*save;
                    if(tongue)pose("tongueJoint/tongue_base",e.age,e.x-len*.5f,e.y);
                    if(beam)pose("magEnd/idle",e.age,e.x+len*.5f,e.y);
                    if(input)pose("magCap/animation",e.age,e.x-len*.5f,e.y);
                }
                screen=save;rt->SetTransform(screen);
            }else pose(e.id,e.age,e.x,e.y);
        }
        if(cannons){
            if(comboAge>0)drawCannonCombo();
            return;
        }
        for(auto& shot:iceShots){
            float d=float(23*shot.scale);
            pic("snow"+to_string(shot.image),viewX(shot.x())-d/2,viewY(shot.y-shot.height())-d/2,d,d);
        }
        if(power.burning)pose("powerFire/animation",powerRules[Flame].duration-power.left,viewX(power.x),viewY(power.y));
        if(power.contact)for(auto& e:enemies)if(e.number==power.contact&&!e.dead){
            double x=viewX(power.x),y=viewY(power.y),dx=hitX(e)-x,dy=viewY(targetY(e))-y;
            double t=powerRules[Zap].duration-power.left;
            pose("zapPower/animation",t,x,y,.84f);
            if(hypot(dx,dy)>16){
                auto save=screen;
                screen=D2D1::Matrix3x2F::Rotation(float(atan2(dy,dx)*57.29578),D2D1::Point2F(x,y))*save;
                pose("zapPower/attack",t,x,y,float(hypot(dx,dy)/90));
                screen=save;rt->SetTransform(screen);
            }
            break;
        }
        int c=col(),r=lane();
        if(selected==-1&&(lesson!=Lesson::Banana||lessonInput(c,r)))drawBananaAim(c,r);
        if(stage().buried||(selected>=0&&selected<int(deck.size())&&deck[selected]==65)){
            for(int i=0;i<9;++i)for(int j=0;j<5;++j)if(fallen[i][j]&&openTile(i,j,65)){
                int k=fallen[i][j]-1;
                Plant ghost{i,j,k,seeds[k].hp};
                auto [px,py]=plantGround(ghost);
                lawnPose(seeds[k].art,ghost.key(),age,px,py+plantBase,1,previewMask(k),.42f);
            }
        }
        if(selected!=-1&&row(r)&&c>=0&&c<9){
            float x=cx(c),y=cy(r);
            if(canPlant(c,r)){
                int kind=deck[selected];
                Plant ghost{c,r,kind,seeds[kind].hp};
                if(kind==40)ghost.hp=stingForms[ghost.form()-1].hp;
                if(kind==3)ghost.age=seeds[kind].arm;
                if(kind==24)if(auto pod=at(c,r))ghost.growth=pod->growth+1;
                if(kind>=79&&kind<=83)drawBowlingTool(kind,x,y);
                else if(kind==56||kind==57||kind==91)pose(string(toolLink(kind))+"/animation",age,x,y,.89f,0,.66f);
                else{
                    auto [px,py]=plantGround(ghost);
                    if(kind==11)ghost.anim="attack1";
                    lawnPose(seeds[kind].art,ghost.key(),age,px,py+plantBase,1,previewMask(kind),.56f);
                }
            }else if(selected==-2)pic("spade",x-12,y-64,103,64,.89f);
            else if(selected==-3){
                auto p=at(c,r);if(!p)p=at(c,r,true);
                bool valid=p&&canFeed(*p);
                if(valid)pic("glow",x-55,y-65,110,110,.8f);
                pic("leafBtn",x-6,y-74,61,64,valid?1.f:.43f);
            }
        }
        for(auto& d:drops)if(d.bomb){
            pose("bombBeam/animation",age,d.x,d.end);
            pose("bombSun/animation",age,d.x,d.y);
        }else if(d.value){
            double fade=d.claimant?duration("drop/transition_red"):0;
            string_view key=!d.claimant?"drop/animation":d.pullTime<fade?"drop/transition_red":"drop/red";
            double t=!d.claimant?d.life:d.pullTime<fade?d.pullTime:d.pullTime-fade;
            lawnPose({50,50},key,t,d.x,d.y,float(d.sunRule().scale),0,float(min(1.,(sunLifetime-d.age)/sunFade)));
        }else{
            double left=leafLifetime-d.age;
            double pulse=1.-sin(12.566370614*max(0.,leafBlink-left));
            lawnPose({112.5,112.5},"food/idle",d.life,d.x,d.y,leafZoom,0,float(min({1.,pulse,left/leafFade})));
            if(lesson==Lesson::Pickup)pic("prev",d.x+54+6*sin(6*age),d.y-24,52,48);
        }
    }
    void drawCannonCombo(){
        // Match the four 13.6.3 combo brackets without consuming the wave RNG.
        static constexpr unsigned tint[]={0xdcffdc,0xdcdcff,0xfff0dc,0xffc8c8};
        static constexpr const wchar_t* cheers[][3]={
            {L"Cool!",L"Not Bad!",L"Alright!"},{L"Twiddydinkies!",L"Sweet!",L"Crazy!"},
            {L"AWESOME!",L"I'M CRAZY FOR COMBOS!",L"WOOOOOOOOOOOOO!"},
            {L"M-M-M-MONSTER TACO!",L"ARGLEBARGLE!",L"TOASTY!"}};
        static_assert(std::size(cheers)==std::size(cannonBonuses));
        float x=clamp(float(comboX),390.f,1090.f);
        float y=clamp(float(comboY-40-32*(1.5-comboAge)),231.f,640.f);
        int tier=-1;
        for(auto& bonus:cannonBonuses)if(comboKills>=bonus.kills)++tier;
        wstring points=L"+"+to_wstring(comboPoints);
        if(tier>=0){
            text(cheers[tier][cannonScore%3],x-183,y-34,366,40,23,tint[tier]);
            points+=L"  (\u00d7"+to_wstring(cannonBonuses[tier].multiplier)+L")";
        }
        text(points,x-152,y,304,42,tier<0?26:31,tier<0?0xffec7e:tint[tier]);
    }
    void packetCost(int k,float x,float y,bool chosen,bool enough=true){
        bool premium=packetArt.at("seed"+seeds[k].id).premium;
        const char* tab=chosen?"chosenPrice":premium?"premiumPrice":"price";
        pic(tab,x+64,y+33,50.5f,!chosen&&premium?36.f:35.5f);
        text(to_wstring(int(cost(k))),x+24,y+18,88,50,18,enough?0xffffff:0xff0000,true,false,true);
    }
    float packetX()const{return stage().belt?(127-packetWidth())*.5f:16.f;}
    int packetAt()const{
        if(stage().belt&&my>=beltBottom)return -1;
        for(int j=0;j<int(deck.size());++j)
            if(inside(packetX(),packetY(j),packetWidth(),packetStep()))return j;
        return -1;
    }
    void seedBank(){
        bool belt=stage().belt;
        float h=packetStep(),w=packetWidth();
        if(belt){
            rt->PushAxisAlignedClip(D2D1::RectF(0,79,145,beltBottom),D2D1_ANTIALIAS_MODE_ALIASED);
            for(int n=0;n<36;++n)pic("belt",0,77+18*n-float(beltOffset),127,18);
            pic("beltSide",126,74,13,768);
            pic("beltTop",0,79,127,10);
        }
        int hover=packetAt();
        for(int j=0;j<int(deck.size());++j){
            int k=deck[j];float y=packetY(j),x=packetX();
            bool hot=hover==j,chosen=selected==j;
            bool enough=belt||sun>=cost(k);
            auto save=screen;
            float s=h/75;
            rt->SetTransform(D2D1::Matrix3x2F::Scale(s,s)*D2D1::Matrix3x2F::Translation(x,y)*save);
            packetFace(*this,"seed"+seeds[k].id,0,0,1,chosen);
            if(belt&&boostedPacket(k))pic("leafOn",84,39,32,32);
            if(!enough)pic("recharging",1,1,115,71.5f,.5f);
            if(!belt&&cooldown[j]>0){
                float part=float(min(1.,cooldown[j]/max(.01,stage().mult*seeds[k].recharge)));
                rt->PushAxisAlignedClip(D2D1::RectF(0,0,119,1+71.5f*part),D2D1_ANTIALIAS_MODE_ALIASED);
                pic("recharging",1,1,115,71.5f,.62f);
                rt->PopAxisAlignedClip();
            }
            if(!belt){
                if(match){
                    box(66,49,51,24,0xfff6d9,5);
                    text(to_wstring(int(cost(k))),66,48,51,25,17,enough?0x2b1a0a:0xae1e1d,false);
                }else packetCost(k,0,0,chosen,enough);
            }
            box(2,2,18,19,0x142a31,4,.85f);text(to_wstring(j+1),2,1,18,20,14);
            if(chosen||hot)pic("selection",-2,-3,123.5f,78.5f,chosen?1:.73f);
            rt->SetTransform(save);
        }
        if(belt)rt->PopAxisAlignedClip();
        if(hover>=0){
            float y=min(beltBottom-50,packetY(hover)+(h-50)/2),x=belt?144.f:packetX()+w+9;
            strip("bank",x,y,214,50);text(names[deck[hover]],x+1,y,212,50,23);
        }
    }
    void drawFoodBank(){
        // The atlas stores five sockets. Remove whole 24px sections before the end cap.
        auto bank=texture(images.at("leafBank"));
        float cut=float(foodPixels()-23);
        rt->SetTransform(D2D1::Matrix3x2F::Scale(foodScale,foodScale,D2D1::Point2F(0,768))*screen);
        rt->DrawBitmap(bank,D2D1::RectF(0,680,cut,768),1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,D2D1::RectF(0,0,cut,88));
        rt->DrawBitmap(bank,D2D1::RectF(cut,680,cut+23,768),1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,D2D1::RectF(183,0,206,88));
        for(int i=0;i<food;++i){
            if(any_of(collecting.begin(),collecting.end(),[i](auto& f){return f.slot==i;}))
                pic("leafFilling",72+i*24,710,30,30);
            else pic("leafOn",75+i*24,712,25,25);
        }
        if(!collecting.empty()){
            double t=1-abs(1-2*(age-collecting.back().start));
            pic("leafCollect",1,681,80,80,float(t*(2-t)));
        }
        if(selected==-3)pic("leafDown",12,692,61,64);
        else pic("leafBtn",17,697,53,56,food&&!planning?1.f:.6f);
        rt->SetTransform(screen);
        for(auto& f:collecting){
            double left=clamp(1-(age-f.start),0.,1.);
            lawnPose({112.5,112.5},"food/idle",f.phase+age-f.start,foodX+(f.x-foodX)*left*left,foodY+(f.y-foodY)*left*left,
                 fieldZoom*float(.7+(leafZoom-.7)*left),0,float(min(1.,left*4)));
        }
        box(5,728,27,28,0x0a1d26,6,.84f);
        text(L"E",5,728,27,28,19);
    }
    // NPC_Common's text area is fixed. Fit long lines once when the speaker
    // changes, keeping the continue prompt clear even with the wide Pico font.
    ComPtr<IDWriteTextLayout> lineLayout;
    wstring lastLine;
    bool lastPenny=false;
    IDWriteTextLayout* speechLayout(const wchar_t* words,bool penny){
        if(lineLayout&&lastPenny==penny&&lastLine==words)return lineLayout.Get();
        lastLine=words;lastPenny=penny;
        ComPtr<IDWriteTextFormat> fmt;
        float px=penny?24.f:30.f;
        check(dw->CreateTextFormat(!garden?L"Segoe UI":penny?L"Pico12":L"BrianneTod",garden.Get(),
            DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,px,L"en-us",&fmt));
        fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        check(dw->CreateTextLayout(words,UINT(lastLine.size()),fmt.Get(),331,179,lineLayout.ReleaseAndGetAddressOf()));
        DWRITE_TEXT_METRICS m{};
        for(;;){
            check(lineLayout->GetMetrics(&m));
            if((m.height<=156&&m.width<=331)||px<=14)break;
            check(lineLayout->SetFontSize(--px,{0,UINT(lastLine.size())}));
        }
        return lineLayout.Get();
    }
    void drawStory(){
        bool penny=story->speaker==1,zomboss=story->speaker==2;
        box(0,0,1366,768,0x080f1b,0,.24f);
        if(zomboss){
            frame("paper",189,27,988,210,43);
            text(story->words,262,42,673,136,32,0x352643,false);
            text(L"Click to continue",304,174,571,40,18,0x6b604f,false);
        }else{
            // 13.6.3 NPC speech bounds in the 768-high viewport.
            float bx=penny?W-236-359:236;
            if(penny)rt->SetTransform(D2D1::Matrix3x2F::Scale(-1.f,1.f,D2D1::Point2F(bx+179.5f,180))*screen);
            pic("narrBubble",bx,180,359,234);rt->SetTransform(screen);
            brush->SetColor(D2D1::ColorF(0x2b231a));
            rt->DrawTextLayout({bx+16,180},speechLayout(story->words,penny),brush.Get());
            text(L"Click to continue",bx,351,359,34,18,0x392f24,false);
        }
        for(int i=0;i<3;++i){
            int bit=1<<i;
            if(!((speakersMask|leaving)&bit))continue;
            string actor=actorRig[i];
            string action=actor+((leaving&bit)?"leave":"enter");
            double time=actorAge[i];
            if(time>=duration(action)){
                if(leaving&bit)continue;
                time-=duration(action);
                action=actor+"idle";
                if(i==story->speaker&&i!=2){
                    string_view voice=story->voice;
                    action=actor+(voice.ends_with("Short")||voice.ends_with("_01")?"smalltalk":
                                  voice.ends_with("Med")?"mediumtalk":
                                  voice.ends_with("_02")||voice.ends_with("Shout")?"crazyblahblah":"blahblah");
                    time=max(0.,lineAge);
                    if(time>=duration(action)){time-=duration(action);action=actor+"idle";}
                }
            }
            if(i==2)pose(action,time,1060,239);
            else pose(action,time,i?W:0,H);
        }
        if(page==Page::Play)pic("pause",1284,8,72,72);
        bool next=lesson==Lesson::Next;
        btn(assistStep==AssistStep::PowerIntro?623:1083,686,255,66,next?L"Continue":lesson==Lesson::Intro||inLesson()?L"Skip lesson":L"Skip",next?"green":"brown",25);
    }
    static constexpr int powerX=932;
    void drawPowers(){
        int hint=power.kind;
        bool free=stage().unlimitedPowers;
        pic("powerTray",920,676,308,92);
        for(int i=0;i<3;++i){
            int x=powerX+96*i,k=trayPower(i);
            if(power.kind<0&&inside(x,678,84,84))hint=k;
            if(power.kind==k)pic("glow",x-20,652,124,124);
            bool poor=!free&&power.left<=0&&host.wallet.balance<powerRules[k].cost;
            string key=match&&k==Zap?"matchZap":"power"+to_string(k);
            pic(key+(power.kind==k?"_DOWN":""),x,678,84,84,age<0||poor||(match&&slideTime>0)?.65f:1.f);
            if(!free){
                pic("powerPrice",x+12,739,60,26);
                text(to_wstring(powerRules[k].cost),x+12,737,60,28,18,poor?0xb21c16:0x352615,false);
            }
        }
        if(age<0||story||(!free&&(hint<0||denied>0)))return;
        const wchar_t* hints[]={L"Hold and aim at zombies to throw snowballs.",
            L"Swipe to toss. Swipe right again in midair to fling them away.",
            L"Hold and drag over zombies to zap them.",L"Drag across the ice to leave a trail of fire.",
            L"Refill the lawn with a new mix of plants.",L"Pick a plant to remove or a crater to fill."};
        if(free){
            box(226,690,682,62,0x081827,16,.83f);
            text(hint<0?L"Free power-ups! Choose one to try it.":hints[hint],232,692,670,53,hint==Flick?20:23,0xffedaa);
        }else if(!power.left){
            box(357,101,660,79,0x081827,16,.9f);
            text(wstring(powerNames[hint])+L"   "+to_wstring(powerRules[hint].cost)+L" coins"+
                (power.kind<0?L"":L"   Esc to cancel"),361,103,652,35,24,0xffdf70);
            text(hints[hint],361,137,652,36,21);
        }
        if(power.left>0&&power.kind<PowerShuffle){
            auto& rule=powerRules[power.kind];auto c=rule.color;
            if(!free)box(391,105,584,14,0x081827,7,.83f);
            box(free?246:395,free?743:109,float((free?640:576)*power.left/rule.duration),6,(c[0]<<16)|(c[1]<<8)|c[2],3);
        }
    }
    void drawOffer(){
        if(offerLeaf()){
            float x=float(foodWidth());
            pic("leafPlus",x,701,46,46);
            if(foodOffer){
                pic("leafBuy",x-40,554,125,146);
                text(inAssist()?L"Free":to_wstring(leafPrice),x-5,646,77,35,22,0x382915,false);
            }
        }
        if(denied>0){
            box(433,106,500,50,0x081827,16,.9f);
            text(L"Check your coin balance and Assist settings.",433,106,500,50,20,0xffedaa);
        }
    }
    void drawAssist(){
        coinBank(bankX,visibleCoins());
        if(assistStep==AssistStep::PowerIntro)drawPowers();
        else drawFoodBank();
        if(story){drawStory();return;}
        pic("pause",1284,8,72,72);
        bool thanks=assistStep==AssistStep::Thanks;
        btn(1083,686,255,66,thanks?L"Continue":L"Skip lesson",thanks?"green":"brown",25);
        if(assistStep==AssistStep::FreeLeaf||thanks){
            box(290,692,730,61,0x081827,16,.86f);
            text(assistAdvice[thanks],290,692,730,61,26,0xffdf70);
            drawOffer();
            if(!thanks)pic("prev",foodWidth()+(foodOffer?87:44)+6*sin(6*age),foodOffer?578:697,62,56);
        }
    }
    void drawExercise(){
        text(battleName(),370,8,626,46,28);
        pic("pause",1284,8,72,72);
        if(page!=Page::Play)return;
        btn(1083,686,255,66,L"Skip lesson","brown",25);
        if(phase==Phase::Arrival)return;
        auto arrow=[&](int c,int r){
            pic("prev",1195+(cx(c)-1195)*fieldZoom+58+7*sin(6*age),672+(cy(r)-672)*fieldZoom-28,62,56);
        };
        bool praise=phase==Phase::Praise;
        const wchar_t* message=nullptr;
        if(lesson==Lesson::Cannon){
            if(auto p=at(1,2);p&&p->cool<=0){arrow(1,2);message=cannonAdvice[0];}
        }else if(lesson==Lesson::Cart){
            if(!praise)arrow(2,3);
            message=cartAdvice[praise];
        }else if(lesson==Lesson::Tile){
            drawFoodBank();
            if(food&&!praise){
                if(selected==-3)arrow(1,2);
                else pic("prev",foodWidth()+8+6*sin(6*age),697,62,56);
            }
            if(phase!=Phase::Volley)message=tileAdvice[praise?2:phase==Phase::Target?1:0];
        }else if(lesson==Lesson::Grass){
            strip("bank",4,10,159,47);pic("sun",9,0,67,69);
            text(to_wstring(sun),67,5,97,56,31);
            if(!praise&&sun>=magPrice)arrow(1,2);
            message=grassAdvice[praise];
        }else if(lesson==Lesson::Banana){
            if(praise)message=bananaAdvice[2];
            else if(auto p=at(1,2);p&&p->anim!="special"&&p->cool<=0){
                bool armed=p->anim=="ready_idle";
                message=bananaAdvice[armed];
                if(!armed)arrow(1,2);
                else for(auto& e:enemies)if(!e.dead)arrow(int((e.x-leftX)/cw),e.row);
            }
        }
        if(message){
            box(238,686,820,65,0x081827,16,.88f);
            text(message,249,686,798,65,26,0xffdf70);
        }
    }
    void boardMessage(const wchar_t* words,float scale,bool ready=false){
        float y=ready?280*1.28f:H/2;
        rt->SetTransform(D2D1::Matrix3x2F::Scale(scale,scale,D2D1::Point2F(W/2,y))*screen);
        text(words,0,y-72,W,144,34,0xff0000,true,true);
        rt->SetTransform(screen);
    }
    void countdown(){
        int step=age< -1.32-1e-9?0:age<-.82-1e-9?1:2;
        auto words=cannonMode()?cannonStart[step]:match&&step==2?L"SWAP!":readyAdvice[step];
        float scale=step==2?1.3f:.8f+.4f*float(age+(step?1.32:1.82));
        boardMessage(words,scale,true);
    }
    static constexpr float bankX=1015;
    void coinBank(float x,int balance){
        box(x+24,20,153,37,0x080b13,18,.89f);
        pic("coinBank",x,9,61,59);
        text(to_wstring(balance),x+54,16,118,44,balance>=10000000?16:19,0xffffff);
    }
    Coin* hoverCoin(){
        for(auto i=coins.rbegin();i!=coins.rend();++i)
            if(i->flight<0&&!i->bonus&&hypot(fieldX(mx)-i->x,fieldY(my)-i->top())<=coinRules[i->kind-1].radius*cw/64)
                return &*i;
        return nullptr;
    }
    void drawCoins(){
        for(auto& c:coins){
            if(c.age<0)continue;
            auto rule=coinRules[c.kind-1];
            float x=1195+(c.x-1195)*fieldZoom,y=672+(c.top()-672)*fieldZoom;
            float alpha=1;
            if(c.flight>=0){
                double t=min(1.,c.flight/c.duration()),u=t*(2-t);
                x+=(bankX+30-x)*u;y+=(38-y)*u;
                alpha=float(min(1.,(c.duration()-c.flight)/.25));
                alpha*=alpha*(3-2*alpha);
            }else if(!c.bonus)alpha=float(min(1.,(rule.life-c.age)/rule.fade));
            pose(c.kind==1?"silverCoin/animation":"goldCoin/animation",c.age,x,y,rule.scale*fieldZoom,0,alpha);
        }
    }
    void hud(){
        auto& s=stage();
        if(inAssist()){drawAssist();return;}
        if(story){drawStory();return;}
        if(inLesson()){drawExercise();return;}
        if(showPowers())drawPowers();
        if(lesson!=Lesson::Off){
            pic("pause",1284,8,72,72);
            text(L"Ancient Egypt - Day 1",367,15,632,54,31);
            drawFoodBank();
            if(page!=Page::Play)return;
            if(lesson==Lesson::Feed&&selected==-3)
                pic("prev",1195+(cx(2)-1195)*fieldZoom+58+7*sin(6*age),672+(cy(2)-672)*fieldZoom-28,62,56);
            btn(1083,686,255,66,L"Skip lesson","brown",25);
            if(lesson==Lesson::Feed||lesson==Lesson::Pickup){
                box(235,680,826,81,0x081827,18,.88f);
                if(lesson==Lesson::Feed){
                    text(feedHint,237,682,820,42,27,0xffdf70);
                    text(L"Or press E and click the Peashooter.",237,720,820,34,21);
                }else text(pickupHint,237,682,820,76,25,0xffdf70);
            }
            return;
        }
        if(cannonMode()){
            strip("bank",12,9,228,48);
            text(L"Score  "+to_wstring(cannonScore),12,8,228,48,29,cannonScore>=cannonGoal?0xacff71:0xfff9d5);
            text(L"Target  "+to_wstring(cannonGoal),12,56,228,38,23,0xffdf70);
        }else if(!s.belt){
            strip("bank",4,10,159,47);pic("sun",9,0,67,69);
            text(to_wstring(sun),67,5,97,56,31);
        }
        if(!cannonMode()&&(!s.corral||!deck.empty()))seedBank();
        for(auto& f:bankSuns){
            double t=clamp((age-f.start)/bankFlight,0.,1.),left=(1-t)*(1-t);
            lawnPose({50,50},"drop/animation",age,42+(f.x-42)*left,34+(f.y-34)*left,
                     float(.53+(f.scale-.53)*left),0,float(min(1.,(1-t)*5)));
        }
        if(planning)btn(537,13,292,76,L"Start Onslaught","green",28);
        else{
        text(battleName(),370,8,626,46,28);
        if(s.boss){
            int phases=int(boss.script->phases.size());
            float part=boss.dying?0:float((phases-1-boss.phase+(boss.hp>0?boss.hp/boss.rule().hp:1))/phases);
            pic("bossMeter",526,57,313,33);
            if(part>0)pic("bossFill",535,65,288*part,17,1,false);
            for(int i=1;i<phases;i++)pic("bossNotch",533+i*288.f/phases,65,5,17);
            pic("bossHead",804,46,47,53);
        }else if(match){
            strip("bank",550,58,266,42);
            text(to_wstring(matches)+L" / "+to_wstring(match->goal)+L" matches",550,58,266,42,24);
        }else{
            constexpr float scale=1.28f,right=546+273-5*scale,span=273-10*scale;
            float filled=span*wavePercent/100;
            pic("bar",546,62,273,33);
            if(filled>0)strip("fill",right-filled,69,filled,17);
            int marker=0;
            rt->PushAxisAlignedClip(D2D1::RectF(546,62-15*scale,819,62+25*scale),D2D1_ANTIALIAS_MODE_ALIASED);
            for(int j=0;marker<s.markers&&j<int(s.waves.size());j++)if(s.waves[j].flag){
                float x=right-int(span/s.markers)*(++marker);
                float t=j>=wave?0.f:j+1<wave?1.f:float(min(1.,waveAge/.3));
                float y=62+scale*(5-12*t*(2-t));
                pic("pole",x+2*scale,y,29,38);pic("flag",x+4*scale,y,27,22);
            }
            rt->PopAxisAlignedClip();
            // One third of the 22 px fill cap sits beneath the head.
            float head=right-max(0.f,filled-14)-7;
            pic("head",head-21,62-4*scale,42,45);
        }
        }
        if(world)coinBank(bankX,visibleCoins());
        if(!world&&!embedded&&page==Page::Play)btn(996,14,198,58,L"Skip tutorial","brown",23);
        pic(fast?"quick":"speed",1205,8,72,72);
        pic("pause",1284,8,72,72);
        if(cannonMode()){
            text(L"F",1195,51,26,28,19);
            if(age<0&&age>=-1.82-1e-9)countdown();
            if(cannonPraise&&age>=.5&&age<5.5){
                box(286,697,794,53,0x081827,16,.84f);
                text(cannonAdvice[1],286,697,794,53,26,0xffdf70);
            }
            return;
        }
        if(match){
            if(age<0)countdown();
            else if(denied>0)drawOffer();
            else if(matches<4&&power.kind<0){
                box(139,698,761,52,0x081827,16,.83f);
                text(L"Swap neighbors to match 3. Spend sun on plant upgrades.",139,698,761,52,23,0xffedaa);
            }
            return;
        }
        if(world||food)drawFoodBank();
        if(selected==-2)pic("glow",1214,618,152,150);
        pic(selected==-2?"shovelDown":"shovel",1255,664,96,96);
        text(L"Q",1255,726,26,28,19);
        text(L"F",1195,51,26,28,19);
        bool compact=showPowers()&&!s.unlimitedPowers;
        if(compact)rt->SetTransform(D2D1::Matrix3x2F::Scale(.74f,.74f,D2D1::Point2F(176,724))*screen);
        drawGoals();
        if(compact)rt->SetTransform(screen);
        if(page!=Page::Play)return;
        drawOffer();
        if(age>=0&&age<bananaNotice){
            box(403,104,560,54,0x081827,16,.88f);
            text(bananaAdvice[3],403,104,560,54,25,0xffdf70);
        }
        if(age<0)countdown();
        else if(notice>=0&&noticeAge<(notice==1?1.8:7.5))
            boardMessage(waveAdvice[notice],1+2.5f*float(max(0.,1-2*noticeAge)));
    }
    void drawGoals(){
        auto& s=stage();
        if(s.buried&&age>=0&&age<8)text(L"Use Intensive Carrot to revive a faded plant.",215,692,935,63,28);
        auto protectedPlant=find_if(s.init.begin(),s.init.end(),[](auto& p){return p.guarded;});
        if(protectedPlant!=s.init.end()){
            auto total=count_if(protectedPlant,s.init.end(),[](auto& p){return p.guarded;});
            box(448,700,470,48,0x081827,16,.84f);
            text(wstring(L"Protect ")+names[protectedPlant->k]+L"  \u00d7 "+to_wstring(total),448,700,470,48,25,0xffdf70);
        }
        if(s.sunGoal&&!s.killCount&&!s.flowers&&s.plantLimit<0){
            box(479,700,408,48,0x081827,16,.84f);
            text(L"Produce "+to_wstring(min(sunProduced,s.sunGoal))+L" / "+to_wstring(s.sunGoal)+L" sun",479,700,408,48,23,sunProduced>=s.sunGoal?0xacff71:0xffdf70);
        }
        if(s.killCount){
            float x=(s.sunGoal||s.sunLimit>=0||s.flowers)?319.f:478.f;
            int kills=killProgress();
            box(x,700,410,48,0x081827,16,.84f);
            text(L"Defeat "+to_wstring(kills)+L" / "+to_wstring(s.killCount)+L" zombies in "+
                to_wstring(s.killSeconds)+L" sec",x,700,410,48,23,kills==s.killCount?0xacff71:0xffffff);
            if(s.flowers){
                box(739,700,322,48,0x081827,16,.84f);
                text(L"Protect the flowers!",739,700,322,48,23,0xffdf70);
            }
            if(s.sunLimit>=0){
                box(739,700,322,48,0x081827,16,.84f);
                text(L"Sun spent  "+to_wstring(sunSpent)+L" / "+to_wstring(s.sunLimit),739,700,322,48,23,0xffdf70);
            }
            if(s.sunGoal){
                box(739,700,308,48,0x081827,16,.84f);
                text(L"Produce "+to_wstring(min(sunProduced,s.sunGoal))+L" / "+to_wstring(s.sunGoal)+
                    L" sun",739,700,308,48,23,sunProduced>=s.sunGoal?0xacff71:0xffdf70);
            }
        }
        if(page!=Page::Play)return;
        bool mold=any_of(s.terrain.begin(),s.terrain.end(),[](auto& tile){return tile.id=="mold";});
        if(planning)text(L"Last Stand   \u00b7   Set up your defenses. The shovel refunds all sun.",210,696,976,55,25);
        else if(world==0&&age>=0&&age<10)text(tips[s.day-1],260,697,875,55,23);
        else if(corralWaiting)text(L"Plant on an empty minecart to start the next wave",320,694,850,60,25);
        else if(s.corral&&!wave&&plants.empty()&&age>=0){
            text(corralAdvice[s.corralPrompt],405,694,728,60,25);
            if(s.corralTutorial&&!done.contains(s.id)&&selected>=0)
                for(auto& t:tilesOnBoard)if(t.id=="cart"&&t.lo==0&&t.hi==4){
                    pic("prev",1195+(cx(t.c)-1195)*fieldZoom+58+7*sin(6*age),672+(cy(t.r)-672)*fieldZoom-28,62,56);
                    break;
                }
        }
        else if(s.bomb.zombieDamage&&age<9)
            text(L"Tap falling sun to detonate it. Wait for it to land to collect it.",262,694,928,60,24);
        else if(s.foul&&age>=0&&age<9)text(L"Roll a bulb from behind the red line!",405,694,728,60,25);
        else if(!s.killCount&&(s.sunLimit>=0||s.lossLimit>=0||s.flowers||s.plantLimit>=0)){
            wstring goal;
            if(s.sunLimit>=0)goal=L"Sun spent  "+to_wstring(sunSpent)+L" / "+to_wstring(s.sunLimit);
            if(s.sunGoal)goal=L"Produce "+to_wstring(sunProduced)+L" / "+to_wstring(s.sunGoal)+L" sun";
            if(s.plantLimit>=0)goal+=L"   Plants  "+to_wstring(plantCount())+L" / "+to_wstring(s.plantLimit);
            if(s.lossLimit>=0)goal+=L"    Plants lost  "+to_wstring(plantsLost)+L" / "+to_wstring(s.lossLimit);
            if(s.flowers)goal+=L"    Protect the flowers!";
            if(mold)goal+=L"    Avoid the mold!";
            box(368,700,704,48,0x081827,16,.84f);
            text(goal,368,700,704,48,25,0xffdf70);
        }else if(mold&&age>=0&&age<8)
            text(L"You can't plant on the mold!",405,694,728,60,25);
        else if(world==2&&s.saveMowers&&age>=0&&age<10)
            text(L"Stop the zombies without lawn mowers!",405,694,728,60,25);
        else if(world==3&&s.init.empty()&&age>=0&&age<10)
            text(s.saveMowers?L"No mowers! Stack Pea Pods on the carts.":L"Click the track to move a cart.",405,694,728,60,25);
    }
    wstring prizeTitle()const{
        if(!firstClear&&!showingPrize)return L"";
        auto& id=stage().reward;
        if(id.starts_with("dangerroom_"))return L"Danger Room Key";
        if(auto title=adventurePrizeNames.find(id);title!=adventurePrizeNames.end())return title->second;
        for(size_t i=0;i<std::size(seeds);i++)if(seeds[i].id==id)return names[i];
        static const map<string,wstring> labels={
            {"pinata_modern",L"Modern Day Pi\u00f1ata"},{"note_modern",L"A note from the zombies"},
            {"taco",L"Taco"},{"powerupgadget",L"Power Up"},{"note_pirate",L"A note from the zombies"},
            {"mapgadget",L"World Map"},
            {"pinata_egypt",L"Ancient Egypt Pi\u00f1ata"},{"pinata_pirate",L"Pirate Seas Pi\u00f1ata"},
            {"upgrade_pf_slots_lvl1",L"Plant Food slot"},{"upgrade_sunshovel_lvl1",L"Shovel Bonus (+25%)"},
            {"upgrade_starting_sun_lvl1",L"+25 starting sun"},
            {"upgrade_pf_refresh",L"Plant Food refresh"},{"upgrade_wallnut_firstaid",L"Wall-nut First Aid"},
            {"upgrade_7_slots",L"Seventh seed slot"},
            {"cherry_bomb",L"Cherry Bomb"},{"spikerock",L"Spikerock"},
            {"upgrade_sunshovel_lvl2",L"Shovel Boost (+25%)"},{"springbean",L"Spring Bean"},{"splitpea",L"Split Pea"},
            {"pinata_beach",L"Big Wave Beach Pi\u00f1ata"},{"note_beach",L"A note from the zombies"},
            {"pinata_dino",L"Jurassic Marsh Pi\u00f1ata"},{"note_dino",L"A note from the zombies"},
            {"pinata_eighties",L"Neon Mixtape Tour Pi\u00f1ata"},
            {"pinata_dark",L"Dark Ages Pi\u00f1ata"},{"note_dark",L"A note from the zombies"},
            {"pinata_future",L"Far Future Pi\u00f1ata"},{"note_future",L"A note from the zombies"},
            {"upgrade_manual_mowers_1",L"Manual Lawn Mowers"},
            {"pinata_lostcity",L"Lost City Pi\u00f1ata"},{"note_lostcity",L"A note from the zombies"},
            {"note_iceage",L"A note from the zombies"},
            {"pinata_iceage",L"Frostbite Caves Pi\u00f1ata"},{"hotpotato",L"Hot Potato"},{"redstinger",L"Red Stinger"},{"laser_bean",L"Laser Bean"},
            {"pinata_cowboy",L"Wild West Pi\u00f1ata"},
            {"chilibean",L"Chili Bean"},{"peapod",L"Pea Pod"},{"note_cowboy",L"A note from the zombies"},
            {"phatbeet",L"Phat Beet"},{"moonflower",L"Moonflower"}};
        auto it=labels.find(id);
        return it==labels.end()?L"":it->second;
    }
    bool hasNextDay()const{
        return !inZone&&level+1<std::size(stages)&&stages[level+1].wi==stage().wi&&stages[level+1].day==stage().day+1&&unlocked(stageDay[level+1]);
    }
    bool advanceDay()const{
        if(!hasNextDay())return false;
        auto& s=stage();
        if(!s.forceNext.empty())return stages[level+1].id==s.forceNext;
        if(firstClear?s.firstMap:s.replayMap)return false;
        return firstClear;
    }
    bool nextWorld()const{
        return page==Page::Won&&firstClear&&stage().boss&&stage().wi<worldCount&&unlocked(lastStop()+1);
    }
    bool alternativeExit()const{return page!=Page::Won||advanceDay()||nextWorld();}
#include "modern_rewards_ui.h"
    void overlay(){
        if(inZone&&page!=Page::Paused){zoneEnd();return;}
        if(page==Page::Won&&showingPrize){prizeScreen();return;}
        bool won=page==Page::Won,paused=page==Page::Paused;
        box(0,0,W,H,0x080d19,0,won?.65f:.56f);
        wstring day=battleName();
        if(cannonMode())day+=(paused?L"\nScore  ":L"   \u00b7   Score  ")+to_wstring(cannonScore)+L" / "+to_wstring(cannonGoal);
        if(won){
            spin("rays",683,245,665,float(elapsed*11),.53f);
            spin("rays",683,245,490,float(-elapsed*7),.34f);
            text(L"Level complete!",283,24,800,100,65,0xffdc5d);
            text(day,331,113,704,47,28);
            drawAward(683,235+float(sin(elapsed*2.4)*4),1);
            text(prizeTitle(),344,310,678,58,35,0xffedab);
        }else{
            panel(385,131,596,491);topper(!paused);
            if(!paused&&cannonMode()){
                text(L"PENNY IS\nNOT IMPRESSED\nWITH YOUR SCORE!",432,171,502,154,34,0xffde80);
                text(L"Score  "+to_wstring(cannonScore)+L" / "+to_wstring(cannonGoal),432,321,502,50,29);
            }else text(paused?L"Paused":L"The zombies won!",432,182,502,73,44,0xffde80);
            if(paused){
                frame("paper",452,267,462,90,28);
                text(day,461,269,444,83,cannonMode()?25:31,0x473127,false);
            }else if(!cannonMode())pic("brain",565,241,236,142);
        }
        btn(479,381,408,84,paused?L"Resume":won?L"Continue":L"Try again","green",34);
        if(!alternativeExit())return;
        btn(479,481,408,80,nextWorld()?L"Next world":practice()?L"Lessons":world?L"World map":won?L"Worlds":L"Skip tutorial","purple",31);
    }
    // One shared packet layout for hit tests and drawing. Order in the tray
    // also determines keyboard slots on the lawn.
    static constexpr int columns(){return 5;}
    static constexpr float seedTop=344,seedHeight=394,seedPitch=88;
    static float seedX(int i){return 173.f+132*(i%columns());}
    float seedY(int i)const{return seedTop+13+seedPitch*(i/columns())-seedScroll;}
    static float slotY(int j){return 98.f+75*j;}
    float seedLimit()const{return max(0.f,13+seedPitch*((int(available.size())+4)/5)-seedHeight);}
    void showSeed(int i){
        if(i<0)return;
        float y=seedY(i);
        seedScroll=clamp(seedScroll+y-clamp(y,seedTop+13,seedTop+seedHeight-88),0.f,seedLimit());
    }
    int hoveredSeed()const{
        for(int j=0;j<int(deck.size());++j)if(inside(16,slotY(j),119,75))return deck[j];
        if(inside(158,seedTop,678,seedHeight))
            for(int i=0;i<int(available.size());++i)
                if(inside(seedX(i),seedY(i),119,75))return available[i];
        return -1;
    }
    bool seedHeld=false,seedDragged=false;
    float pressY=0,pressScroll=0;
    bool holdSeeds(){
        if(page!=Page::Chooser||pan!=Pan::Picking||seedLimit()==0||!inside(158,seedTop,678,seedHeight))return false;
        pressY=float(my);pressScroll=seedScroll;seedHeld=true;seedDragged=false;return true;
    }
    void slideSeeds(bool release){
        if(page!=Page::Chooser||pan!=Pan::Picking){seedHeld=false;return;}
        float shift=pressY-float(my);
        if(abs(shift)>5)seedDragged=true;
        if(seedDragged)seedScroll=clamp(pressScroll+shift,0.f,seedLimit());
        if(release){
            seedHeld=false;
            if(!seedDragged&&inside(158,seedTop,678,seedHeight))pickSeed(hoveredSeed());
        }
    }
    void drawChoice(int k,float x,float y,bool chosen){
        bool hot=inside(x,y,119,75)&&(x<158||inside(158,seedTop,678,seedHeight));
        packetFace(*this,"seed"+seeds[k].id,x,y,1,chosen);
        packetCost(k,x,y,chosen);
        if(chosen){
            box(x+2,y+2,115,71,0x0b190d,6,.46f);
            int order=1+int(find(deck.begin(),deck.end(),k)-deck.begin());
            disk(x+19,y+18,16,16,0x235512);disk(x+19,y+18,13,13,0x69b321);
            text(to_wstring(order),x+3,y+1,32,33,19);
        }
        if(hot)pic("selection",x-2,y-3,123.5f,78.5f);
    }
    // Board endpoints are derived from the landscape strips and viewport.
    // Measure in lawn coordinates, then apply the same scale to every actor.
    float streetX()const{
        float start=fieldX(0)-OX+278,edge=fieldX(W)-OX-1024-673;
        float tray=fieldX(W)-OX-1024-float(235*cw/64);
        auto slide=[&](float a,float b,double duration){
            auto curve=[](double t){return t*t*(3-2*t);};
            double f=duration>0?curve(curve(min(1.,panTime/duration))):1.;
            return float(a+(b-a)*f);
        };
        auto& s=stage();
        switch(pan){
        case Pan::Out:return slide(fromHome?0:start,s.street.skip?0:directFrame?tray:edge,s.street.out);
        case Pan::Frame:case Pan::Show:return slide(edge,tray,1.5);
        case Pan::Hide:return slide(tray,edge,1.5);
        case Pan::Inspect:return edge;
        case Pan::Wait:return s.choose?tray:edge;
        case Pan::Back:return slide(s.choose?tray:edge,0,s.street.back);
        case Pan::Off:return 0;
        default:return tray;
        }
    }
    void streetScene(){
        auto ui=screen;
        screen=D2D1::Matrix3x2F::Translation(streetX(),0)*
            D2D1::Matrix3x2F::Scale(fieldZoom,fieldZoom,D2D1::Point2F(1195,672))*ui;
        rt->SetTransform(screen);
        ground(introTime);actors();
        for(bool shadows:{true,false})for(auto& z:crowd){
            // ZombieCamel creates exactly two followers on the street.
            int count=z.key=="camel_segment/idle"?3:1;
            for(int j=0;j<count;++j){
                float x=z.x+float(j*camelSpacing*cw/64);
                if(shadows)lawnShadow(*z.art,x,z.foot);
                else lawnPose(*z.art,z.key,introTime+z.offset,x,z.foot,1,z.gear+3*j);
            }
        }
        screen=ui;rt->SetTransform(ui);
        if(pan==Pan::Out||pan==Pan::Frame){
            // Upload a pair of tray textures per street frame. A skipped pan
            // still uses the normal on-demand path, with no delay to input.
            static constexpr const char* tray[]={"border","chooserBack","chooserTop","chooserBottom",
                "packet","ready","price","bank","sun","brown","viewStreet"};
            if(stage().choose)for(int j=0;j<2&&trayUpload<std::size(tray)+available.size();++j){
                size_t i=trayUpload++;
                auto image=images.find(i<std::size(tray)?string(tray[i]):"seed"+seeds[available[i-std::size(tray)]].id);
                if(image!=images.end())texture(image->second);
            }
            return;
        }
        if(pan==Pan::Wait||pan==Pan::Back)return;
        if(pan!=Pan::Inspect){
            double slide=pan==Pan::Picking?0:pan==Pan::Rise?1-panTime/.3:
                pan==Pan::Show?(1.5-panTime)/.3:panTime/.3;
            if(slide<1){
                float offset=H*float(max(0.,slide));
                screen=D2D1::Matrix3x2F::Translation(0,offset)*ui;
                rt->SetTransform(screen);chooser(offset);screen=ui;rt->SetTransform(ui);
            }
        }
        if(pan==Pan::Picking||pan==Pan::Inspect){
            pic("return",1280,6,84,76);
            pic(viewHeld?"viewStreetDown":"viewStreet",1286,90,70,70);
            pose((eyeTime<0?"streetEye/idle":"streetEye/eyemove")+to_string(eye),max(0.,eyeTime),1321,viewHeld?156:152);
        }
    }
    void chooser(float offset){
        worldBar(battleName());
        strip("bank",44,10,120,55);pic("sun",10,2,69,69);
        text(to_wstring(sun),74,10,86,55,28);
        int slots=traySize(),hover=seedFocus<0?hoveredSeed():available[seedFocus];
        box(6,90,139,slots*75+46,0x1d160e,13,.88f);
        for(int j=0;j<slots;++j){
            float y=slotY(j);
            if(j<int(deck.size()))drawChoice(deck[j],16,y,false);
            else{
                pic("packet",16,y,119,75,.51f);
                text(to_wstring(j+1),16,y,119,75,26,0xffecbf);
            }
        }
        text(to_wstring(deck.size())+L" / "+to_wstring(slots),6,slotY(slots),139,36,23);
        panel(134,72,716,691);
        frame("well",157,91,669,240,16);
        frame("chooserBack",156,337,676,406,16);
        rt->PushAxisAlignedClip(D2D1::RectF(158,seedTop,836,seedTop+seedHeight),D2D1_ANTIALIAS_MODE_ALIASED);
        for(int i=0;i<int(available.size());++i){
            float y=seedY(i);
            if(y+80<seedTop)continue;
            if(y-3>=seedTop+seedHeight||y+offset-3>=H)break;
            int k=available[i];
            if(seedFocus==i)box(seedX(i)-3,y-3,125,81,0xffe477,7);
            drawChoice(k,seedX(i),y,find(deck.begin(),deck.end(),k)!=deck.end());
        }
        rt->PopAxisAlignedClip();
        if(seedScroll>0)pic("chooserTop",158,seedTop,672,18,min(1.f,seedScroll/18),false);
        if(seedScroll<seedLimit())pic("chooserBottom",158,seedTop+seedHeight-18,672,18,min(1.f,(seedLimit()-seedScroll)/18),false);
        if(hover<0&&!deck.empty())hover=deck.back();
        bool full=int(deck.size())==slots;
        wstring hint=full?L"Click a seed to change your lineup":deck.empty()?L"Pick "+to_wstring(slots)+L" plants":
            L"Pick "+to_wstring(slots-deck.size())+(slots-deck.size()==1?L" more plant":L" more plants");
        if(world==7&&stage().sunGoal&&find(deck.begin(),deck.end(),47)==deck.end())
            hint=L"Bring Sun Bean to produce 5,000 sun.";
        text(hint,370,202,447,61,22,0xffe4ba);
        if(full)btn(174,10,179,65,L"LET'S ROCK!","purple",24);
        else{strip("brown",174,10,179,65);text(L"LET'S ROCK!",174,7,179,65,24,0xcdb7a2);}
        if(hover<0&&!available.empty())hover=available.front();
        text(L"Space to pick    Backspace to undo    Enter to start",365,259,454,48,16,0xffe4ba);
        if(hover>=0){
            plantPortrait(hover);
            text(names[hover],169,97,644,60,35,0xffe699);
            auto& pool=available;
            int n=int(find(pool.begin(),pool.end(),hover)-pool.begin());
            auto key=n<10?L"Key "+to_wstring((n+1)%10):L"Space to pick";
            int tenths=int(round(seeds[hover].recharge*stage().mult*10));
            auto wait=to_wstring(tenths/10)+(tenths%10?L"."+to_wstring(tenths%10):L"");
            if(hover>=5&&(!*unlockDay[hover]||!done.contains(unlockDay[hover])))key=L"On loan";
            text(key+L"   "+wait+L"s recharge",374,156,440,45,22);
        }
    }
#include "modern_zone_ui.h"
    void enterZone(){
        if(!prepareZone())return;
        level=zoneParent();rematch=nullptr;inZone=false;firstClear=false;
        zoneOpened=elapsed;zonePicked=zoneFlipped=-1;
        zoneHeld=zoneFocus=zoneOffset=zonePrompt=-1;zoneSaveFailed=false;
        page=Page::Zone;audio.pause(false);mapAudio(false);audio.track("space");
        audio.play("Play_UI_Danger_CardSlide");
    }
    void zonePlay(){
        int parent=zoneParent();
        if(parent<0||!zoneReady())return;
        makeZone(parent);
        loadStage(parent,false,true);
    }
    void zoneExit(){go(Page::Days);focusMap(stageDay[level]);}
    void zoneCashOut(){
        int price=zonePayout();
        if(price<=0)return;
        ZoneRun reset;reset.best=zones.at(world).best;
        if(storeZone(reset,price))zoneExit();
        else zoneSaveFailed=true;
    }
    bool zoneHit()const{
        if(zoneParent()<0)return false;
        if(inside(34,670,301,74))return true;
        if(my<92||my>606)return false;
        for(auto& d:decorations)if(d.world==world&&string_view(d.key).starts_with("danger")&&
            inside(float(d.x)+cameraX-63,float(d.y)+cameraY-87,126,118))return true;
        return false;
    }
    void zoneEnd(){
        auto& z=zones.at(world);
        box(0,0,W,H,0x071027,0,.58f);
        panel(345,112,676,532);topper(page==Page::Lost);
        text(zoneNames[world],362,157,642,62,36,0xffdf65);
        auto title=L"Level "+to_wstring(stage().day)+(page==Page::Won?L" complete!":z.lives?L" failed":L"  -  Run over");
        text(title,371,226,624,58,37);
        auto status=L"Lives   "+to_wstring(z.lives)+L"      Best   "+to_wstring(z.best);
        text(zoneSaveFailed?L"Progress could not be saved.":status,367,290,632,64,26,0xfbe9ae);
        btn(479,381,408,84,page==Page::Won?L"Continue":z.lives?L"Try again":L"New run","green",34);
        btn(479,481,408,80,L"World map","purple",31);
    }
    void draw(){
        begin();
        if(page==Page::Zone){
            zoneScreen();
            if(zoneSaveFailed)text(L"Could not save this change.",362,607,642,46,25,0xffdf65);
        }
        else if(page==Page::Chooser)streetScene();
        else if(page<Page::Play)menu();
        else{
            auto ui=screen;
            screen=D2D1::Matrix3x2F::Scale(fieldZoom,fieldZoom,D2D1::Point2F(1195,672))*ui;
            rt->SetTransform(screen);ground(age);actors();
            screen=ui;rt->SetTransform(screen);
            if(page==Page::Won&&payout>0){
                hud();lawnReward();drawCoins();
                if(world)coinBank(bankX,visibleCoins());
            }else if(!(page==Page::Won&&showingPrize&&!story)){drawCoins();hud();}
            if(page!=Page::Play&&!(page==Page::Won&&(story||payout>0)))overlay();
        }
        end();
    }
    void pauseGame(){
        if(page!=Page::Play&&page!=Page::Paused)return;
        releasePower();dragCol=-1;draggingFood=false;
        page=page==Page::Play?Page::Paused:Page::Play;audio.pause(page==Page::Paused);
        if(page==Page::Paused&&world)account();
    }
    void speed(){fast=!fast;audio.play(fast?"fastOn":"fastOff");}
    void go(Page p){
        packetPage=-1;
        stopStory();endPower();resetAssist();
        // The host owns both the title and the atlas. Return in one step.
        if(embedded && p==Page::Worlds){page=Page::Title;return;}
        if(rematch&&(p==Page::Days||p==Page::Worlds)){world=stage().wi;rematch=nullptr;}
        if(p==Page::Days)enterMap();
        if(p<=Page::Days)inZone=false;
        if(p==Page::Worlds){
            world=clamp(world,1,worldCount);
            selector.reset();selector.select(world,elapsed,false);
        }
        Page previous=page;
        audio.pause(false);page=p;
        if(previous==Page::Worlds&&p==Page::Days)audio.play("worldPress",.155f);
        else if(!(embedded&&previous==Page::Title&&p==Page::Days)&&(p!=Page::Days||newWin.empty()))audio.play("click");
        if(embedded && p==Page::Days){
            audio.track("");mapAudio(true);
        }else audio.track(p==Page::Title||p==Page::News?"title":"space");
        if(p==Page::Worlds||p==Page::Days)audio.spaceAmbience(!embedded);
    }
    void escape(){
        if(page==Page::Worlds&&selector.preview){selector.preview=0;audio.play("click");return;}
        if(page==Page::Zone){zoneKey(VK_ESCAPE);return;}
        if(inZone&&page==Page::Chooser&&pan!=Pan::Inspect){enterZone();return;}
        if(packetPage>=0){packetPage=-1;audio.play("click");return;}
        if(page==Page::Won&&payout>0)return;
        if(page==Page::Won&&story){nextLine(true);return;}
        if(mapHeld){dropMap(true);ReleaseCapture();return;}
        if(page==Page::Play&&foodOffer){foodOffer=false;return;}
        if(page==Page::Play&&power.kind>=0&&power.left<=0){endPower();return;}
        if(page==Page::Play&&selected!=-1){
            if(selected==-3)audio.play("foodDisarm");
            selected=-1;return;
        }
        if(page==Page::Play||page==Page::Paused){pauseGame();return;}
        if(page==Page::Chooser){
            if((pan==Pan::Picking||pan==Pan::Inspect)&&inside(1280,6,84,76)){escape();return;}
            if(pan==Pan::Inspect){viewStreet();return;}
            go(Page::Days);return;
        }
        if(page!=Page::Title)go(page==Page::Days?Page::Worlds:page>=Page::Won?Page::Days:Page::Title);
    }
    void choose(int j){
        if(match){upgradeMatch(j);return;}
        if(selected==-3&&food>0&&upgrades.contains("upgrade_pf_refresh")&&!stage().belt&&
           j>=0&&j<int(cooldown.size())&&cooldown[j]>0){
            spendFood();cooldown[j]=0;return;
        }
        // Selection is independent of recharge. canPlant checks readiness
        // again at the moment the player clicks a tile.
        if(j>=0&&j<int(deck.size())&&(selected==j||stage().belt||sun>=cost(deck[j]))){
            if(selected==-3)audio.play("foodDisarm");
            selected=selected==j?-1:j;
            audio.play(selected==j&&deck[j]==18?"Play_SpringBean_Select":"seed");
        }
    }
    void toggleTool(int tool){
        if(match)return;
        if(lesson!=Lesson::Off&&((lesson!=Lesson::Feed&&lesson!=Lesson::Tile)||tool!=-3))return;
        if(boss.dying||(tool==-3&&(planning||!food)))return;
        if(selected==-3||tool==-3)audio.play(tool==-3&&selected!=-3?"foodArm":"foodDisarm");
        selected=selected==tool?-1:tool;
    }
    bool tileFocus=false;
    void keyDown(int key){
        if(key==VK_ESCAPE){escape();return;}
        if(key=='M'){audio.toggle();if(page==Page::Days)mapAudio(true);return;}
        if(key>=VK_NUMPAD0&&key<=VK_NUMPAD9)key='0'+key-VK_NUMPAD0;
        if(page==Page::Zone){zoneKey(key);return;}
        int slot=key>='1'&&key<='9'?key-'1':key=='0'?9:-1;
        int dx=(key=='D'||key==VK_RIGHT)-(key=='A'||key==VK_LEFT);
        int dy=(key=='S'||key==VK_DOWN)-(key=='W'||key==VK_UP);
        if(page==Page::Worlds){
            if(mapHeld)return;
            bool enter=key==VK_RETURN||key==VK_SPACE;
            if(selector.preview){if(enter||key=='I')escape();return;}
            if(dx||key==VK_NEXT||key==VK_PRIOR||key==VK_TAB)turn(dx?dx:key==VK_PRIOR?-1:1);
            else if(key==VK_HOME||key==VK_END)focusWorld(key==VK_HOME?1:worldCount);
            else if(key=='I'){selector.preview=world;audio.play("click");}
            else if(enter)go(Page::Days);
            return;
        }
        if(page==Page::Chooser){
            if((key==VK_TAB||key=='V')&&(pan==Pan::Picking||pan==Pan::Inspect)){audio.play("viewPress");viewStreet();return;}
            if(pan!=Pan::Picking){
                if(key==VK_RETURN||key==VK_SPACE)skipPan();
                return;
            }
            int n=int(available.size());
            if(key==VK_PRIOR||key==VK_NEXT){turn(key==VK_PRIOR?-4:4);return;}
            if(key==VK_RETURN)beginBattle();
            else if(key==VK_BACK&&!deck.empty())pickSeed(deck.back());
            else if(slot>=0&&slot<n){seedFocus=slot;pickSeed(available[slot]);}
            else if(n&&(dx||dy||key==VK_SPACE)){
                if(seedFocus<0)seedFocus=0;
                if(key==VK_SPACE)pickSeed(available[seedFocus]);
                else seedFocus=clamp(seedFocus+dx+dy*columns(),0,n-1);
            }
            showSeed(seedFocus);
            return;
        }
        if(page==Page::Won&&story){if(key==VK_RETURN)nextLine();return;}
        if(page==Page::Won&&payout>0){if(key==VK_RETURN||key==VK_SPACE)collectReward();return;}
        if(packetPage>=0){
            if(dx)turn(dx);
            if(key==VK_RETURN||key==VK_SPACE)escape();
            return;
        }
        if(page==Page::Won&&showingPrize&&(key==VK_RETURN||key==VK_SPACE)){
            if(prizeTime<0)openPrize();
            else if(prizesReady())continueWin();
            return;
        }
        if(key==VK_SPACE){pauseGame();return;}
        if(page==Page::Play){
            if(boss.dying)return;
            if(story){if(key==VK_RETURN)nextLine();return;}
            if(assistKey(key))return;
            if(power.kind>=0&&key!='F')return;
            if(key=='F'&&lesson==Lesson::Off)speed();
            else if(lesson==Lesson::Cannon&&slot==2)use(1,2);
            else if(cannonMode()){
                if(slot>=0&&slot<5)shootCannon(slot);
            }else if(key=='Q')toggleTool(-2);
            else if(key=='E'||key=='P')toggleTool(-3);
            else if(key=='C'){
                for(int i=0;i<int(drops.size());++i)
                    if(!drops[i].bomb&&drops[i].y>=fieldY(0)&&collectDrop(i))return;
                for(auto& c:coins)if(c.flight<0){takeCoin(c);return;}
            }
            else if(slot>=0)choose(slot);
            else if(key==VK_RETURN&&planning&&selected==-1)startHorde();
            else if(dx||dy){
                tileFocus=true;
                int top=(5-stage().lanes)/2;
                int c=clamp(col()<0||col()>8?0:col()+dx,0,8);
                int r=clamp(!row(lane())?2:lane()+dy,top,4-top);
                mx=1195+(cx(c)-1195)*fieldZoom;my=672+(cy(r)-672)*fieldZoom;
            }else if(key==VK_RETURN||key=='X')use(col(),lane());
            return;
        }
        if(dx)turn(dx);
        if(page==Page::Days){
            if(key==VK_RETURN)playFocused();
            if(key==VK_HOME||key==VK_END)focusMap(key==VK_HOME?firstStop():lastStop(),true);
        }else if(page>=Page::Paused&&key==VK_RETURN){
            mx=680;my=420;click();
        }
    }
    void skipLessons(){
        skippedTutorial=true;saveProgress();go(Page::Worlds);
    }
    bool collectDrop(int i){
        auto d=drops[i];
        if(d.bomb)detonate(d);
        else if(d.value){
            sun+=d.value;fx("sun",4);
            if(!stage().belt&&!cannonMode())bankSuns.push_back({
                1195+(d.x-1195)*fieldZoom,672+(d.y-672)*fieldZoom,age,d.sunRule().scale*fieldZoom});
        }
        else{
            if(food>=foodSlots)return false;
            collecting.push_back({1195+(d.x-1195)*fieldZoom,672+(d.y-672)*fieldZoom,age,food,d.life});
            ++food;audio.play("foodPickup");
            if(lesson==Lesson::Pickup)lesson=Lesson::Next;
        }
        drops.erase(drops.begin()+i);return true;
    }
    bool draggingFood=false;
    bool assistClick(){
        if(inAssist()&&inside(1083,686,255,66)){finishAssist();return true;}
        if(assistStep==AssistStep::Gift){collectGift();return true;}
        if(assistStep==AssistStep::Thanks){finishAssist();return true;}
        if(foodOffer){
            if(inside(foodWidth()-40,554,125,146))leafOrder();
            else foodOffer=false;
            return true;
        }
        if(offerLeaf()&&inside(foodWidth(),701,46,46)){leafOrder();return true;}
        return inAssist();
    }
    bool pressFood(){
        if(story||inAssist()||foodOffer||power.kind>=0||page!=Page::Play||!overFood()||cannonMode())return false;
        toggleTool(-3);
        draggingFood=selected==-3;
        return draggingFood;
    }
    // Keep the source cell, never a plant pointer across ticks or a board change.
    int dragCol=-1,dragRow=-1;
    bool dragCart=false,cartMoved=false;
    bool holdCell(){
        if(page!=Page::Play||story||inAssist()||foodOffer||selected!=-1||age<0||power.kind>=0||match||boss.dying||hoverCoin())return false;
        int c=col(),r=lane();
        if(c<0||c>=9||!row(r)||(lesson!=Lesson::Off&&inside(1083,686,255,66)))return false;
        for(auto& t:tilesOnBoard)if(t.id=="cart"&&t.c==c&&t.r==r){
            dragCol=c;dragRow=r;dragCart=true;cartMoved=false;return true;
        }
        auto p=at(c,r);
        if(!p||p->k!=78||planning)return false;
        click();
        p=at(c,r);
        if(!p||p->anim!="ready_idle"||selected!=-1)return true;
        dragCol=c;dragRow=r;dragCart=false;return true;
    }
    void moveCell(bool release){
        if(page!=Page::Play||story||selected!=-1||age<0){dragCol=-1;return;}
        if(dragCart){
            for(auto& t:tilesOnBoard)if(t.id=="cart"&&t.c==dragCol&&dragRow>=t.lo&&dragRow<=t.hi){
                int r=clamp(lane(),t.lo,t.hi);
                if(r!=t.r){use(t.c,r);cartMoved=true;}
                break;
            }
            if(release&&!cartMoved&&col()==dragCol&&lane()==dragRow)click();
        }else if(release&&(col()!=dragCol||lane()!=dragRow)){
            auto p=at(dragCol,dragRow);
            if(p&&p->k==78&&p->anim=="ready_idle"){
                if(col()>=0&&col()<9&&row(lane()))use(col(),lane());
                else use(dragCol,dragRow);
            }
        }
        if(release)dragCol=-1;
    }
    void releaseFood(){
        if(!draggingFood)return;
        draggingFood=false;
        if(page!=Page::Play||selected!=-3)return;
        if(overFood())return;
        if(int slot=packetAt();slot>=0)choose(slot);
        else use(col(),lane());
    }
    void continueWin(){
        if(advanceDay())start(level+1);
        else go(world?Page::Days:Page::Worlds);
    }
    void click(){
        if(page==Page::Zone){zoneClick();return;}
        if(inZone&&page>=Page::Paused){
            if(inside(479,381,408,84)){
                if(page==Page::Paused)pauseGame();
                else if(page==Page::Lost&&zones.at(world).lives&&!zoneSaveFailed)zonePlay();
                else enterZone();
            }else if(inside(479,481,408,80)){
                if(page==Page::Paused)zoneResult(false);
                go(Page::Days);
            }
            return;
        }
        if(page==Page::Won&&story){nextLine(inside(1083,686,255,66));return;}
        if(page==Page::Won&&payout>0){if(overReward())collectReward();return;}
        if(page==Page::Won&&showingPrize){
            if(prizeTime<0){openPrize();return;}
            if(!prizesReady())return;
            if(inside(479,614,408,84))continueWin();
            else if(alternativeExit()&&inside(940,618,270,76))go(Page::Days);
            return;
        }
        if(page==Page::Days&&packetPage>=0){
            if(inside(518,617,330,76))escape();
            else if(inside(167,618,79,73))turn(-1);
            else if(inside(1120,618,79,73))turn(1);
            return;
        }
        if(page==Page::Days&&world&&inside(1042,672,286,70)){showCollection();return;}
        if(page==Page::Chooser){
            if((pan==Pan::Picking||pan==Pan::Inspect)&&inside(1286,90,70,70)){viewStreet();return;}
            if((pan==Pan::Picking||pan==Pan::Inspect)&&inside(1280,6,84,76)){escape();return;}
            if(pan==Pan::Inspect){viewStreet();return;}
            if(pan!=Pan::Picking){skipPan();return;}
        }
        if(page<Page::Play&&page!=Page::Title&&page!=Page::Chooser&&inside(16,5,94,86)){escape();return;}
        switch(page){
        case Page::Title:
            if(inside(582,596,202,74)){
                int lesson=nextLesson();
                if(lesson>=0){audio.play("play");start(lesson);}
                else go(Page::Worlds);
            }
            else if(inside(33,28,85,71)){news=0;go(Page::News);}
            else if(inside(1175,28,159,65))audio.toggle();
            else if(inside(1175,105,159,65)&&!openTitleLink(githubPage,captureLink))
                MessageBoxW(nullptr,githubPage,L"Open in your browser",MB_OK|MB_ICONINFORMATION);
            return;
        case Page::News:
            if(news&&inside(261,624,179,62))--news;
            if(news+1<std::size(updates)&&inside(926,624,179,62))++news;
            return;
        case Page::Worlds:{
            if(selector.preview){if(WorldSelect::dismiss(mx,my))escape();return;}
            if(inside(982,13,192,51)){world=0;go(Page::Days);return;}
            if(inside(399,667,72,75)){turn(-1);return;}
            if(inside(895,667,72,75)){turn(1);return;}
            int dot=WorldSelect::dot(mx,my,worldCount);
            if(dot>=0){focusWorld(dot+1);return;}
            int id=worldUnderCursor();
            if(id==-2){selector.preview=world;audio.play("click");}
            else if(id==world)go(Page::Days);
            else if(id>0)focusWorld(id);
            return;
        }
        case Page::Days:
            if(zoneHit()){enterZone();return;}
            if(inside(402,662,100,94))turn(-1);
            else if(inside(864,662,100,94))turn(1);
            else if(inside(509,666,348,82))playFocused();
            else if(world&&inside(683-12*daysPerWorld[world],609,24*daysPerWorld[world],38)){
                focusMap(firstStop()+int((mx-683+12*daysPerWorld[world])/24),true);
                audio.play("click");
            }else for(int i=firstStop();i<=lastStop();++i){
                float x=dayX(i),y=dayY(i);
                if(inside(x-51,y-65,102,110)){
                    focusMap(i,true);
                    playFocused();
                    break;
                }
            }
            return;
        case Page::Chooser:
            if(inside(174,10,179,65))beginBattle();
            else pickSeed(hoveredSeed());
            return;
        case Page::Play:{
            if(!world&&!embedded&&inside(996,14,198,58)){skipLessons();return;}
            if(inside(1284,8,72,72)){pauseGame();return;}
            if(lesson!=Lesson::Off&&(lesson!=Lesson::Next||!story)&&inside(1083,686,255,66)){leaveLesson(true);return;}
            if(story){nextLine(inside(assistStep==AssistStep::PowerIntro?623:1083,686,255,66));return;}
            if(assistClick())return;
            if(planning&&inside(537,13,292,76)){startHorde();return;}
            if(lesson==Lesson::Off&&inside(1205,8,72,72)){speed();return;}
            if(showPowers()){
                for(int i=0;i<3;++i)if(inside(powerX+96*i,678,84,84)){pickPower(trayPower(i));return;}
                if(power.kind>=0){
                    if(power.kind==PowerShovel)use(col(),lane());
                    else if(power.kind!=PowerShuffle&&(power.kind==Flick?inside(204,0,1162,678):(row(lane())&&col()>=0&&col()<9)))
                        powerDown(fieldX(mx),fieldY(my));
                    return;
                }
            }
            if(boss.dying)return;
            if(cannonMode()){
                int r=lane(),c=col();
                if(row(r)&&c>=0&&c<9)if(auto p=at(c,r);p&&p->k==20)shootCannon(r);
                return;
            }
            if(inside(1255,664,96,96)){toggleTool(-2);return;}
            if(overFood()){toggleTool(-3);return;}
            if(int slot=packetAt();slot>=0){choose(slot);return;}
            auto coin=hoverCoin();
            double nearest=coin?hypot(fieldX(mx)-coin->x,fieldY(my)-coin->top()):1e9;
            int pickup=-1;
            for(int i=int(drops.size())-1;i>=0;--i){
                auto& d=drops[i];
                if(!d.value&&!d.bomb&&food>=foodSlots)continue;
                double dist=hypot(d.x-fieldX(mx),d.y-fieldY(my));
                if(dist<=d.radius()&&dist<nearest){nearest=dist;pickup=i;}
            }
            if(pickup>=0&&collectDrop(pickup))return;
            if(coin){takeCoin(*coin);return;}
            if(selected==-1&&age>=0&&!planning&&upgrades.contains("upgrade_manual_mowers_1")&&row(lane())&&
               mower[lane()]==371&&abs(fieldX(mx)-371)<44){launchMower(lane());return;}
            use(col(),lane());return;
        }
        default:
            if(inside(479,381,408,84)){
                if(page==Page::Paused)pauseGame();
                else if(page==Page::Lost)loadStage(level,true);
                else continueWin();
            }else if(inside(479,481,408,80)&&alternativeExit()){
                if(nextWorld()){
                    ++world;
                    if(host.changeWorld)host.changeWorld(world);
                    go(Page::Days);
                }else if(!world && !embedded){
                    if(page!=Page::Won)skipLessons();
                    else go(Page::Worlds);
                }else go(Page::Days);
            }
        }
    }
};
