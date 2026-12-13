#pragma once
#include "modern_scenery.h"
constexpr const wchar_t* worlds[]={L"Player\u2019s House",L"Ancient Egypt",L"Pirate Seas",L"Wild West",L"Frostbite Caves",L"Lost City",L"Far Future",L"Dark Ages",L"Neon Mixtape Tour",L"Jurassic Marsh",L"Big Wave Beach",L"Modern Day"};
static_assert(std::size(worlds)==worldCount+1);
const wchar_t* worldName(int world){return worlds[world];}
constexpr const wchar_t* names[]={L"Peashooter",L"Sunflower",L"Wall-nut",L"Potato Mine",L"Cabbage-pult",L"Bloomerang",L"Kernel-pult",L"Repeater",L"Bonk Choy",L"Iceberg Lettuce",L"Snapdragon",L"Grave Buster",L"Spikeweed",L"Sun-shroom",L"Primal Peashooter",L"Lily Pad",L"Twin Sunflower",L"Melon-pult",L"Spring Bean",L"Threepeater",L"Coconut Cannon",L"Cherry Bomb",L"Split Pea",L"Chili Bean",L"Pea Pod",L"Lightning Reed",L"Winter Melon",L"Tall-nut"};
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
    wstring stageName(int day)const{return (practice()?L"Lesson ":L"Day ")+to_wstring(day);}
    wstring player;
    double mx=-1,my=-1;
    bool inside(float x,float y,float w,float h)const{return mx>=x&&mx<x+w&&my>=y&&my<y+h;}
    static constexpr float fieldZoom=1.20f;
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
    int spread=0,focusDay=0;
    WorldScenery scenery;
    double focusAt=-100,bossAt=-1,unlockAt=-1;
    string newWin;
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
        if(!world||page!=Page::Days||!inside(0,92,W,515))return false;
        downX=mx;downY=my;dragX=cameraX;dragY=cameraY;dragging=false;
        return mapHeld=true;
    }
    void moveMap(){
        if(!mapHeld||page!=Page::Days)return;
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
        if(page!=Page::Days)return;
        if(moved)focusMap(focusDay,true);
        else if(!cancel)click();
    }
    static constexpr float centerX=683,centerY=390;
    void focusMap(int id,bool animate=false){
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
        spread=world/4;
        if(scenery.id!=world)scenery.load(world,elapsed,*this);
        newWin=firstClear&&page==Page::Won&&stage().wi==world?stage().id:"";
        unlockAt=elapsed;bossAt=-1;
        int first=firstStop(),pending=nextStop(world);
        if(pending>=first&&pending<=lastStop()&&itinerary[pending].stage>=0)first=pending;
        else for(int i=first;i<=lastStop();++i)
            if(unlocked(i,pending)){first=i;break;}
        if((page==Page::Chooser||page>=Page::Play)&&stage().wi==world)first=stageDay[level];
        focusMap(first);
        if(world&&!newWin.empty()&&first<lastStop()&&first+1==pending&&itinerary[pending].stage>=0){
            auto a=itinerary[first].pos,b=itinerary[first+1].pos;
            focusMap(first+1,true);
            panDuration=max(.01,hypot(double(a.c-b.c),double(a.r-b.r))/pathUnlockSpeed);
            focusAt=elapsed+panDuration;
        }
    }
    void turn(int dir){
        if(mapHeld)return;
        if(page==Page::Worlds)spread=(spread+dir+3)%3;
        else if(page==Page::Days){
            int i=focusDay+dir;
            if(i<firstStop()||i>lastStop())return;
            focusMap(i,true);
        }else return;
        audio.play("click");
    }
    void worldScreen(){
        worldBar(L"Worlds");
        text(player,1003,13,342,50,25);
        for(int j=0;j<4;j++){
            int id=spread*4+j,cleared=0,count=daysPerWorld[id];
            string art;
            for(auto& s:stages)if(s.wi==id){cleared+=int(done.count(s.id));art=s.world;}
            float x=210+j*315;
            bool hot=inside(x-150,84,300,568);
            float y=143+float(sin(elapsed*1.65+j*1.5)*7)-(hot?11:0);
            if(hot){
                pic("glow",x-206,84,412,442,.70f);
                pose("ring/idle",elapsed,x,y+149,.83f);
            }
            text(worlds[id],x-157,78,314,67,33,hot?0xffffff:0xffedb5);
            pic(id?"map"+art:"home",x-148,y,296,445);
            strip("counter",x-86,611,172,49);
            pic("star",x-103,603,65,64);
            text(to_wstring(cleared)+L" / "+to_wstring(count)+(count==1?L" day":L" days"),x-48,610,130,50,24);
        }
        pic("prev",478,677,76,74);
        pic("next",812,677,76,74);
        for(int j=0;j<3;j++){
            float x=636+j*47;
            pic(j==spread?"dotOn":"dots",x-13.5f,700.5f,27,27);
        }
    }
    float dayX(int i)const{return world?itinerary[i].pos.c+cameraX:243.f+220*i;}
    float dayY(int i)const{return world?itinerary[i].pos.r+cameraY:417.f-43*(i%2);}
    void dayScreen(){
        if(panAt>=0){
            double t=clamp((elapsed-panAt)/panDuration,0.,1.);
            float f=float(t*t*(3-2*t));
            cameraX=panX+(centerX-itinerary[focusDay].pos.c-panX)*f;
            cameraY=panY+(centerY-itinerary[focusDay].pos.r-panY)*f;
            if(t>=1)panAt=-1;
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
                pose(key+(opening?"/unlocked_animation":earned?"/unlocked_idle":"/locked_idle"),
                     opening?age:elapsed,x,y,.85f);
            }else{
                float bob=float(4*sin(elapsed*2.5+d.x*.07));
                disk(x,y+4,36,10,0x23132d,.40f);
                if(key.starts_with("seed")){
                    pic("ready",x-45,y-54+bob,90,57);
                    pic(key,x-40,y-52+bob,75,51);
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
            string state=won?"/defeated":lookup(badge+"/active")?"/active":"/Active";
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
                pose(clip,time,x,y-44,.65f);
            }
        }
        if(!showingBoss)bossAt=-1;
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
        strip("counter",1118,15,225,49);pic("star",1097,6,68,65);
        text(to_wstring(wins)+L" / "+to_wstring(count)+(practice()?L" won":L" days"),1160,14,169,50,25);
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
                auto target=area+stageName(required.day);
                text(required.stage<0?target+L" in preview":L"Clear "+target,515,707,336,32,19);
            }
        }
    }
    void menu(){
        backdrop();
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
        if(page!=Page::Title)pic("return",21,9,84,76);
    }
    void surf(float line,double sceneTime){
        // Use overlapping animated water cells to form the scalloped shoreline.
        float sway=float(sin(sceneTime*1.52)*5);
        for(int r=0;r<5;r++){
            float y=cy(r)+6;
            for(int c=0;line+82*c<1355;c++)
                pose("water/Water",sceneTime+r*.27+c*.19,line+37+82*c+sway,y,.84f,0,.7f);
        }
        pose("foam/water_foam_right",sceneTime,line-75+sway,421,.48f,0,.93f);
        pose("tide/idle",sceneTime,line,682);
        pic("shore",line-24,198,48,86);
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
        if(w=="dark"){
            pose("flameTop/animation",sceneTime,1068,165,.76f);
            pose("flameBase/animation",sceneTime,1170,747,.84f);
        }
        for(int r:s.planks)pic("plankShade",839,cy(r)+10,263,88,.75f);
        for(int r:s.planks)pic((r%2)?"plank2":"plank",809,cy(r)-78,370,156);
        for(auto& t:tilesOnBoard){
            float x=cx(t.c),y=cy(t.r);
            if(t.id=="cart"){
                for(int i=t.lo;i<=t.hi;i++)pic(i==t.lo?"railTOP":i==t.hi?"railBOTTOM":"railMID",x-40,cy(i)-48,80,96,1,false);
                pic("railMINING_CART",x-46,y-43+float(t.offset),92,96);
            }else if(t.id=="goldtile")pose("goldtile/"+string(at(t.c,t.r)?"active_idle":"inactive_unused"),sceneTime,x,y+47);
            else if(t.id.starts_with("link")){
                auto p=at(t.c,t.r);
                pose(t.id+(p&&p->burst>0?"/animation3":"/animation"),sceneTime,x,y,.89f);
            }
            else if(t.id!="ice")pose(t.id+"/idle",sceneTime,x,y+46);
        }
        if(s.flowers){
            string clip=page==Page::Lost?"fail_idle":page==Page::Won?"win_idle":"idle";
            for(int i=0;i<20;i++)pose("flowers/"+clip,sceneTime+i*.13,leftX+s.flowers*cw,topY+24+i*rh/4);
        }
        if(s.tide)surf(float(cx(s.tide-1)-41),sceneTime);
        for(auto& p:portals)pose("portal/loop",sceneTime,cx(p.c),cy(p.r)+39);
        if(selected!=-1&&row(lane())&&col()>=0&&col()<9){
            box(cx(col())-41,topY,82,480,0xffffff,0,.2f);box(leftX,cy(lane())-48,738,96,0xffffff,0,.2f);
        }
    }
    void actors(){
        for(auto& e:effects)if(e.id=="cherryRear/explosion")pose(e.id,e.age,e.x,e.y);
        for(int r=0;r<5;r++)if(row(r)){
            float y=cy(r);
            for(auto& g:graves)if(g.r==r){
                auto id=world==1?"tomb/":world==7?"darkStone/":"grave/";
                pose(id+(g.hp>=500?string("undamaged"):"damage"+to_string(clamp(5-int(g.hp/100),1,4))),0,cx(g.c),y+43);
            }
            if(mower[r]<1400)pose("mower"+stage().world+(mower[r]==371?"/idle":"/attack"),age,mower[r],y+36);
            for(auto& p:plants)if(p.r==r&&p.hp>0){
                float x=cx(p.c),y=cy(r);
                if(world==3)for(auto& t:tilesOnBoard)if(t.r==r&&t.c==p.c)y+=float(t.offset);
                if(p.guarded)pose("protected/animation",age,x,y+48);
                if(p.k!=15)pic("shadow",x-40,y+17,80,24,.7f);
                int iceState=clamp(1+int((500-p.ice)*6/500),1,6);
                if(p.ice>0)pose("iceBack/idle",age,x,y,.95f,iceState);
                string id=p.key();double t=p.time;
                if(p.anim=="plantfood"){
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
                int armor=p.k==2&&p.hp>seeds[p.k].hp?1+int(p.hp<6667)+int(p.hp<5334):
                          p.k==27&&p.hp>seeds[p.k].hp?1+int(p.hp<16000)+int(p.hp<12000):0;
                pose(id,t,x,y+40,1,armor);
                if(p.ice>0)pose("iceFront/freeze_idle",age,x,y,.95f,iceState);
            }
            for(auto& z:enemies)if(z.row==r&&z.x<1480&&z.delay<=0){
                float lift=z.b->id=="pirate_captain_parrot"?68:0;
                if(z.bounce>0){
                    double f=z.bounce/beanKnockbackTime;
                    lift=float(4*f*(1-f)*beanKnockbackHeight*.64);
                }
                if(z.action=="fly"&&z.landing>0){
                    double f=min(1.,z.time/z.landing);
                    lift=float((1-f)*(z.impY+4*f*z.impHeight));
                }
                float x=float(z.x),foot=y+42-lift;
                if(!z.dead&&z.action=="dance loop")foot+=float((z.danceRow-r)*rh*min(1.,z.time/duration(z.key())));
                bool inWater=stage().tide&&x>=cx(stage().tide-1)-41&&!lift;
                bool frozen=z.freeze>0&&!z.dead&&!z.buttered;
                if(!z.dead&&!inWater&&!z.arriving()){
                    float width=z.b->id=="chicken"?41.f:z.b->id=="west_bull"?164.f:z.b->id=="west_bullrider"?66.f:82.f;
                    pic("shadow",x-width/2,y+19,width,z.b->id=="chicken"?11.f:22.f,.66f);
                }
                if(z.food&&!z.dead&&!z.arriving()){
                    pose("aura/plantfood",age,x+8,foot-110,1.14f);
                    pic("leafBtn",x-16,foot-158,32,33,.94f);
                }
                int iceState=clamp(1+int((10-z.freeze)*.6),1,6);
                if(frozen)pose("iceBehind/idle",age,x,foot-74,1,iceState);
                if(z.stormGoal>0&&!z.dead){
                    double intro=duration("stormFront/intro");
                    string clip=z.time<intro?"/intro":z.time<z.landing?"/loop":"/outro";
                    double t=z.time-(z.time<intro?0:z.time<z.landing?intro:z.landing);
                    pose("stormBack"+clip,t,x,foot);
                    pose(z.key(),z.time,x,foot-12,1,z.gear());
                    pose("stormFront"+clip,t,x,foot);
                }else{
                    auto save=screen;
                    if(z.reverse)screen=D2D1::Matrix3x2F::Scale(-1.f,1.f,D2D1::Point2F(x,foot))*save;
                    pose(z.key(),z.time,x,foot,1,z.gear(),1,!z.dead&&z.flash>0);
                    if(z.reverse){screen=save;rt->SetTransform(screen);}
                }
                if(frozen)pose("iceEnemy/idle",age,x,foot-74,1,iceState);
                else if(z.chill>0&&!z.dead)disk(x,foot-4,37,9,0x55dcff,.52f);
                if(z.freeze>0&&z.buttered&&!z.dead)pic("butter",x-38,foot-142,61,40);
                if(z.gas>0&&!z.dead)pose("chiliStun/animation",chiliStun-z.gas,x,foot-79,.61f);
                if(inWater&&!z.dead&&!z.arriving())pose("ripple/ripple",age+z.number*.18,x,foot-18);
            }
        }
        if(stage().boss){
            auto& b=boss;
            float foot=float(cy(0)+rh*b.row+40);
            if(b.clip!="intro"&&!b.dying)pic("shadow",b.x-123,foot-79,254,92,.7f);
            pose(b.rig+b.clip,b.t,b.x,foot-b.lift,1,b.damageState(),1,b.flash>0);
            for(auto [c,r]:b.targets){
                float x=cx(c),y=cy(r);
                pose(b.missileRig()+"missile_lock_reticle",b.lockTime,x,y+43);
                if(b.falling>0)pose(b.missileRig()+"missile",b.rule().hitTime-b.falling,x,y-b.rule().speed*b.falling);
            }
        }
        for(auto& q:shots)if(q.wait<=0){
            if(q.k==20)pose(q.boost?"coconut/coconut_projectile_plantfood":"coconut/coconut_projectile",age,q.x,q.y+26,q.boost?1.25f:1.f);
            else if(q.lob)pose(q.k==26?"winter/animation":"melon/animation",q.flight,q.x,q.y+26,
                               q.lob==&megaMelon||q.lob==&megaWinter?1.2f:1.f);
            else if(q.k==22&&q.damage==giantDamage)pose("shot/animation",age,q.x,q.y+36,2.4f);
            else if(q.k==24&&q.boost)pose("podPea/animation",age,q.x,q.y,.72f);
            else if(q.butter)pic("butter",q.x-16,q.y-16,32,32);
            else pose(q.k==4?"cabbage/animation":q.k==5?"bloom/animation":q.k==6?"kernel/animation":"shot/animation",age,q.x,q.y+15);
        }
        for(auto& c:clouds){
            double start=duration("reedCloud/plant"),end=cloudDuration-duration("reedCloud/die");
            if(c.time<start)pose("reedCloud/plant",c.time,c.x,c.y);
            else if(c.time>=end)pose("reedCloud/die",c.time-end,c.x,c.y);
            else pose("reedCloud/idle",c.time-start,c.x,c.y);
        }
        for(auto& e:effects)if(e.id!="cherryRear/explosion"){
            if(e.dx||e.dy){
                // Tile the original bolt along its path without scaling its thickness by distance.
                float len=float(sqrt(e.dx*e.dx+e.dy*e.dy));
                int n=max(1,int(round(len/90)));
                auto save=screen;
                screen=D2D1::Matrix3x2F::Rotation(float(atan2(e.dy,e.dx)*57.29578),D2D1::Point2F(e.x,e.y))*save;
                for(int i=0;i<n;++i)pose(e.id,e.age,e.x+len*((i+.5)/n-.5),e.y,len/(n*90));
                screen=save;rt->SetTransform(screen);
            }else pose(e.id,e.age,e.x,e.y);
        }
        int c=col(),r=lane();
        if(selected!=-1&&row(r)&&c>=0&&c<9){
            float x=cx(c),y=cy(r);
            if(canPlant(c,r)){
                int kind=deck[selected];
                Plant ghost{c,r,kind,seeds[kind].hp};
                if(kind==24)if(auto pod=at(c,r))ghost.growth=pod->growth+1;
                if(kind==11)ghost.anim="attack";
                pose(ghost.key(),age,x,y+40,1,0,.56f);
            }else if(selected==-2)pic("spade",x-12,y-64,103,64,.89f);
            else if(selected==-3)pic("leafBtn",x-4,y-70,52,55,.89f);
        }
        for(auto& d:drops)pose(d.value?"drop/animation":"food/idle",age,d.x,d.y+(d.value?60:32),1,0,float(min(1.,(sunLifetime-d.age)/sunFade)));
    }
    float packetStep()const{return min(75.f,586.f/max(1,int(deck.size())));}
    float packetWidth()const{return packetStep()*119/75;}
    void seedBank(){
        bool belt=stage().belt;
        float h=packetStep(),w=packetWidth();
        if(belt){
            rt->PushAxisAlignedClip(D2D1::RectF(0,79,145,677),D2D1_ANTIALIAS_MODE_ALIASED);
            for(int n=0;n<36;++n)pic("belt",0,77+18*n-float(fmod(max(0.,age)*38,18.)),127,18);
            pic("beltSide",126,74,13,768);
            pic("beltTop",0,79,127,10);
            rt->PopAxisAlignedClip();
        }
        int hover=-1;
        for(int j=0;j<int(deck.size());++j){
            int k=deck[j];float y=87+j*h,x=5;
            bool hot=inside(x,y,w,h),chosen=selected==j;
            bool enough=belt||sun>=seeds[k].cost;
            if(hot)hover=j;
            auto save=screen;
            float s=h/75;
            rt->SetTransform(D2D1::Matrix3x2F::Scale(s,s)*D2D1::Matrix3x2F::Translation(x,y)*save);
            pic(chosen?"chosen":enough?"ready":"packet",0,0,119,75);
            pic("seed"+seeds[k].id,8,3,94,66);
            if(!enough)box(2,1,115,72,0x0b1020,4,.55f);
            if(!belt&&cooldown[j]>0){
                float part=float(min(1.,cooldown[j]/max(.01,stage().mult*seeds[k].recharge)));
                rt->PushAxisAlignedClip(D2D1::RectF(0,0,119,1+72*part),D2D1_ANTIALIAS_MODE_ALIASED);
                pic("recharging",2,1,115,72,.62f);
                rt->PopAxisAlignedClip();
            }
            if(!belt){
                pic(chosen?"chosenPrice":"price",67,38,51,36);
                text(to_wstring(int(seeds[k].cost)),75,47,44,30,18,enough?0x2b1a0a:0xae1e1d,false);
            }
            if(chosen||hot)pic("selection",-3,-2,124,79,chosen?1:.73f);
            rt->SetTransform(save);
        }
        if(hover>=0){
            float y=87+hover*h+(h-50)/2;
            strip("bank",w+14,y,214,50);text(names[deck[hover]],w+15,y,212,50,23);
        }
    }
    void hud(){
        auto& s=stage();
        if(!s.belt){
            strip("bank",4,10,159,47);pic("sun",9,0,67,69);
            text(to_wstring(sun),67,5,97,56,31);
        }
        seedBank();
        if(planning)btn(537,13,292,76,L"Start Onslaught","green",28);
        else{
        text(wstring(worlds[world])+L" - "+stageName(s.day),370,8,626,46,28);
        if(s.boss){
            float part=boss.dying?0:float((2-boss.phase+(boss.hp>0?boss.hp/boss.rule().hp:1))/3);
            pic("bossMeter",526,57,313,33);
            if(part>0)pic("bossFill",535,65,288*part,17,1,false);
            for(int i:{1,2})pic("bossNotch",533+i*96,65,5,17);
            pic("bossHead",804,46,47,53);
        }else{
        float part=float(wave)/s.waves.size();
        pic("bar",546,62,273,33);
        if(part>0)pic("fill",554+256*(1-part),70,256*part,17,1,false);
        for(int j=0;j<int(s.waves.size());j++)if(s.waves[j].flag){
            float x=810-256.f*(j+1)/s.waves.size();
            pic("pole",x-14,46,29,38);pic("flag",x-14,45,27,22);
        }
        pic("head",789-256*part,55,42,45);
        }
        }
        if(!world&&!embedded&&page==Page::Play)btn(996,14,198,58,L"Skip tutorial","brown",23);
        pic(fast?"quick":"speed",1205,8,72,72);
        pic("pause",1284,8,72,72);
        if(world||food){
            pic("leafBank",0,680,206,88);
            pic(selected==-3?"leafDown":"leafBtn",11,694,60,61);
            for(int i=food;i<foodSlots;i++)disk(86+i*24,723,9,9,0x112b13,.65f);
            for(int i=0;i<food;i++)pic("leafOn",74+i*24,711,25,25);
        }
        if(selected==-2)pic("glow",1214,618,152,150);
        pic(selected==-2?"shovelDown":"shovel",1255,664,96,96);
        if(any_of(s.init.begin(),s.init.end(),[](auto& p){return p.guarded;})){
            box(448,700,470,48,0x081827,16,.84f);
            text(world==3?(s.init.size()==1?L"Protect the Wall-nut!":L"Protect all three Wall-nuts!"):
                 L"Protect both Spring Beans!",448,700,470,48,25,0xffdf70);
        }
        if(s.killCount){
            float x=s.sunGoal?319.f:478.f;
            int kills=killProgress();
            box(x,700,410,48,0x081827,16,.84f);
            text(L"Defeat "+to_wstring(kills)+L" / "+to_wstring(s.killCount)+L" zombies in "+
                to_wstring(s.killSeconds)+L" sec",x,700,410,48,23,kills==s.killCount?0xacff71:0xffffff);
            if(s.sunGoal){
                box(739,700,308,48,0x081827,16,.84f);
                text(L"Produce "+to_wstring(min(sunProduced,s.sunGoal))+L" / "+to_wstring(s.sunGoal)+
                    L" sun",739,700,308,48,23,sunProduced>=s.sunGoal?0xacff71:0xffdf70);
            }
        }
        if(page!=Page::Play)return;
        if(planning)text(L"Last Stand   \u00b7   Set up your defenses. The shovel refunds all sun.",210,696,976,55,25);
        else if(world==0&&age>=0&&age<10)text(tips[s.day-1],260,697,875,55,23);
        else if(s.corral&&!wave&&plants.empty()&&age>=0)text(L"Plant on a cart to begin",405,694,728,60,25);
        else if(s.sunLimit>=0||s.lossLimit>=0||s.flowers){
            wstring goal;
            if(s.sunLimit>=0)goal=L"Sun spent  "+to_wstring(sunSpent)+L" / "+to_wstring(s.sunLimit);
            if(s.lossLimit>=0)goal+=L"    Plants lost  "+to_wstring(plantsLost)+L" / "+to_wstring(s.lossLimit);
            if(s.flowers)goal+=L"    Protect the flowers!";
            box(368,700,704,48,0x081827,16,.84f);
            text(goal,368,700,704,48,25,0xffdf70);
        }else if(world==3&&s.init.empty()&&age>=0&&age<10)
            text(s.saveMowers?L"No mowers! Stack Pea Pods on the carts.":L"Click the track to move a cart.",405,694,728,60,25);
        if(age<0)text(age<-1.2?L"Readyâ€¦":age<-.6?L"Setâ€¦":L"PLANT!",320,280,820,171,88,0xffc231);
        else if(wave>0&&waveAge<2.1&&s.waves[wave-1].flag)
            text(wave==s.waves.size()?L"Final Wave!":L"A huge wave of zombies is approaching!",210,110,1140,92,43,0xff5033);
    }
    wstring prizeTitle()const{
        if(!firstClear)return L"";
        auto& id=stage().reward;
        for(size_t i=0;i<std::size(seeds);i++)if(seeds[i].id==id)return names[i];
        static const map<string,wstring> labels={
            {"taco",L"Taco"},{"powerupgadget",L"Power Up"},{"note_pirate",L"A note from the zombies"},
            {"mapgadget",L"World Map"},{"worldtrophy_pirate",L"Pirate Seas Trophy"},
            {"pinata_egypt",L"Ancient Egypt Pi\u00f1ata"},{"pinata_pirate",L"Pirate Seas Pi\u00f1ata"},
            {"upgrade_pf_slots_lvl1",L"Plant Food slot"},{"upgrade_sunshovel_lvl1",L"Shovel Bonus (+25%)"},
            {"upgrade_starting_sun_lvl1",L"+25 starting sun"},
            {"upgrade_pf_refresh",L"Plant Food refresh"},{"upgrade_wallnut_firstaid",L"Wall-nut First Aid"},
            {"worldtrophy_egypt",L"Ancient Egypt Trophy"},{"upgrade_7_slots",L"Seventh seed slot"},
            {"cherry_bomb",L"Cherry Bomb"},{"spikerock",L"Spikerock"},
            {"upgrade_sunshovel_lvl2",L"Shovel Boost (+25%)"},{"springbean",L"Spring Bean"},{"splitpea",L"Split Pea"},
            {"hotpotato",L"Hot Potato"},{"redstinger",L"Red Stinger"},{"laser_bean",L"Laser Bean"},
            {"pinata_cowboy",L"Wild West Pi\u00f1ata"},{"worldtrophy_cowboy",L"Wild West Trophy"},
            {"chilibean",L"Chili Bean"},{"peapod",L"Pea Pod"},{"note_cowboy",L"A note from the zombies"},
            {"phatbeet",L"Phat Beet"},{"moonflower",L"Moonflower"}};
        auto it=labels.find(id);
        return it==labels.end()?L"":it->second;
    }
    bool hasNextDay()const{
        return level+1<std::size(stages)&&stages[level+1].wi==world&&stages[level+1].day==stage().day+1&&unlocked(stageDay[level+1]);
    }
    void overlay(){
        bool won=page==Page::Won,paused=page==Page::Paused;
        box(0,0,W,H,0x080d19,0,won?.65f:.56f);
        wstring day=wstring(worlds[world])+L" - "+stageName(stage().day);
        if(won){
            spin("rays",683,245,665,float(elapsed*11),.53f);
            spin("rays",683,245,490,float(-elapsed*7),.34f);
            text(L"Level complete!",283,24,800,100,65,0xffdc5d);
            text(day,331,113,704,47,28);
            auto& id=stage().reward;
            float y=235+float(sin(elapsed*2.4)*4);
            if(!firstClear||id.empty())pic("star",602,y-80,162,160);
            else if(id.starts_with("pinata_")&&lookup(id+"/idle"))pose(id+"/idle",elapsed,683,y+72);
            else if(images.count("seed"+id)){
                pic("ready",560,y-76,246,155);
                pic("seed"+id,583,y-68,200,136);
            }else if(id=="taco"){
                pic("rewardtaco",553,y-70,219,140);
                pic("hotSauce",708,y-37,108,105);
            }else if(images.count("reward"+id))pic("reward"+id,577,y-76,212,152);
            else pic("star",602,y-80,162,160);
            text(prizeTitle(),344,310,678,58,35,0xffedab);
        }else{
            panel(385,131,596,491);topper(!paused);
            text(paused?L"Paused":L"The zombies won!",432,182,502,73,44,0xffde80);
            if(paused){
                frame("paper",452,267,462,90,28);
                text(day,461,269,444,83,31,0x473127,false);
            }else pic("brain",565,241,236,142);
        }
        btn(479,381,408,84,paused?L"Resume":won?L"Continue":L"Try again","green",34);
        if(!world&&won&&!hasNextDay())return;
        btn(479,481,408,80,practice()?L"Lessons":world?L"World map":won?L"Worlds":L"Skip tutorial","purple",31);
    }
    // One shared packet layout for hit tests and drawing. Order in the tray
    // also determines keyboard slots on the lawn.
    float seedX(int i)const{return stage().deck.size()>20?192.f+124*(i%6):244.f+131*(i%5);}
    float seedY(int i)const{return 191.f+98*(i/(stage().deck.size()>20?6:5));}
    static float slotY(int j){return 133.f+81*j;}
    int hoveredSeed()const{
        for(int j=0;j<int(deck.size());++j)if(inside(38,slotY(j),119,75))return deck[j];
        for(int i=0;i<int(stage().deck.size());++i)
            if(inside(seedX(i),seedY(i),119,75))return stage().deck[i];
        return -1;
    }
    void drawChoice(int k,float x,float y,bool chosen){
        bool hot=inside(x,y,119,75);
        pic(chosen?"chosen":"ready",x,y,119,75);
        pic("seed"+seeds[k].id,x+8,y+3,94,66);
        pic(chosen?"chosenPrice":"price",x+67,y+38,51,36);
        text(to_wstring(int(seeds[k].cost)),x+75,y+47,44,30,18,0x301800,false);
        if(chosen){
            box(x+2,y+2,115,71,0x0b190d,6,.46f);
            int order=1+int(find(deck.begin(),deck.end(),k)-deck.begin());
            disk(x+19,y+18,16,16,0x235512);disk(x+19,y+18,13,13,0x69b321);
            text(to_wstring(order),x+3,y+1,32,33,19);
        }
        if(hot)pic("selection",x-3,y-2,124,79);
    }
    void chooser(){
        ground(elapsed);
        box(0,0,W,H,0x0a1821,0,.28f);
        worldBar(wstring(worlds[world])+L"  -  "+stageName(stage().day));
        pic("return",21,9,84,76);
        strip("bank",1145,16,174,55);pic("sun",1126,1,82,82);
        text(to_wstring(sun),1200,15,105,55,31);
        int slots=traySize(),hover=hoveredSeed();
        box(26,116,143,slots*81+54,0x1d160e,18,.88f);
        for(int j=0;j<slots;++j){
            float y=slotY(j);
            if(j<int(deck.size()))drawChoice(deck[j],38,y,false);
            else{
                pic("packet",38,y,119,75,.51f);
                text(to_wstring(j+1),38,y,119,75,26,0xffecbf);
            }
        }
        text(to_wstring(deck.size())+L" / "+to_wstring(slots),28,slotY(slots)-4,139,36,23);
        panel(180,78,765,661);
        text(L"Choose Your Plants",236,104,653,65,41,0xffea9d);
        for(int i=0;i<int(stage().deck.size());++i){
            int k=stage().deck[i];
            drawChoice(k,seedX(i),seedY(i),find(deck.begin(),deck.end(),k)!=deck.end());
        }
        if(hover<0&&!deck.empty())hover=deck.back();
        bool full=int(deck.size())==slots;
        wstring hint=full?L"Click a seed to change your lineup":deck.empty()?L"Pick "+to_wstring(slots)+L" plants":
            L"Pick "+to_wstring(slots-deck.size())+(slots-deck.size()==1?L" more plant":L" more plants");
        text(hint,226,567,665,48,25,0xffe4ba);
        if(full)btn(403,618,316,76,L"Let's Rock!","green",34);
        else{strip("brown",403,618,316,76);text(L"Let's Rock!",403,615,316,76,34,0xcdb7a2);}
        // A live enemy lineup uses only breeds from this level.
        for(int i=0;i<int(previewEnemies.size());++i){
            auto b=previewEnemies[i];
            Enemy z{0,0,b,0,b->hp,b->armor,0,1};
            auto key=b->id+"/idle";if(!lookup(key))key=z.key();
            float x=i==0?1145.f:i==1?1030.f:1258.f,y=i==0?301.f:352.f;
            pic("shadow",x-48,y-14,96,29,.8f);
            pose(key,elapsed+i*.35,x,y,.93f,z.gear());
        }
        if(hover>=0){
            Plant plant{0,0,hover,seeds[hover].hp};
            if(hover==11)plant.anim="attack";
            pic("glow",1002,362,286,286,.8f);
            pic("shadow",1072,546,146,42);
            pose(plant.key(),elapsed,1145,570,1.56f);
            strip("bank",965,595,360,59);
            text(names[hover],973,594,344,60,30,0xffe699);
            auto& pool=stage().deck;
            int n=int(find(pool.begin(),pool.end(),hover)-pool.begin());
            auto key=n<10?to_wstring((n+1)%10):L"F"+to_wstring(n-9);
            int tenths=int(round(seeds[hover].recharge*stage().mult*10));
            auto wait=to_wstring(tenths/10)+(tenths%10?L"."+to_wstring(tenths%10):L"");
            text((n<20?L"Key "+key:L"Click packet")+L"   \u00b7   "+wait+L"s recharge",953,655,384,46,22);
        }
    }
    void draw(){
        begin();
        if(page==Page::Chooser)chooser();
        else if(page<Page::Play)menu();
        else{
            auto ui=screen;
            screen=D2D1::Matrix3x2F::Scale(fieldZoom,fieldZoom,D2D1::Point2F(1195,672))*ui;
            rt->SetTransform(screen);ground(age);actors();
            screen=ui;rt->SetTransform(screen);hud();if(page!=Page::Play)overlay();
        }
        end();
    }
    void pauseGame(){
        if(page!=Page::Play&&page!=Page::Paused)return;
        page=page==Page::Play?Page::Paused:Page::Play;audio.pause(page==Page::Paused);
    }
    void speed(){fast=!fast;audio.play(fast?"fastOn":"fastOff");}
    void go(Page p){
        // The host owns both the title and the atlas. Return in one step.
        if(embedded && p==Page::Worlds){page=Page::Title;return;}
        if(p==Page::Days)enterMap();
        if(p==Page::Worlds)spread=world/4;
        audio.pause(false);page=p;audio.play("click");
        if(embedded && p==Page::Days){
            audio.track("");mapAudio(true);
        }else audio.track(p==Page::Title||p==Page::News?"title":"space");
    }
    void escape(){
        if(mapHeld){dropMap(true);ReleaseCapture();return;}
        if(page==Page::Play&&selected!=-1){
            if(selected==-3)audio.play("foodDisarm");
            selected=-1;return;
        }
        if(page==Page::Play||page==Page::Paused){pauseGame();return;}
        if(page==Page::Chooser){go(Page::Days);return;}
        if(page!=Page::Title)go(page==Page::Days?Page::Worlds:page>=Page::Won?Page::Days:Page::Title);
    }
    void choose(int j){
        if(selected==-3&&food>0&&done.contains("cowboy20")&&!stage().belt&&
           j>=0&&j<int(cooldown.size())&&cooldown[j]>0){
            --food;cooldown[j]=0;selected=-1;audio.play("food");return;
        }
        if(j>=0&&j<int(deck.size())&&cooldown[j]<=0&&(stage().belt||sun>=seeds[deck[j]].cost)){
            if(selected==-3)audio.play("foodDisarm");
            selected=selected==j?-1:j;
            audio.play(selected==j&&deck[j]==18?"Play_SpringBean_Select":"seed");
        }
    }
    void skipLessons(){
        skippedTutorial=true;saveProgress();go(Page::Worlds);
    }
    void click(){
        if(page<Page::Play&&page!=Page::Title&&inside(16,5,94,86)){escape();return;}
        switch(page){
        case Page::Title:
            if(inside(582,596,202,74)){
                int lesson=nextLesson();
                if(lesson>=0){audio.play("play");start(lesson);}
                else{world=0;go(Page::Worlds);}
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
        case Page::Worlds:
            if(inside(465,665,110,96))turn(-1);
            else if(inside(795,665,110,96))turn(1);
            else for(int j=0;j<4;j++)if(inside(60+j*315,84,300,578)){world=spread*4+j;go(Page::Days);break;}
            return;
        case Page::Days:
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
            if(inside(403,618,316,76))beginBattle();
            else pickSeed(hoveredSeed());
            return;
        case Page::Play:
            if(planning&&inside(537,13,292,76)){startHorde();return;}
            if(!world&&!embedded&&inside(996,14,198,58)){skipLessons();return;}
            if(inside(1284,8,72,72)){pauseGame();return;}
            if(inside(1205,8,72,72)){speed();return;}
            if(boss.dying)return;
            if(inside(1255,664,96,96)){
                if(selected==-3)audio.play("foodDisarm");
                selected=selected==-2?-1:-2;return;
            }
            if(!planning&&inside(0,680,206,88)&&food>0){
                selected=selected==-3?-1:-3;
                audio.play(selected==-3?"foodArm":"foodDisarm");return;
            }
            if(inside(5,87,packetWidth(),packetStep()*deck.size())){choose(int((my-87)/packetStep()));return;}
            for(int i=int(drops.size())-1;i>=0;--i){
                auto d=drops[i];if(hypot(d.x-fieldX(mx),d.y-fieldY(my))>(d.value?52:39))continue;
                if(d.value){sun+=d.value;fx("sun",4);}
                else{if(food>=foodSlots)continue;++food;audio.play("foodPickup");}
                drops.erase(drops.begin()+i);return;
            }
            use(col(),lane());return;
        default:
            if(inside(479,381,408,84)){
                if(page==Page::Paused)pauseGame();
                else if(page==Page::Lost)start(level);
                else if(hasNextDay())start(level+1);
                else if(stage().boss&&world<worldCount&&unlocked(lastStop()+1)){
                    ++world;
                    if(host.changeWorld)host.changeWorld(world);
                    go(Page::Days);
                }
                else if(world)go(Page::Days);
                else go(Page::Worlds);
            }else if(inside(479,481,408,80)&&(world||page!=Page::Won||hasNextDay())){
                if(!world && !embedded){
                    if(page!=Page::Won)skipLessons();
                    else go(Page::Worlds);
                }else go(Page::Days);
            }
        }
    }
};
