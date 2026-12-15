#define PORT_TEST
#include "window.cpp"
#include <fstream>
#include <iostream>

static void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
static void selectTestPlants(Game& g){
    check(g.scene==Scene::chooser && g.packetCount==0 && g.selected==Kind::none &&
        std::all_of(g.packetOrder.begin(),g.packetOrder.end(),[](int k){return k==-1;}),"Preselected packets");
    g.beginDefense();check(g.scene==Scene::chooser,"Empty tray accepted");
    for(int i=0;i<g.requiredPackets();++i)g.togglePacket(i);
    check(g.packetCount==g.requiredPackets(),"Manual selection failed");
}
static void frame(View& v,const std::filesystem::path& path={},int width=1024,int height=768) {
    v.compose(width,height);
    Bitmap& bmp=*v.framebuffer.bitmap;
    // The Almanac has a flat cream reading panel. Sample across all
    // quadrants to distinguish a painted card from an empty surface.
    auto bits=static_cast<const uint32_t*>(v.framebuffer.bits);
    uint32_t first=bits[(height/2)*width+width/2];
    int different=0;
    for(int y=1;y<16;++y)for(int x=1;x<16;++x)
        different+=bits[(height*y/16)*width+width*x/16]!=first;
    check(different>=6,"Empty scene buffer");
    if(!path.empty()){
        const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        check(bmp.Save(path.c_str(),&png)==Ok,"Could not save frame");
    }
}
static void verifyMummyDamage();
static void verifyContact();
static void verifyDesert();
static void verifyPlantColors(){
    // The pale masks in the atlas are colored by their parent PAM layers.
    // Check assembled, opaque pixels on poses with open eyes.
    struct Palette {int id,minimumBlack;};
    constexpr Palette poses[]={{twinIdle,100},{twinAttack,100},{threeIdle,300},
                               {threeAttack,200},{doubleSunIdle,30},{doubleSunBloom,30}};
    for(auto [id,minimum]:poses){
        Clip clip(id);
        auto pixels=clip.decode(clip.order[0]);
        int dark=0,light=0;
        for(auto px:pixels)if((px>>24)>200){
            int b=px&255,g=(px>>8)&255,r=(px>>16)&255;
            dark+=std::max({b,g,r})<32;
            light+=std::min({b,g,r})>210;
        }
        check(dark>=minimum,"Missing dark PAM tint on plant face");
        check(light>0,"Missing plant highlights");
    }
}
static void verifyPultTimelines(){
    const Clip plain(cabbageIdle),blink(cabbageIdle2),corn(kernelIdle),melon(melonIdle);
    check(plain.count==120 && blink.count==120 && corn.count==60 && melon.count==41 &&
          plain.fps==30 && blink.fps==30 && corn.fps==30 && melon.fps==30,"Pult idle duration");
    // The alternate take ends with a subpixel brow shift. Allow one pixel
    // of aggregate channel error across the entire frame at a loop boundary.
    auto seam=[](const Clip& a,const Clip& b){
        auto end=a.decode(a.order[a.count-1]),start=b.decode(b.order[0]);
        if(a.width!=b.width || a.height!=b.height || a.pivotX!=b.pivotX || a.pivotY!=b.pivotY)return false;
        int delta=0;
        for(size_t i=0;i<end.size();++i)for(int n=0;n<32;n+=8)
            delta+=std::abs(int((end[i]>>n)&255)-int((start[i]>>n)&255));
        return delta<=4*255;
    };
    check(seam(plain,blink) && seam(blink,plain),"Cabbage idle seam");
    check(plain.decode(plain.order[64])!=blink.decode(blink.order[64]),"Missing cabbage blink");
    for(double speed:{1.,1.5}){
        Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=11;g.start(21);
        g.plants={};g.graves={};g.zombies.clear();g.time=37.31;
        int steps=speed==1.?1:2;
        double dt=speed/(60.*steps);
        for(int i=0;i<4;++i){
            auto& p=g.plants[i];
            p={i==0?Kind::cabbage:i==3?Kind::melon:Kind::kernel,300,60,dt,12.78+i};
            p.swing=i==2;
        }
        g.updatePlants(dt);
        for(int i=0;i<4;++i)check(g.plants[i].idleTime()==0. && !g.plants[i].motion,"Attack to idle");
        for(int tick=0;tick<=int(480*steps/speed);++tick){
            int pose=int(tick*speed/(2*steps));
            auto t=g.plants[0].idleTime();
            check(View::cabbageRest(t)==(pose%240<120?cabbageIdle:cabbageIdle2),"Cabbage idle selection");
            for(int i=0;i<4;++i){
                auto& clip=i==0?(pose%240<120?plain:blink):i==3?melon:corn;
                check(clip.index(g.plants[i].idleTime(),true)==clip.order[pose%clip.count],"Pult clock drift");
            }
            g.updatePlants(dt);
        }
        for(int i:{0,1,3}){
            auto& p=g.plants[i];
            p.boost=(i==0?cabbageBoostFrames/30.:i==1?kernelFoodDuration:melonFoodDuration)-dt;
            p.released=i==3?int(std::size(melonMarkers)):1;
        }
        g.updatePlants(dt);
        for(int i:{0,1,3})check(g.plants[i].boost<0 && g.plants[i].idleTime()==0.,"Plant Food to idle");
    }
}
static void lawnFrames(const std::filesystem::path& dir){
    verifyPlantColors();
    verifyPultTimelines();
    View v(std::filesystem::path{});auto& g=v.game;
    g.profile.cleared=4;g.profile.mapUnlocked=true;g.profile.egyptCleared=11;
    g.start(5);g.scene=Scene::lawn;g.time=38;g.graves={};g.plants={};g.zombies.clear();
    constexpr int rows[][4]={{0,1,2,3},{7,10,2,5},{4,12,13,6},{8,11,0,7},{1,0,6,8}};
    for(int row=0;row<5;++row){
        for(int col=0;col<4;++col){
            int t=row*9+col;
            g.plants[t]={Kind(rows[row][col]),4000,4,0,25};
        }
        for(int i=0;i<2;++i){
            int armor=i==0?std::min(row,3):0;
            Zombie z{row,armor,Game::cx(row*9+5+2*i),270,.27+row*.14,false,0,0,i==1 || row==4};
            z.ra=i && row==1;z.raiser=i && row==2;z.explorer=z.torch=i && row==3;z.pharaoh=i && row==4;
            z.hp=Game::bodyHealth(z)+(armor==1?coneHealth:armor==2?bucketHealth:0);
            g.zombies.push_back(z);
        }
    }
    v.spriteCache.checkProportions=true;
    frame(v,dir/L"lawn-scale.png",1600,900);
    frame(v,dir/L"lawn-scale-classic.png");

    // Release using the actual event markers and let combat find bite range.
    g.plants={};g.zombies.clear();
    for(int row=0;row<5;++row){
        int t=9*row+5;
        g.plants[t]={Kind::nut,4000,4,0,25};
        Zombie z{row,row%3,Game::cx(t)+46,zombieHealth,0,false,0,0,row>=2};
        if(z.armor)z.hp+=z.armor==1?coneHealth:bucketHealth;
        z.id=++g.nextId;
        g.zombies.push_back(z);
    }
    for(int i=0;i<100;++i)g.updateCombat(1./60);
    constexpr Kind ranged[]={Kind::pea,Kind::repeater,Kind::cabbage,Kind::kernel,Kind::melon};
    constexpr double remaining[]={plantAttackDuration-plantAttackRelease,(twinAttackFrames-twinFire)/30.,
        (cabbageAttackFrames-lobFrame)/30.,kernelAttackDuration-kernelRelease/30.,melonAttackDuration-melonRelease/30.};
    for(int row=0;row<5;++row){
        check(g.zombies[row].eating,"Bite range on calibration lawn");
        g.plants[9*row+1]={ranged[row],300,4,remaining[row]+.015,25};
    }
    g.updatePlants(1./60);
    check(g.peas.size()==3 && g.cabbages.size()==1 && g.missiles.size()==2,"Release markers on calibration lawn");
    frame(v,dir/L"lawn-contact.png",1600,900);
    g.plants={};g.zombies.clear();g.peas.clear();g.cabbages.clear();g.missiles.clear();
    // Idle, windup, last loaded pose, follow-through. Include both payloads.
    constexpr Kind types[]={Kind::cabbage,Kind::kernel,Kind::kernel,Kind::melon};
    constexpr int event[]={lobFrame,kernelRelease,kernelRelease,melonRelease};
    constexpr double length[]={cabbageAttackFrames/30.,kernelAttackDuration,butterAttackDuration,melonAttackDuration};
    for(int r=0;r<4;++r)for(int c=0;c<4;++c){
        auto& p=g.plants[(r+1)*9+c*2+1-(r%2)];
        int tick=event[r]+(c==1?-6:c==2?-1:4);
        p={types[r],300,4,c?length[r]-tick/30.:0.,8.};
        p.swing=r==2;
    }
    frame(v,dir/L"lawn-pults.png",1600,900);
    check(v.spriteCache.proportionChecks>=75,"Missing sprite checks");
    std::cout<<"Verified original proportions on "<<v.spriteCache.proportionChecks<<" rendered sprites.\n";
}
// Optional native preview. Sample the original 30 Hz poses from a 60 Hz lawn.
static void pultPreview(){
    View v(std::filesystem::path{});auto& g=v.game;
    g.profile.cleared=4;g.profile.mapUnlocked=true;g.profile.egyptCleared=11;
    g.start(5);g.scene=Scene::lawn;g.time=38;g.graves={};g.plants={};g.zombies.clear();
    constexpr Kind types[]={Kind::cabbage,Kind::kernel,Kind::melon};
    for(int i=0;i<3;++i)g.plants[19+2*i]={types[i],300,60,1./60.,14.+i};
    g.updatePlants(1./60);
    std::ofstream video("work/pult-idle.bgra",std::ios::binary);
    v.spriteCache.checkProportions=true;
    constexpr int w=816,h=288;
    for(int i=0;i<240;++i){
        frame(v,{},1920,1080);
        auto center=v.onScreen(Game::cx(21)-15,Game::cy(21)-21);
        int x=int(std::lround(v.viewport.x+center.X*v.viewport.scale))-w/2;
        int y=int(std::lround(v.viewport.y+center.Y*v.viewport.scale))-h/2;
        check(x>=0 && y>=0 && x+w<=1920 && y+h<=1080,"Invalid pult capture area");
        auto pixels=static_cast<const char*>(v.framebuffer.bits);
        for(int row=y;row<y+h;++row)video.write(pixels+4*(1920*row+x),4*w);
        for(int j=0;j<2;++j){g.time+=1./60;g.updatePlants(1./60);}
    }
    video.close();check(bool(video),"Pult preview write failed");
    std::cout<<"Rendered 240 idle poses per pult at 1080p.\n";
}
static void injuryFrames(){
    const auto path=std::filesystem::temp_directory_path()/(L"pvz2-damage-"+std::to_wstring(GetCurrentProcessId())+L".dat");
    View v(path);auto& g=v.game;g.profile.cleared=4;g.profile.mapUnlocked=true;g.profile.egyptCleared=2;
    g.start(5);g.scene=Scene::lawn;g.time=60;
    for(int armor:{1,2})for(int state=0;state<5;++state){
        double hp=armor==1?coneHealth:bucketHealth;
        Zombie z{armor-1,armor,350.+142*state,zombieHealth+hp,.48,false,0,0,true};
        g.strike(z,state<3?.38*state*hp:state==3?hp:hp+109);
        z.flash=0;g.zombies.push_back(z);
    }
    for(int row=2;row<=4;++row)for(int col=0;col<5;++col){
        Zombie z{row,col==0?3:0,350.+142*col,270,.32,false,0,0,true};
        z.ra=col==1;z.raiser=col==2;z.explorer=z.torch=col==3;z.pharaoh=col==4;
        z.hp=Game::bodyHealth(z);
        if(row>=3)g.strike(z,z.hp*.42);
        if(row==4)g.strike(z,z.hp*.65);
        z.flash=0;g.zombies.push_back(z);
    }
    for(auto& piece:g.debris)piece.age=.39;
    frame(v,L"work/injuries.png",1600,900);
    g.debris.clear();
    frame(v,L"work/damage.png",1600,900);
    verifyMummyDamage();verifyContact();verifyDesert();
}
struct Player {
    View& v; HWND window;
    void syncLayout(){
        RECT r{};GetClientRect(window,&r);v.viewport=Layout(r.right,r.bottom);
    }
    void key(WPARAM code){SendMessageW(window,WM_KEYDOWN,code,0);}
    void pointer(UINT msg,double x,double y){
        RECT r{};GetClientRect(window,&r);Layout l(r.right,r.bottom);
        SendMessageW(window,msg,msg==WM_LBUTTONDOWN?MK_LBUTTON:0,
            MAKELPARAM(int(std::round(l.x+x*l.scale)),int(std::round(l.y+y*l.scale))));
    }
    void click(double x,double y){pointer(WM_LBUTTONDOWN,x,y);pointer(WM_LBUTTONUP,x,y);}
    void fieldClick(double x,double y){syncLayout();auto p=v.onScreen(x,y);click(p.X,p.Y);}
    void button(Action action){
        if(v.game.presentingChoices())key(VK_SPACE);
        syncLayout();
        for(auto& b:v.buttons())if(b.action==action && b.enabled){click(b.box.X+b.box.Width/2,b.box.Y+b.box.Height/2);return;}
        throw std::runtime_error("Button unexpectedly unavailable");
    }
    void plant(Kind k,int tile,bool drag=false){
        syncLayout();auto target=v.onScreen(Game::cx(tile),Game::cy(tile));
        auto r=k==Kind::food?v.foodBox():k==Kind::shovel?v.shovelBox():v.seedBox(v.game.packetSlot(int(k)));
        double x=r.X+r.Width/2,y=r.Y+r.Height/2;
        if(drag) {pointer(WM_LBUTTONDOWN,x,y);pointer(WM_MOUSEMOVE,target.X,target.Y);
                  pointer(WM_LBUTTONUP,target.X,target.Y);}
        else {click(x,y);click(target.X,target.Y);}
    }
    void handlePowers(){
        auto& g=v.game;syncLayout();
        if(g.showing)return;
        auto victim=std::find_if(g.zombies.begin(),g.zombies.end(),[](auto& z){
            return z.hp>0 && !z.headless && z.x<978;
        });
        if(victim==g.zombies.end())return;
        if(g.activePower<0){
            int n=g.powerLesson()?g.demonstration:g.wave%3;
            auto r=v.powerBox(n);click(r.X+38,r.Y+38);
        }
        double x=victim->x,y=Game::targetY(*victim);auto screen=v.onScreen(x,y);
        if(g.activePower==0)click(screen.X,screen.Y);
        if(g.activePower==1){
            double dx=victim->lift>0?70:0,dy=victim->lift>0?0:-62;
            pointer(WM_LBUTTONDOWN,screen.X,screen.Y);
            pointer(WM_MOUSEMOVE,screen.X+dx,screen.Y+dy);
            pointer(WM_LBUTTONUP,screen.X+dx,screen.Y+dy);
        }
        if(g.activePower==2){
            if(g.holding)pointer(WM_LBUTTONUP,screen.X,screen.Y);
            pointer(WM_LBUTTONDOWN,screen.X-60,screen.Y);
        }
    }
    bool pickPair(bool equal=true){
        auto& g=v.game;
        if(g.firstCard)return false;
        // A pickup over a face-down card takes priority. Click any visible
        // treasure first, so the next two clicks always target the pair.
        for(auto it=g.treasure.rbegin();it!=g.treasure.rend();++it)if(it->travel<0)fieldClick(it->x(),it->y());
        for(auto& a:g.cards)if(a.selectable() && a.x<1000)for(auto& b:g.cards)
            if(b.id>a.id && b.selectable() && b.x<1000 && (a.symbol==b.symbol)==equal){
                fieldClick(a.x,Game::cardY(a.row));
                check(g.firstCard==a.id,"Could not flip first card");
                fieldClick(b.x,Game::cardY(b.row));
                check(g.secondCard==b.id,"Could not flip second card");
                return true;
            }
        return false;
    }
    void defendBelt(){
        auto& g=v.game;
        std::array<double,5> risk{};
        std::array<double,5> nearX{1180,1180,1180,1180,1180};
        bool boosting=false;
        for(int i=0;i<45;++i){
            auto& p=g.plants[i];
            boosting|=p.boost>=0;
            if(p.kind==Kind::cabbage || p.kind==Kind::bloomerang || p.kind==Kind::repeater)risk[i/9]-=600;
            if(p.kind==Kind::bonk)risk[i/9]-=300;
        }
        int total=0;
        for(auto& z:g.zombies)if(z.hp>0){
            nearX[z.row]=std::min(nearX[z.row],z.x);
            risk[z.row]+=std::min(1100.,z.hp*.5)+(z.torch?800:0);
            total+=int(z.hp);
        }
        int row=0;
        for(int r=0;r<5;++r){
            risk[r]+=(1180-nearX[r])*2+(g.mowers[r].used?450:0);
            if(risk[r]>risk[row])row=r;
        }
        if(g.food && !boosting && (nearX[row]<800 || (total>3000 && nearX[row]<920))){
            int best=-1;double score=0;
            for(int i=0;i<45;++i){
                Kind k=g.plants[i].kind;
                if(k==Kind::cabbage && g.zombies.size()>5 && score<1800){score=1800;best=i;}
                if(k==Kind::iceberg && g.wave>=14 && total>5000 && score<1650 && std::any_of(g.zombies.begin(),g.zombies.end(),[](auto& z){return z.torch;})){score=1650;best=i;}
                if(k==Kind::bonk && std::abs(Game::cx(i)-nearX[row])<85 && std::abs(row-i/9)<=1){best=i;score=2500;}
                if(i/9!=row || Game::cx(i)>nearX[row])continue;
                if(k==Kind::repeater && score<1200){best=i;score=1200;}
                if(k==Kind::bloomerang && score<1100){best=i;score=1100;}
            }
            if(best>=0){plant(Kind::food,best,true);return;}
        }
        if(!g.spawned)return;
        for(int n=0;n<g.packetCount && g.beltY[n]<595;++n){
            auto k=Kind(g.packetOrder[n]);
            bool support=k==Kind::iceberg || k==Kind::nut;
            if(support && nearX[row]>805)continue;
            if(k==Kind::bonk && nearX[row]>965)continue;
            for(int j=0;j<5;++j){
                int r=(row+j)%5;
                if(support && j)break;
                for(int c=0;c<8;++c){
                    int tile=r*9+(support?8-c:k==Kind::bonk?5-c:c);
                    if(tile<r*9 || !g.validTile(tile,k) || Game::cx(tile)>nearX[r]-15)continue;
                    plant(k,tile,true);return;
                }
            }
        }
    }
    void fixedBank(){
        auto& g=v.game;
        if(g.activePower==0){handlePowers();return;}
        const bool lob=g.stage==21;
        int dest=2;
        std::array<double,5> danger{},x{};
        x.fill(1200);
        int enemies=0;
        for(auto& z:g.zombies)if(z.hp>0 && z.x<1085){
            ++enemies;
            x[z.row]=std::min(x[z.row],z.x);danger[z.row]+=z.hp*.45+(1100-z.x)*(z.torch?4:1.7);
            if(z.x<435 && z.frozen<=0 && z.butter<=0 && g.profile.coins>=800){
                auto r=v.powerBox(0);click(r.X+38,r.Y+38);click(r.X+38,r.Y+38);
                fieldClick(z.x,Game::targetY(z));return;
            }
        }
        for(int t=0;t<45;++t){
            auto k=g.plants[t].kind;
            if(k==Kind::three)for(int d:{-1,0,1}){
                int row=t/9+d;if(row>=0 && row<5)danger[row]-=260;
            }
            if(k==Kind::pea || k==Kind::kernel || k==Kind::cabbage || k==Kind::melon || k==Kind::repeater || k==Kind::bloomerang || k==Kind::bonk)
                danger[t/9]-=k==Kind::melon?710:k==Kind::repeater?520:310;
        }
        double best=-1e6;
        for(int r=0;r<5;++r)if(danger[r]>best){best=danger[r];dest=r;}
        int income=g.count(Kind::flower)+2*g.count(Kind::twinSun);
        auto use=[&](Kind k,int row=-1){
            for(int t=0;t<45;++t)if((row<0 || t/9==row) && g.plants[t].kind==k && g.validTile(t,Kind::food)){
                plant(Kind::food,t,true);return true;
            }
            return false;
        };
        if(g.food){
            if(enemies>=4 && (use(Kind::melon) || use(Kind::three) || use(Kind::kernel)))return;
            if(income<9 && (use(Kind::twinSun) || use(Kind::flower)))return;
            if(x[dest]<790 && (use(Kind::bloomerang,dest) || use(Kind::repeater,dest) || use(Kind::pea,dest) || use(Kind::cabbage)))return;
        }
        auto place=[&](Kind k,int row,int first,int last){
            if(!g.ready(k))return false;
            for(int col=first;col<=last;++col)if(g.validTile(row*9+col,k)){
                plant(k,row*9+col,true);return true;
            }
            return false;
        };
        if(x[dest]<900){
            int c=std::clamp(int((x[dest]-Game::left)/Game::cell-.5),3,7);
            if(place(Kind::iceberg,dest,c-1,c) || (x[dest]<720 && place(Kind::nut,dest,4,c)))return;
        }
        if(income<10 && (income<3 || x[dest]>841 || best<130 || g.sun>175)){
            for(int r:{2,1,3,0,4})if(place(Kind::twinSun,r,1,2) || place(Kind::flower,r,1,1))return;
        }
        if(!g.spawned)return;
        if(place(Kind::melon,dest,0,4) || place(Kind::three,std::clamp(dest,1,3),0,3))return;
        if(x[dest]<860 && place(Kind::bonk,dest,4,5))return;
        if(g.sun>=100 && (best>40 || g.sun>=425 || income>=8 || x[dest]<970)){
            if(g.stage==20 && best<100 && g.count(Kind::three)<3 && g.sun<300)return;
            if(lob && best<150 && income>=6 && g.sun<325 && g.count(Kind::melon)<4)return;
            if(place(Kind::bloomerang,dest,0,4) || place(Kind::repeater,dest,0,4) ||
               place(Kind::kernel,dest,0,4) || place(Kind::cabbage,dest,0,4) || place(Kind::pea,dest,0,4))return;
        }
        if(g.sun>=200)place(Kind::nut,dest,5,5);
    }
    void defendEgypt(){
        if(v.game.memoryDay()){pickPair();return;}
        if(v.game.powerDay()){handlePowers();return;}
        auto& g=v.game;
        syncLayout();
        for(auto& l:g.leaves)if(l.travel<0 && g.food<g.foodCapacity())fieldClick(l.x,l.y);
        for(size_t i=g.suns.size();i>0;--i){
            auto d=g.suns[i-1];auto q=v.onScreen(d.x,d.y);
            if(q.Y<=82 || q.Y>=675)continue;
            // Check the actual client pixel before attempting to collect.
            auto& l=v.viewport;
            q=l.point(std::lround(l.x+q.X*l.scale),std::lround(l.y+q.Y*l.scale));
            auto buttons=v.buttons();
            if(std::none_of(buttons.begin(),buttons.end(),[&](auto& b){return v.buttonAt(b,q.X,q.Y);}))click(q.X,q.Y);
        }
        if(g.beltDay()){defendBelt();return;}
        if(g.presetDay()){fixedBank();return;}
        if(g.protectDay()){
            auto position=[&](int r){
                for(int t=r*9;t<r*9+9;++t)if(g.endangered[t])return t;
                return r*9+2;
            };
            if(g.activePower==0){handlePowers();return;}
            if(g.profile.coins>=gameData::powerRule[0].price)for(const auto& z:g.zombies){
                int t=position(z.row);
                if(!g.endangered[t] || z.hp<=0 || z.frozen>0 || z.x>Game::cx(t)+(z.torch?130:84))continue;
                if(g.plants[t+1].kind==Kind::nut && !z.torch)continue;
                auto r=v.powerBox(0);click(r.X+38,r.Y+38);click(r.X+38,r.Y+38);
                fieldClick(z.x,Game::targetY(z));return;
            }
            if(g.ready(Kind::buster)){
                for(int t=0;t<45;++t)if(g.validTile(t,Kind::buster)){plant(Kind::buster,t,true);return;}
            }
            int wall=-1,atRisk=-1;
            double most=10000,closest=10000;
            for(auto& z:g.zombies){
                auto t=position(z.row);
                double dx=z.x-Game::cx(t);
                if(z.torch && z.x<1010 && g.ready(Kind::iceberg)){
                    for(int i=t+1;i<z.row*9+9;++i)if(g.validTile(i,Kind::iceberg) && Game::cx(i)<=z.x){
                        plant(Kind::iceberg,i,true);return;
                    }
                }
                if(!g.endangered[t])continue;
                if(g.validTile(t+1,Kind::nut) && dx<most){most=dx;wall=t+1;}
                if(z.frozen<=0 && dx<closest){closest=dx;atRisk=t;}
            }
            if(wall>=0 && most<290 && g.ready(Kind::nut)){plant(Kind::nut,wall,true);return;}
            if(atRisk>=0 && closest<240 && g.ready(Kind::iceberg)){
                for(int t=atRisk/9*9+8;t>atRisk;--t)if(Game::cx(t)<Game::cx(atRisk)+closest+28 && g.validTile(t,Kind::iceberg)){
                    plant(Kind::iceberg,t,true);return;
                }
            }
            if(g.food && atRisk>=0 && closest<205){
                if(g.plants[atRisk+1].kind==Kind::nut && g.plants[atRisk+1].hp<1300 && g.validTile(atRisk+1,Kind::food)){
                    plant(Kind::food,atRisk+1,true);return;
                }
                if(g.plants[atRisk+1].kind!=Kind::nut){
                    for(int t=atRisk-1;t>=atRisk/9*9;--t)if((g.plants[t].kind==Kind::pea || g.plants[t].kind==Kind::cabbage) && g.validTile(t,Kind::food)){
                        plant(Kind::food,t,true);return;
                    }
                }
            }
            if(g.ready(Kind::nut) && g.sun>=200)for(int row:{2,0,4,1,3}){
                int t=position(row);
                if(g.endangered[t] && g.validTile(t+1,Kind::nut)){plant(Kind::nut,t+1,true);return;}
            }
        }
        if(g.level().seeds>=6){
            // Use the zero-cost freeze against a lit torch. Spend a leaf on
            // a whole-board freeze when a packed flag wave reaches the lawn.
            for(auto& z:g.zombies)if(z.torch && z.x<1060 && g.ready(Kind::iceberg)){
                for(int t=z.row*9+8;t>=z.row*9;--t)if(Game::cx(t)<=z.x && g.validTile(t,Kind::iceberg)){
                    plant(Kind::iceberg,t,true);return;
                }
            }
            if(g.food && g.zombies.size()>=6 && g.wave+1==g.level().waves){
                for(int t=0;t<45;++t)if(g.plants[t].kind==Kind::iceberg && g.plants[t].boost<0 && g.plants[t].motion<=0){
                    plant(Kind::food,t,true);return;
                }
            }
        }
        if(g.stage>=12 && g.food>0){
            for(int i=0;i<45;++i)if(g.plants[i].kind==Kind::bonk && g.plants[i].boost<0){
                int targets=0;
                for(auto& z:g.zombies)if(std::abs(i/9-z.row)<=1 && std::abs(Game::cx(i)-z.x)<90)targets+=z.hp>800?4:1;
                if(targets>=4){plant(Kind::food,i,true);return;}
            }
        }
        if(g.stage>=10 && g.food>0 && g.zombies.size()>=9 &&
           std::count_if(g.zombies.begin(),g.zombies.end(),[](auto& z){return z.x<1040;})>=7){
            bool volley=false;int lobber=-1;
            for(int i=0;i<45;++i)if(g.plants[i].kind==Kind::cabbage){
                if(g.plants[i].boost>=0)volley=true;
                else lobber=i;
            }
            if(!volley && lobber>=0){plant(Kind::food,lobber,true);return;}
        }
        const bool flagSoon=g.stage>=10 && g.wave+1<g.level().waves && g.wave+5>=g.level().waves;
        int target=-1;double nearest=1e6;
        std::array<int,5> threats{};
        for(const auto& z:g.zombies)if(z.x<1090 && z.hp>0)++threats[z.row];
        for(auto& z:g.zombies){
            if(z.hp<=0)continue;
            int actors=0,pea=-1;
            for(int i=z.row*9;i<z.row*9+9;++i){
                auto& p=g.plants[i];if(Game::cx(i)>=z.x)continue;
                if(p.kind==Kind::pea || p.kind==Kind::cabbage || p.kind==Kind::repeater){actors+=p.kind==Kind::repeater?2:1;if(p.boost<0)pea=i;}
                if(p.kind==Kind::mine)actors+=3;
            }
            if(g.stage>=10 && z.x>415 && z.x<680 && z.frozen<=0 && z.hp>180 && !Game::inStorm(z)){
                for(int t=z.row*9+8;t>=z.row*9;--t)if(g.validTile(t,Kind::nut) && Game::cx(t)<z.x && Game::cx(t)>z.x-123){
                    if(g.ready(Kind::nut) && actors>0){plant(Kind::nut,t,true);return;}
                    if(g.ready(Kind::iceberg)){plant(Kind::iceberg,t,true);return;}
                }
            }
            if(g.food && pea>=0 && z.x<1010 && (z.x<Game::cx(pea)+175 || (z.torch && z.x<790) ||
                (!flagSoon && (z.hp>500 || (g.stage>=10 && threats[z.row]>=3 && z.x<820))))){
                plant(Kind::food,pea,true);return;
            }
            double danger=z.x+430*actors-(z.hp>500?200:0);
            if(g.stage>=10)danger-=std::min(4,std::max(0,threats[z.row]-1))*145+(g.mowers[z.row].used?180:0);
            if(danger<nearest){nearest=danger;target=z.row;}
        }
        if(g.food && (g.stage<10?g.count(Kind::pea)<7:g.wave<6 && g.count(Kind::flower)<9)){
            for(int i=0;i<45;++i)if(g.plants[i].kind==Kind::flower && g.plants[i].boost<0){
                plant(Kind::food,i,true);return;
            }
        }
        if(target>=0 && nearest<1110 && g.ready(Kind::mine) && !g.ready(Kind::pea) && g.stage<10){
            for(int c=3;c>0;--c)if(g.validTile(target*9+c,Kind::mine)){plant(Kind::mine,target*9+c,true);return;}
        }
        if(g.ready(Kind::flower) && g.count(Kind::flower)<(g.stage>=10?9:6) && (nearest>940 || g.sun>=150 || g.count(Kind::flower)<2)){
            for(int i=0;i<10;++i){
                int t=(i%5)*9+(g.stage>=10?(i/5)*3+1:i/5);if(g.validTile(t,Kind::flower)){plant(Kind::flower,t,true);return;}
            }
        }
        if(g.stage>=12 && target>=0 && g.ready(Kind::bonk) && g.sun>=200 && nearest>1120){
            for(int r=0;r<5;++r){
                int t=9*((r+target)%5)+3;
                if(g.validTile(t,Kind::bonk)){plant(Kind::bonk,t,true);return;}
            }
        }
        if(g.stage>=10 && target>=0 && g.ready(Kind::nut) && g.sun>=150 && nearest>1200){
            for(int i=0;i<5;++i){
                int t=9*((target+i)%5)+5;
                if(g.validTile(t,Kind::nut) && g.plants[t-1].kind!=Kind::nut){plant(Kind::nut,t,true);return;}
            }
        }
        // Save 200 sun for Repeaters once every lane has a lobber. Buying
        // Cabbage-pults whenever the bank hits 100 starves the flag defense.
        if(g.stage==13 && target>=0 && g.count(Kind::cabbage)>=5 && nearest>910 && g.sun<200 &&
           g.packetSlot(int(Kind::repeater))>=0 && !g.graveAhead(target*9))return;
        if(target>=0 && g.ready(Kind::repeater) && (!g.graveAhead(target*9) || g.count(Kind::cabbage)>=5)){
            for(int c=0;c<=4;++c)if(g.validTile(target*9+c,Kind::repeater)){plant(Kind::repeater,target*9+c,true);return;}
        }
        if(target>=0 && g.level().seeds>=5 && g.ready(Kind::cabbage) && (g.graveAhead(target*9) || !g.ready(Kind::pea) || g.count(Kind::cabbage)<3)){
            for(int c=g.stage>=10?0:1;c<=5;++c)if(g.validTile(target*9+c,Kind::cabbage)){plant(Kind::cabbage,target*9+c,true);return;}
        }
        if(target>=0 && g.ready(Kind::pea)){
            for(int c=g.stage>=10?0:1;c<=5;++c)if(g.validTile(target*9+c,Kind::pea)){plant(Kind::pea,target*9+c,true);return;}
        }
        if(g.stage<10 && target>=0 && nearest<870 && g.ready(Kind::nut) && g.validTile(target*9+4,Kind::nut))plant(Kind::nut,target*9+4,true);
    }
    void help(){
        auto& g=v.game;
        syncLayout();
        for(size_t n=g.suns.size();n>0;--n){
            auto d=g.suns[n-1];auto p=v.onScreen(d.x,d.y);
            // Hit-test the same client pixel that will be sent in the mouse message.
            auto& l=v.viewport;
            p=l.point(std::lround(l.x+p.X*l.scale),std::lround(l.y+p.Y*l.scale));
            if(p.Y<0 || v.toolAt(p.X,p.Y)!=Kind::none)continue;
            auto buttons=v.buttons();
            if(std::any_of(buttons.begin(),buttons.end(),[&](const Button& b){return v.buttonAt(b,p.X,p.Y);}))continue;
            int before=g.sun;click(p.X,p.Y);
            if(g.sun!=before+Game::pickupSun)std::cerr<<"Day "<<g.stage+1<<", time "<<g.time<<", sun at "<<p.X<<","<<p.Y
                <<" (field "<<d.x<<","<<d.y<<"), paused "<<g.paused<<", coin "<<g.coinCollected<<", fast "<<g.fast<<"\n";
            check(g.sun==before+Game::pickupSun,"Sun collection failed");
        }
        if(g.coinWaiting){fieldClick(g.coinX,g.coinY);check(g.coinCollected,"Coin collection failed");}
        Kind need=g.required();
        if(need!=Kind::none){
            if(!g.ready(need))return;
            int t=-1;
            if(need==Kind::shovel){
                for(int i=0;i<45;++i)if(g.plants[i].backwards){t=i;break;}
            } else if(need==Kind::flower){
                for(int row=1;row<=3;++row)if(g.plants[row*9].kind==Kind::none){t=row*9;break;}
            } else t=g.count(Kind::pea)==0?18:19;
            if(t>=0)plant(need,t,true);
            return;
        }
        if(g.lesson!=Lesson::defend)return;
        if(g.level().seeds>=2 && g.count(Kind::flower)<std::max(3,g.level().lanes) && g.ready(Kind::flower)){
            for(int row=g.firstRow();g.active(row);++row)if(g.plants[row*9].kind==Kind::none){plant(Kind::flower,row*9);return;}
        }
        if(g.ready(Kind::pea)){
            double best=-1e9;int dest=-1;
            for(int row=g.firstRow();g.active(row);++row){
                int shooters=0,t=-1;double pressure=0;
                for(auto& z:g.zombies)if(z.row==row)pressure=std::max(pressure,10.+(1030-z.x)/70);
                for(int col=0;col<7;++col){
                    int i=row*9+col;if(g.plants[i].kind==Kind::pea)++shooters;
                    if(t<0 && g.plants[i].kind==Kind::none)t=i;
                }
                double score=pressure-15*shooters;
                if(t>=0 && score>best){best=score;dest=t;}
            }
            if(dest>=0)plant(Kind::pea,dest);
        }
    }
};

static void verifyCompositor() {
    // Exercise the SIMD batches and scalar tails with transparent, solid, and translucent pixels.
    std::mt19937 rng(12345);
    for(int n=1;n<=31;++n) {
        std::vector<uint32_t> src(n),reference(n),actual(n);
        for(int p=0;p<n;++p){
            unsigned a=p%7==0?0:p%3==0?255:rng()%256;
            actual[p]=rng()|0xff000000u;src[p]=a<<24;reference[p]=0xff000000u;
            for(int shift:{0,8,16}){
                unsigned s=(rng()%256*a+127)/255,d=(actual[p]>>shift)&255;
                src[p]|=s<<shift;reference[p]|=(s+(d*(255-a)+127)/255)<<shift;
            }
        }
        SpritePixels::over(actual.data(),src.data(),n);
        check(actual==reference,"Premultiplied blend differs from scalar reference");
    }
    for(int id:{tombBreak,tombCracks,sandTopLoop,swashSwing,swashFall}){
        Clip clip(id);
        for(auto n:{0u,unsigned(clip.count/2),unsigned(clip.count-1)}){
            auto src=clip.decode(clip.order[n]);
            for(double zoom:{.62,1.6875}){
                int w=int(zoom*clip.width),h=int(zoom*clip.height);
                std::vector<uint32_t> ref(size_t(w)*h),actual(ref.size());
                SpritePixels::scale(src.data(),clip.width,clip.height,clip.width,ref.data(),w,h);
                SpritePixels::scale(src.data(),clip.width,clip.height,clip.width,actual.data(),w,h,true);
                check(actual==ref,"Sparse scaling changed a pixel");
            }
        }
    }
    for(int id:{sandTopIntro,sandRearIntro,sandTopLoop,sandRearLoop,sandTopOutro,sandRearOutro}){
        Clip sand(id);
        check(sand.count==20 && sand.fps==60 && sand.index(Game::stormExit-1./60,false)==sand.order[19],
              "Storm clip did not run through all 20 frames once");
    }
    Clip burn(scorched);
    check(burn.fps==24 && burn.count==50 && burn.index(49./24,false)==burn.order[49],"Burn duration or last frame");
    Clip sod(sodRoll),eat(zombieEat),pea(plantAttack);
    check(sod.count==65 && sod.fps==24 && eat.count==259 && eat.fps==30 && pea.count==31,
          "Authored tutorial clip was truncated or retimed");
    check(eat.index(1000,false)==eat.order[eat.count-1] && sod.index(sodRollDuration+.00001,true)==sod.order[0],
          "One-shot or looping clip ended on the wrong frame");
    check(eat.decode(eat.index(0,true))!=eat.decode(eat.index(2,true)),"Zombie animation was frozen");
    double elapsed=0;
    for(unsigned n=0;n<36000;++n,elapsed+=1./60)
        check(eat.index(elapsed,true)==eat.order[(n/2)%eat.count],"30 Hz animation skipped a 60 Hz boundary");
}

static void verifyMummyMix(){
    Game g;g.stage=5;
    for(int i=0;i<4;++i)g.zombies.push_back({1,i,680,190,0});
    for(int i=0;i<6;++i)g.zombies.push_back({1,0,600,200,0});
    g.zombies[4].ra=true;g.zombies[5].camelPart=1;g.zombies[6].explorer=true;
    g.zombies[7].raiser=true;g.zombies[8].pharaoh=true;g.zombies[9].hp=0;
    check(MummyVoices::basicCount(g)==4,"Special zombie counted as a basic mummy");
    std::mt19937 rng(424242);
    for(int count:{0,1,2,3,4,5,6,7,8,15,27}){
        MummyVoices mix;
        int group=count?std::min(7,(count-1)/2*2+1):0;
        check(MummyVoices::switchValue(count)==group,"Incorrect BasicZombieCount boundary");
        double first=-1;
        std::array<int,10> heard{};
        int layerCount=0;
        std::array<double,9> next{};
        for(int n=0;n<=600*60;++n){
            double now=n/60.;
            mix.advance(count,1./60,rng,[&](int index){
                if(first<0)first=now;
                ++heard.at(index);
                bool found=false;
                for(size_t i=0;i<std::size(mummyLayers);++i){
                    const auto& layer=mummyLayers[i];
                    if(layer.count!=group || std::find(layer.takes,layer.takes+layer.size,index)==layer.takes+layer.size)continue;
                    found=true;
                    if(!next[i]){
                        ++layerCount;
                        check(now>=groanLead+layer.lead-1e-8 && now<groanLead+layer.lead+.017,"Incorrect initial silence in Egypt layer");
                    }else check(now>=next[i] && now<=next[i]+layer.spread+.017,"Egypt groan outside its interval");
                    next[i]=now+mummyLength[index]+layer.delay;
                }
                check(found,"Voice not present in active Egypt switch");
            });
        }
        check(layerCount==std::min(3,(group+1)/2),"Incorrect Egypt voice layering");
        if(count==0)check(first<0,"Empty lawn played a groan");
        if(group==1)check(!heard[9] && first>8.16 && first<8.19,"Lone mummy used the crowd or skipped its lead-in");
        mix.advance(0,.1,rng,[](int){check(false,"Stopped Egypt switch posted another sound");});
        check(!mix.active(),"Egypt ambient voices continued after the last mummy died");
    }
    std::cout<<"Verified Egypt basic counts, four Wwise switches, nine voice layers and staggered intervals.\n";
}
static void verifyTransport(){
    using namespace gameData;
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=11;g.profile.music=true;
    g.start(10);g.time=24;g.scene=Scene::lawn;g.wave=0;
    Sound s;
    auto at=[&](double now){s.sync(g,now);return s.activeTrack();};
    check(at(0)==egyptMain,"Missing path music");
    g.wave=8;g.flagWarning=true;g.spawnTimer=7;
    check(at(.5)==egyptMain && s.currentMusic()==egyptHugeLoop &&
          std::abs(s.switchDelay()+.5-pathBar)<1.e-5,"Huge-wave switch ignored its first bar");
    g.paused=true;at(.75);double delay=s.switchDelay();
    g.paused=false;check(at(30.75)==egyptMain && delay==s.switchDelay(),"Paused switch advanced");
    double hit=pathBar+30.;
    check(at(hit-.01)==egyptMain && at(hit)==0 && s.accentTrack()==waveAccent &&
          s.tailTrack()==egyptMain,"First huge-wave percussion or tail missing");
    double launch=hit+waveHitSpan;
    check(!at(launch-.02) && at(launch)==egyptHugeLoop,"Wave loop missed the accent exit");
    g.flagWarning=false;g.wave=9;at(launch+.2);
    check(!s.tailTrack(),"Music tail didn't finish");
    g.flagWarning=true;g.wave=18;
    check(at(launch+.3)==egyptHugeLoop && s.switchDelay()>2.5,"Missing final wave sync");
    at(launch+pathBar);
    check(s.accentTrack()==finalAccent && s.tailTrack()==egyptHugeLoop,"Wrong final-wave hit");
    g.profile.music=false;
    check(!at(launch+pathBar+.1) && !s.tailTrack() && !s.accentTrack(),"Mute leaked wave transition");
    g.profile.music=true;check(at(50)==egyptFinalLoop,"Final wave did not resume");
    g.scene=Scene::pickup;at(50.2);
    check(s.switchDelay()<=1. && at(51.2)==egyptVictory && s.accentTrack()==victoryAccent,
          "Win missed the reward tap window");
    g.revealAge=0;check(at(51.4)==egyptPrize && !s.accentTrack(),"Win hit leaked into prize");
    g.start(5);g.scene=Scene::chooser;
    check(at(55)==egyptSelectLoop,"Missing chooser");
    g.scene=Scene::lawn;g.time=1;
    double marker=55+3*chooseShortSpan+chooseLongSpan;
    check(at(marker-9)==egyptSelectLoop && std::abs(s.switchDelay()-9)<1.e-5 &&
          at(marker)==egyptMain && s.tailTrack()==egyptSelectLoop,"Wrong chooser ending marker");
    g.scene=Scene::lost;at(marker+.2);
    check(s.tailTrack()==egyptSelectLoop,"Source fade cut on next music request");
    at(marker+.51);check(!s.tailTrack(),"Next transition replaced source fade");
    check(at(marker+pathBar)==egyptLoss && s.accentTrack()==lossAccent,"Loss accent missing");
    for(bool a:{true,false}){
        g.start(a?14:11);g.time=-1;g.scene=Scene::lawn;
        double t=a?100:120;
        check(at(t)==(a?miniASelect:miniBSelect),"Missing minigame preview");
        g.time=1;at(t+.3);
        check(std::abs(s.switchDelay()+.3-(a?miniAGrid:miniBGrid))<1.e-6,"Wrong minigame grid");
        check(at(t+3)==(a?sfxMinigameEgyptA[0]:sfxMinigameEgyptB[0]),"Incorrect minigame loop");
        g.scene=Scene::pickup;at(t+6);
        check(at(t+7.05)==(a?miniAWin:miniBWin),"Incorrect minigame win");
    }
    {
        Game run;run.profile.music=true;run.stage=Game::pyramidStage;
        run.pyramid.level.waves=40;run.pyramid.interval=10;
        run.time=100;run.scene=Scene::lawn;run.wave=17;
        Sound suite;
        auto play=[&](double t){suite.sync(run,t);return suite.activeTrack();};
        check(play(0)==egyptHugeLoop,"First Pyramid loop");
        run.wave=18;run.flagWarning=true;run.spawnTimer=7.4;
        check(play(.1)==egyptHugeLoop && suite.currentMusic()==egyptHugeLoop,"Early second wave");
        run.spawnTimer=7.2;
        check(play(.3)==egyptHugeLoop && suite.currentMusic()!=egyptHugeLoop,"Second wave didn't queue");
        check(!play(pathBar) && suite.accentTrack()==secondWaveAccent && suite.tailTrack()==egyptHugeLoop,
              "Second wave percussion missing");
        double begin=pathBar+waveHitSpan;
        int alt=play(begin);
        check(alt && alt!=egyptHugeLoop && suite.activeEntry()==waveFirstSpan && suite.tailTrack()==egyptHugeLoop,
              "Second arrangement didn't start at the second segment");
        run.wave=19;run.flagWarning=false;
        check(play(begin+.4)==alt && !suite.tailTrack(),"First fade stopped second wave");
        run.wave=28;run.flagWarning=true;run.spawnTimer=7;
        check(play(begin+.6)==alt && std::abs(suite.switchDelay()+.6-pathBar)<1.e-5,"Second wave bar grid");
        check(!play(begin+pathBar) && suite.accentTrack()==waveAccent && suite.tailTrack()==alt,"Third wave accent");
        check(play(2*begin)==egyptHugeLoop && suite.activeEntry()==0,"Third wave didn't return to first segment");
        run.wave=38;
        check(Sound::score(run).id==egyptFinalLoop,"Fourth and final warning should take priority");
    }
    {
        Game drill;drill.profile.mapUnlocked=true;drill.profile.egyptCleared=1;drill.profile.music=true;
        drill.start(5);drill.startFoodLesson();
        Sound path;
        auto hear=[&](double t){path.sync(drill,t);return path.activeTrack();};
        check(hear(0)==egyptSelectLoop,"Day 2 prompt lost the level score");
        drill.demoWave(Game::Practice::aim);
        check(hear(3)==egyptSelectLoop && path.currentMusic()==egyptSelectLoop,"Early battle switch in food drill");
        drill.scene=Scene::story;drill.lines=4;
        check(hear(14)==egyptSelectLoop,"Food outro restarted the music");
        drill.profile.egyptCleared=4;drill.start(8);drill.beginJarTalk();
        check(hear(20)==miniBSelect,"Missing power lesson score");
        drill.scene=Scene::lawn;drill.time=10;drill.preparePower(2,true);
        check(hear(22)==miniBSelect && path.currentMusic()==miniBSelect,"Glove triggered battle loop");
        drill.preparePower(3,true);hear(23);
        check(hear(26)==sfxMinigameEgyptB[0],"Practice never switched to battle");
        drill.profile.egyptCleared=10;drill.start(14);drill.beginWrap(false);
        check(hear(32)==miniASelect,"Missing Day 11 conveyor preview");
        drill.beginWrap(true);
        check(hear(33)==storyTheme,"Missing trophy music command");
        for(const auto& line:lastDayOutroSpeech)check(line.underscore,"Day 11 lost the dialogue track");
        check(deliveryOutroSpeech[0].underscore && standLinesSpeech[5].underscore &&
              !standLinesSpeech[4].underscore && !powerSalesSpeech[0].underscore,"Music tags leaked across scripts");
    }
    for(Cue cue:{Cue::hugeWarning,Cue::secondWarning,Cue::finalWave}){
        Sound calls;g.cues={cue};calls.sync(g,0.);
        auto& queue=calls.scheduled();
        double first=cue==Cue::finalWave?1.5:1.6;
        size_t total=cue==Cue::hugeWarning?8:6;
        check(queue.size()==total && queue.front().at==first &&
              queue.back().at==(cue==Cue::finalWave?2.5:5.5),"Wrong crowd batch");
        if(total==8)check(queue[3].at==2.5 && queue[4].at==2.5,"Lost simultaneous crowd calls");
        for(size_t i=0;i<total;++i)
            for(size_t n=1;n<=crowdAvoid && n<=i;++n)check(queue[i].id!=queue[i-n].id,"Crowd repeated within four calls");
        g.paused=true;calls.sync(g,.2);g.paused=false;calls.sync(g,5.2);
        check(queue.size()==total,"Pause erased crowd voices");
        calls.sync(g,first+5.01);check(queue.size()+1==total,"Deferred crowd timing");
        g.scene=Scene::map;calls.sync(g,8.);check(queue.empty(),"Voice leaked to map");
        g.scene=Scene::lawn;
    }
    std::cout<<"Verified Egypt music timeline, both minigame grids, markers, 5 accents, three Pyramid switches, pause and mute.\n";
}

static void verifyVoiceRouting(){
    verifyTransport();
    verifyMummyMix();
    {
        using namespace gameData;
        Game g;Sound actor;g.profile.mapUnlocked=true;g.profile.egyptCleared=5;
        g.start(5);check(g.stage==5,"Day 2 voice fixture");g.startFoodLesson();
        auto verify=[&](int index,Cue cue,std::span<const int> group){
            g.lines=index;g.cues={cue};actor.sync(g,1.+index);
            check(std::find(group.begin(),group.end(),actor.lineRecording())!=group.end(),"Wrong Egypt dialogue recording");
        };
        check(g.egyptLine().visible==1 && g.egyptLine().pose==2,"Penny entered before her line");
        verify(1,Cue::dave,sfxVOCrazyDaveEmoteTiredLong);
        verify(3,Cue::penny,sfxVOTimeMachineEmotePlayfulMed);
        verify(4,Cue::dave,sfxVOCrazyDaveEmoteExcitedLong);
        verify(5,Cue::dave,sfxVOCrazyDaveEmoteTiredLong);
        g.start(6);check(g.stage==6,"Day 3 voice fixture");g.startBuyLesson();
        check(g.egyptLine().visible==2 && g.egyptLine().entering==2,"Dave entered ahead of the gift script");
        verify(2,Cue::dave,sfxVOCrazyDaveSpecial04);
        check(g.egyptLine().pose==3,"SPECIAL4 should play anim_blahblah");
        g.start(8);check(g.stage==8,"Day 5 voice fixture");g.beginJarTalk();
        verify(0,Cue::penny,sfxVOTimeMachineEmoteExcitedLong);
        verify(1,Cue::dave,sfxVOCrazyDaveSpecial06);
        g.start(9);check(g.stage==9,"Day 6 voice fixture");g.scene=Scene::story;g.powerSalesTalk=true;
        verify(0,Cue::dave,sfxVOCrazyDaveEmoteExcitedLong);
        verify(1,Cue::dave,sfxVOCrazyDaveEmoteGeneralLong);
        auto portrait=[&](int n,int speaker,std::span<const int> pool){
            g.mapLine=g.hall.line=g.lines=n;
            auto p=g.portraitLine();
            check(p && p->speaker==speaker && p->takes==pool.data() && p->count==pool.size(),"Narrator metadata mismatch");
            verify(n,Cue::mapVoice,pool);
        };
        g.scene=Scene::map;
        portrait(1,2,sfxVOTimeMachineEmoteGeneralLong);
        portrait(2,1,sfxVOCrazyDaveEmoteTiredShort);
        portrait(4,1,sfxVOCrazyDaveSpecial03);
        g.almanacTalk=true;portrait(1,1,sfxVOCrazyDaveEmoteExcitedLong);
        g.branchTalk=true;portrait(3,1,sfxVOCrazyDaveEmoteTiredMed);
        g.starTalk=true;portrait(3,2,sfxVOTimeMachineEmotePlayfulLong);
        g.gateTalk=true;portrait(5,2,sfxVOTimeMachineEmoteExcitedMed);
        g.scene=Scene::reward;g.stage=13;portrait(0,2,sfxVOTimeMachineEmoteGeneralLong);
        portrait(1,1,sfxVOCrazyDaveEmoteTiredMed);
        g.scene=Scene::pyramidHall;g.hall.dialogue=PyramidRun::practice;
        portrait(0,2,sfxVOTimeMachineEmoteExcitedMed);
        g.hall.dialogue=PyramidRun::success;portrait(3,1,sfxVOCrazyDaveEmotePlayfulMed);
        g.hall.dialogue=0;g.cues={Cue::mapVoice};actor.sync(g,12.);
        check(!actor.lineRecording(),"Closed dialogue played stale voice");
    }
    {
        Game game;game.stage=5;game.scene=Scene::lawn;game.time=10;
        Sound sound;
        auto tick=[&](double now){
            sound.selectedEffect=0;sound.sync(game,now);return sound.selectedEffect;
        };
        auto in=[](int id,const auto& ids){return std::find(std::begin(ids),std::end(ids),id)!=std::end(ids);};
        game.zombies.push_back({2,0,800,190,0});
        check(!tick(0) && !tick(4.) && !tick(8.16) && in(tick(8.17),egyptGroans),"Two-stage groan delay wrong");
        game.zombies[0].pharaoh=true;
        check(in(tick(9),sfxPharaohChip) && !tick(10),"Pharaoh presence voice did not begin once");
        game.zombies.clear();
        check(!tick(26),"Pharaoh call leaked onto empty lawn");
        game.cues={Cue::powerOn};
        check(tick(27)==powerClick && !tick(27.19) && in(tick(27.2),sfxUIPowerUpMenuSelect),"Power selection delay wrong");
        game.cues={Cue::discAttack};
        check(!tick(28) && !tick(28.39) && in(tick(28.4),sfxPlantBloomerangeAttack),"Boomerang cue missed its windup");
        game.scene=Scene::map;game.cues={Cue::starSpin};
        check(!tick(30) && in(tick(30.5),sfxUIMapSpinStarWhoosh) && !tick(31.29) && in(tick(31.3),sfxUIMapSpinStarWhoosh),"Star spin did not post two delayed whooshes");
        game.cues={Cue::starSpin};tick(32);game.scene=Scene::title;
        check(!tick(32.6) && !tick(33.31),"Sound cue leaked across scene change");
        game.scene=Scene::lawn;game.cues={Cue::discAttack};tick(34);
        game.paused=true;tick(34.1);game.paused=false;
        check(!tick(34.5) && !tick(34.79) && in(tick(34.8),sfxPlantBloomerangeAttack),"Pause lost the remaining action delay");
        game.trackingSand=true;
        check(!tick(35) && !tick(38.19) && in(tick(38.2),sandStart),"Wind entrance did not use the action delay");
        check(in(tick(40.27),sandWind),"Storm missed sustained wind layer");
        game.trackingSand=false;
        check(in(tick(41),sfxZombEgyptSandstormEnd) && !tick(45),"Storm end did not clear wind");
        check(panelChance==.5 && panelLead==1 && pharaohChance==.05,"Wwise action probability mismatch");
        game.cues={Cue::rapidFire};
        check(tick(46)==levelWem833828293 && sound.selectedLevel==-1500 && !tick(47.59),"Pea burst played both layers together");
        check(tick(47.6)==levelWem287910843 && sound.selectedLevel==-2300 &&
              std::abs(sound.selectedPitch-std::exp2(200./1200.))<.00001,"Pea burst tail lost its delay or pitch");
        game.cues={Cue::cloneMines};
        check(!tick(48) && !tick(48.24) && tick(48.25)==levelWem381099299,"Mine launch sounded before jump");
        game.cues={Cue::foodFail};
        check(tick(49)==levelWem947785019,"Ineligible plant did not use Nitro_Fail");
        auto& plant=game.plants[8];plant.kind=Kind::bloomerang;plant.boost=.69;
        tick(50);check(!sound.spinningDisc(),"Boomerang sounded during windup");
        plant.boost=.70;tick(50.01);check(in(sound.spinningDisc(),sfxPlantBloomerangNitro),"Missed .7 s disc loop");
        plant.boost=Game::burstEnd;tick(52);check(!sound.spinningDisc(),"Disc kept spinning after attack");
        for(int i=0;i<64;++i){
            game.cues={Cue::volleyImpact};tick(53+i);
            check(sound.selectedPitch>.55 && sound.selectedPitch<.62,"Powered cabbage lost its deep impact");
            game.cues={Cue::discHit};tick(53.1+i);
            check(sound.selectedPitch>1.4 && sound.selectedPitch<1.61,"Disc impact lost its pitch");
        }
        std::cout<<"Verified Plant Food action delays, loops, relative levels, pitch ranges and rejection audio.\n";
    }
    Game g;Sound mixer;
    // Inspect the actual IDs passed by sync(), even without a sound device.
    auto verify=[&](Cue cue,const auto& clips,int& previous){
        g.cues={cue};mixer.selectedEffect=0;mixer.sync(g);
        auto id=mixer.selectedEffect;
        check(std::find(std::begin(clips),std::end(clips),id)!=std::end(clips),"Wrong sound bank for cue");
        check(id!=previous,"Repeated identical voice or impact");previous=id;
    };
    int shock=0;
    for(int i=0;i<12;++i)verify(Cue::zap,sfxLightningReedElectrocutePF,shock);
    int walk=0,egypt=0,light=0,hit=0;
    constexpr int hits[]={splat1,splat2,splat3};
    for(int i=0;i<100;++i){
        verify(Cue::groan,tutorialGroans,walk);
        verify(Cue::crowd,tutorialGroans,walk);
        verify(Cue::egyptGroan,egyptGroans,egypt);
        verify(Cue::sun,sunTakes,light);
        verify(Cue::splat,hits,hit);
    }
    std::cout<<"Verified 500 tutorial, warning, Egypt, pickup and impact cue selections.\n";
    auto track=[&](Scene scene,int id,bool loop=false){
        g.scene=scene;
        auto t=Sound::score(g);
        check(t.id==id && t.loop==loop,"Scene music or looping mismatch");
    };
    track(Scene::title,titleTheme,true);track(Scene::intro,openingTheme);
    track(Scene::lawn,tutorialTheme,true);track(Scene::lost,rewardTheme);track(Scene::pickup,0);
    g.revealAge=0;track(Scene::pickup,prizeTheme);g.revealAge=3.1;track(Scene::reward,prizeTheme);
    g.tick(1.3);track(Scene::reward,cardTheme,true);track(Scene::story,storyTheme,true);
    track(Scene::outro,tunnelMusic);
    g.profile.cleared=4;g.start(4);track(Scene::chooser,egyptSelectLoop,true);track(Scene::lawn,egyptSelectLoop,true);
    g.time=8;track(Scene::lawn,egyptMain,true);g.flagWarning=true;g.spawnTimer=7;track(Scene::lawn,egyptFinalLoop,true);
    track(Scene::pickup,egyptVictory);g.revealAge=0;track(Scene::pickup,egyptPrize);
    g.revealAge=3.1;track(Scene::reward,egyptPrize);g.tick(4.2);track(Scene::reward,cardTheme,true);
    track(Scene::lost,egyptLoss);track(Scene::album,0);
    g.profile.egyptCleared=4;g.profile.mapUnlocked=true;g.start(8);
    track(Scene::lawn,sfxMinigameEgyptB[0],true);
    g.wave=5;track(Scene::lawn,sfxMinigameEgyptB[0],true);
    g.profile.egyptCleared=7;g.start(11);
    track(Scene::lawn,sfxMinigameEgyptB[0],true);
    for(auto [cue,id]:{std::pair{Cue::bite,chewSound},std::pair{Cue::finishBite,sfxGulp[0]},
                      std::pair{Cue::cardFlip,sfxZombEgyptMatchFlip[0]},std::pair{Cue::cardSuccess,sfxZombEgyptMatchSuccess[0]},
                      std::pair{Cue::startPlant,sfxUIGameWaveMatch[0]}}){
        g.cues={cue};mixer.selectedEffect=0;mixer.sync(g);
        check(mixer.selectedEffect==id,"Memory audio cue failed");
    }
    g.cues={Cue::crunch};mixer.selectedEffect=0;mixer.sync(g);
    check((mixer.selectedEffect==chomp1 || mixer.selectedEffect==chomp2) && chompMin==-1400 &&
          chompMax==-900 && chompFlat==-100 && chompSharp==100,"Ordinary plant crunch routing or mix");
    for(Scene scene:{Scene::map,Scene::universe,Scene::worldPreview})track(scene,mapMusic,true);
    auto mapCue=[&](Cue cue,int id){
        g.cues={cue};mixer.selectedEffect=0;mixer.sync(g);
        check(mixer.selectedEffect==id && mixer.currentAmbience()==spaceLoop,"Map audio routing mismatch");
    };
    mapCue(Cue::goalMiss,sfxUIGameObjectiveFail[0]);mapCue(Cue::goalFlash,sfxUIGameObjectiveFlash[0]);
    mapCue(Cue::goalMet,sfxUIGameObjectiveSuccessFlower[0]);mapCue(Cue::moldWin,sfxUIGameObjectiveSuccessMoldLP[0]);
    mapCue(Cue::starPurchaseDown,sfxUIMapStargateBuyWithStarsPress[0]);
    mapCue(Cue::starPurchaseUp,sfxUIMapStargateBuyWithStarsRelease[0]);mapCue(Cue::starGateUp,sfxUIMenuStargateRelease[0]);
    mapCue(Cue::bookDown,sfxUIMenuAlmanacOpenPress[0]);
    mapCue(Cue::bookUp,sfxUIMenuAlmanacOpenRelease[0]);
    mapCue(Cue::bookCloseDown,sfxUIMenuAlmanacClosePress[0]);
    mapCue(Cue::bookCloseUp,sfxUIMenuAlmanacCloseRelease[0]);
    mapCue(Cue::bookPlant,sfxUIMenuAlmanacTabPlant[0]);
    mapCue(Cue::bookZombie,sfxUIMenuAlmanacTabZombie[0]);
    mapCue(Cue::bookUpgrade,sfxUIMenuAlmanacTabUpgrades[0]);
    mapCue(Cue::bookSelect,sfxUIButtonAlmanacTabSmall[0]);
    mapCue(Cue::mapMenuDown,mapMenuPress);mapCue(Cue::mapMenuUp,mapMenuRelease);
    mapCue(Cue::zoomDown,zoomPress);mapCue(Cue::zoomUp,zoomRelease);
    mapCue(Cue::universeDown,universePress);mapCue(Cue::universeUp,universeRelease);
    mapCue(Cue::revealNode,blueReveal);mapCue(Cue::revealPath,pathLawn);
    mapCue(Cue::gate,gateEffect);mapCue(Cue::deny,gateDeny);
    mapCue(Cue::mapLevel,playRelease);mapCue(Cue::dissolve,mapDissolve);
    g.profile.effects=false;mixer.sync(g);
    check(!mixer.currentAmbience() && mixer.currentMusic()==mapMusic,"Effects mute stopped map music");
    g.profile.effects=true;g.profile.music=false;mixer.sync(g);
    check(mixer.currentAmbience()==spaceLoop && !mixer.currentMusic(),"Music mute stopped space ambience");
    track(Scene::lawn,0);mixer.sync(g);check(mixer.currentAmbience()==desertWind,"Space ambience leaked to lawn");
    std::cout<<"Verified opening, tutorial, Egypt, prize, menu and mute music routing.\n";
}

static void verifyBelt(){
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=10;g.start(14);g.time=80;
    check(Sound::score(g).id==sfxMinigameEgyptA[0],"Wrong Day 11 score");
    check(g.beltDay() && g.level().waves==24 && g.flagInterval()==12 && std::count(g.graves.begin(),g.graves.end(),700)==13,"Day 11 layout");
    for(int n=0;n<59;++n)g.updateBelt(1./60);
    check(g.packetCount==0,"Early first conveyor packet");
    g.updateBelt(1./60);check(g.packetCount==1 && g.beltWait==10,"Missing first conveyor packet");
    for(int n=0;n<7800;++n)g.updateBelt(1./60);
    check(g.packetCount==9 && g.beltY[0]==9 && g.beltY[8]==9+8*Game::beltStride,"Conveyor spacing");
    g.packetOrder[0]=g.packetOrder[3]=int(Kind::bloomerang);
    g.packetOrder[4]=int(Kind::nut);
    g.graves.fill(0);
    g.graves[2]=g.graves[3]=g.graves[4]=g.graves[6]=700;
    check(g.select(Kind::bloomerang,3),"Could not select packet");
    g.place(2);check(g.packetCount==9,"Invalid placement consumed seed");
    g.place(0);check(g.packetCount==8 && g.packetOrder[0]==8 && g.packetOrder[3]==2 && g.sun==0,"Wrong seed consumed");
    g.plants[0].timer=0;
    for(int n=0;n<40;++n)g.updatePlants(1./60);
    check(g.discs.empty(),"Early disc release");
    g.updatePlants(1./60);check(g.discs.size()==1,"Missing disc release");
    for(int n=0;n<300;++n)g.updateDiscs(1./60);
    check(g.discs.empty() && g.graves[2]==660 && g.graves[3]==660 && g.graves[4]==660 && g.graves[6]==700,"Three targets, twice");
    g.food=1;g.feed(0);
    for(int n=0;n<175;++n)g.updatePlants(1./60);
    check(g.discs.size()==64 && std::count_if(g.discs.begin(),g.discs.end(),[](auto& d){return d.dy==1;})==16,"Bloomerang cross count");
    g.wave=3;g.launchWave();
    check(g.zombies.size()==6,"Long camel group size");
    g.zombies.clear();g.wave=23;g.launchWave();
    check(std::count_if(g.zombies.begin(),g.zombies.end(),[](auto& z){return z.carrier;})==2,"Final two carriers");
    check(g.zombies[1].pharaoh && g.zombies[1].carrier && g.zombies[2].armor==1 && g.zombies[2].carrier,
          "Day 11 final leaves should be on the first Pharaoh and Conehead");
    std::cout<<"Verified Day 11 belt capacity, duplicate packets, 3-target return, 64-way burst and 6-panel camel.\n";
}
static void verifyMemory(){
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=7;g.start(11);g.random.seed(1849);
    using Panel=Game::Panel;
    auto step=[&](int frames){while(frames-->0)g.tick(1./60);};
    auto tap=[&](int i){g.flipCard(g.cards[i].x,Game::cardY(g.cards[i].row));};
    auto heard=[&](Cue id){return std::count(g.cues.begin(),g.cues.end(),id);};
    step(119);check(g.memoryLesson && g.cards.empty(),"Early practice deal");
    step(1);check(g.cards.size()==3,"Missing practice chain");
    for(int i=0;i<3;++i){
        auto& c=g.cards[i];
        check(c.row==1 && c.symbol==0 && c.x==Game::memoryX(520)+55*i && std::abs(c.rise+.33*i)<1e-6 && !c.haste,"Practice deal layout");
    }
    step(58);tap(0);check(!g.firstCard && heard(Cue::sandRumble)==3,"Rise input or cue timing");
    step(50);tap(0);step(72);tap(1);
    step(30);check(g.secondCard && !g.pairsFound && heard(Cue::cardFlip)==2,"Early pair resolution");
    step(1);check(g.cards[0].pose==Panel::matched && g.pairsFound==1 && heard(Cue::cardSuccess)==1,"Match cue");
    step(30);check(g.cards[1].pose==Panel::falling,"Board did not break");
    g.profile.egyptCleared=11;g.profile.prizes=g.profile.gateMask=31;g.profile.sideStars=8191;
    g.start(11);g.time=45;g.dealWave();step(135);
    g.cards[0].symbol=0;g.cards[1].symbol=1;
    tap(0);tap(1);step(12);tap(2);
    check(g.firstCard==3 && !g.secondCard && g.cards[0].pose==Panel::closing && heard(Cue::cardFlip)==3,"Third tap on mismatch");
    step(51);check(g.cards[1].selectable() && heard(Cue::cardFlip)==3,"Extra flip while hiding");
    g.cards[2].symbol=0;tap(1);step(120);
    check(g.secondCard && g.cards[1].pose==Panel::face,"Short mismatch hold");
    step(1);check(!g.secondCard && !g.pairsFound && g.cards[2].pose==Panel::closing,"Mismatched pair timer");
    g.start(11);g.time=45;g.dealWave();step(1079);
    check(!g.spawned && g.dealCount==7,"Authored memory wave before setup");
    step(1);check(g.spawned==1 && g.dealCount==13 && g.spawnTimer>=25 && g.spawnTimer<=31,"First timed memory wave");
    for(auto& c:g.cards)if(c.sourceWave==0 && c.id>9)c.pose=Panel::matched;
    step(239);check(g.spawned==1,"Early memory chain after matches");
    step(1);check(g.spawned==2 && g.wave==1,"Old cards delayed a cleared wave");
    double deadline=g.spawnTimer;
    step(int(deadline*60)-1);check(g.spawned==2,"New panels ignored healthy wave");
    step(2);check(g.spawned==3,"Memory wave deadline");
    g.start(11);g.addCards(0,5,600);
    for(auto& c:g.cards){c.x=Game::memoryX(399);c.symbol=0;}
    g.cards[0].symbol=1;g.cards[0].x=Game::memoryX(400);
    g.cards[1].symbol=g.cards[2].symbol=2;g.cards[1].pose=Panel::falling;
    for(int i=0;i<100;++i)check(g.dealSymbol()==2,"Singleton rescue");
    int trials=0,dazed=0;
    for(int s:{11,22,23,24})for(int k=0;k<1000;++k){
        g.profile.egyptCleared=s==11 && k<500?7:11;g.start(s);
        if(g.memoryLesson){g.addCards(1,3,Game::memoryX(520));g.memoryLesson=false;}
        int first=g.dealCount;
        g.dealWave();
        check(g.cards[first].row!=g.cards[first+3].row && g.cards[first].haste==1,"Chain row or speed");
        while(g.dealCount<g.dealSize)g.dealWave();
        check(g.dealCount==(s==11?(first?74:72):s==23?98:88) && g.wave==g.level().waves-1,"Incorrect pack size");
        for(int i=0;i<g.symbolCount();++i)check(std::count(g.deck.begin(),g.deck.end(),i)%2==0,"Stranded panel");
        check(g.cards.back().haste==3 && g.cards[first].haste==1,"Wave speed carried over");
        for(auto& c:g.cards){
            c.pose=Panel::matched;c.rise=2;c.age=.5;
            if(c.haste){
                c.x=Game::memoryX(240+80*c.haste);
                check(c.pace()==(c.haste==1?1.25:c.haste==2?1.5:2.),"Haste multiplier");
                c.x-=.01;check(c.pace()==1.,"Haste release");
            }
        }
        g.updateMemory(1./60);
        trials+=g.dealSize;for(auto& c:g.cards)dazed+=c.dazed;
    }
    check(dazed>.047*trials && dazed<.053*trials,"Post-match stumble frequency");
    std::cout<<"Verified 4,000 memory deals, lesson, stagger, pace, taps, cues, singleton rescue and "<<dazed<<" stumbles in "<<trials<<" panels.\n";
}
static void verifyOrchard(){
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=11;g.profile.prizes=g.profile.gateMask=7;g.profile.sideStars=127;
    auto start=[&](int s){
        g.start(s);g.time=90;g.graves.fill(0);g.food=3;
        check(g.stage==s,"Preset stage missing");
    };
    auto step=[&](int n){while(n-->0)g.updatePlants(1./60);};
    start(19);g.plants[18]={Kind::twinSun,300};
    step(28);check(g.suns.empty(),"Sun heads fired early");
    step(1);check(g.suns.size()==2 && g.suns[0].x==Game::cx(18)+firstHeadX && g.suns[1].x==Game::cx(18)+secondHeadX &&
                  g.suns[0].y==Game::cy(18)+firstHeadY && g.suns[1].y==Game::cy(18)+secondHeadY,"Twin Sunflower pair");
    g.feed(18);step(35);check(g.suns.size()==2,"Twin Sunflower early bonus");
    step(1);check(g.suns.size()==4,"Twin Sunflower first bonus pair");
    step(8);check(g.suns.size()==6,"Twin Sunflower second bonus pair");
    step(8);check(g.suns.size()==8,"Twin Sunflower third bonus pair");
    step(14);check(g.suns.size()==10,"Twin Sunflower fourth bonus pair");
    step(8);check(g.suns.size()==11 && g.suns.back().x==Game::cx(18)+firstHeadX,"Twin Sunflower ninth sun");
    step(61);
    check(g.suns.size()==11 && g.plants[18].boost<0,"Twin Sunflower burst");
    start(20);g.plants[18]={Kind::three,300};g.graves[15]=g.graves[24]=g.graves[33]=700;
    step(32);check(g.peas.empty(),"Early triple shot");
    step(1);check(g.peas.size()==3 && g.peas[0].dy==-200*Game::rowUnit && g.peas[1].dy==200*Game::rowUnit,"Triple release");
    for(int i=0;i<120;++i)g.updateCombat(1./60);
    check(g.graves[15]==680 && g.graves[24]==680 && g.graves[33]==680,"Three lanes did not connect");
    g.feed(18);step(120);
    check(g.peas.size()==99 && std::abs(g.peas[45].dy+g.peas[46].dy)<.01 && g.peas[45].dy<-327 && g.peas[47].dy==0,"Five degree sweep to 80");
    start(21);
    auto add=[&](int t){
        g.zombies.push_back({t/9,0,g.cx(t),600,0,false,1,0,true});g.zombies.back().id=++g.nextId;
    };
    add(24);add(32);add(6);
    g.plants[18]={Kind::melon,300};
    g.graves[25]=700;step(42);
    check(g.missiles.empty(),"Melon left the sling too soon");
    step(1);check(g.missiles.size()==1,"Melon not thrown");
    g.advanceProduce(1.21);
    check(g.zombies[0].hp==520 && g.zombies[1].hp==560 && g.zombies[2].hp==600 && g.graves[25]==660,"3x3 melon impact");
    g.feed(18);step(59);check(g.missiles.empty(),"Early mega melon");
    step(1);check(g.missiles.size()==1 && g.missiles.front().target==g.zombies.front().id,"First melon target");
    step(32);check(g.missiles.size()==2 && g.missiles.back().target==g.zombies[1].id,"Second melon target");
    step(20);check(g.missiles.size()==3 && g.missiles.back().target==g.zombies[2].id,"Third melon target");
    step(22);check(g.missiles.size()==4 && g.missiles.back().target==-26,"Missing grave target");
    for(auto& m:g.missiles)check(m.flight>=2. && m.flight<=2.2 && m.scale>=1. && m.scale<=1.2,"Mega melon arc");
    g.advanceProduce(2.25);check(g.zombies[0].hp==280 && g.zombies[1].hp==340 && g.zombies[2].hp==400 && g.graves[25]==440,"Mega melon damage");
    g.plants[18]={Kind::kernel,300};
    g.throwProduce(18,Game::Payload::butter,&g.zombies[0]);g.advanceProduce(1.21);
    check(g.zombies[0].hp==240 && g.zombies[0].butter==8 && g.zombies[0].frozen==0,"Normal butter");
    g.feed(18);step(36);
    check(g.missiles.size()==4,"Butter storm count");
    for(auto& m:g.missiles)check(m.x==g.cx(18) && m.flight>=1.11-1e-6 && m.flight<=1.29+1e-6 && m.age==0,"Butter storm arc");
    g.advanceProduce(1.10);check(g.zombies[1].hp==340 && g.missiles.size()==4,"Butter fell too soon");
    g.advanceProduce(.2);
    check(g.zombies[0].hp==200 && g.zombies[1].hp==300 && g.zombies[2].hp==360 && g.zombies[1].butter==16 && g.graves[25]==400,"Boosted butter hit or stun");
    double x=g.zombies[1].x;
    for(int i=0;i<900;++i)g.updateCombat(1./60);
    check(g.zombies[1].x==x && g.zombies[1].butter>0,"Stunned zombie moved");
    for(int i=0;i<65;++i)g.updateCombat(1./60);
    check(g.zombies[1].x<x && g.zombies[1].butter==0,"Butter failed to wear off");
    start(21);g.plants[22]={Kind::melon,300};g.feed(22);step(60);
    check(g.missiles.size()==1 && !g.missiles.front().target && g.missiles.front().endX>=g.cx(22),"Empty volley fallback");
    add(8);add(6);add(14);g.graves[0]=700;step(32);
    check(g.missiles.size()==2 && g.missiles.back().target==g.zombies[0].id,"New mid-barrage target");
    g.zombies[1].hp=0;step(38);
    check(g.missiles.size()==4 && g.missiles[2].target==g.zombies[2].id && g.missiles[3].target==-1,"Retargeted dead zombie or skipped grave behind plant");
    start(21);g.plants[22]={Kind::kernel,300};g.feed(22);step(36);
    check(g.missiles.empty(),"Empty butter storm invented targets");
    std::cout<<"Verified two and nine suns, three-lane shot, 99 pea fan, 3x3 damage and 8/16 s butter.\n";
}
static void verifyVolley(const Game& g){
    int slow=0,fast=0,above=0,below=0;
    for(int i=0;i<60;++i){
        const auto& shot=g.peas[i];
        check(std::abs(shot.screenOffset()-15*Game::rowUnit*std::sin(10.*i))<.0001 && std::abs(shot.offset-shot.screenOffset()/3)<.0001,"Volley height");
        double nativeSpeed=shot.speed*64./Game::cell;
        check(shot.scale>=.95 && shot.scale<=1.05 && nativeSpeed>=332.9999 && nativeSpeed<=566.1001,"Volley velocity or scale");
        slow+=nativeSpeed<410;fast+=nativeSpeed>485;above+=shot.screenOffset()<-10;below+=shot.screenOffset()>10;
    }
    check(fast>3 && slow>3 && above>=10 && below>=10,"Missing Plant Food scatter");
}
static void verifyRepeater(){
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=9;g.start(13);g.time=90;
    check(g.stage==13 && g.level().waves==20 && g.flagInterval()==10 && std::count(g.graves.begin(),g.graves.end(),700)==11,"Day 10 layout");
    int t=1;g.plants[t]={Kind::repeater,300};
    auto grow=[&](int n){while(n--)g.updatePlants(1./60);};
    grow(30);check(g.peas.empty(),"Early Repeater launch");
    grow(1);check(g.peas.size()==2 && g.peas[0].x-g.peas[1].x==40*Game::boardUnit && g.peas[0].x==g.cx(t)+35,"Repeater release/spacing");
    for(int n=0;n<70;++n)g.updateCombat(1./60);
    check(g.peas.empty() && g.graves[4]==660,"Dual pea hit");
    g.food=1;g.feed(t);grow(120);check(g.peas.size()==60 && !g.peas.back().giant,"Rapid shot count");verifyVolley(g);
    g.peas.clear();grow(109);check(g.peas.empty(),"Early cannon");
    grow(1);check(g.peas.size()==1 && g.peas.front().giant && g.cues.back()==Cue::cannon,"Cannon release");
    double x=g.peas.front().x;g.updateCombat(1./60);
    check(std::abs(g.peas.front().x-x-(400./64.)*Game::cell/60)<1e-5,"Giant shot speed");
    for(int n=0;n<70;++n)g.updateCombat(1./60);
    check(g.graves[4]==260 && g.impacts.back().giant && g.cues.back()==Cue::cannonHit,"Giant grave hit");
    g.graves.fill(0);g.zombies.push_back({0,0,g.cx(6),500,0,false,1,0,true});
    g.peas.push_back({0,g.cx(5),true});
    for(int i=0;i<28;++i)g.updateCombat(1./60);
    check(g.zombies.front().hp==100 && g.impacts.back().clip()==giantSplat,"Cannon damage or impact art");
    grow(40);check(g.plants[t].boost<0,"Repeater stuck after cannon");
    g.wave=19;g.launchWave();check(g.stormsLeft==6,"Day 10 last storm");
    for(int group=0;group<3;++group){
        g.updateStorm(group==0?.85:3.);
        check(g.stormsLeft==4-group*2,"Day 10 paired arrival");
    }
    std::cout<<"Verified Day 10 graves, Repeater double shot and giant pea impact.\n";
}
static void verifyPharaoh(){
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=8;g.start(12);g.time=80;
    check(g.stage==12 && g.level().waves==20 && std::count(g.graves.begin(),g.graves.end(),700)==11,"Day 9 layout");
    g.wave=7;g.launchWave();
    check(g.zombies.size()==1 && g.zombies.front().pharaoh && g.zombies.front().row==2,"Pharaoh center lane");
    auto& z=g.zombies.front();
    check(z.hp==1605 && Game::walkerClip(z)==pharaohNormWalk,"Pharaoh shell missing");
    double x=z.x;
    auto advance=[&](int n){while(n--)g.updateCombat(1./60);};
    double pace=z.pace;
    advance(60);check(pace>=.9 && pace<=1.1 && z.pace==pace && std::abs(x-z.x-.185*pace*Game::cell)<.01,
                      "Pharaoh lost his spawn speed before the shell broke");
    g.strike(z,410);check(Game::walkerClip(z)==pharaohDamage1Walk,"First shell damage");
    g.strike(z,400);check(Game::walkerClip(z)==pharaohDamage2Walk,"Second shell damage");
    g.strike(z,1800);check(z.hp==405 && z.emerging && Game::walkerClip(z)==pharaohEmerge,"Armor did not absorb overflow");
    x=z.x;advance(120);check(!z.emerging && z.x==x && Game::walkerClip(z)==pharaohUnwrappedWalk,"Break timing");
    advance(60);check(std::abs(x-z.x-.5*Game::cell)<.01,"Pharaoh failed to sprint");
    g.zombies.clear();g.graves.fill(0);
    int t=22;g.plants[t]={Kind::bonk,300};
    for(int dx:{-79,79})g.zombies.push_back({2,0,g.cx(t)+dx,300,0});
    auto grow=[&](int n){while(n--)g.updatePlants(1./60);};
    grow(8);check(g.plants[t].swing==2 && g.zombies[1].hp==300,"Early fist collision");
    grow(1);check(g.zombies[0].hp==300 && g.zombies[1].hp==285,"Front fist missed marker");
    grow(20);check(g.zombies[0].hp==285 && g.zombies[1].hp==285,"Rear fist missed marker");
    g.zombies={{1,0,g.cx(t)-82,3000,0},{3,0,g.cx(t)+82,3000,0},{0,0,g.cx(t),3000,0},{2,0,g.cx(t)+164,3000,0}};
    g.graves[t+1]=700;g.food=1;g.feed(t);
    grow(59);check(g.zombies[0].hp==3000,"Windup caused melee damage");
    grow(210);check(g.zombies[0].hp==1200 && g.zombies[1].hp==1200 && g.zombies[2].hp==3000 && g.zombies[3].hp==3000 &&
          !g.graves[t+1] && g.plants[t].boost<0,"Bonk Choy Plant Food reach or 30 hit cadence");
    std::cout<<"Verified Day 9 shell, breakout, sprint, two-sided fists and Plant Food.\n";
}
static void verifyTombs(){
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=6;
    g.start(10);g.time=100;
    check(g.level().waves==20 && g.flagInterval()==10 && std::count(g.graves.begin(),g.graves.end(),700)==8,"Day 7 starting lawn mismatch");
    g.wave=7;g.launchWave();auto& z=g.zombies.front();
    check(z.row==3 && z.raiser && z.hp==540 && z.bonesLeft==5 && Game::walkerClip(z)==raiserWalk,"Missing Tomb Raiser");
    auto advance=[&](int n){while(n--){g.updateDesert(1./60);g.updateCombat(1./60);}};
    z.x=Game::cx(8);
    advance(119);check(z.castingLeft==2 && z.boneTarget==34 && Game::walkerClip(z)==raiserPower && g.flyingBones.empty(),"Wrong initial cast");
    z.frozen=.5;double phase=z.phase;advance(30);
    check(z.phase==phase && g.flyingBones.empty(),"Frozen Tomb Raiser threw a bone");
    advance(3);check(g.flyingBones.size()==1 && z.bonesLeft==4,"Bone not released on PAM throw command");
    advance(55);check(g.graves[34]==700 && g.rising[34]>0 && !g.validTile(34,Kind::pea),"Tomb missing on landing");
    advance(130);check(g.flyingBones.size()==1 && z.bonesLeft==3,"Second throw missing");
    int blocked=g.flyingBones[0].tile;
    check(blocked%9>=5 && blocked%9<=7,"Bone outside targeting band");
    g.plants[blocked]={Kind::nut,4000};
    advance(60);check(g.graves[blocked]==0 && g.plants[blocked].kind==Kind::nut && z.raiseWait>5.6,"Bone covered a plant or missed rest");
    advance(2100);
    check(z.bonesLeft==0 && std::count(g.cues.begin(),g.cues.end(),Cue::boneThrow)==5 &&
          std::count(g.cues.begin(),g.cues.end(),Cue::tombRise)==4,"Ammo or sound routing mismatch");
    g.zombies.clear();g.wave=8;g.launchWave();
    check(g.zombies.size()==5 && g.zombies[1].camelPart==0 && g.zombies[2].camelPart==1 &&
          g.zombies[3].camelPart==1 && g.zombies[4].camelPart==2 && g.zombies[4].row==2,"Missing two-hump camel");
    g.zombies.clear();g.waveAge=9;g.updateWaves(.01);
    check(g.midWarning() && Sound::score(g).id==egyptMain,"Midpoint switched music before advice");
    g.updateWaves(.26);
    check(Sound::score(g).id==egyptHugeLoop && g.cues.back()==Cue::hugeWarning,"Midpoint failed to start Huge Wave score");
    g.spawnTimer=.5;check(!g.finalBanner(),"Midpoint displayed FINAL WAVE");
    g.updateWaves(.6);check(g.wave==9 && g.stormTiles.size()==4 && g.zombies.front().armor==3,"Wave ten flag and storm mismatch");
    g.wave=18;g.flagWarning=true;g.spawnTimer=1;
    check(!g.finalBanner() && Sound::score(g).id==egyptFinalLoop,"Final wave score did not replace huge wave");
    std::cout<<"Verified Day 7 cast frames, five throws, targeting, interruption, two humps and both wave scores.\n";
}

static void verifyFrost(){
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=5;g.start(9);g.time=12;
    check(g.level().seeds==6 && g.cooldown[5]==20 && !g.ready(Kind::iceberg),"Lettuce should start on cooldown");
    g.wave=4;g.launchWave();
    check(g.zombies.size()==1 && g.zombies.front().torch && g.zombies.front().row==2,"Missing Wave 5 Explorer");
    auto& z=g.zombies.front();
    g.plants[24]={Kind::nut,4000};z.x=Game::cx(24)+87;g.updateCombat(1./60);
    check(g.plants[24].kind==Kind::none && !g.smashes.empty() && g.smashes.front().clip==scorched,"Torch failed to burn a Wall-nut");
    check(g.smashes.front().duration==scorchedFrames/24.,"Scorch effect ended early");
    z.x=Game::cx(22)+43;g.cooldown[5]=0;g.select(Kind::iceberg);g.place(22);
    g.updatePlants(0);check(g.plants[22].motion==0,"Iceberg fired beyond its original trigger");
    z.x=Game::cx(22)+31*Game::boardUnit;
    check(g.plants[22].kind==Kind::iceberg && g.cooldown[5]==30,"Lettuce packet mismatch");
    auto tick=[&](int n){for(int i=0;i<n;++i){g.updatePlants(1./60);g.updateCombat(1./60);}};
    tick(34);check(z.torch && !z.frozen,"Freeze fired before the PAM marker");
    tick(3);check(!z.torch && z.frozen>9.9 && Game::walkerClip(z)==explorerColdWalk,"Lettuce failed to extinguish the torch");
    double at=z.x;
    tick(595);check(z.x==at && g.plants[22].kind==Kind::none,"Thawed early or lettuce failed to disappear");
    tick(12);check(z.x<at && !z.torch,"Thaw failed or rekindled a torch");
    g.zombies.push_back({1,0,810,270,0,false,0,0,true});
    g.plants[1]={Kind::iceberg,300};g.food=1;g.select(Kind::food);g.place(1);tick(48);
    check(g.zombies[0].frozen>14.8 && g.zombies[1].frozen>14.8 && g.food==0,"Boosted freeze missed visible walkers");
    tick(45);check(g.plants[1].kind==Kind::none,"Boosted lettuce should be single use");
    g.profile.coins=1200;g.startPower(1);g.startPower(1);
    check(!g.profile.assist && g.activePower<0 && g.pendingPower<0 && g.profile.coins==1200,"Power purchase without Assist");
    g.profile.assist=true;g.startPower(1);check(g.pendingPower==1 && g.profile.coins==1200,"Power charged before confirmation");
    g.cancelTool();g.startPower(1);g.startPower(1);check(g.profile.coins==0 && g.activePower==1,"Toss confirmation did not consume the displayed price");
    g.clearPower();g.startPower(0);g.startPower(0);check(g.activePower<0 && !g.profile.coins,"Overspent coins");
    std::cout<<"Verified Explorer torch, fire contact, 10 and 15 second freezes, thaw and coin-only power costs.\n";
}
static void verifyLightning(){
    using namespace gameData;
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=5;g.start(8);g.time=40;
    auto step=[&](int n){while(n-->0)g.updatePowers(1./60);};
    g.zombies.push_back({2,0,600,zombieHealth,0,false,0,0,true});
    g.zombies.push_back({2,2,800,1370,0,false,0,0,true});
    g.graves[22]=graveHealth;
    g.startPower(2);g.powerDown(Game::cx(22),Game::cy(22));
    step(9);
    check(g.zapping() && g.zapLinked && std::abs(g.zombies[0].hp-105)<1.e-6 && g.zombies[1].hp==1370 &&
          g.graves[22]==graveHealth,"Lightning target priority, DPS or range");
    g.paused=true;g.tick(2);g.paused=false;
    check(std::abs(g.zombies[0].hp-105)<1.e-6,"Lightning advanced on pause");
    step(1);
    check(g.zombies[0].powerKill && !g.zombies[0].headless && g.cues.back()==Cue::zap &&
          g.smashes.size()==1 && g.smashes[0].clip==electrocute && std::abs(g.smashes[0].duration-4.8)<1e-6,
          "Electric death, bleed threshold or shock-to-ash timing");
    g.powerMove(800,Game::cy(22));step(60);
    check(std::abs(g.zombies[1].hp-270)<1.e-6 && g.zapLinked,"Zap should deal 1100 damage over one second");
    g.powerMove(400,Game::cy(22));step(3);
    check(!g.zapLinked && std::abs(g.zombies[1].hp-270)<1.e-6,"Zap reached too far");
    g.powerMove(Game::cx(22),Game::cy(22));step(39);
    check(g.graves[22]==0 && std::count(g.cues.begin(),g.cues.end(),Cue::crumble)==1,"Gravestone fallback");
    g.holding=false;step(1);check(!g.zapping() && !g.zapLinked,"Lightning stuck after release");
    step(80);check(g.activePower<0 && g.cues.back()==Cue::powerOff,"Lightning timer");
    std::cout<<"Verified sustained lightning, hit priority, armor, shock, ash, graves, release and pause.\n";
}
static void verifyPinch(){
    using namespace gameData;
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=5;g.start(8);g.time=40;g.startPower(0);
    g.zombies.push_back({2,0,600,zombieHealth,0,false,0,0,true});
    g.zombies.push_back({2,2,636,zombieHealth+bucketHealth,0,false,0,0,true});
    auto& z=g.zombies[0];auto& other=g.zombies[1];
    auto center=Game::cy(18);
    auto a=g.headAnchor(z);
    // First-frame skull center and butter height from the 134 px walk
    // registration. The importer applies the lawn zoom before rounding.
    check(a.x==std::lround(.400037*walkerZoom) && a.y==std::lround(-103.651534*walkerZoom) &&
          a.pat && a.h==std::lround(43.328927*walkerZoom) && headAt(mummyWalk,25).dx!=a.dx,"Skull or butter tracking");
    z.ra=true;z.spell=10;
    auto ra=g.headAnchor(z);
    check(ra.pat && ra.pat!=a.pat && ra.y<-100,"Ra power skull or butter");
    z.ra=false;z.spell=-1;
    int left=int(bodyBoxes[0].x)-int(bodyBoxes[0].w)/2;
    auto edge=z.x+(left-20)*Game::boardUnit;
    check(!g.pinchTarget(edge-.1,center-20) && g.pinchTarget(edge+.1,center-20)==&z,"Pinch outer edge");
    g.cues.clear();
    g.powerDown(624,center-48);
    check(!z.headless && other.headless && other.hp==89 && !other.powerKill && g.debris.size()==3 &&
          g.debris.front().image==lostBucket && g.cues.back()==Cue::pinch && g.smashes.size()==1 &&
          std::abs(g.powerLeft-4.98)<1e-5,"Nearest head, helmet, limbs or pinch budget");
    g.powerDown(624,center-48);check(z.headless && z.hp==89 && g.smashes.size()==2,"Re-pinched detached head");
    double x=z.x;
    for(int i=0;i<240;++i)g.updateCombat(1./60);
    check(g.zombies.size()==2 && z.x<x && z.hp>13 && z.hp<14,"Pinch did not continue bleed-out");
    for(int i=0;i<50;++i)g.updateCombat(1./60);
    check(g.zombies.empty() && g.impacts.size()==2,"Pinch remains did not fall");
    g.addCamel(1,550);
    g.powerDown(550,Game::cy(9)-23);
    check(g.zombies[0].headless && g.zombies[0].camelPart<0 && g.zombies[0].hp==camelHp/3.-1.,"Pinched panel did not break");
    std::cout<<"Verified Power Pinch reach, overlapping helmets, head and butter tracks, panels and bleeding.\n";
}
static void verifyToss(){
    using namespace gameData;
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=5;g.start(8);g.time=40;g.startPower(1);
    g.zombies.push_back({2,0,600,zombieHealth,0,false,0,0,true});
    auto& z=g.zombies[0];
    auto step=[&](int n){while(n-->0)g.updatePowers(1./60);};
    auto swipe=[&](double dx,double dy){
        double y=Game::targetY(z);
        g.powerDown(z.x,y);g.powerMove(z.x+dx,y+dy);
    };
    auto b=Game::bodyBox(z);
    swipe(0,-24*Game::rowUnit);check(!z.lift && g.smashes.empty(),"Toss reacted to a tap");
    swipe(0,-26*Game::rowUnit);
    check(z.lift==1.25 && g.smashes.back().clip==tossStroke && g.cues.back()==Cue::sweep,"First toss swipe");
    step(37);
    check(z.row==2 && Game::tossZ(z)>68 && Game::tossZ(z)<68.2 &&
        std::abs(b.y-Game::bodyBox(z).y-Game::liftHeight(z))<1.e-6,"Toss elevation or hitbox");
    step(38);
    check(z.row==1 && !z.lift && z.x==600,"Toss did not settle in the upper lane");
    swipe(-60,0);step(30);
    check(std::abs(z.x-600+.4*Game::cell)<.001 && z.lift>0,"Lateral toss movement");
    g.cues.clear();swipe(60,0);
    check(!z.hp && z.powerKill && g.flights.size()==1 && g.cues.empty(),"Right swipe did not launch silently");
    step(15);auto& f=g.flights.at(0);
    check(std::abs(f.angle()+4.88692)<.001 && std::abs(std::hypot(f.vx/Game::boardUnit,f.vy/Game::rowUnit)-400)<.001,"Toss spin or exit speed");
    step(65);check(g.flights.empty(),"Toss did not leave the field");
    std::cout<<"Verified swipe thresholds, launch direction, lane change, body, spin and exit.\n";
}
static void verifyStreet(){
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=11;
    g.profile.prizes=g.profile.gateMask=31;g.profile.sideStars=8191;
    int tested=0;
    for(int stage=4;stage<=27;++stage)for(int seed=0;seed<64;++seed){
        g.random.seed(seed);g.start(stage);check(g.stage==stage,"Missing preview fixture");
        if(g.memoryDay() || g.powerDay()){check(g.street.empty(),"Skipped preview built a crowd");continue;}
        std::array<int,10> count{},seen{};int total=0;
        for(int n=0;n<g.level().waves;++n){
            auto w=g.waveAt(n);
            for(int i=0;i<w.count;++i){
                auto e=g.waveEnemy(w.first+i);
                if(e.armor!=3){++count[Game::streetType(e)];++total;}
            }
        }
        auto rng=g.random;g.fillStreet();
        check(rng==g.random && total>0 && !g.street.empty(),"Preview changed the wave random sequence");
        double foot=0;
        for(auto z:g.street){
            check(z.y()>=foot && z.y()<700 && z.x()>990,"Street grid or depth order incorrect");
            foot=z.y();auto a=gameData::streetLayout[z.kind];
            check(!(gameData::egyptStreet[z.row+a.y]&(1<<(z.column+a.x))),"Blocked street cell");
            ++seen[z.kind];
        }
        for(int k=0;k<10;++k){
            bool large=gameData::streetLayout[k].w>2;
            int expected=count[k]?(large?1:std::max(1,6*count[k]/total)):0;
            check(seen[k]==expected,"Unexpected preview type or count");
        }
        check(g.panOut()==2 && g.panBack()==2.5,"Wrong pan durations");
        if(stage==20){
            Game finale=g;finale.wave=15;finale.time=180;finale.launchWave();
            // The flag draws a random lane. The following four mummies
            // inherit the second Explorer's lane via RowSpawnType prev.
            constexpr int lanes[]={1,2,3,3,3,3,3,0,2,4};
            check(finale.zombies.size()==1+std::size(lanes),"Locked and Loaded II finale size");
            for(int i=0;i<int(std::size(lanes));++i)
                check(finale.zombies[i+1].row==lanes[i],"Locked and Loaded II lost a chained lane");
        }
        if(!g.beltDay() && !g.presetDay()){
            g.offerSeeds();check(g.presentingChoices() && g.cues.back()==Cue::pan,"Missing outward pan");
            auto delay=g.spawnTimer;
            g.cues.clear();g.tick(1.99);
            check(g.cues.empty() && g.presentingChoices(),"Chooser arrived early");
            g.tick(.02);
            check(g.cues==std::vector{Cue::offerSeeds},"Chooser arrival cue out of sync");
            g.tick(.4);check(!g.presentingChoices() && !g.wave && !g.spawned && g.spawnTimer==delay,"Preview advanced the lawn");
            selectTestPlants(g);g.beginDefense();g.tick(2.49);check(g.preview(),"Return pan ended early");
            g.tick(.02);check(!g.preview() && !g.spawned,"Return pan ended late");
        }
        ++tested;
    }
    std::cout<<"Verified "<<tested<<" randomized Egyptian street lineups against their wave types and blocked cells.\n";
}
static void verifyPowers(){
    verifyPinch();
    verifyToss();
    verifyLightning();
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=4;g.start(8);
    check(g.powerDay() && !g.hasFood() && !g.ready(Kind::shovel) && !g.level().seeds && !g.sun,"Power tutorial loaded regular tools");
    g.time=Game::openingEnd;
    for(int kind=0;kind<3;++kind){
        g.preparePower(kind,true);
        check(g.zombies.size()==Game::demoCounts[kind],"Wrong tutorial target count");
        for(int i=0;i<Game::demoCounts[kind];++i){
            auto& z=g.zombies[i];
            check(z.row==2 && std::abs(z.x-Game::handX(Game::demoOffsets[kind][i]))<1.e-5,"Wrong demo target position");
        }
        auto live=[&](){return std::count_if(g.zombies.begin(),g.zombies.end(),[](const auto& z){return z.hp>0 && !z.headless;});};
        check(!g.handVisible() && !g.demoBar(),"Premature demonstration");
        for(int t=0;t<120;++t){
            g.tick(1./60);
            if(t==8)check(std::abs(g.demoBar()-.5)<1.e-6,"Incorrect banner entrance");
            if(t<119)check(!g.handVisible(),"Glove did not wait for formation");
        }
        check(g.handVisible() && g.demoBar()==1 && live()==Game::demoCounts[kind],"Demo not ready after two seconds");
        double prior=g.handPose().x;
        int start=g.spawned;
        for(int t=0;g.demoAge+1./60<g.handDuration()-1.e-8 && t<800;++t){
            g.tick(1./60);
            auto pose=g.handPose();
            check(g.showing && pose.x>=prior-.001 && pose.x-prior<13,"Glove jumped or skipped an action");
            prior=pose.x;
            if(kind==0 && t==98)check(live()==4,"Pinch before contact frame");
            if(kind==0 && t==99)check(live()==3,"Missed first pinch");
            if(kind==1 && t==79)check(g.zombies[0].lift>0 && g.zombies[0].row==2,"Demo toss should lift to the right");
            if(kind==2 && t==149)check(g.zapping() && pose.id==gameData::gloveHold,"Missing three-second sustained zap");
        }
        check(!live() && start==g.spawned,"Demo did not hit the entire formation");
        g.tick(1./60);
        for(int t=0;t<120;++t){
            check(g.showing && !live(),"Demo did not wait after the glove exited");
            if(t==9)check(std::abs(g.demoBar()-.5)<1.e-6,"Incorrect banner exit");
            g.tick(1./60);
        }
        check(g.feedback==gameData::powerAdvice[kind],"Incorrect power selection prompt");
        check(!g.showing && live()==Game::demoCounts[kind],"Player did not get a fresh formation");
        g.preparePower(kind,true);g.tick(.125);g.startPower(kind);
        check(!g.showing && g.activePower==kind && live()==Game::demoCounts[kind],"Interrupted demo");
    }
    std::cout<<"Verified the 4/3/5 practice layouts, six glove clips, paired targets, sustained zap and player takeover.\n";
    g.preparePower(0,false);g.startPower(2);check(g.activePower<0,"Wrong socket advanced lesson");
    g.startPower(0);g.powerDown(0,0);g.paused=true;g.tick(1.);
    check(g.activePower==0 && g.powerLeft==5,"Paused power timed out");g.paused=false;
    for(int t=0;t<305;++t)g.tick(1./60);
    check(g.zombies.size()==4 && g.demonstration==0 && g.activePower<0,"Missed targets did not reset practice");
    check(g.retryWait>0 && g.missedPowers==1,"Practice retry started too soon");
    for(int t=0;t<120;++t)g.tick(1./60);
    check(g.activePower==0 && g.feedback==gameData::powerAdvice[4] && !g.spawned,"Practice retry or hint failed");
    g.preparePower(3,true);
    check(!g.powerLesson() && !g.missedPowers && g.feedback==gameData::powerAdvice[6],"Missing wave handoff");
    g.start(8);g.wave=4;g.launchWave();
    check(g.stormsLeft==8 && g.zombies.size()==9,"Day 5 storm incorrect");
    for(int t=0;t<55;++t)g.tick(1./60);
    check(g.stormsLeft==6 && g.zombies.size()==11 && g.zombies[9].row!=g.zombies[10].row,"Sandstorm should deliver two at a time");
    for(int t=0;t<120;++t)g.tick(1./60);
    check(g.stormsLeft==4 && g.zombies.size()==13,"Sandstorm group timing incorrect");
    std::cout<<"Verified power cooldowns, missed gestures, pause and paired sandstorm arrivals.\n";
}
static void verifyPanels(){
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=3;g.start(7);g.time=42;
    check(g.stage==7 && std::count(g.graves.begin(),g.graves.end(),700)==5,"Incorrect Day 4 layout");
    g.wave=4;g.launchWave();
    check(g.zombies.size()==3 && g.zombies[0].row==3 && g.waveHealth==1470,"Missing one-hump camel");
    for(int i=0;i<180;++i)g.updateCombat(1./60);
    auto& front=g.zombies[0];auto& hump=g.zombies[1];auto& tail=g.zombies[2];
    check(std::abs(tail.x-front.x-100)<1e-6 && Game::walkerClip(hump)==camelHumpNormWalk,"Separated camel panels");
    front.hp-=90;check(Game::walkerClip(front)==camelHeadDamage1Walk,"Panel did not crack");
    front.hp-=90;check(Game::walkerClip(front)==camelHeadDamage2Walk,"Panel did not splinter");
    front.hp-=80;g.updateCombat(1./60);
    check(front.surprise>2.9 && hump.camelPart==0 && tail.hp==490 && hump.hp==490 && g.smashes.size()==1,"Panel break propagated damage");
    double old=front.x;
    for(int i=0;i<175;++i)g.updateCombat(1./60);
    check(front.x==old,"Uncovered mummy skipped surprise");
    for(int i=0;i<12;++i)g.updateCombat(1./60);
    check(front.x<old,"Uncovered mummy stuck");
    g.zombies.clear();g.wave=11;g.launchWave();
    int mask=0,drops=0;
    for(auto& z:g.zombies){if(z.camelPart==0)mask|=1<<z.row;drops+=z.carrier;}
    check(mask==21 && g.zombies.size()==10 && drops==1 && g.stormsLeft==3,"Day 4 final formation wrong");
    check(g.zombies[1].camelPart==0 && g.zombies[1].carrier,"Day 4 carrier belongs to the first camel head");
    std::cout<<"Verified camel spacing, damage states, exposed mummies and fixed final rows.\n";
}
static void verifyWindContact(){
    using namespace gameData;
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=5;g.start(9);g.time=30;
    g.graves.fill(0);
    auto setup=[&](){
        g.zombies={{2,0,Game::sandX(600,5.),270,0,false,1,0,true}};
        auto& z=g.zombies.front();z.land=600;z.wind=5.;z.id=1;
        g.updateStorm(0);
    };
    setup();auto& z=g.zombies.front();
    check(g.nearestWalker(18) && g.trackingSand,"Traveling mummy did not attract pea fire");
    const double edge=z.x+contactOffset(mummyWalk,0);
    g.launchPea(2,z.x-40);
    double untilContact=(edge-(z.x-40+peaBox.x+peaBox.w))/(peaSpeed*Game::boardUnit);
    // Stop a quarter pixel short of the visible mummy, then cross that edge.
    const double margin=.25/(peaSpeed*Game::boardUnit);
    g.updateCombat(untilContact-margin);
    check(z.hp==270 && g.peas.size()==1,"Pea hit ahead of the traveling sprite");
    g.updateCombat(2*margin);
    check(z.hp==250 && g.peas.empty() && z.flash>0 && !g.impacts.empty() &&
          std::abs(g.impacts.back().x-edge)<1e-6,"Storm absorbed or displaced a pea");
    g.chill(z,1.);
    for(int n=0;n<60;++n){g.updateStorm(1./60);g.updateCombat(1./60);}
    check(z.wind==5 && z.x==Game::sandX(600,5.),"Frozen sandstorm kept traveling");
    g.strike(z,160);check(z.headless && z.hp==90,"Storm bleed boundary");
    g.strike(z,200);g.updateCombat(1./60);
    check(g.zombies.size()==1 && !z.powerKill && z.hp==0,"Fell before the end of the storm");
    g.updateStorm(2.);g.updateCombat(1./60);
    check(g.zombies.empty() && !g.trackingSand && g.sandFades.size()==1 && g.sandFades[0].x==600,
          "Wind failed to release at the correct position");
    g.updateStorm(19./60);check(!g.sandFades.empty(),"Lost last wind frame");
    g.updateStorm(1./60);check(g.sandFades.empty(),"Repeated wind outro");
    setup();auto& fresh=g.zombies.front();
    int tile=g.tileAt(fresh.x,Game::cy(18));
    g.plants[tile]={Kind::mine,300,0,0,Game::armingTime};
    check(Game::groundedAt(tile,fresh),"Sandstorm wrongly treated as a leap");
    g.updatePlants(0);
    check(g.bursts.size()==1 && !fresh.powerKill && fresh.headless,"Mine did not trigger in a sandstorm");
    setup();auto& swept=g.zombies.front();g.toss(swept,0,-64);g.updateStorm(.05);
    check(swept.lift>0 && !Game::inStorm(swept) && !g.trackingSand,"Power Toss dragged the storm along");
    std::cout<<"Verified traveling hits, freeze, bleed threshold, mine trigger, toss and 20-frame wind exit.\n";
}
static void verifyDesert(){
    verifyWindContact();
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=2;g.start(6);g.time=10;
    check(g.level().waves==12 && g.graves[14]==700 && g.graves[16]==700 && g.graves[33]==700,"Day 3 gravestones missing");
    check(!g.validTile(14,Kind::pea),"Could plant inside a tomb");
    g.plants[10]={Kind::cabbage,300};
    g.zombies.push_back({1,0,955,270,0,false,0,0,true});g.zombies.back().id=1;
    g.peas.push_back({1,Game::cx(14)-60});
    for(int i=0;i<120;++i){g.updateDesert(1./60);g.updatePlants(1./60);g.updateCombat(1./60);}
    check(g.graves[14]==680 && g.zombies.front().hp==230,"Projectile did not respect grave height");
    g.zombies.push_back({4,0,916,270,0,false,0,0,true});g.zombies.back().id=2;
    g.food=1;g.select(Kind::food);g.place(10);
    // Hold combat while projectiles land independently so the headless
    // walk cannot drain HP between two separate impacts.
    g.graves[0]=g.graves[1]=700;
    g.zombies[1].x=1024.75;
    g.zombies.push_back({3,0,1024.76,270,0,false,0,0,true});g.zombies.back().id=3;
    for(int i=0;i<31;++i)g.updatePlants(1./60);
    check(g.cabbages.empty(),"Plant Food barrage preceded use_action");
    g.updatePlants(1./60);
    if(g.cabbages.size()!=6){
        std::cerr<<"Cabbages "<<g.cabbages.size()<<" food "<<g.food<<" timer "<<g.plants[10].boost<<" graves ";
        for(int t=0;t<45;++t)if(g.graves[t]>0)std::cerr<<t<<' ';
        std::cerr<<"target ids ";
        for(auto& lob:g.cabbages)std::cerr<<lob.target<<' ';
        std::cerr<<'\n';
    }
    check(g.cabbages.size()==6,"Cabbage-pult missed a column, row, or off-board cutoff");
    g.zombies.pop_back();
    for(auto& lob:g.cabbages){
        check(lob.heavy && lob.flight>=1.2 && lob.flight<=1.38 && lob.arc>0,"Mega cabbage flight");
        check(lob.heightAt(0)==lob.y && lob.heightAt(1)==lob.destY && lob.heightAt(.5)<lob.y,"Lob endpoints or elevation");
    }
    int soundTick=-6;
    for(int i=0;i<84;++i){
        g.cues.clear();g.updateDesert(1./60);
        if(std::count(g.cues.begin(),g.cues.end(),Cue::volleyImpact)){
            check(i-soundTick>=6,"Mega cabbage sound not throttled across frame boundaries");
            soundTick=i;
        }
    }
    check(g.cabbages.empty() && soundTick>=71,"Barrage sound or impact missing");
    check(g.graves[0]==700 && g.graves[1]==500 && g.graves[14]==480 && g.graves[16]==500 &&
          g.graves[33]==500,"Barrage hit the wrong graves or dealt standard damage");
    check(g.zombies.size()==2 && g.zombies[0].hp==30 && g.zombies[1].hp==70,"Cabbage-pult volley missed a target");
    int before=g.profile.coins;g.profile.coins=2000;
    check(!g.buyFood() && !g.buyFood() && !g.confirmFood && g.profile.coins==2000,"Leaf purchase without Assist");
    g.profile.assist=true;
    g.buyFood();check(g.profile.coins==2000 && g.confirmFood,"Coin spend on first click");
    g.buyFood();check(g.profile.coins==1000 && g.food==1,"Plant Food purchase mismatch");
    g.profile.coins=before;
    g.profile.egyptCleared=5;g.start(9);
    for(int n=0;n<300;++n){
        g.startStorm(egyptEvents[g.level().first+11]);
        int mask=0;
        for(int i=0;i<6;++i){
            int tile=g.stormTiles.at(i);
            check(tile>=0 && tile<45 && tile%9>=4,"Off-board storm destination");
            if(i<5)mask|=1<<(tile/9);
            else check(std::find(g.stormTiles.begin(),g.stormTiles.begin()+5,tile)==g.stormTiles.begin()+5,"Duplicate storm destination");
        }
        check(mask==31,"Storm repeated a lane before drawing all five");
    }
    g.start(6);g.time=100;g.wave=11;g.launchWave();
    check(g.stormsLeft==3 && g.spawned==11,"Incorrect storm and final flag sizes");
    g.zombies.clear();
    for(int tick=0;tick<440;++tick)g.tick(1./60);
    check(g.scene==Scene::lawn && g.zombies.size()==3 && g.stormsLeft==0,"Storm cadence or victory gate wrong");
    check(!Game::inStorm(g.zombies[0]) && Game::inStorm(g.zombies[1]) && Game::inStorm(g.zombies[2]) && g.trackingSand,"Wind state incorrect");
    check(std::abs(g.zombies[2].wind-80./60)<1e-6,"Third storm group started at wrong time");
    check(Game::sandX(700,0)==700+Game::stormDistance && Game::sandX(700,3.5)==700+Game::stormDistance*.5 &&
          std::abs(Game::sandX(700,1.75)-700-Game::stormDistance*(1.-.06561279296875))<1e-6,"Storm easing curve mismatch");
    for(int tick=440;tick<779;++tick)g.tick(1./60);
    check(g.trackingSand && Game::inStorm(g.zombies.back()),"Wind ended with the first landing");
    g.tick(1./60);
    check(!g.trackingSand && !Game::inStorm(g.zombies.back()),"Storm did not end after seven seconds of travel");
    std::cout<<"Verified cover, lobbed shots, whole-board barrage, coin confirmation and storm groups.\n";
}
static void verifyMineFlight(){
    {
        Game board;board.profile.mapUnlocked=true;board.start(5);board.time=20;board.scene=Scene::lawn;
        constexpr int t=22;
        board.plants[t]={Kind::mine,300,0,0,Game::armingTime};
        auto at=[](int dx,int row=2){
            return Zombie{row,0,Game::cx(t)+dx*Game::boardUnit,270,0,false,0,0,true};
        };
        board.zombies={at(42),at(66),at(67),at(-86),at(-87),at(0,1),at(0,3),at(0),at(0)};
        board.zombies[7]=at(89);board.zombies[7].wind=2;board.zombies[8].lift=.25;
        board.updatePlants(0);check(board.bursts.empty(),"Mine triggered beyond its lane or on airborne enemies");
        board.zombies[0]=at(41);board.zombies[7].x=Game::cx(t);board.updatePlants(0);
        check(board.bursts.size()==1,"Mine trigger missed the rectangle edge");
        for(int i=0;i<9;++i){
            bool hit=i==0 || i==1 || i==3;
            check(board.zombies[i].powerKill==hit,"Mine victim kept walking or received a second death effect");
            check((hit || i==7)?board.zombies[i].hp<=0:board.zombies[i].hp==270,"Mine blast ignored the 60-unit edge, altitude or row");
        }
        std::cout<<"Verified mine trigger, both splash edges, adjacent lanes, sandstorm damage and flick immunity.\n";
    }
    Game g;g.profile.mapUnlocked=true;g.start(5);g.time=30;g.scene=Scene::lawn;
    g.random.seed(182);g.food=3;
    g.plants[20]={Kind::mine,300};
    g.feed(20);
    for(int i=0;i<41;++i)g.updatePlants(1./60);
    check(g.sprouts.empty(),"Mine launch early");
    g.updatePlants(1./60);check(g.sprouts.size()==2,"Missing mine use_action");
    auto a=g.sprouts[0].tile,b=g.sprouts[1].tile;
    check(a/9!=b/9 && a%9>=6 && b%9>=6 && !g.validTile(a,Kind::pea) && !g.validTile(b,Kind::nut),"Mine lane shuffle or reservation");
    g.updateFood(1.-1./60);check(g.sprouts.size()==2,"Clone landed early");
    g.updateFood(1./60);
    check(g.sprouts.empty() && !g.reserved[a] && g.plants[a].motion==Game::landingTime && g.count(Kind::mine)==3,"Clone landing pose");
    g.zombies={{a/9,0,Game::cx(a)+10,270,0,false,0,0,true}};
    for(int i=0;i<21;++i)g.updatePlants(1./60);
    check(g.bursts.empty(),"Mine detonated during landing");
    g.updatePlants(1./60);check(g.bursts.size()==1 && g.zombies.front().hp<=0,"Clone did not arm on landing");
    g.graves.fill(700);g.graves[5]=g.graves[3]=0;
    g.clonePotatoes(20);check(g.sprouts.size()==2 && g.sprouts[0].tile==5 && g.sprouts[1].tile==3,"One-lane fallback order");
    g.sprouts.clear();g.clonePotatoes(20);check(g.sprouts.empty(),"Clone landed on blocked tile");
    std::cout<<"Verified Potato Mine launch, lane choices, three-column priority, impact pose, arming and blocked rows.\n";
}
static void verifyFood(){
    verifyMineFlight();
    Game g;g.profile.mapUnlocked=true;g.start(5);g.time=10;
    check(g.level().waves==9 && g.sunValue()==25,"Egypt 2 rules mismatch");
    check(g.cooldown[2]==20 && g.cooldown[3]==20,"Tutorial cooldown leaked into Egypt");
    {
        Game clock=g;
        for(int i=0;i<1199;++i)clock.tick(1./60);
        check(clock.cooldown[2]>0 && clock.cooldown[3]>0,"Day 2 packets available early");
        clock.tick(1./60);
        check(!clock.cooldown[2] && !clock.cooldown[3],"Day 2 packets still locked at 20 seconds");
    }
    for(int i=0;i<9;++i){
        g.wave=i;g.zombies.clear();g.launchWave();
        int drops=int(std::count_if(g.zombies.begin(),g.zombies.end(),[](auto& z){return z.carrier;}));
        check(drops==int(i==1 || i==4 || i==6 || i==8),"Plant Food carrier on wrong wave");
        if(drops){
            const auto& first=g.zombies[i==8?1:0];
            check(first.carrier && !first.ra && first.armor==(i==8?1:0),"Wrong Day 2 carrier type");
        }
        if(i==2)check(g.zombies.front().armor==2 && g.zombies.front().row==2 && Game::walkerClip(g.zombies.front())==mummyBucket,"Missing center Buckethead");
    }
    g.start(5);g.time=20;
    g.launchPea(2,Game::cx(18));
    for(int n=0;n<60;++n)g.updateCombat(1./60);
    check(g.peas.size()==1 && std::abs((g.peas.front().x-Game::cx(18))/Game::cell-333./64.)<.00001,
          "Android pea travel must cover 333/64 tiles in one second");
    g.peas.clear();
    for(int k=0;k<4;++k){
        g.plants[k]={Kind(k),double(Game::seed(k).hp),10};g.food=1;
        check(g.select(Kind::food),"Could not arm Plant Food");
        g.place(8);check(g.food==1 && g.selected==Kind::none && g.cues.back()==Cue::foodOff,"Empty tile consumed Plant Food or did not disarm");
        check(g.select(Kind::food),"Could not rearm Plant Food");
        g.place(k);check(g.food==0,"Plant Food did not apply");
    }
    for(int i=0;i<130;++i){g.updatePlants(1./60);g.updateFood(1./60);}
    check(g.peas.size()==60 && g.suns.size()==6,"Plant Food counts mismatch");verifyVolley(g);
    check(g.plants[2].shield==8000 && g.count(Kind::mine)==3,"Armor or clones missing");
    for(auto& p:g.plants)if(p.kind==Kind::mine)check(p.age>=Game::armingTime,"Mine clone not armed");
    g.dropFood({1,0,623,0,0});g.food=Game::bankSize;
    check(g.pickLeaf(613,Game::cy(9)-47) && g.leaves.front().travel<0,"Full bank lost a drop");
    g.updateFood(12);check(g.leaves.empty(),"Expired leaf persisted");
    g.food=0;
    for(int i=0;i<2;++i){
        g.dropFood({1,0,623,0,0});check(g.pickLeaf(613,Game::cy(9)-47),"Could not collect leaf");
        check(g.leaves.back().slot==i && g.food==i+1,"Collected leaves overlap");
    }
    g.plants[0].boost=-1;g.feed(0);g.updateFood(Game::collectTime+.01);
    check(g.leaves.empty() && !g.leafFlash() && !g.fillingBank(),"Spent leaf left a phantom glow");
    Zombie z{};z.id=34;
    Game::updateCarrier(z,Game::arcDuration);
    check(z.arcTime<=-.5 && z.arcTime>=-2,"Carrier sparks repeat without delay");
    Game::updateCarrier(z,-z.arcTime);
    check(z.arcTime==0,"Carrier spark did not restart");
}
static void verifyWallnut(){
    using namespace gameData;
    Game g;g.profile.egyptCleared=1;g.profile.mapUnlocked=true;g.start(5);g.scene=Scene::lawn;g.time=12;
    constexpr int t=22;auto& p=g.plants[t];p={Kind::nut,4000};g.food=2;
    g.feed(t);g.updateBoost(t,1);
    check(p.boost<0 && p.shield==8000 && !g.validTile(t,Kind::food),"Full armor accepted another leaf");
    check(g.select(Kind::food),"Could not select spare leaf");
    g.place(t);check(g.cues.back()==Cue::foodFail && g.selected==Kind::none && g.food==1,"Full armor did not reject the extra leaf");
    Game::bitePlant(p,2666);
    check(Game::nutArmorPose(p.shield)==nutArmor1 && g.validTile(t,Kind::food),"Damaged shield cannot be repaired");
    Game::bitePlant(p,1);
    check(Game::nutArmorPose(p.shield)==nutArmor2 && p.hp==4000,"First shield threshold");
    Game::bitePlant(p,2667);
    check(Game::nutArmorPose(p.shield)==nutArmor3 && p.hp==4000,"Second shield threshold");
    Game::bitePlant(p,2676);
    check(!p.shield && p.hp==3990 && p.fading>0,"Armor failed to absorb partial bite");
    g.feed(t);g.updateBoost(t,1);
    check(p.shield==8000 && p.hp==3990,"Wall-nut repair reset underlying damage");
    constexpr int pose[]={nutIdle,nutCrack,nutSplit,nutBroken};
    for(int hp=4000;hp>0;--hp)
        check(Game::nutPose(hp)==pose[(hp>=3000)?0:(hp>=2000)?1:(hp>=1000)?2:3],"Wall-nut damage pose");
}
static void verifyPractice(){
    using P=Game::Practice;
    Game g;g.profile.mapUnlocked=true;g.profile.egyptCleared=1;g.start(5);g.startFoodLesson();
    g.tick(2.);for(int i=0;i<4;++i)g.advanceFoodDialog();
    for(int i=0;i<360;++i)g.tick(1./60);
    check(g.practice==P::aim && g.food==1 && g.zombies.empty() && g.wave==0,"Dry run advanced without feeding");
    check(g.select(Kind::food),"Demo leaf locked");g.place(Game::demoTile);
    for(int i=0;i<210;++i){
        g.tick(1./60);
        if(i==45)check(!g.peas.empty() && g.zombies.empty(),"Dry run needs real peas");
    }
    check(g.practice==P::firing && !g.food && g.zombies.empty(),"Dry run ended before 3.5 seconds");
    g.paused=true;g.tick(1);g.paused=false;
    check(g.practice==P::firing,"Practice timer advanced while paused");
    g.tick(1./60);
    check(g.practice==P::group && g.zombies.size()==4 && g.food==1 && !g.spawned,"Wrong first demonstration group");
    for(int i=0;i<3600 && g.scene==Scene::lawn;++i)g.tick(1./60);
    check(g.practice==P::retry && g.lines==5 && g.plants[Game::demoTile].kind==Kind::none,"Eaten demo Peashooter did not trigger retry");
    g.advanceFoodDialog();
    check(g.practice==P::intro && g.zombies.empty() && !g.food && !g.lines && g.plants[Game::demoTile].hp==Game::seed(0).hp,
          "Failed demonstration did not restart at Dave");
    std::cout<<"Verified empty lane, timed volley, mummies, plant death and Dave retry.\n";
}
static void verifyLeafMotion(){
    verifyPractice();
    Game g;g.profile.mapUnlocked=true;g.start(5);g.time=8;g.scene=Scene::lawn;g.food=0;
    Zombie z{2,0,560,0,0};z.id=1;g.dropFood(z);
    auto& leaf=g.leaves.front();auto body=Game::bodyBox(z);
    check(leaf.x==body.x+int(body.w)/2 && leaf.y==body.y+int(body.h)/4,"Wrong Plant Food emission point");
    double x=leaf.x,y=leaf.y;
    g.updateFood(1./60);
    check(std::abs(std::hypot((leaf.x-x)/Game::boardUnit,(leaf.y-y)/Game::rowUnit)-100./60)<1.e-6 &&
          std::abs(leaf.angle-50./60)<1.e-6,"Wrong Plant Food speed or turn");
    g.updateFood(.7);
    check(!g.pickLeaf(x,y) && g.pickLeaf(leaf.x,leaf.y),"Pickup box did not follow the leaf");
    x=leaf.x;y=leaf.y;g.updateFood(.1);
    check(leaf.x==x && leaf.y==y && g.food==1,"Flight continued after tap");
    g.updateFood(.4);
    check(leaf.progress()==.75 && leaf.opacity(false)==1. && g.leafFlash()==255 && g.fillingBank(),"Incorrect pickup easing or peak");
    g.updateFood(.375);
    check(leaf.opacity(false)==.5 && g.leafFlash()==111 && g.fillingBank(),"Incorrect pickup fade");
    g.updateFood(.125);
    check(g.leaves.empty() && !g.fillingBank() && !g.leafFlash(),"Bank missed one-second arrival");
    Game::Leaf ending{500,400};ending.age=gameData::leafLifetime-3.875;
    check(ending.opacity(false)<1.e-6 && ending.opacity(true)==1.,"Leaf blink or lesson exemption");
    ending.age=gameData::leafLifetime-.5;
    check(std::abs(ending.opacity(false)-.5)<1.e-5,"Incorrect final fade");
    auto saved=g.random;
    for(int row=0;row<5;++row)for(int origin:{125,305,700,960,1150,1340}){
        Zombie carrier{row,0,double(origin),0,0};carrier.id=10*origin+row;
        g.dropFood(carrier);
        for(int tick=0;tick<690;++tick){
            g.updateFood(1./60.);
            if(tick<120 || g.leaves.empty())continue;
            auto& l=g.leaves.front();
            check(l.x>=Game::cx(0)-.001 && l.x<=Game::cx(8)+.001 &&
                  l.y>=Game::cy(0)-.001 && l.y<=Game::cy(36)+.001,"Leaf drifted outside lawn");
        }
        g.updateFood(.1);check(g.leaves.empty(),"Plant Food did not expire");
    }
    check(g.random==saved,"Leaf flight altered enemy rolls");
    std::cout<<"Verified 30 Plant Food flights, off-screen returns, moving pickup, bank and expiry.\n";
}
static void verifyEgyptReturn(){
    {
        Game route;auto& profile=route.profile;profile.mapUnlocked=true;profile.cleared=4;
        for(int gate=0;gate<int(std::size(Profile::gateDay));++gate){
            profile.egyptCleared=Profile::gateDay[gate]-1;
            check(!route.canOpenGate(gate),"Egypt gate appeared a day early");
            ++profile.egyptCleared;
            check(route.canOpenGate(gate),"Gate requires a random key drop");
            profile.gateMask|=1<<gate;profile.prizes|=1<<gate;
            int start=gate?16+(gate-1)*3:15;
            for(int stage=start;stage<start+(gate?3:1);++stage){
                int before=profile.clearKeys();
                profile.sideStars|=1<<(stage-15);
                check(profile.clearKeys()==std::min(before+1,Profile::totalKeyCost()),"Side path key");
            }
        }
        profile.egyptCleared=11;
        check(profile.keys()==0 && profile.clearKeys()==17 && !profile.bonusKeys,"Unbalanced path cost");
        check(route.earnedPlant(11) && route.earnedPlant(12) && route.earnedPlant(13),"Challenge plants missing");
        profile.sideStars=1<<(20-15);profile.prizes=0;
        route.start(7);
        check(route.seedAt(route.seedChoices()-1)==11 && !route.earnedPlant(12),"Partial collection order");
    }
    Clip dave(daveIdle),penny(pennyIdle);
    check(dave.width>=310 && dave.height>=475 && penny.width>=550 && penny.height>=670,
          "Low-resolution dialogue resources");
    Game g;g.profile.cleared=4;g.profile.mapUnlocked=true;
    g.start(5);g.time=Game::openingEnd;
    g.updateWaves(17.99);
    check(g.cues.empty() && !g.spawned,"Warning before the wave");
    g.updateWaves(.01);
    check(g.spawned && std::count(g.cues.begin(),g.cues.end(),Cue::incoming)==1,"No warning at first spawn");
    Sound s;s.sync(g,100);
    check(s.selectedEffect==sfxAwooga[0] && s.scheduled().size()==1 &&
          std::abs(s.scheduled().front().at-104)<1.e-6,"Wrong incoming voice or crowd action");
    g.paused=true;s.sync(g,101);g.paused=false;s.sync(g,107);
    check(s.scheduled().size()==1 && std::abs(s.scheduled().front().at-110)<1.e-6,"Warning tail did not pause");
    s.sync(g,110);check(s.scheduled().empty(),"Warning crowd never fired");
    g.updateWaves(46);
    check(std::count(g.cues.begin(),g.cues.end(),Cue::incoming)==0,"Second warning over a normal wave");
    g.start(5);g.profile.effects=false;g.updateWaves(18);s.selectedEffect=0;s.sync(g,113);
    check(s.scheduled().empty() && s.selectedEffect==0,"Disabled effects played a warning");
    g.cues={Cue::fastOn,Cue::fastOff};s.sync(g,114);
    check(s.selectedEffect==0,"Disabled effects played a speed cue");
    g.profile.effects=true;g.cues={Cue::fastOn};s.sync(g,115);
    check(s.selectedEffect==zoomRelease && s.selectedPitch>1.,"Missing speed-up accent");
    g.cues={Cue::fastOff};s.sync(g,116);
    check(s.selectedEffect==zoomPress && s.selectedPitch<1.,"Missing slow-down accent");
    for(int day=1;day<=11;++day){
        g.profile.egyptCleared=day;g.profile.coins=0;
        g.start(day+3);
        check(g.repeatEgypt && g.bagPrize() && !g.starReward(),"Repeat day still awards a unique item");
        for(auto& m:g.mowers)m.used=true;
        g.scene=Scene::pickup;g.tick(Game::pickupDelay+.01);
        check(g.cues.back()==Cue::bagDrop && std::count(g.cues.begin(),g.cues.end(),Cue::specialDrop)==0,"Conflicting prize sounds");
        g.takePrize();check(g.cues.back()==Cue::bagOpen,"Repeat award sound");
        g.tick(Game::revealDuration+.01);
        check(g.scene==Scene::reward && g.profile.progress()==day && !g.readingNote() &&
              g.profile.coins==bagCoins*silverValue && !g.clearKeyAward,"Repeat award not credited once");
        g.rewardNext();check(g.scene==Scene::map && g.mapLine<0,"Repeat opened first-clear dialogue");
    }
    g.profile.egyptCleared=9;g.profile.prizes=7;g.profile.assist=true;g.start(4);
    check(g.requiredPackets()==4 && g.seedChoices()==11 && g.hasFood() && g.foodShop() && g.powersEnabled(),
          "Replay lost unlocked tools");
    g.offerSeeds();selectTestPlants(g);g.togglePacket(0);g.togglePacket(4);
    check(g.packetSlot(int(Kind::cabbage))==3,"Unlocked plant missing on replay");
    g.beginDefense();g.time=28;g.zombies.push_back({1,0,760,270});g.zombies.back().id=++g.nextId;
    g.plants[9]={Kind::cabbage,300};g.plants[9].age=12;
    for(int i=0;i<230 && g.zombies[0].hp==270;++i)g.tick(1./60);
    check(g.zombies[0].hp<270,"Unlocked cabbage on Day 1 never landed");
    g.profile.egyptCleared=11;g.start(4);
    check(g.replayStar() && !g.bagPrize() && g.requiredPackets()==6,"Star challenge replaced by bag");
}
static void verifyWaves() {
    verifyEgyptReturn();
    verifyWallnut();
    verifyLeafMotion();
    Game g;g.start(0);g.defend(3);g.updateWaves(3);
    check(g.wave==0 && g.spawned==1 && g.zombies.front().row==2,"First wave roster failed");
    check(g.nextWaveHealth>=int(zombieHealth*.5) && g.nextWaveHealth<=int(zombieHealth*.65),"Health trigger out of range");
    g.zombies.front().hp=g.nextWaveHealth;
    g.updateWaves(3.99);check(g.wave==0,"Wave arrived before four seconds");
    g.updateWaves(.02);
    check(g.wave==1 && g.zombies.size()==3 && g.spawnTimer==45,"Overlapping waves or flag deadline failed");
    double gap=g.zombies[2].x-g.zombies[1].x;
    check(g.zombies[1].wave==1 && g.zombies[1].x>=1067 && g.zombies[1].x<=1098 &&
          g.zombies[2].wave==1 && gap>=21 && gap<=52,"Jittered group spacing failed");
    g.updateWaves(44.99);check(!g.flagWarning,"Undamaged wave ended before deadline");
    g.updateWaves(.02);check(g.flagWarning && g.wave==1,"Flag warning did not precede wave");
    g.cues.clear();g.updateWaves(.24);
    check(g.cues.empty() && !g.finalBanner(),"Warning mixed before switch trigger");
    g.updateWaves(.02);
    check(g.cues.size()==1 && g.cues[0]==Cue::lastWarning,"Final warning switch timing");
    g.updateWaves(7.23);check(g.wave==1 && !g.finalBanner() && g.cues.size()==1,"Early flag or final banner");
    g.updateWaves(.02);check(g.wave==2 && g.zombies.size()==7,"Flag wave did not launch as a group");
    check(g.finalBanner() && g.cues.back()==Cue::flagSiren && g.banner==0,"Siren or banner missed launch");
    g.updateWaves(.59);check(g.cues.back()==Cue::flagSiren,"Play_FinalWave fired too soon");
    g.updateWaves(.02);check(g.cues.back()==Cue::finalWave,"Play_FinalWave not posted");
    g.updateWaves(1.4);check(!g.finalBanner(),"Final banner stuck on screen");
    check(g.zombies[3].armor==3,"Day 1 flag carrier missing");
    check(std::count(g.cues.begin(),g.cues.end(),Cue::finalWave)==1,"Flag sound repeated");
    for(auto& z:g.zombies)if(z.wave==2)z.hp=0;
    check(g.waveProgressPixels()==184,"Final wave meter overflowed or stopped short");
    g.profile.cleared=3;g.start(3);
    check(g.spawnTimer>=12.5 && g.spawnTimer<=14.5,"Day 4 setup window exceeded");
    g.updateWaves(g.spawnTimer-.01);
    check(!g.spawned,"Day 4 first wave arrived before setup time elapsed");
    g.updateWaves(.02);
    double deadline=g.spawnTimer;check(deadline>=25 && deadline<=31,"Normal wave deadline out of range");
    g.updateWaves(deadline-.01);check(g.wave==0,"Healthy wave ended before deadline");
    g.updateWaves(.02);check(g.wave==1 && g.zombies.size()==2,"Deadline failed with healthy survivor");
}

static void verifyMummyDamage(){
    Game g;g.stage=5;g.scene=Scene::lawn;
    Zombie basic{2,0,750,270,0,false,0,0,true};
    Zombie z=basic;
    auto pose=[&](){return Game::walkerClip(z);};
    g.strike(z,90);check(!z.armLost && pose()==mummyWalk,"Mummy lost arm before crossing threshold");
    g.strike(z,1);check(z.armLost && pose()==egyptWornWalk && g.debris.size()==1,"Missing loose arm");
    z.eating=true;g.strike(z,89);
    check(!z.headless && pose()==egyptWornEat,"Mummy lost head at exact threshold");
    g.strike(z,1);
    check(z.headless && !z.eating && pose()==mummyWalkNoHead && g.debris.size()==2,"Head loss failed to end meal");
    g.zombies={z};g.plants[2*9+6]={Kind::nut,4000};
    for(int i=0;i<60;++i)g.updateCombat(1./60);
    check(!g.zombies.empty() && std::abs(g.zombies[0].hp-70.1)<1e-7 && g.plants[24].hp==4000,"Headless walk damage");
    for(int i=0;i<224;++i)g.updateCombat(1./60);
    check(g.zombies.empty() && g.impacts.size()==1 && g.impacts.front().clip()==mummyDie,"Delayed collapse");
    auto falls=[&](){return std::count(g.cues.begin(),g.cues.end(),Cue::mummyFall);};
    g.scene=Scene::pickup;
    for(int i=0;i<75;++i)g.tick(1./60);
    check(!falls(),"Mummy fell before PAM sample");
    g.tick(1./60);check(falls()==1,"Mummy fall sample late");
    g.tick(1.);check(falls()==1 && g.impacts.empty(),"Repeated mummy fall");
    for(int armor=1;armor<=2;++armor){
        z=basic;z.armor=armor;int total=armor==1?coneHealth:bucketHealth;
        z.hp+=total;g.debris.clear();
        g.strike(z,total/3+1);check(pose()==(armor==1?egyptConeDentWalk:egyptBucketDentWalk),"First helmet dent");
        z.eating=true;g.strike(z,total/3+1);check(pose()==(armor==1?egyptConeCrushEat:egyptBucketCrushEat),"Helmet crush");
        g.strike(z,z.hp-270);check(pose()==mummyEat && g.debris.size()==1 && g.debris[0].image==(armor==1?lostCone:lostBucket),"Helmet release");
    }
    for(int role=1;role<=5;++role){
        z=basic;z.armor=role==1?3:0;z.ra=role==2;z.explorer=z.torch=role==3;z.raiser=role==4;z.pharaoh=role==5;
        z.hp=Game::bodyHealth(z);g.debris.clear();
        g.strike(z,z.hp*.4);check(Game::damagedPose(z) && !z.headless,"Missing hurt walk");
        z.eating=true;z.torch=false;check(Game::damagedPose(z),"Missing hurt bite");
        g.strike(z,z.hp*.6);
        check(z.headless && !z.eating && Game::damagedPose(z) && g.debris.size()==2 &&
              g.debris[1].image==looseEgypt[role][1],"Wrong Egypt accessory on head loss");
    }
    std::cout<<"Verified Egypt body and helmet transitions, no biting, 7% decay and frame-38 fall event.\n";
}

static void verifyVariation() {
    verifyMummyDamage();
    {
        Game test;test.stage=5;
        Zombie sample{2,0,820,270,0,false,0,0,true};
        double slow=1,fast=1;
        for(int i=0;i<2000;++i){
            test.beginWalk(sample);
            slow=std::min(slow,sample.pace);fast=std::max(fast,sample.pace);
            check(sample.phase>=0 && sample.phase<3 && sample.pace>=.9 && sample.pace<=1.1,"Mummy gait outside sheet limits");
        }
        check(slow<.901 && fast>1.099,"Mummy speed no longer randomized per zombie");
        for(int k=0;k<8;++k){
            Zombie z{2,0,900,270,0,false,0,0,true};
            if(k==1)z.armor=3;
            if(k==2)z.camelPart=0,z.hp=camelHp+camelFrontHp;
            if(k==3)z.ra=true;
            if(k==4 || k==5)z.pharaoh=true,z.hp=pharaohHp+(k==4?pharaohHelm:0);
            if(k==6)z.explorer=z.torch=true;
            if(k==7)z.raiser=true;
            test.beginWalk(z);
            const auto& gait=Game::gait(z);
            if(k==2 || k==5)check(z.pace==1,"Camel or sprint speed gained a random offset");
            constexpr int ground[]={10,16,16,16,12,23,16,16};
            check(gait.groundSpeed==ground[k] && z.phase<gait.frames/30.,"Wrong ground track");
            test.zombies={z};
            test.updateCombat(1./60);
            auto& after=test.zombies.front();
            const double step=(z.x-after.x)*64/Game::cell;
            check(std::abs(step-gait.speed*z.pace*64/60)<1e-8 &&
                  std::abs(step-(after.phase-z.phase)*ground[k])<1e-8,"Stride and feet diverged");
        }
        std::cout<<"Verified eight Egyptian walk tracks and 2,000 spawn speeds.\n";
    }
    Game g;g.profile.cleared=4;
    g.profile.egyptCleared=2;g.start(5);
    check(Game::adjustedWeight(0,{})==0 && std::abs(Game::adjustedWeight(.2f,{})-.002)<1e-6 &&
          std::abs(Game::adjustedWeight(.2f,{4,9})-.2)<1e-6 && std::abs(Game::adjustedWeight(.2f,{7,13})-.42)<1e-6,
          "Two-interval draw did not follow ARM weighting");
    g.wave=2;g.launchWave();
    check(g.zombies.front().row==2 && g.laneHistory[2].prior==0,"Authored bucket consumed a random lane");
    check(Game::egyptEntry(0,0,0)==1050.375 && Game::egyptEntry(mummyWidth,0,0)==1091.375 &&
          Game::egyptEntry(mummyWidth,1,39)==1166.96875 && Game::egyptEntry(camelBody.w,0,0)==1097.78125,
          "Egypt x conversion did not match 64-unit cells");
    std::array<int,5> counts{};
    int previous=-1,repeated=0;
    for(int n=0;n<10000;++n){
        auto before=g.laneHistory;
        int chosen=g.pickLane();++counts[chosen];
        repeated+=chosen==previous;previous=chosen;
        for(int r=0;r<5;++r){
            auto h=g.laneHistory[r];
            check(h.last==(r==chosen?0:before[r].last+1) && h.prior==(r==chosen?before[r].last+1:before[r].prior+1),
                "Lane history advanced incorrectly");
        }
    }
    for(auto count:counts)check(count>=1800 && count<=2200,"Biased lane draw");
    check(repeated>0 && repeated<800,"Lane draw became round-robin or ignored history");
    g.start(0);
    for(int i=0;i<5;++i)check(!g.laneHistory[i].last && !g.laneHistory[i].prior &&
        g.laneWeight(i)==float(g.active(i)),"History carried between levels or inactive row eligible");
    std::cout<<"Verified 10,000 two-interval lane draws with "<<repeated<<" adjacent repeats.\n";
    for(int stage:{5,6,7,9,10,12,13,14}){
        g.profile.egyptCleared=stage-4;g.start(stage);
        int frames=60*(stage==14?5:18);
        for(int n=0;n<frames-1;++n)g.updateWaves(1./60);
        check(!g.spawned && g.wave==0,"Early Egyptian wave");
        g.updateWaves(1./60);
        check(g.spawned && g.wave==0,"Incorrect Egyptian wave startup");
    }
    g.profile.egyptCleared=2;
    uint64_t offsets=0;
    for(int run=0;run<96;++run){
        g.start(5);g.wave=8;g.launchWave();
        std::array<int,5> index{};
        for(auto& z:g.zombies){
            double first=Game::egyptEntry(z.armor==3?0:mummyWidth,z.armor==3?0:index[z.row]++,0);
            double offset=(z.x-first)*64./Game::cell;
            check(offset==std::floor(offset) && offset>=0 && offset<40,"Invalid Egypt wave jitter");
            offsets|=uint64_t(1)<<int(offset);
        }
    }
    check(offsets==(uint64_t(1)<<40)-1,"Incomplete spread in Day 2 flag wave");
    int rowMask=0,spacing=0,delays=0;
    for(int i=0;i<96;++i){
        g.start(3);delays|=1<<int((g.spawnTimer-12.5)*5);
        for(int wave=0;wave<g.level().waves;++wave){
            g.wave=wave;g.zombies.clear();g.launchWave();
            check(g.spawned==g.roster().count,"Changed authored enemy count");
            for(int n=0;n<g.spawned;++n){
                auto& z=g.zombies[n];auto& e=enemies[g.roster().first+n];
                check(g.active(z.row) && (e.row==-1 || e.row==z.row) && e.armor==z.armor,"Invalid lane or armor");
                if(e.row==-1)rowMask|=1<<z.row;
            }
        }
        g.start(0);g.wave=1;g.launchWave();
        spacing|=1<<int((g.zombies[1].x-g.zombies[0].x-21)/4);
    }
    check(rowMask==31 && spacing==255 && delays==1023,"Replay RNG did not cover expected ranges");
    std::cout<<"96 replays: five random lanes, eight stagger bands, ten setup time bands. Fixed rows preserved.\n";
}

static void verifyVisibleEntry() {
    Game g;g.start(0);g.tick(Game::previewDuration+Game::openingEnd+.001);g.lesson=Lesson::secondPea;
    g.plants[18]={Kind::pea,300};
    g.select(Kind::pea);g.place(19);
    Clip clip(zombieWalk);
    bool seen=false,fired=false;
    for(int tick=1;tick<=450;++tick){
        g.tick(1./60);
        if(!fired && !g.peas.empty()){
            check(seen && tick>=322 && tick<=333,"Misaligned first shot");
            fired=true;
            std::cout<<"First pea released after "<<tick/60.<<" seconds\n";
        }
        if(!g.impacts.empty()){
            check(fired && tick>=395 && tick<=412 && g.zombies.front().flash>0,"First impact outside walkthrough interval");
            check(std::count(g.cues.begin(),g.cues.end(),Cue::groan)==1,"Opening groan missing or repeated");
            std::cout<<"First pea hit after "<<tick/60.<<" seconds at "<<g.impacts[0].x<<"\n";return;
        }
        if(seen)continue;
        if(g.zombies.empty())continue;
        const auto& z=g.zombies.front();
        auto frame=clip.decode(clip.index(z.phase,true));
        int visible=int(std::ceil((1024-z.x)/walkerZoom+clip.pivotX));
        for(int x=0;!seen && x<std::min(visible,int(clip.width));++x)for(DWORD y=0;y<clip.height;++y){
            if((frame[y*clip.width+x]>>24)<96)continue;
            std::cout<<"First visible Day 1 zombie pixel after second planting: "<<tick/60.<<" seconds\n";
            check(tick>=263 && tick<=271,"First visible zombie outside walkthrough interval");
            seen=true;break;
        }
    }
    check(false,"First zombie or shot never reached the viewport");
}

static void verifyJaws(){
    using namespace gameData;
    auto verify=[](Zombie z,int frames,const std::vector<int>& markers){
        Game g;g.profile.cleared=4;g.profile.egyptCleared=1;g.start(5);
        g.plants[23]={Kind::nut,double(seeds[2].hp)};
        z.row=2;z.x=Game::cx(23)+31;z.egypt=true;z.eating=true;
        g.zombies.push_back(z);
        for(int cycle=0;cycle<2;++cycle){
            std::vector<int> bites;
            for(int n=1;n<=frames*2;++n){
                g.cues.clear();g.updateCombat(1./60);
                if(std::count(g.cues.begin(),g.cues.end(),Cue::bite)){
                    bites.push_back(n);check(g.plants[23].flash>0,"Bite flash missing");
                }
            }
            check(bites==markers,"Jaw events did not match two full PAM cycles");
        }
    };
    Zombie z{};z.hp=zombieHealth;
    verify(z,259,{84,118,138,164,192,226,246,270,300,334,354,388,408,442,462,488});
    z.armor=3;verify(z,100,{70,98,134,160});
    z.armor=0;z.ra=true;verify(z,100,{70,98,134,160});
    z.ra=false;z.explorer=true;z.hp=350;verify(z,190,{102,142,188,236,276,314});
    z.explorer=false;z.raiser=true;z.hp=540;verify(z,123,{66,94,126,158,190,222});
    z.raiser=false;z.pharaoh=true;z.hp=pharaohHp+pharaohHelm;verify(z,118,{108,192});
    z.hp=pharaohHp;verify(z,54,{22,42});
    z.pharaoh=false;z.camelPart=0;z.hp=camelHp+camelFrontHp;verify(z,60,{26,86});
    Game g;g.profile.mapUnlocked=true;g.start(5);g.plants[23]={Kind::flower,eatDamage*.025};
    g.zombies.push_back({2,0,Game::cx(23)+30,zombieHealth,1.39,true,0,0,true});
    g.cues.clear();g.updateCombat(1./60);
    check(g.cues==std::vector{Cue::crunch},"Sunflower used a Wall-nut chew");
    g.cues.clear();g.updateCombat(1./60);
    check(g.plants[23].kind==Kind::none && g.cues==std::vector{Cue::finishBite},"Plant removal lost its gulp");
    g.cues.clear();g.updateCombat(1./60);
    check(g.cues.empty(),"Gulp repeated on an empty tile");
    std::cout<<"Verified bites and flashes through two loops on each of eight Egypt rigs.\n";
}
static void verifyContact() {
    verifyJaws();
    Game g;g.start(0);
    g.zombies={{2,0,620,zombieHealth,0},{1,0,515,zombieHealth,0},{2,0,555,zombieHealth,0}};
    g.peas={{2,500},{2,500}};g.updateCombat(.35);
    check(g.peas.empty() && g.zombies[2].hp==zombieHealth-2*peaDamage &&
          g.zombies[0].hp==zombieHealth && g.zombies[1].hp==zombieHealth,"Swept pea hit wrong target or lane");
    check(std::count(g.cues.begin(),g.cues.end(),Cue::splat)==1,"Simultaneous splats exceeded throttle");
    check(std::abs(g.impacts[0].x-(555+contactOffset(zombieWalk,0)))<1e-6,"Splat appeared behind contact");
    g.peas={{2,500}};g.updateCombat(.2);
    check(std::count(g.cues.begin(),g.cues.end(),Cue::splat)==2,"Later impact was muted");
    int tested=0;
    std::vector<Zombie> poses;
    for(int armor=0;armor<4;++armor)for(bool eat:{false,true})
    for(int state=0;state<(armor==0?2:armor==3?1:3);++state){
        double hp=armor==0?zombieHealth*(state==0?1.:.4):armor==3?zombieHealth:
                  zombieHealth+(armor==1?coneHealth:bucketHealth)*(1.-state*.4);
        poses.push_back({2,armor,640,hp,0,eat});
    }
    for(bool eat:{false,true})for(int type:{0,1,3,4})
        poses.push_back({2,type==4?0:type,640,zombieHealth+(type==1?coneHealth:0),0,eat,0,0,true,type==4});
    for(double spell:{0.,raUpDuration,raUpDuration+raPowerDuration}){
        poses.push_back({2,0,640,double(zombieHealth),0,false,0,0,true,true,50,spell});
        poses.back().lowering=spell>raUpDuration;
    }
    for(bool eat:{false,true})for(int armor:{1,2})for(double part:{.55,.20})
        poses.push_back({2,armor,640,zombieHealth+part*(armor==1?coneHealth:bucketHealth),0,eat,0,0,true});
    for(int role=0;role<7;++role){
        Zombie z{2,role==1?3:0,640,110,0,false,0,0,true};
        z.armLost=true;z.ra=role==2;z.explorer=role==3 || role==6;z.torch=role==3;
        z.raiser=role==4;z.pharaoh=role==5;
        poses.push_back(z);
        if(!z.torch){
            auto meal=z;meal.eating=true;poses.push_back(meal);
        }
        if(z.ra)for(double spell:{0.,raUpDuration,raUpDuration+raPowerDuration}){
            auto cast=z;cast.spell=spell;cast.lowering=spell>raUpDuration;poses.push_back(cast);
        }
        if(z.raiser){auto cast=z;cast.castingLeft=1;poses.push_back(cast);}
        z.headless=true;z.hp=54;poses.push_back(z);
    }
    for(auto z:poses){
        Clip rig(Game::walkerClip(z));
        for(unsigned i=0;i<rig.count;++i){
            z.phase=(i+.25)/rig.fps;
            auto frame=rig.decode(rig.order[i]);
            double front=1000;
            for(unsigned y=0;y<rig.height;++y){
                double dy=(y+.5-rig.pivotY)*walkerZoom+walkerFoot-Game::projectileY;
                if(std::abs(dy)>=projectileRadius)continue;
                for(unsigned x=0;x<rig.width;++x)if((frame[y*rig.width+x]>>24)>=112){
                    front=std::min(front,(double(x)-rig.pivotX)*walkerZoom+projectileRadius-
                                   std::sqrt(projectileRadius*projectileRadius-dy*dy));break;
                }
            }
            check(std::abs(Game::peaTarget(z).x-z.x-front)<.51,"Collision missed animated silhouette");
            ++tested;
        }
    }
    std::cout<<"Checked silhouette contact on "<<tested<<" frames in "<<poses.size()<<" walking, eating and casting clips.\n";
    g.zombies.clear();g.plants[23]={Kind::nut,double(seeds[2].hp)};
    double edge=Game::cx(23)+36;
    double speed=Game::cell*zombieSpeed;
    g.zombies.push_back({2,0,edge+speed,zombieHealth,0});
    g.updateCombat(.5);check(!g.zombies.front().eating && g.plants[23].hp==seeds[2].hp,"Bite began before contact");
    g.updateCombat(1);
    check(g.zombies.front().eating && std::abs(g.plants[23].hp-(seeds[2].hp-.5*eatDamage))<1e-6 &&
          std::abs(g.zombies.front().x-edge)<1e-6,"Bite damage included time spent walking");
    g.updateCombat(.89);check(std::count(g.cues.begin(),g.cues.end(),Cue::bite)==0,"Chew sounded before the jaw closed");
    g.updateCombat(.02);check(std::count(g.cues.begin(),g.cues.end(),Cue::bite)==1 && g.plants[23].flash>0,"Jaw flash or chew sound missed");
    g.plants[23]={Kind::mine,300,0,0,Game::armingTime};
    auto trigger=Game::translated(mineTrigger,Game::cx(23),Game::cy(23));
    double contact=trigger.x+trigger.w-Game::zombieOriginX-bodyBoxes[0].x;
    g.zombies.front().x=contact+.01;g.updatePlants(0);
    check(g.bursts.empty(),"Mine exploded outside trigger");
    g.zombies.front().x=contact;g.updatePlants(0);
    check(g.bursts.size()==1 && g.zombies.front().hp<=0,"Mine missed its trigger edge");
    for(bool ra:{false,true}){
        Game egypt;egypt.profile.cleared=4;egypt.start(4);
        egypt.plants[23]={Kind::nut,double(seeds[2].hp)};
        egypt.zombies.push_back({2,ra?0:3,edge-5,zombieHealth,0,true,0,0,true,ra});
        std::vector<int> bites;
        for(int n=1;n<=200;++n){
            egypt.cues.clear();egypt.updateCombat(1./60);
            if(std::count(egypt.cues.begin(),egypt.cues.end(),Cue::bite))bites.push_back(n);
        }
        check(bites==std::vector<int>{70,98,134,160},"Egyptian jaw timing drifted");
    }
}

static void isolatedMechanics() {
    verifyPlantColors();
    verifyPultTimelines();
    {
        Game memory;memory.profile.mapUnlocked=true;memory.profile.egyptCleared=8;memory.start(11);
        memory.profile.coins=2000;
        for(int i=0;i<60*65 && memory.scene==Scene::lawn;++i){
            memory.tick(1./60);
            if(i==380){
                memory.startPower(1);memory.startPower(1);memory.buyFood();memory.buyFood();
                check(memory.profile.coins==2000 && !memory.food && !memory.select(Kind::shovel),"Ghost controls in Mummy Memory");
            }
        }
        check(memory.scene==Scene::lost,"Undefended panels did not reach house");
    }
    verifyBelt();verifyMemory();verifyOrchard();verifyRepeater();verifyPharaoh();verifyTombs();verifyFrost();verifyStreet();verifyPowers();verifyPanels();verifyDesert();verifyFood();verifyWaves();verifyVisibleEntry();verifyContact();
    {
        Game g;g.scene=Scene::pickup;g.stage=3;g.profile.coins=goldValue;g.mowers[2].used=true;
        g.rewardAge=Game::pickupDelay;g.takePrize();
        g.tick(.95);check(g.profile.coins==goldValue,"Silver credited before flight");
        g.tick(1.);g.tick(.95);
        check(g.profile.coins==goldValue+4*silverValue && std::count(g.cues.begin(),g.cues.end(),Cue::silver)==4,
              "Used mower earned a coin or a bonus paid twice");
        g.tick(1);g.nextLine();check(g.lines==0,"Skipped Dave's opening entrance");
    }
    {
        Game g;g.profile.cleared=1;g.start(1);
        g.time=20;g.dropTimer=30;g.plants[9]={Kind::flower,300,6,flowerSunDuration-flowerSunRelease+.01};
        g.updatePlants(.02);check(g.suns.size()==1,"Sunflower emission missing");
        auto initial=g.suns.front();
        g.produceSun(.32);
        check(g.suns.front().y<initial.y && g.suns.front().x!=initial.x,"Sunflower sun skipped the arc");
        g.produceSun(.6);check(g.suns.front().y==initial.ground,"Sun failed to settle");
    }
    {
        Game speech;speech.scene=Scene::story;speech.lines=2;speech.nextLine();
        speech.tick(tacoBiteTime-.001);check(speech.cues.empty(),"Taco sounded before contact");
        speech.tick(.002);check(speech.cues==std::vector{Cue::tacoBite},"Missing taco chomp");
        speech.tick(1.);check(speech.cues==std::vector{Cue::tacoBite,Cue::dave},"Chomp did not precede Dave's reaction");
    }
    {
        Game timed;timed.profile.cleared=4;timed.start(3);
        timed.plants[18]={Kind::pea,300};timed.plants[27]={Kind::flower,300};
        timed.zombies.push_back({2,0,990,zombieHealth,0});
        timed.updatePlants(0);
        double epsilon=.00001;
        timed.updatePlants(plantAttackRelease-epsilon);
        check(timed.peas.empty() && timed.suns.empty(),"Action fired before its PAM marker");
        timed.updatePlants(2*epsilon);
        check(timed.peas.size()==1 && timed.peas[0].x==Game::cx(18)+shotX,"Peashooter missed its firing marker");
        timed.updatePlants(flowerSunRelease-plantAttackRelease-2*epsilon);
        check(timed.suns.empty(),"Sunflower released sun early");
        timed.updatePlants(2*epsilon);
        check(timed.suns.size()==1 && timed.suns[0].y==Game::cy(27)+flowerSunY,"Sunflower missed its release marker");
    }
    Game g;g.profile.cleared=4;g.start(3);g.tick(Game::previewDuration);g.tick(Game::openingEnd);
    check(g.required()==Kind::none && g.level().seeds==4 && g.cooldown[3]==12. &&
          g.validTile(0,Kind::mine) && g.validTile(44,Kind::mine),"Day 4 restricted the seed bank or planting area");
    g.cooldown[3]=0;g.select(Kind::mine);g.place(23);
    g.zombies.push_back({2,2,Game::cx(23)+39,zombieHealth+bucketHealth,0});
    g.updatePlants(.1);check(g.plants[23].kind==Kind::mine && g.bursts.empty(),"Unarmed mine exploded");
    g.plants[23].age=Game::armingTime;g.updatePlants(.1);g.updateCombat(.01);
    check(g.plants[23].kind==Kind::none && g.zombies.empty() && g.coinWaiting,"Armed mine or bucket coin failed");
    g.start(2);g.tick(Game::previewDuration);g.tick(Game::openingEnd);
    for(int tile:{11,21,14}){
        check(g.plants[tile].backwards,"Day 3 Peashooter started on wrong tile");
        g.select(Kind::shovel);g.place(tile);
    }
    check(g.secondCountdown && !g.preview() && !g.select(Kind::flower),"Missing Day 3 second countdown");
    g.cues.clear();g.tick(Game::shovelAdviceDuration);g.tick(Game::openingEnd);
    check(g.cues==std::vector{Cue::ready,Cue::set,Cue::startPlant} && g.suns.empty(),"Shovel countdown effects out of order");
    check(g.required()==Kind::none && g.lesson==Lesson::defend && g.cooldown[2]==12.,
          "Day 3 forced a Wall-nut after digging");
    g.cooldown[2]=0;g.select(Kind::nut);g.place(23);g.zombies.push_back({2,1,Game::cx(23)+30,zombieHealth+coneHealth,0});
    g.updateCombat(1);check(g.zombies[0].eating && g.plants[23].hp==seeds[2].hp-eatDamage,"Wall-nut blocking failed");
    g.zombies.clear();g.zombies.push_back({2,0,228,270,0});g.updateCombat(.01);
    check(g.mowers[2].used && g.zombies.empty() && g.mowers[2].launched==g.time,"First breach did not launch mower");
    const auto launched=g.time;
    g.time=launched+4.99;check(g.laneWeight(2)==.01f,"Missing mower grace period");
    g.time=launched+5;check(std::abs(g.laneWeight(2)-1./9.)<1e-6,"Wrong mower ramp start");
    g.time=launched+22.5;check(g.laneWeight(2)==.5f,"Wrong mower ramp midpoint");
    g.time=launched+45;check(g.laneWeight(2)==1.f,"Mower row never restored");
    for(int i=0;i<200;++i)g.updateCombat(.02);
    check(std::count(g.cues.begin(),g.cues.end(),Cue::mower)==1,"Mower did not sound once");
    g.zombies.push_back({2,0,170,270,0});g.updateCombat(.01);check(g.scene==Scene::lost,"Second breach did not lose");
}

static void replayTest(){
    auto temp=std::filesystem::temp_directory_path()/(L"pvz2-replays-"+std::to_wstring(GetCurrentProcessId())+L".dat");
    View v(temp);auto& g=v.game;
    HWND wnd=createWindow(GetModuleHandleW(nullptr),v);check(wnd!=nullptr,"Replay window creation failed");
    Player p{v,wnd};g.profile.cleared=4;
    constexpr int runs=16;
    int completed=0,retries=0;
    std::array<int,Game::lastDay+1> losses{};
    for(int seed=0;seed<runs;++seed){
        std::filesystem::remove(temp);
        v.saved=g.profile=Profile{};g.profile.cleared=4;
        g.random.seed(1729+seed*7919);
        for(int stage=0;stage<=Game::lastDay+3;++stage){
            g.profile.mapUnlocked=stage>=5;g.profile.egyptCleared=std::max(0,stage-4);
            g.start(stage);
            // Simulate a second window finishing the day after this deal began.
            if(g.memoryDay() && seed%2==0)g.profile.egyptCleared=8;
            int attempts=0;
            for(;;){
            try{
            for(int tick=0;tick<60*std::max(500,45*g.level().waves) && g.scene==Scene::lawn;++tick){
                if(g.openingPhase()==3 && tick%15==0){if(stage>=5)p.defendEgypt();else p.help();}
                g.tick(1./60);
            }
            }catch(const std::exception&){
                std::cerr<<"Error at seed "<<seed<<", stage "<<stage<<" active "<<g.stage<<" tick "<<g.time<<" profile "<<g.profile.progress()
                         <<" wave "<<g.wave<<" count "<<g.dealCount<<"/"<<g.dealSize<<" initial "<<g.initialGroups<<" deck "<<g.deck.size()<<"\n";
                throw;
            }
            // Repeat from the actual loss dialog. Keep the same bank, upgrades
            // and coin balance, and require a clean opening before trying again.
            if(stage>=9 && !g.memoryDay() && g.scene==Scene::lost && ++attempts<(g.beltDay()?8:4)){
                check(g.profile.progress()==stage-4,"Loss saved a win");
                auto coins=g.profile.coins;
                ++retries;++losses[stage-3];p.button(Action::retry);g.finishMovie();
                for(int n=0;n<12 && g.scene==Scene::story;++n){g.tick(2);g.nextLine();}
                if(!g.beltDay()){
                    check(g.scene==Scene::chooser && g.packetCount==0,"Missing chooser on retry");selectTestPlants(g);
                    p.button(Action::plantNow);
                }
                check(g.scene==Scene::lawn && !g.spawned && g.zombies.empty() && !g.food && g.profile.coins==coins,
                      "Dirty lawn on retry");
                if(g.beltDay())check(!g.packetCount,"Dirty conveyor on retry");
                continue;
            }
            break;
            }
            if(g.scene!=Scene::pickup){
                for(auto& z:g.zombies)std::cerr<<"row="<<z.row<<" x="<<z.x<<" hp="<<z.hp<<" torch="<<z.torch<<" ";
                std::cerr<<"sun="<<g.sun<<" PF="<<g.food<<" peas="<<g.count(Kind::pea)<<" cabbage="<<g.count(Kind::cabbage)<<" ";
            }
            if(g.scene!=Scene::pickup)std::cerr<<"Replay "<<seed<<(stage>=4?", Egypt ":", Tutorial ")<<(stage>=4?stage-3:stage+1)<<" stalled at wave "<<g.wave+1<<" after "<<g.time<<"s, scene "<<int(g.scene)<<" zombies "<<g.zombies.size()<<"\n";
            check(g.scene==Scene::pickup,"Replay did not reach the reward");
            ++completed;
        }
    }
    DestroyWindow(wnd);std::filesystem::remove(temp);
    for(int d=1;d<=Game::lastDay;++d)if(losses[d])std::cout<<"Egypt Day "<<d<<": "<<losses[d]<<" retries.\n";
    std::cout<<retries<<" total retries after legitimate losses.\n";
    std::cout<<completed<<" complete campaign encounters across "<<runs<<" random seeds reached the prize.\n";
}

static void verifyLoot(const std::filesystem::path& temp){
    SaveFile file(temp);Game g;
    g.profile.cleared=4;g.profile.egyptCleared=3;g.profile.mapUnlocked=true;
    g.profile.rollSeed=3317;
    int silver=0,keys=0,diamonds=0;
    // 15 x 10-wave replays span exactly two full key periods.
    for(int i=0;i<15;++i){
        auto old=file.read();g.start(4);auto savedRng=g.random;
        g.rollLoot();g.rollLoot();
        check(g.random==savedRng && g.profile.lootTicks==(i+1)*12,"Loot stream affected lanes or rolled twice");
        for(auto item:g.assigned){
            keys+=item.kind==Game::keyDrop;silver+=item.kind==Game::silverDrop;diamonds+=item.kind==Game::jewelDrop;
            check(g.lootFor(item.group,item.slot)==item.kind,"Duplicate loot slot");
        }
        check(file.write(g.profile,old) && file.read()==g.profile,"Loot schedule was lost on disk");
        g.profile=file.read();
    }
    check(keys==4 && silver>=60 && silver<=180 && diamonds>=3 && diamonds<=4,"Per-period roll count");
    g.profile.egyptCleared=4;g.start(8);auto old=g.profile;g.rollLoot();
    check(g.profile==old && g.assigned.empty(),"Loot during power tutorial");
    g.start(7);int before=g.profile.keys();
    for(int kind=Game::silverDrop;kind<=Game::keyDrop;++kind)g.dropPrize(kind,150.+165*kind,385.);
    g.updateLoot(.84);
    check(std::count(g.cues.begin(),g.cues.end(),Cue::keyGround)==1,"Key landing sound");
    for(auto& p:g.treasure){
        check(g.pickLoot(p.x(),p.y()) && !g.pickLoot(p.x(),p.y()),"Treasure pickup repeated");
    }
    check(g.profile.coins==1110 && g.profile.keys()==before+1,"Wrong diamond, silver, gold or key value");
    g.updateLoot(1.);
    g.dropPrize(Game::keyDrop,520,310);g.dropPrize(Game::goldDrop,680,310);g.updateLoot(20);
    check(g.treasure.size()==1 && g.treasure[0].kind==Game::keyDrop,"Expired key or lingering coin");
    g.scene=Scene::pickup;g.tick(.05);
    check(g.profile.keys()==before+2,"Lost last zombie's key");
    std::filesystem::remove(temp);
    std::cout<<"Verified silver, gold, diamonds, keys, loot periods, audio and save round trips.\n";
}
static void verifySunlight(){
    Game g;g.stage=5;g.time=70;g.scene=Scene::lawn;g.random.seed(358);
    constexpr double xUnit=Game::boardUnit,yUnit=Game::rowUnit;
    double soon=100,late=0;
    for(int i=0;i<500;++i){
        double first=g.initialBloom(i%2?Kind::twinSun:Kind::flower);
        soon=std::min(soon,first);late=std::max(late,first);
    }
    check(soon>=3.125 && soon<3.4 && late>12.2 && late<=12.5,"First bloom distribution");
    bool cappedJitter=false;
    for(int i=1;i<=128;++i){
        g.suns.clear();g.dropFromSky();
        const auto& s=g.suns.back();
        double base=std::min(skyMax,skyBase+skyIncrease*i);
        check(s.x>=Game::left+60*xUnit && s.x<Game::left+9*Game::cell-60*xUnit && s.ground>=Game::top+140*yUnit &&
              s.ground<Game::top+5*Game::lane-60*yUnit && s.y<50,"Sky margins or initial altitude");
        check(g.dropTimer>=base && g.dropTimer<base+skyRange,"Sky increase and range");
        cappedJitter|=g.dropTimer>skyMax+1;
        double start=s.y;g.produceSun(.5);check(std::abs(s.y-start-33.5*yUnit)<.0001,"Sky fall speed");
    }
    check(cappedJitter,"Sky stopped varying after the cap");
    g.suns.clear();g.dropTimer=30;
    bool east=false,west=false;
    for(int t=0;t<45;++t){
        g.flowerDrop(t,0,flowerSunY);
        auto& s=g.suns.back();
        check(s.flying && std::abs(s.dx)<=40*xUnit && s.dz>=170*yUnit && s.dz<=340*yUnit,"Flower launch range");
        check(s.ground==Game::cy(t)-(t>=36?10*yUnit:0) && s.dy==(t>=36?0:5*yUnit),"Bottom-row release");
        east|=s.dx>0;west|=s.dx<0;
        auto single=s;
        Game::advanceSun(single,1.5);
        for(int frame=0;frame<90;++frame)Game::advanceSun(s,1./60);
        check(!s.flying && s.y==s.ground && std::abs(s.x-single.x)<.001 && std::abs(s.settled-single.settled)<.001,
              "Sun flight depended on render rate");
        check(s.x>=Game::left+Game::sunRadius*xUnit && s.x<=Game::left+(600-Game::sunRadius)*xUnit,"Sun crossed wall");
    }
    check(east && west,"One-way flower spray");
    g.suns.clear();Zombie ra{2,0,640,270};ra.stolen=75;g.releaseRa(ra);
    check(g.suns.size()==3 && g.suns[0].dx>0 && std::abs(g.suns[1].dx)<.001 && g.suns[2].dx<0 &&
          std::abs(g.suns[1].dz-100*yUnit)<.001,"Ra refund angles");
    g.produceSun(1.5);g.sun=maxSun-5;g.displayedSun=g.sun;
    auto s=g.suns.front();
    check(g.collect(s.x,s.y) && g.sun==maxSun && g.collected.back().amount==5,"Partial pickup near cap");
    s=g.suns.front();check(g.collect(s.x,s.y) && g.sun==maxSun && !g.collected.back().amount,"Sun cap");
    g.produceSun(8);check(g.suns.empty(),"Sun expiration");
    std::cout<<"Verified 128 sky drops, 45 launch arcs, Twin and Ra paths, expiration and currency cap.\n";
}
static void verifyRa(){
    verifySunlight();
    Game g;g.stage=5;g.time=70;g.scene=Scene::lawn;
    g.zombies={{0,0,690,270,0,false,0,0,true,true},{3,0,510,270,0,false,0,0,true,true}};
    auto& closeRa=g.zombies[1];auto& distantRa=g.zombies[0];
    g.suns={{440,310,520,.9},{600,535,550,1.1,0,4,455}};
    auto tick=[&](int n){for(int i=0;i<n;++i)g.updateCombat(1./60);};
    tick(1);
    check(!g.suns[0].claimant && closeRa.claimed==25 && !distantRa.claimed && g.cues.back()==Cue::siphon,"Ra chose the wrong sun or distance");
    g.suns[0].age=1.01;tick(1);
    check(closeRa.claimed==50 && std::count(g.cues.begin(),g.cues.end(),Cue::siphon)==1,"Multi-link replayed wand");
    check(g.collect(600,535) && g.sun==25,"Player could not rescue moving sun");
    tick(5);
    check(g.suns[0].x==440 && closeRa.stolen==0,"First tug too early");
    tick(12);double x=g.suns[0].x;
    check(x>440 && closeRa.claimed==25,"Missing first tug");
    tick(24);check(g.suns[0].x==x,"Gap between pulls lost");
    closeRa.frozen=2;double phase=closeRa.phase;tick(20);
    check(closeRa.phase==phase && g.suns[0].x==x,"Frozen Ra pulled a sun");
    closeRa.frozen=0;tick(12);check(g.suns[0].x>x,"Missing second tug");
    distantRa.stolen=raCapacity;closeRa.hp=0;tick(1);
    check(g.suns.size()==1 && !g.suns.front().claimant && g.zombies.size()==1,"Interrupted link released twice");
    tick(2);check(!g.suns[0].claimant,"Full Ra claimed another sun");
    g.zombies[0].stolen=raCapacity-25;tick(1);check(g.suns[0].claimant,"Free slot not used");
    tick(240);check(g.zombies[0].stolen==raCapacity && g.suns.empty(),"Distant transfer never completed");
    Sound sound;int wands=0;
    sound.seedVoices(2);g.zombies.clear();
    for(int i=0;i<400;++i){
        g.cues={Cue::siphon};sound.sync(g,i*2.);
        check(sound.selectedEffect==raSuck1 || sound.selectedEffect==raSuck2,"Missing Ra suction");
        if(sound.scheduled().empty())continue;
        auto entry=sound.scheduled().back();
        check(std::find(std::begin(sfxRaZombieWandActivate),std::end(sfxRaZombieWandActivate),entry.id)!=std::end(sfxRaZombieWandActivate) &&
              entry.pitch>=std::exp2(580/1200.) && entry.pitch<=std::exp2(880/1200.),"Ra wand pitch");
        ++wands;sound.selectedEffect=0;sound.sync(g,i*2.+.99);check(!sound.selectedEffect,"Wand early");
        sound.sync(g,i*2.+1);check(sound.selectedEffect==entry.id,"Wand delayed cue");
    }
    check(wands>10 && wands<54,"Wand probability");
    g.cues={Cue::raDeath};sound.sync(g,802);check(sound.selectedEffect==sfxRaZombieDeath[0],"Ra death sound missing");
    std::cout<<"Verified Ra selection, multiple suns, rescue, interruption and absorption. "<<wands<<" wand takes in 400 claims.\n";
}
static void verifyMowers(const std::filesystem::path& captures={}){
    auto sandbox=std::filesystem::temp_directory_path()/(L"pvz2-sweep-"+std::to_wstring(GetCurrentProcessId())+L".dat");
    View v(sandbox);
    Game& g=v.game;
    g.profile.egyptCleared=7;g.profile.mapUnlocked=true;g.start(9);g.time=24;g.scene=Scene::lawn;
    Sound mix;
    auto expect=[&](int id){
        g.cues={Cue::mower};mix.selectedEffect=0;mix.sync(g);
        check(mix.selectedEffect==id,"World-specific mower activation");
    };
    expect(sfxEgyptLawnmower[0]);g.stage=0;expect(mowerSound);g.stage=9;
    g.cues.clear();
    check(egyptMowerStartFrames==8 && mowerStartFrames==7 && std::size(mowerPoses)==8,"Mower transitions");
    Mower& m=g.mowers[2];
    g.zombies.push_back({2,2,m.x+69,zombieHealth+bucketHealth,.7});
    g.zombies[0].egypt=g.zombies[0].carrier=true;
    g.updateCombat(1./60);
    check(!m.running && !m.used,"Mower jumped before contact");
    g.zombies[0].x=m.x+66;
    g.updateCombat(1./60);
    check(m.running && m.used && m.speed()==100 && m.age==0,"Mower failed to start on contact");
    check(g.mowerImpacts.size()==1 && g.impacts.empty() && g.leaves.size()==1 && g.zombies.empty(),"Mower duplicated death or lost food");
    check(g.mowerImpacts.front().clip==mummyBucket,"Bucket lost in knockdown");
    auto shot=[&](int i){
        if(!captures.empty())frame(v,captures/(L"egypt-mower-"+std::to_wstring(i)+L".png"),1280,720);
    };
    shot(0);g.paused=true;g.tick(1);g.paused=false;
    check(m.x==210 && m.age==0,"Paused mower moved");
    for(int i=1;i<=30;++i){
        g.tick(1./60);
        if(i==15)check(std::abs(m.speed()-200)<1.e-6,"Mower startup recovery");
        if(i%2==0 && (i<=16 || i==30))shot(i/2);
    }
    check(m.x>312 && m.x<320 && g.mowerImpacts.empty(),"Mower half second distance");
    g.zombies.push_back({2,1,m.x+69,zombieHealth+coneHealth,0});g.zombies.back().egypt=true;
    g.zombies.push_back({1,0,555,zombieHealth,0});g.zombies.back().egypt=true;
    g.updateCombat(1./60);
    check(g.zombies.size()==1 && g.zombies[0].row==1 && m.slow==.5 && m.speed()==200,"Mower swept overlap");
    for(int j=0;j<15;++j)g.updateCombat(1./60);
    check(std::abs(m.speed()-100)<1.e-6,"Mower hit resistance");
    for(int j=0;j<260;++j)g.updateCombat(1./60);
    check(!m.running && m.used && m.x==1024.75,"Mower exit");
    check(std::count(g.cues.begin(),g.cues.end(),Cue::mower)==1 && std::count(g.cues.begin(),g.cues.end(),Cue::splat)==2,"Mower and collision sounds");
    std::cout<<"Verified both mower cues, launch frames, victim pose, Plant Food, speed curve, second hit and exit.\n";
}
static void verifySpins(const std::filesystem::path& temp){
    View v(temp);
    for(int id:{melonMissile,kernelMissile,butterMissile,boneShot}){
        auto& sprite=*v.pictures.try_emplace(id,id).first->second.image;
        int w=int(sprite.GetWidth()),h=int(sprite.GetHeight()),size=std::max(w,h)+8;
        View::ScaledPicture ref;ref.scale(sprite,w,h);
        auto& frame=v.framebuffer;frame.resize(size,size);
        auto pixels=static_cast<uint32_t*>(frame.bits);
        v.actorClip={0,0,size,size};
        for(int turn=0;turn<2;++turn){
            std::fill_n(pixels,size*size,0u);
            v.fieldSpin(id,4+.5*(turn?h:w),4+.5*(turn?w:h),w,h,turn*1.5707963267948966);
            for(int y=0;y<h;++y)for(int x=0;x<w;++x){
                auto dest=turn?(x+4)*size+(h-1-y+4):(y+4)*size+(x+4);
                check(pixels[dest]==ref.data[y*w+x],"Spinning artwork did not preserve original texels");
            }
        }
        std::fill_n(pixels,size*size,0xff403020u);
        v.actorClip={4,4,size-4,size-4};
        v.fieldSpin(id,size*.5,size*.5,w*5,h*5,-2.714);
        for(int y=0;y<size;++y)for(int x=0;x<size;++x)
            if(y<4 || x<4 || y>=size-4 || x>=size-4)
                check(pixels[y*size+x]==0xff403020u,"Projectile outside the field clip");
    }
    std::cout<<"Verified original projectile pixels, rotations and clipped edges.\n";
}
static void verifyGoals(){
    using Goal=Game::Goal;
    Profile garden;garden.mapUnlocked=true;garden.cleared=4;garden.egyptCleared=11;
    garden.assist=true;
    check(garden.starCount()==3 && garden.dayStars(5)==1 && garden.dayStars(8)==1 && garden.dayStars(11)==1,"Legacy single-star migration");
    for(int day:{1,2,3,4,6,7,9,10}){
        for(int rank=0;rank<3;++rank){
            Game g;g.profile=garden;g.start(day+3);
            check(g.replayStar() && g.objective.rank==rank && g.goals().size()>=2 && g.hasFood() && g.powersEnabled(),"Tier activation");
            check(g.packetCount==6 && g.seedChoices()==8,"Replay chooser");
            auto miss=g;
            miss.mowers[2].used=true;miss.updateGoals(true);miss.saveChallenge();
            check(miss.failedStar() && miss.profile==garden && miss.goalFailed(Goal::mowers),"Lost mower awarded a star");
            for(auto spec:g.goals()){
                auto bad=g;
                auto type=spec.type;
                switch(type){
                    case Goal::mold:
                        for(int t=0;t<45;++t)check(g.mold(t)==(t%9<2) && (!g.mold(t) || !g.validTile(t,Kind::pea)),"Mold barrier");
                        break;
                    case Goal::flowers:
                        bad.zombies.push_back({1,0,bad.flowerLine()+1,200,0});
                        bad.updateGoals(false);
                        check(!bad.failedStar() && bad.objective.warning,"Flower warning radius");
                        bad.zombies.back().x-=1;
                        bad.updateGoals(false);check(bad.goalFailed(type),"Crossing the flower line");
                        break;
                    case Goal::capacity:
                        for(int i=0;i<=spec.amount;++i){bad.plants[i]={Kind::pea,300};bad.countPlant(0);}
                        bad.plants[0]={};bad.updateGoals(false);
                        check(bad.goalFailed(type),"Clearing an excess plant restored the star");break;
                    case Goal::lost:
                        for(int i=0;i<=spec.amount;++i){bad.plants[0]={Kind::pea,300};bad.countPlant(0);bad.plants[0]={};}
                        bad.updateGoals(false);check(bad.goalFailed(type),"Plant losses missing");break;
                    case Goal::spent:
                        bad.plants[0]={Kind::pea,300};bad.countPlant(spec.amount);
                        check(!bad.goalFailed(type),"Exact budget failed");
                        bad.plants[1]={Kind::pea,300};bad.countPlant(25);check(bad.goalFailed(type),"Excess sun not counted");break;
                    case Goal::hold:
                        bad.defenseAge=spec.amount-.01;bad.plants[0]={Kind::pea,300};bad.countPlant(100);
                        bad.defenseAge+=2.;bad.updateGoals(true);check(bad.goalFailed(type),"Sun holdout did not restart");
                        g.defenseAge=spec.amount;g.updateGoals(false);check(g.goalReached(type),"Sun holdout not latched");break;
                    case Goal::produced:
                        bad.suns.push_back({550,320,320});bad.updateGoals(true);check(bad.goalFailed(type) && bad.score(type)==0,"Falling sun counted");
                        for(int i=0;i<spec.amount/g.sunValue();++i)g.plantSun({550,320,320});break;
                    case Goal::combo:
                        bad.defeated=spec.amount-1;bad.updateGoals(false);bad.defenseAge+=spec.seconds+.05;++bad.defeated;
                        bad.updateGoals(true);check(bad.goalFailed(type) && bad.score(type)==1,"Expired combo counted");
                        g.defeated=spec.amount;break;
                    default:break;
                }
            }
            g.updateGoals(true);check(!g.failedStar(),"Valid replay missed its goals");
            g.saveChallenge();g.saveChallenge();garden=g.profile;
            check(garden.dayStars(day)==rank+1,"Incorrect replay rank after duplicate write");
        }
    }
    garden.sideStars=8191;
    check(garden.starCount()==40 && garden.storyStars()==27,"Egypt maximum star count");
    std::cout<<"Verified all 40 Egyptian stars, 24 replay tiers, timers, mold, flowers and failure boundaries.\n";
}
static void verifyGateSave(const std::filesystem::path& temp){
    SaveFile file(temp);
    {std::ofstream f(temp);f<<"PVZ2-T1 4 1 0 560 1 1 3\n";}
    auto old=file.read();
    check(old.keys()==1 && old.progress()==3 && !old.assist && !old.medal(0) && old.gardenUpgrades && old.music && !old.effects && old.coins==560,"Legacy Day 3 migration");
    auto first=old,second=old;
    first.gateMask=first.prizes=1;first.sideStars=1;
    check(file.write(first,old) && first.keys()==1,"First gate write");
    second.gateMask=second.prizes=2;second.coins+=150;
    check(file.write(second,old) && second.keys()==1 && second.gateMask==1 && second.prizes==1,"Concurrent key spend");
    auto merged=file.read();
    check(merged.progress()==3 && merged.starCount()==1 && merged.coins==710 && merged.prize(0),"Lost merged progress");
    Game early;early.profile=merged;early.start(15);
    early.scene=Scene::pickup;early.revealAge=0;early.tick(Game::revealDuration+.01);
    check(early.profile.progress()==3 && early.profile.starCount()==1,"Early challenge advanced campaign");
    auto complete=merged;complete.sideStars=63;complete.egyptCleared=10;
    check(complete.balance()==8 && !complete.canCross(),"Day 11 lock bypassed");
    complete.egyptCleared=11;complete.sideStars=31;
    check(complete.balance()==8 && complete.canCross(),"Passage refused after Day 11");
    Profile storyOnly{};storyOnly.egyptCleared=11;
    check(storyOnly.starCount()==3 && storyOnly.canCross(),"Optional paths required to reach Pirate Seas");
    check(file.write(complete,merged),"Gate save setup");
    auto concurrent=complete,unopened=complete;
    complete.pirateUnlocked=concurrent.pirateUnlocked=true;
    check(file.write(complete,unopened) && complete.balance()==5,"Exact star cost");
    check(file.write(concurrent,unopened) && concurrent.pirateUnlocked && concurrent.balance()==5,"Concurrent gate purchase");
    std::filesystem::remove(temp);
}
static void verify(const std::filesystem::path& captures) {
    auto temp=std::filesystem::temp_directory_path()/(L"pvz2-tutorial-test-"+std::to_wstring(GetCurrentProcessId())+
        L"-"+std::to_wstring(Clock::now().time_since_epoch().count())+L".dat");
    std::filesystem::remove(temp);verifyGateSave(temp);verifyLoot(temp);verifyGoals();verifyVariation();verifySpins(temp);verifyMowers(captures);verifyRa();
    View v(temp);auto& g=v.game;
    HWND wnd=createWindow(GetModuleHandleW(nullptr),v);check(wnd!=nullptr,"Window creation failed");
    Player p{v,wnd};
    auto capture=[&](const wchar_t* name){frame(v,captures.empty()?std::filesystem::path{}:captures/name);};
    v.last=Clock::now()-std::chrono::seconds(2);v.step();
    check(v.welcome && g.scene==Scene::rename,"First launch name entry missing");
    capture(L"welcome.png");p.key(VK_RETURN);check(g.scene==Scene::title && !View(temp).players.firstVisit,"Name entry did not persist");
    capture(L"Start Menu.png");frame(v,captures.empty()?std::filesystem::path{}:captures/L"wide-menu.png",1280,720);
    std::wstring requestedUrl;
    v.captureLink=&requestedUrl;
    p.button(Action::changes);
    check(g.scene==Scene::service && v.service==Action::changes && requestedUrl.empty(),"Title shortcut failed");
    capture(L"changelog.png");
    check(v.updatePage==0,"Changelog must open newest first");
    p.key(VK_LEFT);check(v.updatePage==0,"Newer than first update");
    p.button(Action::nextPage);check(v.updatePage==1,"Older changelog page missing");
    capture(L"changelog-history.png");
    for(int i=2;i<int(std::size(v.updates));++i){
        p.button(Action::nextPage);check(v.updatePage==i,"Skipped changelog page");
    }
    p.key(VK_RIGHT);check(v.updatePage+1==int(std::size(v.updates)),"Past oldest update");
    for(int i=int(std::size(v.updates))-2;i>=1;--i){
        p.button(Action::previousPage);check(v.updatePage==i,"Cannot revisit update");
    }
    p.key(VK_PRIOR);check(v.updatePage==0,"Changelog page up");
    p.key(VK_RIGHT);p.button(Action::back);p.button(Action::changes);
    check(v.updatePage==0,"Reopening did not reset changelog");
    p.button(Action::back);
    p.button(Action::github);
    check(requestedUrl==L"https://github.com/DeadHaven-dev/PVZ2_WindowPort" && g.scene==Scene::title,"Wrong GitHub destination");
    p.button(Action::discord);
    check(requestedUrl==L"https://discord.gg/48GDFhjRft" && g.scene==Scene::title,"Wrong invite destination");
    v.captureLink=nullptr;
    p.button(Action::settings);p.button(Action::days);p.click(640,428);check(g.scene==Scene::days,"Locked day started");
    p.button(Action::worldsMenu);check(g.scene==Scene::universe,"World selection missing from settings");
    p.key(VK_RETURN);p.key(VK_RETURN);check(g.scene==Scene::map && v.atlas.selected>=0,"Map bypassed tutorial");
    p.key(VK_ESCAPE);p.key(VK_ESCAPE);p.key(VK_ESCAPE);
    check(g.scene==Scene::days && !g.profile.mapUnlocked,"World preview wrote progress");
    {
        Game skipped;skipped.firstMap=true;skipped.goHome();skipped.enterMap();
        check(skipped.mapLine<0 && skipped.mapRevealAt<0,"Skipped map reward leaked into the next visit");
    }
    p.key(VK_ESCAPE);check(g.scene==Scene::settings,"Day picker returned to wrong menu");
    if(v.album.songs.empty() && !captures.empty())v.album=Album(captures.parent_path()/"outputs"/"PvZ2-Windows"/"Soundtrack");
    if(!v.album.songs.empty()){
        v.sound.init(wnd);
        auto& album=v.album;
        check(album.songs.size()==79,"Incomplete listening library");
        p.button(Action::album);check(g.scene==Scene::album,"Missing soundtrack screen");
        p.button(Action::nextPage);p.button(Action::song3);
        check(album.current==8,"Album navigation failed");
        if(v.sound.hasDevice()){
            auto started=[&](){
                for(int i=0;i<200 && !album.audio.buffer && album.playing;++i){Sleep(10);v.sync();}
                check(album.audio.playing(),"Album failed to play");
            };
            started();p.key(VK_SPACE);check(!album.playing,"Album did not pause");p.key(VK_SPACE);started();
            p.key(VK_LEFT);started();check(album.current==7,"Previous recording failed");
            p.key(VK_RIGHT);started();
            album.audio.buffer->Stop();v.sync();started();check(album.current==9,"Automatic advance failed");
            for(auto& song:album.songs){
                auto wav=v.sound.loadRecording(song.path).get();
                if(!wav.buffer || std::abs(wav.length-song.length)>=.51)
                    throw std::runtime_error("Recording failed PCM check: "+song.path.filename().string());
            }
            std::cout<<"Verified all "<<album.songs.size()<<" external recordings and album controls.\n";
        }
        capture(L"soundtrack.png");p.key(VK_ESCAPE);
        check(!album.playing && g.scene==Scene::settings,"Album failed to close");
    }
    check(!g.profile.assist,"Default Assist");
    p.button(Action::upgrades);capture(L"garden-options.png");
    p.button(Action::assist);
    check(g.profile.assist && SaveFile(temp).read().assist,"Assist preference before first day");
    check(!g.profile.gardenUpgrades && !SaveFile(temp).read().gardenUpgrades,"Garden preference before first day");
    p.button(Action::music);p.button(Action::effects);
    auto pref=SaveFile(temp).read();check(!pref.music && !pref.effects,"Settings persistence failed");
    p.button(Action::controls);capture(L"controls.png");p.key(VK_ESCAPE);check(g.scene==Scene::settings,"Controls navigation failed");
    p.key(VK_ESCAPE);p.button(Action::players);p.button(Action::slot2);
    check(g.profile.music && g.profile.effects && g.profile.gardenUpgrades && !g.profile.assist && g.profile.cleared==0,"Profiles shared progress");
    p.button(Action::players);p.button(Action::rename);
    for(auto c:std::wstring(L"Rose"))SendMessageW(wnd,WM_CHAR,c,0);
    p.key(VK_RETURN);check(v.name()==L"Rose","Player rename failed");
    check(View(temp).name()==L"Rose","Active player or name failed to persist");
    p.button(Action::slot1);
    check(!g.profile.music && !g.profile.gardenUpgrades && g.profile.assist && v.name()==L"Player","Profile selection failed");
    p.button(Action::settings);p.button(Action::upgrades);
    p.key(VK_ESCAPE);frame(v,{},1280,720);p.key(VK_RETURN);check(g.scene==Scene::intro,"Intro did not start");
    auto movie=[&](double at,const wchar_t* name){
        g.tick(at-g.movieTime);frame(v,captures.empty()?std::filesystem::path{}:captures/name,1280,720);
    };
    movie(.18,L"menu-fade.png");check(v.outgoingMenu!=nullptr,"Missing title dissolve");
    movie(1.82,L"loading.png");check(!v.outgoingMenu,"Held onto the menu after loading");
    movie(5.6,L"credit.png");movie(8.68,L"egypt.png");
    check(std::count(g.cues.begin(),g.cues.end(),Cue::logo)==0,"Logo sound played early");
    movie(10.7,L"intro.png");movie(12.7,L"egypt-suns.png");movie(13.1,L"rapid.png");movie(14.65,L"intro-blast.png");
    movie(17.6,L"late.png");movie(21.3,L"return.png");
    check(std::count(g.cues.begin(),g.cues.end(),Cue::logo)==1 && std::count(g.cues.begin(),g.cues.end(),Cue::blast)==1,
          "Intro effects out of sequence");
    g.tick(Game::introDuration-g.movieTime+.001);check(g.scene==Scene::tutorialPrompt,"First-run question missing");
    capture(L"tutorial-prompt.png");p.key(VK_RETURN);check(g.scene==Scene::lawn && g.stage==0,"Menu keyboard launch failed");
    p.key('1');check(g.selected==Kind::none,"Seed selection interrupted the countdown");
    g.tick(2);check(g.preview() && g.zombies.empty(),"Preview affected combat");capture(L"sidewalk.png");
    g.tick(Game::previewDuration-2);
    check(g.cues==std::vector{Cue::mowerEnter},"Mower arrival missed");g.cues.clear();
    if(!captures.empty()){g.time=.43;frame(v,captures/L"mower.png",960,540);g.time=0;}
    g.tick(1.49);check(g.openingPhase()==-1 && g.cues.empty(),"Ready cue arrived early");
    g.tick(.02);check(g.cues==std::vector{Cue::ready},"Ready cue mistimed");
    g.tick(.5);check(g.openingPhase()==1 && g.cues.back()==Cue::set,"Set cue mistimed");capture(L"countdown.png");
    g.tick(.5);check(g.openingPhase()==2 && g.cues.back()==Cue::startPlant,"Plant cue mistimed");
    g.tick(.82);check(g.openingPhase()==3,"Packet input stayed locked");capture(L"first-packet.png");
    p.key('1');p.fieldClick(Game::cx(18),250);check(g.sun==100,"Off-lane input spent sun");
    p.key(VK_RETURN);check(g.sun==0 && g.plants[18].kind==Kind::pea,"Keyboard planting failed");
    p.key('1');check(g.selected==Kind::none,"Unaffordable packet was preselected");
    SendMessageW(wnd,WM_KILLFOCUS,0,0);double t=g.time;g.tick(1);check(g.time==t && g.paused,"Focus pause failed");
    p.button(Action::resume);p.key(VK_SPACE);p.button(Action::retry);p.key(VK_SPACE);check(g.sun==100 && g.count(Kind::pea)==0,"Retry failed");
    SetWindowPos(wnd,nullptr,0,0,983,642,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    bool lateFrame=false,shotFrame=false;
    for(int day=0;day<4;++day) {
        check(g.stage==day && g.scene==Scene::lawn,"Encounter transition failed");
        for(int i=0;i<60*750 && g.scene==Scene::lawn;++i) {
            if(g.openingPhase()==3 && i%15==0)p.help();
            g.tick(1./60);
            if(day==0 && !shotFrame && !g.peas.empty() && !captures.empty()){
                frame(v,captures/L"first-shot.png",960,540);shotFrame=true;
            }
            if(day==0 && i==530 && !captures.empty())frame(v,captures/L"first-plant.png",960,540);
            if(i==450 && day==2)capture(L"shovel.png");
            if(i==480 && day==3){
                p.button(Action::speed);check(g.fast,"Speed button ignored");p.key('F');check(!g.fast,"Speed key ignored");
            }
            if(!lateFrame && day==3 && g.wave>=4 && g.zombies.size()>=2 && g.zombies.front().x<955){
                capture(L"Tutorial.png");frame(v,captures.empty()?std::filesystem::path{}:captures/L"wide-lawn.png",1280,720);lateFrame=true;
            }
        }
        if(g.scene!=Scene::pickup)std::cerr<<"Day "<<day+1<<" stopped at wave "<<g.wave+1
            <<", lesson "<<int(g.lesson)<<", sun "<<g.sun<<", zombies "<<g.zombies.size()<<"\n";
        check(g.scene==Scene::pickup,"Day did not finish");
        auto before=v.buttons();
        check(std::none_of(before.begin(),before.end(),[](auto& b){return b.action==Action::takePrize;}),"Reward clickable before last death animation");
        g.tick(Game::pickupDelay+.2);
        if(day==3)capture(L"taco-drop.png");
        if(day==0)capture(L"packet-drop.png");
        p.button(Action::takePrize);check(g.revealAge==0,"Reward pickup was ignored");
        g.tick(.8);if(day==3)capture(L"taco-reveal.png");
        if(day==0)capture(L"packet-rise.png");
        g.tick(1.28);if(day==0)capture(L"packet-reveal.png");
        g.tick(Game::revealDuration-2.08+.01);check(g.scene==(day==3?Scene::story:Scene::reward),"Prize transition failed");
        if(day==0){capture(L"Reward.png");frame(v,captures.empty()?std::filesystem::path{}:captures/L"wide-reward.png",1280,720);}
        if(day>0 && day<3 && !captures.empty())frame(v,captures/(L"reward-"+std::to_wstring(day+1)+L".png"),960,540);
        int expected=0;for(int w=0;w<g.level().waves;++w)expected+=waves[g.level().first+w].count;
        check(g.defeated==expected,"Enemy roster did not clear");
        if(day==3){
            int unused=int(std::count_if(g.mowers.begin(),g.mowers.end(),[](auto& m){return !m.used;}));
            check(g.coinCollected && g.profile.coins==goldValue+unused*silverValue,"Day 4 payout failed");
        }
        v.sync();check(View(temp).game.profile.cleared==day+1,"Unlock failed to survive relaunch");
        frame(v);std::cout<<"Day "<<day+1<<": "<<g.level().waves<<" waves, "<<expected<<" zombies, "<<int(g.time)<<" seconds\n";
        if(day==0){p.key(VK_ESCAPE);p.button(Action::play);}else if(day<3)p.button(Action::next);
        if(day<3){
            check(g.scene==Scene::loading,"Missing intermission");g.tick(Game::loadDuration+.01);
            check(g.preview() && g.cues.back()==Cue::pan,"Preview transition failed");
        }
    }
    check(lateFrame && g.scene==Scene::story,"Taco finale missing");
    for(int n=0;n<9;++n){
        check(g.lines==n,"Dialogue order failed");g.tick(3.1);
        if(n==6)capture(L"finale.png");else frame(v);
        if(!captures.empty())frame(v,captures/(L"line-"+std::to_wstring(n)+L".png"),960,540);
        p.key(VK_RETURN);
    }
    auto wide=[&](const wchar_t* file){
        if(g.presentingChoices())g.tick(g.choiceWait()+Game::choiceSlide);
        frame(v,captures.empty()?std::filesystem::path{}:captures/file,1280,720);
    };
    check(g.scene==Scene::outro,"Missing time tunnel");
    g.tick(.6);wide(L"tunnel-start.png");g.tick(1);wide(L"outro.png");g.tick(1.2);wide(L"tunnel-end.png");
    g.tick(timeTunnelDuration-g.movieTime+.02);
    check(g.scene==Scene::story && g.egypt(),"Time travel did not lead to Egypt");
    for(int n=0;n<5;++n){
        check(g.lines==n,"Arrival line skipped");g.tick(3.2);
        if(n==1)wide(L"egypt-arrive.png");else frame(v);
        p.key(VK_RETURN);
    }
    check(g.scene==Scene::chooser,"Missing packet selection");wide(L"egypt-chooser.png");selectTestPlants(g);
    p.button(Action::seed0);p.key(VK_RETURN);
    check(g.scene==Scene::chooser && g.packetCount==3,"Started without a full seed bank");
    p.button(Action::seed0);p.button(Action::plantNow);
    check(g.preview(),"Missing pan back from the chooser");g.tick(g.panBack()+.01);g.tick(Game::openingEnd+.01);p.key('1');
    check(g.selected==Kind::flower,"Reordered seed bank ignored");p.key(VK_SPACE);p.button(Action::home);
    p.button(Action::play);check(g.scene==Scene::universe,"Completed tutorial did not go to Worlds");
    p.key(VK_ESCAPE);check(g.scene==Scene::title,"Worlds back did not return to title");
    p.button(Action::settings);p.button(Action::days);wide(L"days.png");
    p.button(Action::replayIntro);check(g.scene==Scene::intro,"Opening replay button failed");
    p.click(500,350);check(g.scene==Scene::tutorialPrompt && g.profile.cleared==4,"Movie skip changed progress");
    p.key(VK_ESCAPE);p.button(Action::play);check(g.scene==Scene::universe,"Opening replay changed Play destination");
    p.key(VK_ESCAPE);p.button(Action::settings);p.button(Action::days);
    p.button(Action::day3);p.key(VK_RETURN);check(g.stage==2 && g.lesson==Lesson::dig,"Day selection failed");
    p.key(VK_SPACE);p.button(Action::home);check(g.profile.cleared==4,"Replay erased completion");
    p.button(Action::players);p.button(Action::slot2);check(g.profile.cleared==0 && g.profile.coins==0,"Progress leaked across players");
    p.button(Action::play);p.key(VK_ESCAPE);p.button(Action::skip);
    check(g.scene==Scene::universe && !g.profile.mapUnlocked && g.available(4) && !g.available(5),"Skip must open Worlds without awarding a day");
    p.key(VK_ESCAPE);p.button(Action::settings);p.button(Action::days);p.button(Action::replayIntro);
    p.key(VK_ESCAPE);p.button(Action::through);check(g.scene==Scene::lawn && !g.stage,"Replay opening to tutorial");
    p.key(VK_SPACE);p.button(Action::home);p.button(Action::play);
    check(g.scene==Scene::universe && g.profile.choice==TutorialChoice::skip,"Replay reset the skip decision");
    p.key(VK_RETURN);check(g.scene==Scene::map,"First world unavailable after skipping");
    p.key(VK_ESCAPE);check(g.scene==Scene::universe,"Back from first world skipped Worlds");
    p.key(VK_ESCAPE);p.button(Action::settings);p.button(Action::days);p.button(Action::day4);p.key(VK_SPACE);
    check(g.stage==3 && !g.profile.cleared && View(temp).game.profile.choice==TutorialChoice::skip,"Skipping counted as a win or failed to persist");
    p.key(VK_SPACE);p.button(Action::home);
    p.button(Action::players);p.button(Action::slot1);check(g.profile.cleared==4 && g.profile.coins==150,"Returning player lost progress");
    g.start(0);g.scene=Scene::lost;frame(v);p.button(Action::retry);p.key(VK_RETURN);check(g.scene==Scene::lawn,"Loss retry failed");
    g.start(4);g.time=20;
    g.zombies.push_back({2,0,748,200,0,false,0,0,true,true});
    g.suns.push_back({510,205,573,1.1});g.updateCombat(.1);
    check(g.suns.front().claimant && g.zombies[0].claimed==Game::pickupSun && g.cues.back()==Cue::siphon,"Ra failed to claim the sun");
    g.updateCombat(raUpDuration);wide(L"ra.png");
    for(int i=0;i<240 && !g.suns.empty();++i)g.updateCombat(1./60);
    check(g.suns.empty() && g.zombies[0].stolen==Game::pickupSun && g.zombies[0].lowering,"Ra failed to take the sun");
    g.zombies.front().hp=0;g.updateCombat(.01);
    check(g.zombies.empty() && g.suns.size()==1,"Ra failed to return the sun");
    g.start(4);bool egyptFrame=false;
    for(int i=0;g.scene==Scene::lawn && i<30000;++i){
        g.tick(1./60);
        if(i%12==0 && g.openingPhase()==3)p.help();
        if(!egyptFrame && g.wave>=6 && g.zombies.size()>=2){wide(L"egypt-lawn.png");egyptFrame=true;}
    }
    check(egyptFrame && g.scene==Scene::pickup && !g.profile.mapUnlocked,"Egypt failed to drop the map");
    g.tick(Game::pickupDelay+.1);wide(L"map-drop.png");p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
    check(g.scene==Scene::reward && View(temp).game.profile.mapUnlocked,"Map unlock lost");wide(L"egypt-map.png");
    p.button(Action::next);check(g.scene==Scene::map && g.mapLine==0,"World introduction missing");
    for(int i=0;i<std::size(mapIntro);++i){
        check(g.mapLine==i,"Map intro skipped a line");
        if(i==1)wide(L"world-intro.png");
        p.click(500,570);
    }
    check(g.mapLine<0 && g.scene==Scene::map,"Did not return to map");
    check(g.mapRevealAt>=0,"The first node didn't start turning blue");
    g.tick(nodeWinDuration*.5);wide(L"world-node-win.png");
    g.tick(nodeWinDuration*.6);g.tick(Game::pathDuration);
    check(std::count(g.cues.begin(),g.cues.end(),Cue::revealPath)==1,"Path audio did not play once");
    v.sync();g.tick(nodeOpeningDuration*.23);wide(L"world-node-open.png");
    g.tick(nodeOpeningDuration);
    check(g.mapRevealAt<0,"Map opening animation didn't finish");
    p.key('A');check(!v.book.visible,"Almanac opened before Day 2");
    wide(L"world-egypt.png");
    auto original=v.atlas.panX;
    p.pointer(WM_LBUTTONDOWN,700,330);p.pointer(WM_MOUSEMOVE,414,320);p.pointer(WM_LBUTTONUP,414,320);
    check(v.atlas.panX>original+270 && g.scene==Scene::map,"Map drag triggered a node or failed to pan");
    p.key('Z');check(v.atlas.overview,"Map zoom failed");wide(L"world-egypt-overview.png");
    p.syncLayout();p.click(54-v.fieldShift(),715);check(g.scene==Scene::universe,"World selector did not open");
    wide(L"worlds.png");capture(L"worlds-classic.png");
    for(int i=1;i<=3;++i){
        p.syncLayout();auto r=v.islandBox(i);p.click(r.X+r.Width/2,317);
        check(g.scene==Scene::worldPreview && v.atlas.preview==i,"Wrong world preview");
        wide(i==1?L"world-pirate-preview.png":i==2?L"world-west-preview.png":L"world-future.png");
        p.click(388,584);
        if(i!=3){
            check(g.scene==Scene::map && v.atlas.world==i && v.atlas.overview,"Locked map not browsable");
            wide(i==1?L"world-pirate.png":L"world-west.png");
            p.key('Z');p.key(VK_RETURN);check(g.scene==Scene::map && v.atlas.selected>=0,"Locked day started");
            p.key(VK_ESCAPE);p.key(VK_ESCAPE);
        }
        check(g.scene==Scene::universe,"World preview back failed");
    }
    p.syncLayout();auto r=v.islandBox(0);p.click(r.X+r.Width/2,317);
    check(g.scene==Scene::map && !v.atlas.world,"Egypt navigation failed");p.key(VK_ESCAPE);
    check(g.scene==Scene::title,"Map did not exit");p.button(Action::play);
    check(g.scene==Scene::universe,"Completed profile did not resume on Worlds");
    p.key(VK_RETURN);check(g.scene==Scene::map && g.mapLine<0,"Completed profile could not enter Egypt");
    auto visit=[&](int day){
        auto& n=v.region().nodes[v.dayNode(day)];auto pos=v.mapPosition(n.x,n.y);p.click(pos.X,pos.Y);
    };
    visit(2);check(g.scene==Scene::loading && g.stage==5,"Could not launch Day 2");
    p.key(VK_RETURN);check(g.talkingFood(),"Missing Plant Food intro");
    g.tick(2);wide(L"food-intro.png");
    for(int i=0;i<4;++i){
        if(i==2){
            check(g.egyptLine().entering==2 && g.egyptLine().visible==3,"Missing second entrance");
            p.button(Action::advance);check(g.lines==2,"Skipped Penny");
            g.tick(1.7);wide(L"food-penny.png");
        }
        p.button(Action::advance);g.tick(.3);
    }
    check(g.practice==Game::Practice::aim && g.zombies.empty() && g.food==1 && v.lessonHint()==foodAdvice[0],"Missing first drag lesson");
    wide(L"food-aim.png");p.syncLayout();
    auto meter=v.foodBox();check(meter.Width==158,"Day 2 showed locked sockets");
    p.click(meter.X+38,meter.Y+42);
    check(g.selected==Kind::food && g.food==1,"Tap-to-select was mistaken for an invalid drop");
    wide(L"food-armed.png");p.fieldClick(Game::cx(Game::demoTile),Game::cy(Game::demoTile));
    for(int i=0;i<211;++i){
        g.tick(1./60);
        if(i==47)wide(L"food-drill.png");
    }
    check(g.practice==Game::Practice::group && g.food==1 && g.zombies.size()==4,"Missing practice group");
    wide(L"food-practice.png");p.syncLayout();
    for(int pass=0;pass<2;++pass){
        p.plant(Kind::food,Game::demoTile,true);
        check(!g.food && g.plants[Game::demoTile].boost>=0,"Plant Food drag missed");
        for(int i=0;i<2400 && g.practice==(pass?Game::Practice::bucket:Game::Practice::group);++i){
            g.tick(1./60);
            if(i==43)wide(pass?L"food-bucket.png":L"food-rapid.png");
        }
        check(g.practice==(pass?Game::Practice::carrier:Game::Practice::bucket),"Practice stalled");
    }
    for(int i=0;i<19;++i)g.tick(1./60);
    wide(L"food-glow.png");
    for(int i=0;i<2400 && g.leaves.empty();++i)g.tick(1./60);
    check(!g.leaves.empty(),"Glowing zombie failed to drop Plant Food");
    for(int i=0;i<60;++i)g.tick(1./60);
    wide(L"food-leaf.png");
    p.fieldClick(g.leaves[0].x,g.leaves[0].y);
    for(int i=0;i<90;++i){
        g.tick(1./60);
        if(i==20)wide(L"food-collect.png");
    }
    check(g.talkingFood() && g.lines==4,"Collect lesson failed");
    g.tick(2);wide(L"food-outro.png");
    p.button(Action::advance);check(g.scene==Scene::chooser && g.wave==0 && g.zombies.empty(),"Practice board leaked");
    for(int method=0;method<3;++method){
        Game pending=g;
        if(!method)p.click(488,190);
        else p.key(method==1?VK_SPACE:VK_RETURN);
        check(!g.presentingChoices() && g.scene==Scene::chooser && g.packetCount==0,"Pan skip leaked into the tray");
        g=std::move(pending);
    }
    g.tick(1.);frame(v,captures.empty()?std::filesystem::path{}:captures/"day2-out.png",1280,720);
    g.tick(1.15);frame(v,captures.empty()?std::filesystem::path{}:captures/"day2-slide.png",1280,720);
    wide(L"day2-choose.png");
    p.syncLayout();
    selectTestPlants(g);
    auto bankSlot=v.seedBox(3);p.click(bankSlot.X+55,bankSlot.Y+35);
    check(g.packetCount==3 && g.packetSlot(3)<0,"The vertical bank did not release the packet");
    p.button(Action::seed3);check(g.packetCount==4,"Could not restore fourth packet");
    p.button(Action::plantNow);
    if(!captures.empty()){
        auto save=std::make_unique<Game>(g);
        g.time=45;g.food=2;g.random.seed(125);
        g.plants[20]={Kind::mine,300};g.plants[27]={Kind::flower,300,8};
        g.feed(20);g.feed(27);
        for(int i=0;i<130;++i){
            g.produceSun(1./60);g.updateFood(1./60);g.updatePlants(1./60);
            if(i==66)wide(L"potato-flight.png");
            if(i==108)wide(L"potato-land.png");
        }
        g=std::move(*save);
    }
    bool sawFood=false;
    for(int i=0;g.scene==Scene::lawn && i<30000;++i){
        g.tick(1./60);
        if(i%12==0 && g.openingPhase()==3)p.defendEgypt();
        if(!sawFood && g.wave==2 && !g.zombies.empty() && g.zombies.back().x<960){
            wide(L"egypt-day2.png");sawFood=true;
            check(!g.fast,"Unintentional speed change during sun collection");
            const auto initial=std::make_unique<Game>(g);
            const auto dt=std::chrono::milliseconds(101);
            auto advance=[&](){v.accumulator=0;v.step(v.last+dt);};
            wide(L"speed-off.png");
            advance();double normal=g.time-initial->time;
            g=*initial;
            // Slot one muted sound in the settings check. Enable it just for
            // this exercise and restore the profile with the saved lawn.
            g.profile.effects=true;g.cues.clear();p.button(Action::speed);
            check(g.fast,"Fast-forward control did not engage");
            wide(L"speed-on.png");capture(L"speed-classic.png");
            check(v.sound.selectedEffect==zoomRelease,"Button played generic click over fast-forward");
            SendMessageW(p.window,WM_KEYDOWN,'F',1u<<30);
            check(g.fast,"Holding F toggled speed repeatedly");
            g.plants={};g.zombies={{1,0,820,270}};g.zombies.front().egypt=true;
            g.suns={{460,100,410}};g.peas.clear();g.launchPea(0,185);
            g.plants[9]={Kind::flower,300,8};g.cooldown[0]=3;
            v.accumulator=0;
            for(int frame=1;frame<=6;++frame){
                v.step(v.last+std::chrono::milliseconds(17));
                const auto& z=g.zombies.front();
                double dt=.025*frame;
                check(std::abs(g.time-initial->time-dt)<1.e-6 &&
                      std::abs(g.suns.front().y-100-67*Game::rowUnit*dt)<1.e-6 &&
                      std::abs(g.peas.front().x-185-g.peas.front().speed*dt)<1.e-6 &&
                      std::abs(z.x-820+Game::walkSpeed(z)*Game::cell*dt)<1.e-6 &&
                      std::abs(z.phase-Game::walkRate(z)*dt)<1.e-6 &&
                      std::abs(g.plants[9].age-dt)<1.e-6 && std::abs(g.cooldown[0]-3+dt)<1.e-6,
                      "Fast clock, sprite and travel disagree");
            }
            check(std::abs(normal-.1)<1.e-6 && std::abs(g.time-initial->time-1.5*normal)<1.e-6,
                  "Fast-forward should run at 1.5 times normal speed");
            g.paused=true;double frozen=g.time;advance();check(g.time==frozen,"Fast-forward ran during pause");
            g.paused=false;p.key('F');
            check(v.sound.selectedEffect==zoomPress,"Speed key did not play slow-down accent");
            advance();
            check(!g.fast && std::abs(g.time-frozen-normal)<1.e-6,"Switching off did not restore normal time");
            g=*initial;v.accumulator=0;v.last=Clock::now();v.sync();
        }
    }
    check(g.scene==Scene::pickup && g.defeated==21 && !g.coinWaiting,"Egypt Day 2 failed to complete all nine waves");
    g.tick(Game::pickupDelay+.1);wide(L"cabbage-drop.png");p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
    check(g.scene==Scene::reward && View(temp).game.profile.progress()==2,"Day 2 progression not saved");
    wide(L"cabbage-reward.png");
    p.button(Action::next);
    check(g.scene==Scene::map && g.almanacTalk,"Missing Almanac dialogue");
    wide(L"almanac-intro.png");
    for(int i=0;i<4;++i){p.click(512,560);g.tick(.3);}
    g.tick(5);p.syncLayout();
    check(g.mapLine<0,"Almanac dialogue did not exit");
    {
        float origin=v.atlas.panX;auto profile=g.profile;
        auto box=v.bookBox();p.click(box.X+35,box.Y+26);
        check(v.book.visible && v.book.tab==0 && v.book.item()==4,"Book did not open to Cabbage-pult");
        wide(L"book-cabbage.png");capture(L"book-classic.png");
        for(int tab=0;tab<3;++tab){
            auto r=v.bookTabBox(tab);p.syncLayout();p.click(r.X+100,r.Y+35);
            check(v.book.tab==tab,"Almanac tab");
            for(int i=0;i<v.book.count();++i){
                p.syncLayout();auto rect=v.entryBox(i);p.click(rect.X+20,rect.Y+33);
                check(v.book.item()==i,"Almanac entry");
                if(!tab)check(bookPlants[i].cost==Game::seed(i).cost,"Almanac cost mismatch");
                g.tick(.09);
                if(!captures.empty())frame(v,captures/("guide-"+std::to_string(tab)+"-"+std::to_string(i)+".png"),1280,720);
                else frame(v);
            }
        }
        check(v.book.item()==2 && !v.hasUpgrade(2),"Shovel Bonus locked entry");
        p.key(VK_LEFT);check(v.book.item()==1,"Keyboard bonus sun");
        p.key(VK_LEFT);check(v.book.item()==0,"Keyboard item");
        p.key(VK_TAB);check(v.book.tab==(GetKeyState(VK_SHIFT)<0?1:0),"Keyboard tab");
        p.key('2');p.key(VK_RIGHT);check(v.book.tab==1 && v.book.item()==0,"Zombie tab wrap");
        p.pointer(WM_LBUTTONDOWN,683,436);p.pointer(WM_MOUSEMOVE,401,523);p.pointer(WM_LBUTTONUP,401,523);
        p.click(931,85);check(!v.book.visible && g.scene==Scene::map && v.atlas.panX==origin && g.profile==profile,"Book camera or profile");
        p.key('A');p.key(VK_ESCAPE);check(!v.book.visible && g.scene==Scene::map,"Almanac escape");
        p.syncLayout();
    }
    std::cout<<"Verified Almanac navigation, 18 plants, 24 zombies and three upgrades.\n";
    std::cout<<"Verified Plant Food lesson, nine waves, Cabbage-pult reward and map progress.\n";
    wide(L"day3-map.png");visit(3);p.key(VK_RETURN);
    check(g.buyTalk && g.stage==6,"No coin lesson on Day 3");
    g.tick(2);wide(L"buy-intro.png");
    for(int i=0;i<3;++i){
        if(i){g.tick(2);if(i==2)wide(L"buy-special.png");}
        p.button(Action::advance);
    }
    check(g.scene==Scene::lawn && g.freeLesson && !g.speedAvailable() && !g.ready(Kind::pea),"Purchase lesson must precede seed selection");
    check(!g.buyFood() && !g.confirmFood && g.shownCoins()==g.profile.coins,"Premature credit");
    for(int i=0;i<45;++i)g.tick(1./60);
    wide(L"day3-fan.png");
    for(int i=45;i<120;++i)g.tick(1./60);
    check(g.giftReady() && g.shownCoins()==g.profile.coins+1000,"Gift not credited");
    auto savedCooldown=g.cooldown;
    g.tick(34);
    check(!g.spawned && g.suns.empty() && g.cooldown==savedCooldown && !g.rolledLoot,"Lesson advanced battle");
    wide(L"day3-coins.png");p.syncLayout();
    auto plus=v.plusBox();auto cost=v.priceBox();int entryCoins=g.profile.coins;
    check(plus.X-v.foodBox().X==160 && cost.Y+cost.Height==plus.Y,"Food confirmation or button misplaced");
    p.click(plus.X+22,plus.Y+22);wide(L"day3-buy.png");p.syncLayout();
    p.click(cost.X+40,cost.Y+44);
    check(g.food==1 && !g.freeLesson && g.profile.coins==entryCoins,"Free lesson affected earned coins");
    check(g.purchaseAge==0 && !g.buyFood() && !g.confirmFood && !g.ready(Kind::food),"Repeat lesson purchase");
    wide(L"day3-bought.png");
    for(int i=0;i<300;++i)g.tick(1./60);
    check(g.buyDrill() && g.scene==Scene::lawn,"Truncated post-purchase message");
    g.tick(1./60);
    selectTestPlants(g);check(g.scene==Scene::chooser && g.packetCount==5 && g.packetOrder[4]==4,"Cabbage missing from seed tray");
    wide(L"day3-choose.png");p.syncLayout();p.button(Action::plantNow);
    while(g.openingPhase()!=3)g.tick(1./60);
    check(!g.buyDrill() && g.food==1 && g.ready(Kind::food),"Plant Food lost after chooser");
    {
        auto before=g;
        g.random.seed(73);g.plants[28]={Kind::cabbage,300};g.feed(28);
        for(int row:{0,2,4}){
            g.zombies.push_back({row,0,865.-row*31,zombieHealth,.7*row,false,0,0,true});
            g.zombies.back().id=row+1;
        }
        for(int i=0;i<94;++i){g.updateDesert(1./60);g.updatePlants(1./60);g.updateCombat(1./60);}
        wide(L"day3-barrage.png");
        g=std::move(before);
    }
    bool sawStorm=false,sawLob=false;
    for(int i=0;g.scene==Scene::lawn && i<30000;++i){
        g.tick(1./60);
        if(i%12==0)p.defendEgypt();
        if(!sawLob)for(auto& shot:g.cabbages)if(!shot.heavy && shot.destX<985 && shot.age>shot.flight-.18 &&
                  shot.heightAt(shot.age/shot.flight)>Game::top+15){wide(L"day3-cabbage.png");sawLob=true;break;}
        if(!sawStorm && g.wave==11 && g.waveAge>4.73){wide(L"day3-storm.png");sawStorm=true;}
    }
    check(sawLob && sawStorm && g.scene==Scene::pickup,"Day 3 did not reach the Egyptian Key");
    g.tick(Game::pickupDelay+.1);wide(L"key-drop.png");p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
    check(g.scene==Scene::reward && View(temp).game.profile.progress()==3,"Day 3 progress lost");
    wide(L"key-reward.png");p.button(Action::next);g.tick(2);
    check(g.branchTalk && g.profile.keys()==1,"Day 3 key introduction");
    wide(L"brain-busters.png");for(int i=0;i<4;++i)p.click(500,330);
    g.tick(5);wide(L"day4-map.png");
    p.syncLayout();
    std::cout<<"Verified Day 3 chooser, coin tutorial, 12 waves, storm and key reward.\n";
    visit(4);p.key(VK_RETURN);check(g.stage==7 && g.scene==Scene::chooser,"Day 4 chooser failed");
    wide(L"day4-choose.png");selectTestPlants(g);p.button(Action::plantNow);
    bool camelSeen=false,broken=false;
    for(int i=0;g.scene==Scene::lawn && i<30000;++i){
        g.tick(1./60);
        if(i%12==0 && g.openingPhase()==3)p.defendEgypt();
        if(!camelSeen && std::any_of(g.zombies.begin(),g.zombies.end(),[](auto& z){return z.camelPart==0 && z.x<941;})){
            wide(L"camel.png");camelSeen=true;
        }
        if(!broken && std::any_of(g.smashes.begin(),g.smashes.end(),[](auto& d){return d.clip==signFalls && d.age>.45;})){
            wide(L"sign-fall.png");broken=true;
        }
    }
    check(broken && g.scene==Scene::pickup,"Day 4 did not reach the power jar");
    g.tick(Game::pickupDelay+.1);wide(L"jar-drop.png");p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
    check(g.scene==Scene::reward && View(temp).game.profile.progress()==4,"Day 4 progress lost");
    wide(L"jar-reward.png");p.button(Action::next);g.tick(5);wide(L"day5-map.png");
    std::cout<<"Verified Day 4 twelve waves, camel formations, jar reward and map progress.\n";
    visit(5);p.key(VK_RETURN);check(g.powerDay() && g.scene==Scene::story,"No jar tutorial");
    int coinsAtEntry=g.profile.coins;
    g.tick(2);wide(L"power-intro.png");p.button(Action::advance);g.tick(2);wide(L"power-dave.png");p.button(Action::advance);
    check(g.powerLesson() && g.scene==Scene::lawn,"Power lesson missing");
    int demos=0,used=0;bool army=false,paired=false,shocked=false,ashed=false,beam=false,lifted=false,tossed=false;
    for(int i=0;g.scene==Scene::lawn && i<20000;++i){
        g.tick(1./60);
        if(i==8)wide(L"demo-slide.png");
        if(g.showing && g.demoAge>.73 && !(demos & (1<<g.demonstration))){
            demos|=1<<g.demonstration;
            wide(!g.demonstration?L"pinch-demo.png":g.demonstration==1?L"flick-demo.png":L"zap-demo.png");
        }
        if(g.showing && g.demonstration==2 && std::abs(g.demoAge-3.1)<.007)wide(L"zap-sweep.png");
        if(g.showing && g.demonstration==1 && std::abs(g.demoAge-5.2)<.007)wide(L"toss-pair.png");
        if(g.showing && g.demonstration==0 && std::abs(g.demoAge-9.1)<.007)wide(L"pinch-pair.png");
        if(i%12==0 && !g.showing && g.powerLesson() && g.activePower<0 && g.demonstration==0 && !used)wide(L"power-prompt.png");
        if(i%12==0)p.handlePowers();
        if(g.showing && !g.demonstration && !g.smashes.empty() && std::abs(g.smashes.front().age-.15)<.007)
            wide(L"pinch-hit.png");
        if(g.activePower>=0 && !(used & (1<<g.activePower))){
            used|=1<<g.activePower;
            wide(!g.activePower?L"power-pinch.png":g.activePower==1?L"power-toss.png":L"power-zap.png");
        }
        if(!lifted && g.showing && g.demonstration==1 && g.demoAge>1.60){lifted=true;wide(L"toss-lift.png");}
        if(!tossed && !g.flights.empty() && g.flights.front().age>.13){tossed=true;wide(L"toss-away.png");}
        if(!beam && g.zapping() && g.zapLinked && !g.showing){beam=true;wide(L"zap-beam.png");}
        for(auto& d:g.smashes)if(d.clip==gameData::electrocute){
            if(!shocked && d.age>.2){shocked=true;wide(L"zap-skeleton.png");}
            if(!ashed && d.age>2.1){ashed=true;wide(L"zap-ash.png");}
        }
        if(!army && g.spawned && g.wave==0 && g.waveAge>7.3){wide(L"power-wave.png");army=true;}
        if(!paired && g.wave==4 && g.waveAge>4.63){wide(L"power-storm.png");paired=true;}
    }
    check(lifted && tossed && beam && shocked && ashed && army && paired && used==7 && demos==7 && g.scene==Scene::pickup && g.suns.empty(),"Power demo or battle failed");
    p.pointer(WM_LBUTTONUP,0,0);g.tick(Game::pickupDelay+.1);wide(L"ice-drop.png");
    p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
    check(g.profile.coins==coinsAtEntry && g.scene==Scene::reward && View(temp).game.profile.progress()==5,"Day 5 charged coins or lost progress");
    wide(L"ice-reward.png");p.button(Action::next);g.tick(5);
    check(g.starTalk && g.profile.starCount()==1,"First single star");wide(L"first-star.png");
    for(int i=0;i<5;++i)p.click(512,310);
    check(g.mapLine<0,"First star conversation length");wide(L"day5-done.png");p.syncLayout();
    visit(5);p.key(VK_RETURN);check(g.lines==2 && g.scene==Scene::story,"Missing power replay dialogue");
    g.tick(2);p.button(Action::advance);check(!g.powerLesson() && g.scene==Scene::lawn,"Replay forced the glove demo");
    g.enterMap();v.openAtlas(Scene::title);g.tick(5);p.syncLayout();
    visit(6);p.key(VK_RETURN);check(g.stage==9 && g.powerSalesTalk,"Missing first Day 6 dialogue");
    g.tick(2);wide(L"power-sales.png");p.button(Action::advance);p.button(Action::advance);
    selectTestPlants(g);check(g.scene==Scene::chooser && g.packetCount==6 && g.packetOrder[5]==5,"Iceberg missing from tray");
    wide(L"day6-choose.png");p.button(Action::plantNow);
    while(g.openingPhase()!=3)g.tick(1./60);
    p.syncLayout();auto power=v.powerBox(0);
    p.click(power.X+44,power.Y+44);wide(L"buy-power.png");p.click(302,428);
    check(g.pendingPower<0 && g.profile.coins==coinsAtEntry,"Canceled power charged coins");
    {
        auto before=g;
        for(int k=1;k<=4;++k)g.dropPrize(k,193+k*160,410);
        g.updateLoot(.81);wide(L"lawn-loot.png");
        auto& key=g.treasure.back();int balance=g.profile.keys();
        p.fieldClick(key.x(),key.y());check(g.profile.keys()==balance+1,"Click did not collect the key");
        g.updateLoot(.24);wide(L"key-flight.png");
        // Input above writes a temporary test balance. Restore the saved and active test profiles.
        auto restored=before.profile;
        check(SaveFile(temp).write(restored,v.saved),"Failed to restore hidden test balance");
        g=std::move(before);v.saved=g.profile;
    }
    bool lit=false,iced=false,putIce=false;
    for(int i=0;g.scene==Scene::lawn && i<30000;++i){
        g.tick(1./60);
        if(!lit && std::any_of(g.zombies.begin(),g.zombies.end(),[](auto& z){return z.torch && z.x<955;})){
            wide(L"explorer.png");lit=true;
        }
        if(!putIce && g.wave==4 && g.ready(Kind::iceberg) && g.validTile(26,Kind::iceberg)){
            p.plant(Kind::iceberg,26,true);putIce=g.plants[26].kind==Kind::iceberg;
        }
        if(!iced && std::any_of(g.zombies.begin(),g.zombies.end(),[](auto& z){return z.frozen>0;})){
            wide(L"extinguished.png");iced=true;
        }
        if(i%12==0)p.defendEgypt();
    }
    check(putIce && lit && g.scene==Scene::pickup,"Day 6 did not reach moneybag");
    g.tick(Game::pickupDelay+.1);wide(L"bag-drop.png");p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
    check(g.scene==Scene::reward && View(temp).game.profile.progress()==6 && g.profile.coins>=coinsAtEntry+50,"Bag reward not saved");
    wide(L"bag-reward.png");p.button(Action::next);g.tick(5);wide(L"day7-map.png");p.syncLayout();
    std::cout<<"Verified Day 6 six plants, 12 waves, Explorers, coin bag and map progress.\n";
    visit(7);p.key(VK_RETURN);check(g.stage==10 && g.scene==Scene::chooser,"Could not enter Day 7");
    wide(L"day7-choose.png");selectTestPlants(g);p.button(Action::plantNow);
    bool bone=false,cast=false,rise=false,huge=false,two=false;
    for(int i=0;g.scene==Scene::lawn && i<54000;++i){
        g.tick(1./60);
        if(i%12==0 && g.openingPhase()==3)p.defendEgypt();
        if(!cast && std::any_of(g.zombies.begin(),g.zombies.end(),[](auto& z){return z.castingLeft && z.phase>1.56;})){
            wide(L"raiser.png");cast=true;
        }
        if(!bone && !g.flyingBones.empty() && g.flyingBones[0].age>.38){wide(L"bone.png");bone=true;}
        if(!rise && std::any_of(g.smashes.begin(),g.smashes.end(),[](auto& d){return d.clip==boneRise && d.age>.35;})){
            wide(L"rise.png");rise=true;
        }
        if(!two && g.wave==8 && g.waveAge>14){wide(L"double-camel.png");two=true;}
        if(!huge && g.wave==9 && g.waveAge>4.86){wide(L"huge-storm.png");huge=true;}
    }
    check(g.scene==Scene::pickup && huge && g.wave==19,"Day 7 failed to reach reward");
    g.tick(Game::pickupDelay+.1);p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
    check(g.scene==Scene::reward && View(temp).game.profile.progress()==7,"Day 7 progress not saved");
    p.button(Action::next);g.tick(5);wide(L"day8-map.png");p.syncLayout();
    std::cout<<"Verified Day 7 twenty waves and map. Cast, flight, rise, camel "<<cast<<bone<<rise<<two<<".\n";
    visit(8);p.key(VK_RETURN);
    check(g.scene==Scene::lawn && g.memoryDay() && g.dealSize==74 && g.memoryLesson && !g.hasFood() && !g.powersEnabled(),"Day 8 tutorial rules");
    auto playFrames=[&](int count){while(count-->0)g.tick(1./60);};
    playFrames(80);wide(L"match-start.png");playFrames(68);wide(L"match-rise.png");playFrames(82);
    check(g.cards.size()==3 && g.cards[0].row==1 && g.cards[2].selectable(),"Day 8 opening deal");
    wide(L"match-open.png");p.fieldClick(g.cards[1].x,Game::cardY(1));playFrames(20);wide(L"match-spin.png");
    p.fieldClick(g.cards[1].x,Game::cardY(1));check(!g.secondCard,"Self match accepted");
    playFrames(35);wide(L"match-one.png");p.fieldClick(g.cards[2].x,Game::cardY(1));
    playFrames(29);wide(L"match-pair.png");playFrames(17);wide(L"match-success.png");
    check(g.pairsFound==1 && !g.memoryLesson && g.cards[1].pose==Game::Panel::matched,"First pair failed");
    playFrames(30);wide(L"match-break.png");playFrames(80);wide(L"match-groups.png");
    bool wrong=false,capturedMemory=false;
    for(int i=0;i<17000 && g.scene==Scene::lawn;++i){
        if(i%12==0){
            if(!wrong && p.pickPair(false)){
                int before=g.pairsFound;playFrames(66);wide(L"match-miss.png");
                double first=g.cards.front().x;
                g.paused=true;playFrames(300);
                check(g.cards.front().x==first && g.secondCard,"Paused match advanced");
                g.paused=false;playFrames(78);wide(L"match-hide.png");
                check(!g.secondCard && g.pairsFound==before,"Mismatched cards awarded");
                wrong=true;
            }else p.pickPair();
        }
        g.tick(1./60);
        if(!capturedMemory && g.wave>=3 && g.secondCard && g.pairTime>.44){wide(L"match-play.png");capturedMemory=true;}
    }
    check(wrong && g.scene==Scene::pickup && g.wave==8 && g.pairsFound==37 && g.dealCount==74,"Mummy Memory win");
    g.tick(Game::pickupDelay+.4);wide(L"bonk-drop.png");p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
    check(g.scene==Scene::reward && View(temp).game.profile.progress()==8,"Day 8 progress not saved");
    wide(L"bonk-reward.png");p.button(Action::next);g.tick(5);wide(L"day9-map.png");p.syncLayout();
    visit(8);p.key(VK_RETURN);
    check(g.memoryDay() && !g.memoryLesson && g.dealSize==72,"Replay did not skip the three-panel lesson");
    playFrames(458);wide(L"match-replay.png");
    check(g.cards.size()==7 && g.cards.front().row!=g.cards.back().row,"Memory opening replay rows");
    for(int i=0;i<16000 && g.scene==Scene::lawn;++i){if(i%12==0)p.pickPair();g.tick(1./60);}
    check(g.scene==Scene::pickup && g.pairsFound==36,"Replay did not reach the reward");
    g.tick(Game::pickupDelay+.4);p.button(Action::takePrize);g.tick(Game::revealDuration+.05);p.button(Action::next);g.tick(5);p.syncLayout();
    std::cout<<"Verified Day 8 first deal and replay, nine waves, misses, pause and Bonk Choy.\n";
    visit(9);p.key(VK_RETURN);check(g.scene==Scene::chooser && g.stage==12,"Map to Day 9");
    selectTestPlants(g);g.togglePacket(3);g.togglePacket(6);wide(L"choose-bonk.png");
    p.button(Action::seed3);check(g.packetSlot(3)==-1 && g.packetCount==6,"Bank overfilled");
    p.button(Action::seed6);p.button(Action::seed3);check(g.packetSlot(3)==5,"Swap to Potato Mine");
    p.button(Action::seed3);p.key('7');check(g.packetSlot(6)==5 && g.packetCount==6,"Swap to Bonk Choy");
    p.button(Action::plantNow);
    bool shell=false,cracked=false,emerge=false,sprint=false,boxing=false,blitz=false;
    for(int i=0;g.scene==Scene::lawn && i<61000;++i){
        g.tick(1./60);
        if(i%12==0 && g.openingPhase()==3)p.defendEgypt();
        if(!boxing || !blitz)for(const auto& pl:g.plants)if(pl.kind==Kind::bonk){
            if(!boxing && pl.motion>0 && std::abs(punches[pl.swing].frames-pl.motion*30-4)<.1){wide(L"bonk-hit.png");boxing=true;}
            if(!blitz && pl.boost>1.3){wide(L"bonk-food.png");blitz=true;}
        }
        for(const auto& z:g.zombies)if(z.pharaoh && z.x<945){
            if(!shell && Game::sealed(z)){wide(L"pharaoh.png");shell=true;}
            if(!cracked && Game::sealed(z) && z.hp<800){wide(L"pharaoh-crack.png");cracked=true;}
            if(!emerge && z.emerging && z.phase>.58){wide(L"pharaoh-break.png");emerge=true;}
            if(!sprint && !Game::sealed(z) && !z.emerging && z.phase>.12){wide(L"pharaoh-run.png");sprint=true;}
        }
    }
    if(g.scene!=Scene::pickup)std::cerr<<"Day 9 wave "<<g.wave+1<<" at "<<g.time<<" scene "<<int(g.scene)<<"\n";
    check(g.scene==Scene::pickup && g.wave==19,"Day 9 playthrough failure");
    // The player can clear the lane before a Pharaoh reaches the fists.
    // Separately exercise the contact poses on a repeatable board.
    {
        Game saved=std::move(g);g=Game{};g.profile=saved.profile;g.start(12);g.time=80;
        g.wave=7;g.launchWave();g.zombies.front().x=Game::cx(22)+79;
        g.graves[22]=g.graves[23]=0;g.plants[22]={Kind::bonk,300};
        for(int i=0;i<9;++i)g.updatePlants(1./60);
        check(g.zombies.front().hp==1590,"Sarcophagus fist contact");
        if(!boxing)wide(L"bonk-hit.png");
        if(!shell)wide(L"pharaoh.png");
        g.food=1;g.feed(22);
        for(int i=0;i<79;++i)g.updatePlants(1./60);
        check(g.zombies.front().hp==1350,"Sarcophagus flurry contact");
        if(!blitz)wide(L"bonk-food.png");
        g=std::move(saved);
    }
    g.tick(Game::pickupDelay+.4);wide(L"twin-drop.png");p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
    check(g.scene==Scene::reward && View(temp).game.profile.progress()==9,"Day 9 progress not saved");
    wide(L"twin-reward.png");p.button(Action::next);g.tick(5);wide(L"day10-map.png");p.syncLayout();
    std::cout<<"Verified Day 9 and Repeater. Armor, damage, break, run, fist, flurry "<<shell<<cracked<<emerge<<sprint<<boxing<<blitz<<".\n";
    visit(10);p.key(VK_RETURN);selectTestPlants(g);g.togglePacket(3);g.togglePacket(6);g.togglePacket(0);g.togglePacket(7);check(g.scene==Scene::chooser && g.stage==13 && g.packetCount==6 && g.seedChoices()==8,"Map to Day 10");
    wide(L"choose-twin.png");
    p.button(Action::seed7);p.key('1');check(g.packetSlot(0)==5 && g.packetSlot(7)<0,"Peashooter swap");
    p.button(Action::seed0);p.key('8');check(g.packetSlot(7)==5 && g.packetSlot(0)<0,"Repeater swap");
    p.button(Action::plantNow);
    bool firing=false;
    for(int i=0;g.scene==Scene::lawn && i<64000;++i){
        g.tick(1./60);
        if(i%12==0 && g.openingPhase()==3)p.defendEgypt();
        if(!firing)for(const auto& pl:g.plants)if(pl.kind==Kind::repeater && pl.motion>.22 && pl.motion<.24){
            wide(L"twin-fire.png");firing=true;break;
        }
    }
    if(g.scene!=Scene::pickup)std::cerr<<"Day 10 wave "<<g.wave+1<<" at "<<g.time<<" scene "<<int(g.scene)<<"\n";
    check(g.scene==Scene::pickup && g.wave==19,"Day 10 playthrough failure");
    g.tick(Game::pickupDelay+.4);wide(L"note-drop.png");p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
    check(g.readingNote() && g.lines==0 && View(temp).game.profile.progress()==10,"Day 10 progress or note");
    wide(L"note-penny.png");frame(v,captures.empty()?std::filesystem::path{}:captures/L"note-classic.png");
    p.click(500,300);check(g.readingNote() && g.lines==1,"Egypt note Dave");
    wide(L"note-dave.png");p.key(VK_RETURN);g.tick(5);wide(L"day11-map.png");p.syncLayout();
    check(g.scene==Scene::map,"Leaving Egypt note");
    {
        Game before=std::move(g);g=Game{};g.profile=before.profile;g.start(13);g.time=80;
        g.graves.fill(0);g.graves[25]=700;g.plants[19]={Kind::repeater,300};
        g.food=1;g.feed(19);g.spawnTimer=90;
        playFrames(77);wide(L"twin-fast.png");
        playFrames(171);wide(L"twin-giant.png");
        g.graves[22]=700;playFrames(15);wide(L"twin-impact.png");
        g=std::move(before);
    }
    g.random.seed(1729); // Reproducible screenshots. --replays varies the deal.
    visit(11);p.key(VK_RETURN);check(g.scene==Scene::story && g.finalTalk && !g.afterTrophy,"Day 11 introduction");
    playFrames(125);wide(L"wrap-intro.png");p.button(Action::advance);
    check(g.scene==Scene::lawn && g.beltDay() && g.packetCount==0,"Conveyor never opened");
    bool panel11=false;
    for(int i=0;i<60*1080 && g.scene==Scene::lawn;++i){
        if(i%12==0 && g.openingPhase()==3)p.defendEgypt();
        g.tick(1./60);
        if(i==1090)wide(L"conveyor-start.png");
        if(!panel11 && g.wave==3 && std::any_of(g.zombies.begin(),g.zombies.end(),[](auto& z){return z.camelPart==0 && z.x<885;})){
            wide(L"long-camel.png");panel11=true;
        }
    }
    if(g.scene!=Scene::pickup)std::cerr<<"Day 11 wave "<<g.wave+1<<" at "<<g.time<<" scene "<<int(g.scene)<<"\n";
    check(g.scene==Scene::pickup && g.wave==23 && g.suns.empty(),"Conveyor playthrough failed");
    g.tick(Game::pickupDelay+.4);wide(L"pyramid-drop.png");p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
    check(g.scene==Scene::reward && View(temp).game.profile.progress()==11,"Day 11 award save");
    wide(L"pyramid-award.png");p.button(Action::next);
    check(g.scene==Scene::story && g.afterTrophy,"Missing final dialogue");
    for(int line=0;line<5;++line){
        playFrames(120);check(g.lines==line,"Missing wrap line");
        if(line==1)wide(L"wrap-joke.png");
        p.button(Action::advance);
    }
    g.tick(5);wide(L"gate-star-intro.png");
    check(g.gateTalk && g.profile.starCount()==3,"Gate intro missing");
    for(int i=0;i<7;++i)p.click(512,310);
    check(g.mapLine<0,"Gate conversation length");
    wide(L"egypt-complete.png");p.syncLayout();
    check(g.scene==Scene::map,"Missing completed map");
    auto clickStarGate=[&](){
        p.syncLayout();auto& n=v.crossingNode();auto pos=v.mapPosition(n.x,n.y);
        p.click(pos.X,pos.Y-68);
    };
    playFrames(40);wide(L"stargate-activate.png");playFrames(65);
    clickStarGate();wide(L"stargate-low.png");
    check(g.scene==Scene::worldPreview && v.atlas.preview==1 && g.profile.canCross(),"Missing story passage");
    check(!g.profile.pirateUnlocked && g.profile.balance()==3,"Passage charged before confirmation");
    p.key(VK_ESCAPE);
    {
        Game before=std::move(g);g=Game{};g.profile=before.profile;g.start(14);g.time=80;
        g.graves.fill(0);g.plants[22]={Kind::bloomerang,300};
        for(int n=0;n<6;++n){g.beltWait=0;g.updateBelt(12);}
        g.food=1;g.feed(22);g.spawnTimer=90;playFrames(149);wide(L"boomer-cross.png");
        g=std::move(before);
    }
    std::cout<<"Verified Day 11 from intro to 24 waves, trophy and five-line outro.\n";
    std::cout<<"Verified Day 10 from chooser to papyrus dialogue and map.\n";
    std::cout<<"Verified pinch, double flick, zap, six waves, no coin cost, Iceberg Lettuce and replay.\n";
    p.key('A');p.key('3');p.key(VK_RETURN);
    check(!v.book.visible && v.atlas.selected>=0 && v.region().nodes[v.atlas.selected].branch==3,"View on map did not find Plant Food gate");
    p.key(VK_ESCAPE);
    auto sideNode=[&](NodeKind type,int branch=0,int stage=0){
        for(int i=0;i<v.region().count;++i){
            auto& n=v.region().nodes[i];if(n.branch!=branch || n.kind!=type || (stage && n.sideStage!=stage))continue;
            v.atlas.panX=float(n.x);v.atlas.panY=float(n.y);v.limitCamera();p.syncLayout();
            auto point=v.mapPosition(n.x,n.y);p.click(point.X,point.Y-17);return;
        }
        throw std::runtime_error("Missing Special Delivery path");
    };
    int keysBefore=g.profile.keys();
    check(keysBefore>=1 && !g.available(15),"Unexpected starting key balance or open gate");
    sideNode(NodeKind::key_gate);wide(L"delivery-gate.png");p.key(VK_ESCAPE);
    check(g.profile.keys()==keysBefore && v.atlas.selected<0,"Closing a gate popup spent a key");
    sideNode(NodeKind::key_gate);p.click(501,449);playFrames(102);wide(L"gate-unlocking.png");
    check(g.profile.keys()==keysBefore-1 && !g.available(15) && View(temp).game.profile.gate(0),"Gate or key missing");
    playFrames(185);wide(L"gate-open.png");sideNode(NodeKind::plant);wide(L"bloom-reward.png");p.key(VK_RETURN);
    check(g.available(15) && View(temp).game.profile.prize(0),"Bloomerang claim lost");
    playFrames(180);wide(L"delivery-map.png");g.random.seed(431);sideNode(NodeKind::level);p.key(VK_RETURN);
    check(g.delivery() && g.level().waves==10 && std::count(g.graves.begin(),g.graves.end(),700)==10 && g.scene==Scene::story,"Special Delivery failed to open");
    playFrames(120);wide(L"delivery-intro.png");p.button(Action::advance);
    for(int i=0;i<60*550 && g.scene==Scene::lawn;++i){
        if(i%12==0 && g.openingPhase()==3)p.defendEgypt();
        g.tick(1./60);
        if(i==5740)wide(L"delivery-lawn.png");
    }
    if(g.scene!=Scene::pickup)std::cerr<<"Special Delivery stage "<<g.stage<<" wave "<<g.wave+1<<" at "<<g.time<<" scene "<<int(g.scene)<<"\n";
    check(g.scene==Scene::pickup && g.wave==9,"Special Delivery win");
    g.tick(Game::pickupDelay+.4);wide(L"star-drop.png");p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
    check(g.scene==Scene::reward && View(temp).game.profile.starCount()==4 && g.profile.progress()==11,"Branch save altered numbered progress");
    wide(L"star-award.png");p.button(Action::next);
    for(int i=0;i<3;++i){playFrames(120);check(g.finalTalk && g.lines==i,"Missing star outro");p.button(Action::advance);}
    check(g.scene==Scene::map && !g.starTalk && g.mapLine<0,"Repeated first star conversation");
    playFrames(120);wide(L"delivery-complete.png");
    sideNode(NodeKind::level);p.key(VK_RETURN);
    check(g.delivery() && g.scene==Scene::lawn,"Conveyor replay kept the narrative");
    g.scene=Scene::pickup;g.revealAge=0;g.tick(Game::revealDuration+.1);p.button(Action::next);
    check(g.scene==Scene::map && g.mapLine<0 && View(temp).game.profile.starCount()==4,"Duplicate star or story");
    v.atlas.panX=float(v.region().nodes[v.dayNode(4)].x);v.limitCamera();p.syncLayout();
    visit(4);p.key(VK_RETURN);check(g.scene==Scene::chooser && g.seedChoices()==9 && g.replayStar(),"Extra packet missing");
    selectTestPlants(g);p.button(Action::seed0);p.button(Action::seed8);check(g.packetOrder[5]==8,"Bloomerang slot wrong");
    wide(L"bloom-choose.png");p.button(Action::plantNow);playFrames(int(std::ceil(60*(g.panBack()+Game::openingEnd))));
    g.sun=175;g.cooldown[8]=0;p.plant(Kind::bloomerang,2,true);
    check(g.plants[2].kind==Kind::bloomerang && g.sun==0,"Bloomerang purchase");
    v.openAtlas(Scene::title);g.tick(6);
    std::cout<<"Verified Egyptian key redemption, packet unlock, Special Delivery, star, map and replay.\n";
    // The temporary garden may have spent its only key already.
    keysBefore=g.profile.keys();
    sideNode(NodeKind::key_gate,1);wide(L"protect-gate.png");p.key(VK_RETURN);
    check(g.profile.gate(1) && g.profile.keys()==keysBefore-3 && !g.available(16),"Save Our Seeds gate");
    playFrames(260);sideNode(NodeKind::plant,1);wide(L"buster-reward.png");p.key(VK_RETURN);
    check(g.profile.prize(1) && g.available(16) && !g.available(17),"Grave Buster did not unlock");
    for(int j=0;j<3;++j){
        g.random.seed(12345+3*j);
        g.profile.coins=std::max(g.profile.coins,6400);v.sync();
        sideNode(NodeKind::level,1,16+j);p.key(VK_RETURN);
        check(g.stage==16+j && g.finalTalk && g.scene==Scene::story,"Missing Save Our Seeds intro");
        for(int line=0;line<2;++line){
            playFrames(140);check(g.lines==line && (g.egyptLine().speaker==2)==(j==0?line==1:line==0),"Wrong speaker");
            if(line==1)wide(j==0?L"protect-intro.png":j==1?L"protect-special.png":L"protect-shout.png");
            p.button(Action::advance);
        }
        check(g.scene==Scene::chooser && g.seedChoices()==10 && g.seedAt(9)==9,"Choose ten");
        check(std::count(g.endangered.begin(),g.endangered.end(),true)==3+j && g.count(Kind::flower)==3+j,"Wrong endangered flower count");
        check(std::count(g.graves.begin(),g.graves.end(),700)==(j==0?4:j==1?5:7),"Grave count");
        selectTestPlants(g);p.button(Action::seed3);p.key('0');
        check(g.packetOrder[5]==9,"Missing last packet");
        if(!j)wide(L"protect-choose.png");
        p.button(Action::plantNow);
        while(g.openingPhase()!=3)g.tick(1./60);
        {Game audible=g;audible.profile.music=true;check(Sound::score(audible).id==sfxMinigameEgyptB[0],"Save Our Seeds BGM");}
        auto it=std::find_if(g.graves.begin(),g.graves.end(),[](double hp){return hp>0;});
        int t=int(it-g.graves.begin());
        int flower=int(std::find(g.endangered.begin(),g.endangered.end(),true)-g.endangered.begin());
        check(!g.validTile(flower,Kind::shovel) && g.validTile(flower,Kind::food) && !g.validTile(0,Kind::buster),"Invalid shovel, food or buster target");
        if(!j){
            auto before=g;
            g.plants[flower]={};g.tick(1./60);
            check(g.lostPlant && g.scene==Scene::lost,"Lost sunflower not detected");
            wide(L"protect-loss.png");g=before;
            g.mowers[1].used=true;g.tick(1./60);check(g.mowerFailed,"Missing mower penalty");
            g.scene=Scene::pickup;g.revealAge=0;g.tick(Game::revealDuration+.05);
            check(g.profile.starCount()==4 && !g.available(17),"Mower earned a star");
            wide(L"protect-failed.png");g=std::move(before);
        }
        p.plant(Kind::buster,t,true);
        check(g.cooldown[9]==15 && g.sun==50 && !g.validTile(t,Kind::food),"Grave Buster cost or food");
        playFrames(96);wide(j==0?L"protect-a.png":j==1?L"protect-b.png":L"protect-c.png");
        check(g.plants[t].kind==Kind::buster && g.graves[t]>0,"Grave Buster left too soon");
        playFrames(146);check(!g.graves[t] && g.validTile(t,Kind::pea),"Busted grave still blocks planting");
        for(int tick=0;tick<60*800 && g.scene==Scene::lawn;++tick){
            if(tick%12==0)p.defendEgypt();
            g.tick(1./60);
            if(tick==6580)wide(j==0?L"sos-a.png":j==1?L"sos-b.png":L"sos-c.png");
        }
        if(g.scene!=Scene::pickup || !g.starEarned())wide(L"sos-error.png");
        if(g.scene!=Scene::pickup || !g.starEarned())std::cerr<<"Protect "<<j<<" scene "<<int(g.scene)<<" wave "<<g.wave+1<<" at "<<g.time<<" with "<<g.sun<<" sun\n";
        check(g.scene==Scene::pickup && g.starEarned(),"Protect campaign failed");
        g.tick(Game::pickupDelay+.15);p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
        if(j==2)wide(L"protect-star.png");
        check(g.profile.starCount()==5+j && View(temp).game.profile.sideWon(16+j),"Missing protect star");
        p.button(Action::next);playFrames(150);
        check(g.scene==Scene::map && g.mapLine<0,"Failed to return from Save Our Seeds");
    }
    wide(L"protect-map.png");
    std::cout<<"Verified Save Our Seeds I-III, Grave Buster, four-second eat, 40 waves, failure and three stars.\n";
    keysBefore=g.profile.keys();
    sideNode(NodeKind::key_gate,2);wide(L"preset-gate.png");p.key(VK_RETURN);
    check(g.profile.gate(2) && g.profile.keys()==keysBefore-4 && !g.available(19),"Locked and Loaded gate");
    playFrames(260);sideNode(NodeKind::plant,2);wide(L"twinsun-reward.png");p.key(VK_RETURN);
    check(g.profile.prize(2) && g.available(19) && !g.available(20),"Locked and Loaded claim");
    for(int j=0;j<3;++j){
        g.random.seed(931+j);g.profile.coins=std::max(8000,g.profile.coins);v.sync();
        sideNode(NodeKind::level,2,19+j);p.key(VK_RETURN);
        check(g.stage==19+j && g.finalTalk && g.scene==Scene::story,"Missing Locked and Loaded intro");
        int lineCount=j?2:4;
        for(int line=0;line<lineCount;++line){
            playFrames(130);
            check(g.lines==line && (g.egyptLine().speaker==2)==(line<lineCount-1),"Preset dialogue order");
            if(!line)wide(j==0?L"preset-intro.png":j==1?L"preset-fence.png":L"preset-pults.png");
            p.button(Action::advance);
        }
        selectTestPlants(g);g.beginDefense();
        check(g.scene==Scene::lawn && g.packetCount==6 && g.level().waves==(j==2?12:16),"Preset chooser skipped");
        for(int n=0;n<6;++n)check(g.packetOrder[n]==presetBank[j*6+n],"Wrong preset packet");
        check(std::count(g.graves.begin(),g.graves.end(),700)==(j==0?4:j==1?7:11),"Preset grave layout");
        while(g.openingPhase()!=3)g.tick(1./60);
        {Game audible=g;audible.profile.music=true;check(Sound::score(audible).id==sfxMinigameEgyptA[0],"Preset level score");}
        for(int tick=0;tick<60*800 && g.scene==Scene::lawn;++tick){
            if(tick%12==0)p.defendEgypt();
            g.tick(1./60);
            if(tick==5400)wide(j==0?L"preset-a.png":j==1?L"preset-b.png":L"preset-c.png");
            if(tick==8700)wide(j==0?L"loaded-a.png":j==1?L"loaded-b.png":L"loaded-c.png");
        }
        if(g.scene!=Scene::pickup || !g.starEarned()){
            wide(L"preset-error.png");
            std::cerr<<"Locked and Loaded "<<j<<" scene "<<int(g.scene)<<" wave "<<g.wave+1<<" at "<<g.time<<" with "<<g.sun<<" sun and "<<g.profile.coins<<" coins\n";
        }
        check(g.scene==Scene::pickup && g.starEarned(),"Locked and Loaded campaign failed");
        g.tick(Game::pickupDelay+.15);p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
        if(j==2)wide(L"preset-star.png");
        check(g.profile.starCount()==8+j && View(temp).game.profile.sideWon(19+j),"Missing Locked and Loaded star");
        p.button(Action::next);playFrames(150);
        check(g.scene==Scene::map && g.mapLine<0,"Return from Locked and Loaded");
    }
    wide(L"preset-map.png");
    {
        Game backup=g;
        for(int s:{20,21}){
            g.random.seed(7777);g.start(s);g.time=100;g.defenseAge=23;g.spawnTimer=90;
            g.graves.fill(0);
            for(int row=0;row<5;++row)for(int i=0;i<2;++i){
                g.zombies.push_back({row,i,Game::cx(9*row+6)+i*115,480,.27*row,false,1,0,true});
                g.zombies.back().id=++g.nextId;
            }
            for(int t=0;t<45;++t)if(t%9<3){
                auto k=s==20?std::array{Kind::three,Kind::twinSun,Kind::repeater}[t%9]:
                    std::array{Kind::melon,Kind::twinSun,Kind::kernel}[t%9];
                g.plants[t]={k,300,2.7,0,24};
            }
            g.food=3;g.feed(18);g.feed(19);if(s==21)g.feed(20);
            playFrames(69);wide(s==20?L"three-fan.png":L"lobbers.png");
            if(s==21){playFrames(28);wide(L"butter-storm.png");playFrames(39);wide(L"buttered.png");}
        }
        g=std::move(backup);
    }
    std::cout<<"Verified Locked and Loaded I-III, fixed seed banks, 44 waves, mower goal and stars.\n";
    sideNode(NodeKind::level,1,16);p.key(VK_RETURN);
    check(g.scene==Scene::chooser && g.seedChoices()==14,"Missing earned seed packets");
    selectTestPlants(g);p.button(Action::seed3);p.button(Action::seed10);wide(L"twinsun-choose.png");
    check(g.packetOrder[5]==int(Kind::twinSun),"Twin Sunflower chooser");
    p.key(VK_F1);
    for(int i=11;i<14;++i){
        p.key(VK_F1+i-10);
        check(g.packetCount==6 && g.packetOrder[5]==i,"Missing challenge plant shortcut");
        if(i==13)wide(L"earned-chooser.png");
        p.button(Action(int(Action::seed0)+i));
        check(g.packetCount==5,"Challenge plant click did not remove packet");
    }
    p.key(VK_ESCAPE);check(g.scene==Scene::map,"Chooser return to map");
    keysBefore=g.profile.keys();
    sideNode(NodeKind::key_gate,3);wide(L"memory-gate.png");p.key(VK_RETURN);
    check(g.profile.gate(3) && g.profile.keys()==keysBefore-4 && !g.available(22) && g.foodCapacity()==3,"Memory gate");
    playFrames(260);wide(L"upgrade-flag.png");sideNode(NodeKind::upgrade,3);wide(L"slot-reward.png");p.key(VK_RETURN);
    check(g.profile.prize(3) && g.available(22) && !g.available(23) && g.foodCapacity()==4,"Plant Food Bonus");
    playFrames(28);wide(L"upgrade-pop.png");
    {
        auto backup=g;
        g.start(13);g.time=45;g.food=3;g.displayedSun=g.sun=250;
        g.dropFood({1,0,745,0,0});g.pickLeaf(g.leaves[0].x,g.leaves[0].y);playFrames(47);
        int balance=g.profile.coins;
        g.buyFood();g.buyFood();
        check(g.food==4 && !g.confirmFood && g.profile.coins==balance,"Food capacity, pickup or full bank");
        check(v.foodBox().Width==182 && v.plusBox().X-v.foodBox().X==184,"Fourth socket or upgrade button misplaced");
        wide(L"four-food.png");g=std::move(backup);
    }
    for(int j=0;j<3;++j){
        g.random.seed(3010+j);
        sideNode(NodeKind::level,3,22+j);p.key(VK_RETURN);
        check(g.stage==22+j && g.finalTalk && g.scene==Scene::story,"Missing memory challenge intro");
        for(int line=0;line<(j==1?3:2);++line){
            playFrames(130);check((g.egyptLine().speaker==2)==(j==1?line==1:line==0),"Memory dialogue order");
            if(!line)wide(j==0?L"bucket-intro.png":j==1?L"prize-intro.png":L"clover-intro.png");
            p.button(Action::advance);
        }
        check(g.scene==Scene::lawn && g.memoryDay() && !g.memoryLesson && g.dealSize==(j==1?98:88) && g.level().waves==(j==1?11:10),"Memory challenge deal");
        check(g.symbolCount()==(j==2?5:4) && g.lastSpawnX()==(j==0?350:j==1?300:200),"Memory card rules");
        bool featured=false;
        for(int i=0;i<30000 && g.scene==Scene::lawn;++i){
            if(i%12==0)p.pickPair();
            g.tick(1./60);
            if(!featured && g.secondCard && g.pairTime>.46){
                auto it=std::find_if(g.cards.begin(),g.cards.end(),[&](auto& c){return c.id==g.secondCard;});
                if(it!=g.cards.end() && it->symbol==g.symbolCount()-1){
                    wide(j==0?L"bucket-pair.png":j==1?L"bucket-pair-2.png":L"clover-pair.png");
                    featured=true;
                }
            }
        }
        for(int s=0;s<g.symbolCount();++s){
            auto n=std::count(g.deck.begin(),g.deck.end(),s);check(n>0 && n%2==0,"Unmatched symbol");
        }
        check(featured && g.scene==Scene::pickup && 2*g.pairsFound==g.dealSize && g.wave+1==g.level().waves,"Extra memory incomplete");
        g.tick(Game::pickupDelay+.15);p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
        if(j==2)wide(L"memory-star.png");
        check(g.profile.starCount()==11+j && View(temp).game.profile.sideWon(22+j),"Lost memory star");
        p.button(Action::next);playFrames(150);
        check(g.scene==Scene::map && g.mapLine<0,"Return from memory challenge");
    }
    wide(L"memory-map.png");
    std::cout<<"Verified Plant Food Bonus and Mummy Memory I-III, balanced lanes, new symbols, 31 waves, 137 pairs.\n";
    keysBefore=g.profile.keys();
    sideNode(NodeKind::key_gate,4);wide(L"stand-gate.png");p.key(VK_RETURN);
    check(g.profile.gate(4) && g.profile.keys()==keysBefore-5 && !g.available(25),"Last Stand gate");
    playFrames(260);wide(L"stand-flag.png");sideNode(NodeKind::upgrade,4);wide(L"sun-reward.png");p.key(VK_RETURN);
    check(g.profile.prize(4) && g.available(25) && !g.available(26),"Sun Bonus");
    playFrames(85);
    {
        auto trial=g;
        trial.start(13);check(trial.sun==trial.level().sun+25,"Sun Bonus missing on Egypt 10");
        trial.start(14);check(trial.sun==0,"Unexpected conveyor sun");
        trial.profile.prizes&=~1;
        trial.start(25);trial.offerSeeds();selectTestPlants(trial);trial.beginDefense();
        check(trial.scene==Scene::lawn && trial.packetCount==6 && trial.packetSlot(8)<0,"Chooser without Bloomerang");
    }
    for(int j=0;j<3;++j){
        g.random.seed(441+j);
        sideNode(NodeKind::level,4,25+j);p.key(VK_RETURN);
        check(g.stage==25+j && g.planning && g.standDay(),"Last Stand not initialized");
        if(j<2)for(int line=0;line<(j==0?1:4);++line){
            playFrames(130);check(g.scene==Scene::story && (g.egyptLine().speaker==2)==(line==1 || line==2),"Stand intro");
            if(line==0)wide(j?L"stand-2-intro.png":L"stand-1-intro.png");
            p.button(Action::advance);
        }
        int bank=j==0?2000:j==1?1750:2250;
        check(g.scene==Scene::chooser && g.sun==bank && g.food==(j?3:2),"Stand bank");
        check(std::count_if(g.graves.begin(),g.graves.end(),[](double hp){return hp>0;})==6+j,"Stand tomb count");
        check(g.seedChoices()==(j==2?8:7),"Stand alternatives");
        for(int i=0;i<g.seedChoices();++i){
            auto k=Kind(g.seedAt(i));
            check(k!=Kind::flower && k!=Kind::twinSun && k!=Kind::buster && (j==2 || k!=Kind::iceberg),"Prohibited packet");
        }
        selectTestPlants(g);p.button(Action::seed0);p.button(Action(int(Action::seed0)+g.seedChoices()-1));
        if(j==2){p.button(Action::seed5);p.button(Action::seed6);}
        check(g.packetSlot(int(Kind::bloomerang))>=0 && g.packetSlot(int(Kind::cabbage))>=0 && g.packetSlot(int(Kind::repeater))>=0,"Chooser exchange");
        wide(j==0?L"stand1-choose.png":j==1?L"stand2-choose.png":L"stand3-choose.png");
        p.button(Action::plantNow);playFrames(180);
        check(g.scene==Scene::lawn && g.openingPhase()==3 && !g.speedAvailable() && !g.ready(Kind::food) && !g.powersEnabled(),"Stand build phase");
        p.plant(Kind::mine,0);p.plant(Kind::mine,1,true);
        playFrames(60*23);
        check(!g.spawned && !g.skyDrops && !g.rolledLoot && g.sun==bank-50 && g.plants[0].age<Game::mineRiseTime,"Setup simulation leaked");
        p.plant(Kind::shovel,0,true);p.plant(Kind::shovel,1);
        check(g.sun==bank && !g.count(Kind::mine),"Planning shovel refund");
        for(int row=0;row<5;++row){
            int pos=row*9;
            auto queue=[&](Kind k){
                while(pos<row*9+9 && !g.validTile(pos,k))++pos;
                check(pos<row*9+9,"Not enough clear cells");p.plant(k,pos,true);
                check(g.plants[pos].kind==k,"Failed to plant during setup");++pos;
            };
            if(!j){queue(Kind::bloomerang);queue(Kind::bloomerang);}
            else if(j==1){queue(Kind::cabbage);queue(Kind::cabbage);queue(Kind::cabbage);}
            else {queue(Kind::cabbage);queue(Kind::cabbage);queue(Kind::repeater);}
            queue(Kind::nut);
        }
        playFrames(150);
        check(g.sun==0 && g.displayedSun==0 && !g.spawned && !g.skyDrops && !g.confirmFood,"Overspent Last Stand resources");
        wide(j==0?L"stand1-build.png":j==1?L"stand2-build.png":L"stand3-build.png");
        p.button(Action::viewLineup);playFrames(80);check(g.viewPan==1,"Check lineup");
        if(!j)wide(L"stand1-look.png");
        p.key(VK_RETURN);check(g.planning,"Launched while viewing zombies");
        p.key('V');playFrames(70);check(!g.inspecting(),"Back to defense");
        if(j==1)p.key(VK_RETURN);else p.button(Action::startStand);
        {Game audible=g;audible.profile.music=true;check(!g.planning && g.openingPhase()==0 && Sound::score(audible).id==sfxMinigameEgyptA[0],"Stand combat music");}
        bool captured=false;
        for(int i=0;i<42000 && g.scene==Scene::lawn;++i){
            g.tick(1./60);
            if(i%12 || g.openingPhase()!=3)continue;
            if(!captured && g.wave>=3 && g.zombies.size()>3){
                wide(j==0?L"stand1-fight.png":j==1?L"stand2-fight.png":L"stand3-fight.png");captured=true;
            }
            auto threat=std::min_element(g.zombies.begin(),g.zombies.end(),[](auto& a,auto& b){return a.x<b.x;});
            if(threat==g.zombies.end())continue;
            if(g.food && (threat->x<510 || g.wave+1==g.level().waves && g.zombies.size()>5)){
                int t=threat->row*9;
                if(g.validTile(t,Kind::food)){p.plant(Kind::food,t,true);continue;}
            }
            if(g.activePower==0){p.handlePowers();continue;}
            if(g.profile.coins>=gameData::powerRule[0].price && threat->x<390){
                auto r=v.powerBox(0);p.click(r.X+38,r.Y+38);p.click(r.X+38,r.Y+38);p.handlePowers();
            }
        }
        if(!g.starEarned() || g.scene!=Scene::pickup)std::cerr<<"Stand "<<j<<" stopped at wave "<<g.wave+1<<" coins "<<g.profile.coins<<" food "<<g.food<<"\n";
        check(g.starEarned() && g.scene==Scene::pickup && !g.skyDrops && g.wave+1==(j?10:7),"Last Stand incomplete");
        g.tick(Game::pickupDelay+.15);p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
        check(g.profile.starCount()==14+j && View(temp).game.profile.sideWon(25+j),"Lost Last Stand star");
        p.button(Action::next);
        if(j==2)for(int line=0;line<2;++line){
            playFrames(120);check(g.scene==Scene::story && (g.egyptLine().speaker==2)==(line==0),"Last Stand outro");
            if(line==1)wide(L"stand3-outro.png");p.button(Action::advance);
        }
        playFrames(150);check(g.scene==Scene::map,"Last Stand map");
    }
    wide(L"stand-map.png");
    auto replayNode=[&](int day){
        auto n=v.region().nodes[v.dayNode(day)];v.atlas.panX=float(n.x);v.atlas.panY=float(n.y);v.limitCamera();p.syncLayout();
        visit(day);p.key(VK_RETURN);
        check(g.scene==Scene::chooser && g.replayStar() && g.stage==day+3,"Replay selection");selectTestPlants(g);
    };
    replayNode(2);
    wide(L"hold-choose.png");p.button(Action::plantNow);
    while(g.openingPhase()<3)g.tick(1./60);
    playFrames(60*22);wide(L"hold-timer.png");
    playFrames(60*9);
    check(g.goalReached(Game::Goal::hold),"Day 2 first star holdout");
    for(int i=0;i<32000 && g.scene==Scene::lawn;++i){
        if(i%12==0){
            if(g.activePower>=0)p.handlePowers();else{
                auto close=std::any_of(g.zombies.begin(),g.zombies.end(),[](auto& z){return z.x<455 && z.hp>0;});
                if(close && g.profile.coins>=gameData::powerRule[0].price){p.key('7');p.key('7');p.handlePowers();}
                else p.defendEgypt();
            }
        }
        g.tick(1./60);
        if(i==2560)wide(L"hold-pass.png");
    }
    check(g.scene==Scene::pickup && !g.failedStar(),"Day 2 holdout replay");
    g.tick(Game::pickupDelay+.1);p.button(Action::takePrize);g.tick(Game::revealDuration+.05);v.sync();
    check(g.scene==Scene::reward && View(temp).game.profile.dayStars(2)==1,"Day 2 first star save");
    wide(L"hold-reward.png");p.button(Action::next);playFrames(123);
    replayNode(2);wide(L"flower-choose.png");p.button(Action::plantNow);
    playFrames(325);
    g.zombies.push_back({2,0,g.flowerLine()+47,200,0});g.spawnTimer=120;
    playFrames(49);wide(L"flower-danger.png");
    g.zombies.back().x=g.flowerLine()-5;playFrames(21);wide(L"flower-trampled.png");
    check(g.goalFailed(Game::Goal::flowers),"Missing flower failure");
    g.scene=Scene::pickup;g.revealAge=0;g.tick(Game::revealDuration+.01);v.sync();wide(L"flower-miss.png");
    check(View(temp).game.profile.dayStars(2)==1,"Failed goal gave star");
    p.button(Action::next);playFrames(110);
    replayNode(4);p.button(Action::plantNow);playFrames(388);wide(L"mold-lawn.png");
    check(!g.validTile(0,Kind::pea) && g.validTile(2,Kind::pea),"Mold tiles");
    g.enterMap();v.openAtlas(Scene::title);playFrames(80);
    wide(L"star-map.png");
    int earned=g.profile.starCount(),coinsAtGate=g.profile.coins;
    check(earned==17 && g.profile.canCross(),"Missing Egyptian stars before crossing");
    clickStarGate();wide(L"stargate-buy.png");p.syncLayout();
    check(g.scene==Scene::worldPreview && v.purchasePanel(),"Missing star purchase");
    p.pointer(WM_LBUTTONDOWN,487,591);p.pointer(WM_LBUTTONUP,389,423);
    check(!g.profile.pirateUnlocked && g.profile.balance()==earned,"Cancelled purchase spent stars");
    p.click(487,591);
    check(g.scene==Scene::map && g.profile.pirateUnlocked && g.profile.balance()==earned-3 && g.profile.coins==coinsAtGate,
          "Missing star debit or changed coins");
    auto journey=View(temp).game.profile;
    check(journey.pirateUnlocked && !journey.canCross() && journey.balance()==14 && journey.starCount()==earned,"Gate save did not persist");
    playFrames(103);wide(L"stargate-opening.png");clickStarGate();
    check(!v.atlas.world,"Crossed before animation finished");
    playFrames(159);wide(L"stargate-open.png");clickStarGate();
    check(v.atlas.world==1 && !v.atlas.overview && g.scene==Scene::map,"Gate did not enter Pirate Seas");
    playFrames(104);wide(L"pirate-arrival.png");playFrames(140);wide(L"pirate-gate.png");
    clickStarGate();check(v.atlas.world==0 && g.scene==Scene::map && g.profile.balance()==14,"Second charge or bad return trip");
    v.worldAction(View::mapNav);wide(L"worlds-unlocked.png");v.worldAction(View::tabBase+1);
    check(v.atlas.world==1 && g.scene==Scene::map,"Unlocked island returned to purchase screen");
    v.worldAction(View::tabBase);playFrames(80);
    std::cout<<"Verified Egyptian gate purchase, cancellation, travel, return and saved balance.\n";
    std::cout<<"Verified Sun Bonus, Last Stand I-III, shovel refunds, previews, 27 waves and 13 saved stars.\n";
    v.atlas.panX=float(v.region().nodes[v.dayNode(1)].x);v.limitCamera();p.syncLayout();
    visit(1);p.key(VK_RETURN);check(g.scene==Scene::chooser,"Egypt replay failed");
    p.key(VK_ESCAPE);check(g.scene==Scene::map,"Chooser did not return to map");
    std::cout<<"Verified first map dialogue, drag, zoom, all world previews, locks and Egypt replay.\n";
    if(!captures.empty()){
        g.profile.coins=0;
        g.start(0);g.time=12;g.select(Kind::pea);g.place(18);
        for(int i=0;i<377;++i)g.tick(1./60);
        check(g.suns.size()==1,"Missing Day 1 sun");
        frame(v,captures/L"falling-sun.png",1280,720);
        auto s=g.suns.front();
        check(!v.collectAt(s.x+Game::sunRadius+1,s.y) && v.collectAt(s.x+Game::sunRadius-1,s.y),"Wrong sun hit radius");
        check(g.collected.front().phase==s.age && g.sun==50,"Sun lost phase or pickup value");
        g.tick(g.collected.front().duration*.56);frame(v,captures/L"bank-flight.png",1280,720);
        g.tick(.8);check(g.collected.empty() && g.displayedSun==50,"Sun failed to reach bank");
        g.start(0);g.time=16;g.lesson=Lesson::secondPea;g.plants[18]={Kind::pea,300};
        g.select(Kind::pea);g.place(19);g.dropTimer=40;
        for(int i=0;i<420;++i){
            g.tick(1./60);
            if(i==393)frame(v,captures/L"before-impact.png",1280,720);
            if(!g.impacts.empty()){frame(v,captures/L"first-impact.png",1280,720);break;}
        }
        g.start(1);g.time=26;g.defend(10);
        for(int t:{9,18,27})g.plants[t]={Kind::flower,300,8,0,7};
        g.plants[18].motion=flowerSunDuration-flowerSunRelease+.01;
        g.updatePlants(.02);g.produceSun(.5);
        frame(v,captures/L"sunflower-sun.png",1280,720);
        g.start(2);g.time=30;g.defend(10);g.plants[24]={Kind::nut,4000,0,0,10};
        g.zombies.push_back({2,1,Game::cx(24)+36,zombieHealth+coneHealth*.3,1.38,true});
        g.updateCombat(.03);frame(v,captures/L"bite.png",960,540);
        g.start(3);g.time=-2.;frame(v,captures/L"sidewalk-wide.png",960,540);
        g.time=20;g.selected=Kind::flower;v.keyboard=true;v.cursorTile=20;
        frame(v,captures/L"drag.png",960,540);
    }
    Sound audio;audio.init(wnd);
    if(audio.hasDevice()){
        Game fixture;fixture.profile.cleared=4;fixture.profile.mapUnlocked=true;
        fixture.start(5);fixture.time=40;fixture.updateWaves(18);audio.sync(fixture);
        check(audio.warningPlaying(),"First warning did not reach DirectSound");
        fixture.paused=true;audio.sync(fixture);check(!audio.warningPlaying(),"Warning continued during pause");
        fixture.paused=false;audio.sync(fixture);check(audio.warningPlaying(),"Warning failed to resume");
        fixture.start(5);audio.sync(fixture);check(!audio.warningPlaying(),"Warning leaked across restart");
    }
    if(audio.verifyResources())std::cout<<"DirectSound loaded all "<<std::size(audioResources)+std::size(worldAudio)+std::size(egyptAudio)+std::size(deckVoices)-1+std::size(deckSwing)+11+std::size(gullCalls)+std::size(gullWings)+std::size(gullDeath)+std::size(snapBreath)+std::size(snapRoar)+std::size(spikeLoop)+std::size(spikeWhirl)+std::size(crewSoundIds)+2<<" PCM clips.\n";
    else std::cout<<"Audio device unavailable in this test session.\n";
    DestroyWindow(wnd);std::filesystem::remove(temp);
    auto roster=temp;roster+=L".players";std::filesystem::remove(roster);isolatedMechanics();verifyCompositor();verifyVoiceRouting();
}
static void populateBusyLawn(View& v) {
    auto& g=v.game;
    g.profile.cleared=4;g.start(3);g.lesson=Lesson::defend;
    for(int row=0;row<5;++row){
        for(int col=0;col<5;++col) {
            auto k=Kind((col+row)%4);
            g.plants[row*9+col]={k,double(seeds[int(k)].hp),0,0,24};
        }
        for(int i=0;i<3;++i)g.zombies.push_back({row,i,760.+95*i,1200.,row*.23+i*.44});
        for(int i=0;i<3;++i)g.peas.push_back({row,530.+91*i});
        g.suns.push_back({336.+120*row,380.,400.,1.});
    }
    g.time=20;
}
static void populateDesertBattle(View& v){
    auto& g=v.game;
    g.profile.cleared=4;g.profile.mapUnlocked=true;g.profile.egyptCleared=3;g.start(6);
    g.time=20;g.spawnTimer=10;g.food=3;
    for(int row=0;row<5;++row){
        int base=row*9;
        for(int col=0;col<5;++col){
            auto k=std::array{Kind::flower,Kind::cabbage,Kind::pea,Kind::pea,Kind::nut}[col];
            g.plants[base+col]={k,double(Game::seed(int(k)).hp),.7,0,24};
        }
        for(int i=0;i<4;++i){
            Zombie z{row,i%3,730.+78*i,1200.,row*.23+i*.44};
            z.egypt=true;z.carrier=i==2;z.id=1+int(g.zombies.size());
            g.zombies.push_back(z);
        }
        g.suns.push_back({336.+120*row,380.,400.,1.});
    }
    for(int t:{1,20,40})g.feed(t);
}
static void mapTiming(){
    const auto path=std::filesystem::temp_directory_path()/(L"pvz2-map-"+std::to_wstring(GetCurrentProcessId())+L".dat");
    std::vector<std::vector<uint32_t>> frames;
    for(int mode=0;mode<2;++mode){
        View v(path);auto& g=v.game;g.goHome();
        g.profile.mapUnlocked=true;g.profile.egyptCleared=10;
        std::cout<<(mode?"Prepared":"Cold")<<" 1080p map and Almanac in ms\n";
        auto now=Clock::now();
        auto report=[&](const char* action){
            std::cout<<action<<" "<<std::chrono::duration<double,std::milli>(Clock::now()-now).count()<<"\n";
        };
        if(mode){
            v.compose(1920,1080);
            check(v.preparingAtlas.valid(),"map preload skipped");
            v.preparingAtlas.wait();report("title with parallel preload");
        }
        int step=0;
        auto draw=[&](const char* name,int w=1920,int h=1080){
            now=Clock::now();v.compose(w,h);report(name);
            auto data=static_cast<uint32_t*>(v.framebuffer.bits);
            if(!mode)frames.emplace_back(data,data+w*h);
            else check(std::equal(frames[step].begin(),frames[step].end(),data),"map preload changed rendered pixels");
            ++step;
        };
        now=Clock::now();v.openAtlas(Scene::title);report("click to map");
        draw("map");
        v.changeZoom(true);check(v.atlas.overview,"map zoom disabled");draw("overview");
        v.changeZoom(false);draw("closeup");
        for(int i=0;i<14;++i)v.compose(1920,1080);
        v.bookAction(View::bookOpen);check(v.book.visible,"Almanac not available");draw("plants");
        v.bookAction(View::bookTab+1);v.bookAction(View::bookEntry+9);draw("zombies");
        draw("zombies steady");v.bookAction(View::bookClose);
        draw("resize 4:3",1024,768);v.changeZoom(true);draw("zoom 4:3",1024,768);
    }
    std::cout<<"All cold and prepared atlas frames match pixel for pixel.\n";
}

static void benchmark() {
    View v(std::filesystem::temp_directory_path()/L"pvz2-bench-unused.dat");
    populateBusyLawn(v);
    auto& g=v.game;
    HDC screen=GetDC(nullptr),dc=CreateCompatibleDC(screen);
    for(auto size:{SIZE{1024,768},SIZE{1920,1080}}) {
        auto target=CreateCompatibleBitmap(screen,size.cx,size.cy);
        check(target!=nullptr,"Benchmark surface allocation failed");
        auto old=SelectObject(dc,target);
        g.scene=Scene::title;paintFrame(v,dc,size.cx,size.cy);g.scene=Scene::lawn;GdiFlush();
        std::vector<double> samples;
        for(int i=0;i<68;++i){
            g.time=20+i/60.;
            for(auto& s:g.suns)s.age+=1./60;
            for(auto& z:g.zombies)z.phase+=1./60;
            auto begin=Clock::now();
            paintFrame(v,dc,size.cx,size.cy);GdiFlush();
            if(i>=8)samples.push_back(std::chrono::duration<double,std::milli>(Clock::now()-begin).count());
        }
        check(GetPixel(dc,size.cx/2,size.cy/2)!=GetPixel(dc,size.cx/2,size.cy/3),"Benchmark scene was blank");
        std::sort(samples.begin(),samples.end());
        std::cout<<size.cx<<"x"<<size.cy<<" busy lawn, 60 frames: median "<<samples[29]
                 <<" ms, p95 "<<samples[56]<<" ms, max "<<samples.back()<<" ms"<<std::endl;
        if(size.cx==1920){
            samples.clear();g.scene=Scene::intro;
            for(int i=0;i<726;++i){
                g.movieTime=Game::battleStart+i/60.;
                auto begin=Clock::now();
                paintFrame(v,dc,size.cx,size.cy);GdiFlush();
                samples.push_back(std::chrono::duration<double,std::milli>(Clock::now()-begin).count());
            }
            std::sort(samples.begin(),samples.end());
            std::cout<<"1080p Egypt, 726 frames: median "<<samples[363]<<" ms, p95 "<<samples[689]<<" ms, max "<<samples.back()
                     <<" ms, over 16.67 ms "<<(samples.end()-std::upper_bound(samples.begin(),samples.end(),16.67))<<std::endl;
            g.stage=0;g.scene=Scene::lawn;
            paintFrame(v,dc,size.cx,size.cy);GdiFlush();
            for(auto scene:{Scene::pickup,Scene::reward}){
                g.scene=scene;g.stage=0;g.rewardX=890;g.rewardY=480;
                samples.clear();
                for(int i=0;i<90;++i){
                    g.rewardAge=Game::pickupDelay+i/60.;g.revealAge=i<16?-1.:(i-16)/60.;
                    auto begin=Clock::now();paintFrame(v,dc,size.cx,size.cy);
                    samples.push_back(std::chrono::duration<double,std::milli>(Clock::now()-begin).count());
                }
                std::sort(samples.begin(),samples.end());
                std::cout<<(scene==Scene::pickup?"1080p reward pickup":"1080p reward card")
                         <<", p95 "<<samples[85]<<" ms, max "<<samples.back()<<" ms\n";
            }
            g.profile.mapUnlocked=true;v.openAtlas(Scene::title);
            for(int section=0;section<4;++section){
                if(section==1)v.worldAction(View::mapNav);
                if(section==2)v.showWorld(1);
                if(section==3)v.worldAction(View::inspect);
                paintFrame(v,dc,size.cx,size.cy);GdiFlush();samples.clear();
                for(int i=0;i<90;++i){
                    if(!section)v.atlas.panX+=9;
                    g.tick(1./60);
                    auto begin=Clock::now();paintFrame(v,dc,size.cx,size.cy);GdiFlush();
                    samples.push_back(std::chrono::duration<double,std::milli>(Clock::now()-begin).count());
                }
                std::sort(samples.begin(),samples.end());
                const char* names[]={"Egypt pan","world selection","world preview","Pirate overview"};
                std::cout<<"1080p "<<names[section]<<", p95 "<<samples[85]<<" ms, max "<<samples.back()<<" ms\n";
            }
            for(int scenario=0;scenario<3;++scenario){
                g.profile.cleared=4;g.start(3);
                if(scenario){
                    g.scene=Scene::story;g.time=45;g.lines=scenario==1?4:6;
                    // Arrive via the preceding line, as during regular gameplay.
                    for(int i=0;i<60;++i){g.tick(1./60);paintFrame(v,dc,size.cx,size.cy);}
                    g.nextLine();
                }
                samples.clear();
                for(int i=0;i<(scenario?160:450);++i){
                    g.tick(1./60);
                    auto begin=Clock::now();paintFrame(v,dc,size.cx,size.cy);GdiFlush();
                    samples.push_back(std::chrono::duration<double,std::milli>(Clock::now()-begin).count());
                }
                auto worst=std::max_element(samples.begin(),samples.end())-samples.begin();
                std::sort(samples.begin(),samples.end());
                std::cout<<(scenario==0?"1080p Day 4 intro":scenario==1?"1080p Penny entrance":"1080p dialogue")
                         <<", p95 "<<samples[samples.size()*95/100]<<" ms, max "<<samples.back()<<" ms at "<<worst
                         <<", above budget "<<std::count_if(samples.begin(),samples.end(),[](double t){return t>1000./60;})<<"\n";
            }
        }
        SelectObject(dc,old);DeleteObject(target);
    }
    DeleteDC(dc);ReleaseDC(nullptr,screen);
}

struct PaceSample {
    View& view;
    int phase=0,titlePaints=0,pausePaints=0;
    Clock::time_point start;
    std::vector<double> timestamps,dialogue,cinema,tunnel,egypt,mapPan,selector,preview,desert,powerBattle,tombBattle,pairs,pharaoh,twin,belt,fans,melons,stand,flowers,mold,guide,hall,challenge,pirates,flyers,gallery,finalSea,expertSea;
    int deckSample=0;
    int repeated=0;
    double lastMovie=-1;
    std::vector<double> costs;
    int lastState=-1;
    double stateStart=0;
    bool lessonComplete=false;
    void watchLesson(HWND hwnd){
        auto& g=view.game;
        double t=std::chrono::duration<double>(Clock::now()-start).count();
        if(t>90){DestroyWindow(hwnd);return;}
        int state=int(g.scene)*100+int(g.practice)*10+(g.scene==Scene::story?g.lines:g.preview());
        if(state!=lastState){
            lastState=state;stateStart=t;
            std::cout<<t<<"s state "<<state<<" "<<costs.size()<<" paints\n";
        }
        double age=t-stateStart;
        if(g.scene==Scene::story && age>1.8)g.nextLine();
        if(g.scene==Scene::chooser && age>3.5){selectTestPlants(g);g.beginDefense();}
        if(g.scene==Scene::lawn){
            if(g.practicing()){
                if(age>.7 && g.food && (g.practice==Game::Practice::aim || g.practice==Game::Practice::group || g.practice==Game::Practice::bucket))
                    g.feed(Game::demoTile);
                if(!g.leaves.empty() && g.leaves[0].age>1)g.pickLeaf(g.leaves[0].x,g.leaves[0].y);
            }else if(g.time>4){
                lessonComplete=true;KillTimer(hwnd,55);DestroyWindow(hwnd);
            }
        }
    }
};
static bool stressPair=false;
static LRESULT CALLBACK paceProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    auto& run=*static_cast<PaceSample*>(GetPropW(hwnd,L"paceSample"));
    if(run.phase==31 && msg==WM_TIMER && wp==55){
        run.watchLesson(hwnd);return 0;
    }
    if(run.phase==31 && msg==WM_PAINT && GetUpdateRect(hwnd,nullptr,FALSE)){
        run.timestamps.push_back(std::chrono::duration<double,std::milli>(Clock::now()-run.start).count());
    }
    if(msg==WM_TIMER && wp==55) {
        if(run.phase>=19 && !run.costs.empty()){
            auto& c=run.view.spriteCache;
            auto& stats=run.costs;
            auto slowest=std::max_element(stats.begin(),stats.end())-stats.begin();
            double first=stats.front();
            std::sort(stats.begin(),stats.end());double n=double(stats.size());
            std::cout<<"Phase "<<run.phase<<" paint median "<<stats[stats.size()/2]<<" p95 "<<stats[stats.size()*95/100]
                <<" first "<<first<<" max "<<stats.back()<<" at "<<slowest<<" over "<<(stats.end()-std::upper_bound(stats.begin(),stats.end(),1000./60.))<<" ms, synchronous decode "<<c.demandMs/n<<" ms, cache misses "<<c.demand/n<<" / "<<c.called/n<<" per frame\n";
            if(stressPair){
                for(auto [id,m]:c.missById)if(m.second>10)
                    std::cout<<"Clip "<<id<<" missed "<<m.first<<" times, "<<m.second<<" ms total\n";
                c.missById.clear();
            }
            stats.clear();
        }
        if(run.phase>=18){
            auto& c=run.view.spriteCache;c.demand=c.called=0;c.demandMs=0;
        }
        if(stressPair && run.phase==21)run.phase=29;
        if(run.phase==30 && run.deckSample<4){++run.deckSample;run.phase=29;}
        switch(++run.phase){
        case 1:SetTimer(hwnd,55,700,nullptr);break;
        case 2:
            populateBusyLawn(run.view);run.start=Clock::now();InvalidateRect(hwnd,nullptr,FALSE);
            SetTimer(hwnd,55,4500,nullptr);break;
        case 3:run.view.game.paused=true;InvalidateRect(hwnd,nullptr,FALSE);SetTimer(hwnd,55,250,nullptr);break;
        case 4:SetTimer(hwnd,55,700,nullptr);break;
        case 5:{
            auto& g=run.view.game;g.paused=false;g.scene=Scene::story;g.lines=4;g.storyTime=0;
            InvalidateRect(hwnd,nullptr,FALSE);SetTimer(hwnd,55,1000,nullptr);break;}
        case 6:run.view.game.nextLine();run.start=Clock::now();SetTimer(hwnd,55,3000,nullptr);break;
        case 7:run.view.game.nextLine();SetTimer(hwnd,55,2000,nullptr);break;
        case 8:run.view.game.nextLine();SetTimer(hwnd,55,2500,nullptr);break;
        case 9:{
            auto& g=run.view.game;g.scene=Scene::intro;g.movieTime=Game::battleStart-.15;
            run.start=Clock::now();SetTimer(hwnd,55,12200,nullptr);break;}
        case 10:{
            auto& g=run.view.game;g.scene=Scene::outro;g.movieTime=0;g.cues={Cue::tunnel};
            run.start=Clock::now();SetTimer(hwnd,55,3600,nullptr);break;}
        case 11:{
            auto& g=run.view.game;populateBusyLawn(run.view);g.stage=4;
            for(int i=0;i<int(g.zombies.size());++i){
                auto& z=g.zombies[i];z.egypt=true;z.ra=i%3==2;if(z.ra)z.armor=0;
            }
            run.start=Clock::now();SetTimer(hwnd,55,4500,nullptr);break;}
        case 12:
            run.view.game.profile.mapUnlocked=true;run.view.openAtlas(Scene::title);
            run.start=Clock::now();SetTimer(hwnd,55,3000,nullptr);break;
        case 13:
            run.view.worldAction(View::mapNav);
            run.start=Clock::now();SetTimer(hwnd,55,3000,nullptr);break;
        case 14:
            run.view.worldAction(View::tabBase+1);
            run.start=Clock::now();SetTimer(hwnd,55,3000,nullptr);break;
        case 15:
            populateDesertBattle(run.view);run.start=Clock::now();SetTimer(hwnd,55,5000,nullptr);break;
        case 16:{
            auto& g=run.view.game;
            g.profile.egyptCleared=4;g.start(8);g.wave=4;g.launchWave();
            for(auto& z:g.zombies)z.x-=275;
            g.startPower(2);g.powerDown(765,Game::cy(18));
            run.start=Clock::now();SetTimer(hwnd,55,4500,nullptr);break;}
        case 17:{
            auto& g=run.view.game;
            g.profile.egyptCleared=6;g.start(10);g.time=20;g.wave=19;g.launchWave();
            for(auto& z:g.zombies)z.x-=295;
            for(int i=0;i<45;++i)if(i%9<4 && !g.graves[i]){
                auto k=std::array{Kind::flower,Kind::cabbage,Kind::pea,Kind::nut}[i%9];
                g.plants[i]={k,double(Game::seed(int(k)).hp),.7,0,24};
            }
            g.food=1;g.feed(1);
            run.start=Clock::now();SetTimer(hwnd,55,5200,nullptr);break;}
        case 18:{
            auto& g=run.view.game;g.profile.egyptCleared=8;g.start(11);g.time=20;
            for(int i=0;i<4;++i)g.dealWave();
            for(auto& c:g.cards)c.rise=2;
            for(auto& c:g.cards)if(c.symbol==g.cards[0].symbol && !g.secondCard)g.flipCard(c.x,Game::cardY(c.row));
            run.start=Clock::now();SetTimer(hwnd,55,5000,nullptr);break;}
        case 19:case 20:{
            auto& g=run.view.game;
            g.random.seed(31973);
            bool twin=run.phase==20;
            g.profile.egyptCleared=9;g.start(twin?13:12);g.time=100;g.wave=19;g.launchWave();
            for(auto& z:g.zombies)z.x-=330;
            for(int t=0;t<45;++t)if(t%9<4 && !g.graves[t]){
                auto k=std::array{twin?Kind::repeater:Kind::pea,Kind::flower,Kind::cabbage,Kind::bonk}[t%9];
                g.plants[t]={k,300,.2,0,24};
            }
            g.food=1;g.feed(twin?18:21);
            run.start=Clock::now();SetTimer(hwnd,55,6200,nullptr);break;}
        case 21:{
            auto& g=run.view.game;g.profile.egyptCleared=10;g.start(14);g.time=100;g.wave=23;g.launchWave();g.fast=true;
            for(auto& z:g.zombies)z.x-=300;
            for(int t=0;t<45;++t)if(t%9<4 && !g.graves[t]){
                auto k=std::array{Kind::bloomerang,Kind::repeater,Kind::cabbage,Kind::bonk}[t%9];
                g.plants[t]={k,300,.2,0,24};
            }
            for(int n=0;n<9;++n){g.beltWait=0;g.updateBelt(12);}
            g.food=1;g.feed(18);
            run.start=Clock::now();SetTimer(hwnd,55,6500,nullptr);break;}
        case 22:case 23:{
            auto& g=run.view.game;
            bool three=run.phase==22;
            g.profile.gateMask=7;g.profile.prizes=7;g.profile.sideStars=127;
            g.random.seed(777);g.start(three?20:21);g.time=100;g.wave=g.level().waves-1;g.launchWave();
            for(auto& z:g.zombies)z.x-=296;
            for(int t=0;t<45;++t)if(t%9<4 && !g.graves[t]){
                auto k=three?std::array{Kind::three,Kind::twinSun,Kind::repeater,Kind::bonk}[t%9]:
                    std::array{Kind::melon,Kind::twinSun,Kind::kernel,Kind::cabbage}[t%9];
                g.plants[t]={k,300,.2,0,24};
            }
            g.food=3;g.feed(18);g.feed(three?9:20);g.feed(19);
            run.start=Clock::now();SetTimer(hwnd,55,6400,nullptr);break;}
        case 24:{
            auto& g=run.view.game;
            g.profile.gateMask=g.profile.prizes=31;g.profile.sideStars=8191;
            g.random.seed(441);g.start(25);g.time=100;g.planning=false;
            g.sun=0;g.displayedSun=0;g.wave=g.level().waves-1;g.launchWave();
            for(auto& z:g.zombies)z.x-=333;
            for(int i=0;i<5;++i){
                int t=i*9;
                g.plants[t]=g.plants[t+1]={Kind::bloomerang,300,.2,0,24};
                t+=2;while(g.graves[t])++t;g.plants[t]={Kind::nut,4000,0,0,24};
            }
            g.feed(18);g.feed(27);
            run.start=Clock::now();SetTimer(hwnd,55,6000,nullptr);break;}
        case 25:case 26:{
            auto& g=run.view.game;g.profile.egyptCleared=11;g.profile.dayStarBits=1u<<3;
            bool flowers=run.phase==25;
            g.random.seed(1523);g.start(flowers?5:7);g.time=100;g.wave=g.level().waves-1;g.launchWave();
            for(auto& z:g.zombies)z.x-=333;
            for(int t=0;t<45;++t)if(t%9>=2 && t%9<=4 && !g.graves[t]){
                auto k=std::array{Kind::twinSun,Kind::cabbage,Kind::repeater}[t%9-2];
                g.plants[t]={k,300,.2,0,24};g.countPlant(0);
            }
            if(flowers)g.zombies.push_back({2,0,g.flowerLine()+45,200,0});
            g.food=1;g.feed(21);
            run.start=Clock::now();SetTimer(hwnd,55,6000,nullptr);break;}
        case 27:
            run.view.game.profile.mapUnlocked=true;run.view.openAtlas(Scene::title);
            run.view.bookAction(View::bookOpen);run.view.bookAction(View::bookTab+1);run.view.bookAction(View::bookEntry+9);
            check(run.view.book.visible,"Almanac pacing setup");
            run.start=Clock::now();SetTimer(hwnd,55,4000,nullptr);break;
        case 28:{
            auto& g=run.view.game;
            g.profile.egyptCleared=11;g.profile.run.reset();g.profile.run.seen=63;
            g.profile.run.deck=2047;g.profile.run.state=PyramidRun::ready;g.profile.run.round=12;
            g.profile.run.seed=1777;g.openPyramid();
            run.start=Clock::now();SetTimer(hwnd,55,3800,nullptr);break;}
        case 29:{
            auto& g=run.view.game;g.start(Game::pyramidStage);g.time=100;g.wave=g.level().waves-1;g.launchWave();
            for(auto& z:g.zombies)z.x-=320;
            for(int t=0;t<45;++t)if(t%9<4 && !g.graves[t]){
                auto k=std::array{Kind::repeater,Kind::flower,Kind::cabbage,Kind::bonk}[t%9];
                g.plants[t]={k,300,.2,0,24};
            }
            g.food=2;g.feed(18);g.feed(20);
            run.start=Clock::now();SetTimer(hwnd,55,7000,nullptr);break;}
        case 30:{
            auto& g=run.view.game;g.profile.pirateUnlocked=true;
            g.profile.pirateCleared=9;
            if(run.deckSample==4)g.profile.cannonBest={30000,40000,0};
            g.start(Game::pirateStage+std::array{1,2,4,9,12}[run.deckSample]);g.time=160;g.wave=g.level().waves-1;g.launchWave();
            for(auto& z:g.zombies)if(!z.swash && z.path<0 && z.crew!=Zombie::turret)z.x-=195;
            if(g.shootingGallery())g.shotsFired=1;
            else for(int t=0;t<45;++t)if(t%9<4){
                auto k=std::array{Kind::flower,Kind::kernel,Kind::repeater,run.deckSample?Kind::snap:Kind::cabbage}[t%9];
                g.plants[t]={k,300,.2,0,24};
            }
            run.start=Clock::now();SetTimer(hwnd,55,7600,nullptr);break;}
        case 31:run.phase=32;KillTimer(hwnd,55);DestroyWindow(hwnd);break;
        }
        return 0;
    }
    if(msg==WM_PAINT && GetUpdateRect(hwnd,nullptr,FALSE)){
        if(run.phase==1)++run.titlePaints;
        if(run.phase==4)++run.pausePaints;
        if(run.phase==10 && run.view.game.scene==Scene::outro)
            run.tunnel.push_back(std::chrono::duration<double,std::milli>(Clock::now()-run.start).count());
        if(run.phase>=12 && run.phase<=14){
            double t=std::chrono::duration<double,std::milli>(Clock::now()-run.start).count();
            if(run.phase==12)run.view.atlas.panX+=8;
            if(t>=500)(run.phase==12?run.mapPan:run.phase==13?run.selector:run.preview).push_back(t);
        }
        if(run.phase>=19 && run.phase<=30){
            double t=std::chrono::duration<double,std::milli>(Clock::now()-run.start).count();
            if(t>=500)(run.phase==19?run.pharaoh:run.phase==20?run.twin:run.phase==21?run.belt:run.phase==22?run.fans:run.phase==23?run.melons:run.phase==24?run.stand:run.phase==25?run.flowers:run.phase==26?run.mold:run.phase==27?run.guide:run.phase==28?run.hall:run.phase==29?run.challenge:run.deckSample==4?run.expertSea:run.deckSample==3?run.finalSea:run.deckSample==2?run.gallery:run.deckSample?run.pirates:run.flyers).push_back(t);
        }
        if(run.phase==17 || run.phase==18){
            double t=std::chrono::duration<double,std::milli>(Clock::now()-run.start).count();
            if(t>=500)(run.phase==17?run.tombBattle:run.pairs).push_back(t);
        }
        if(run.phase==16){
            double t=std::chrono::duration<double,std::milli>(Clock::now()-run.start).count();
            if(t>=500)run.powerBattle.push_back(t);
        }
        if(run.phase==15){
            double t=std::chrono::duration<double,std::milli>(Clock::now()-run.start).count();
            if(t>=500)run.desert.push_back(t);
        }
        if(run.phase==11){
            double t=std::chrono::duration<double,std::milli>(Clock::now()-run.start).count();
            if(t>=500)run.egypt.push_back(t);
        }
        if(run.phase==2){
            double t=std::chrono::duration<double,std::milli>(Clock::now()-run.start).count();
            if(t>=500)run.timestamps.push_back(t);
        }
        if(run.phase>=6 && run.phase<=8)
            run.dialogue.push_back(std::chrono::duration<double,std::milli>(Clock::now()-run.start).count());
        if(run.phase==9 && run.view.game.movieTime>=Game::battleStart){
            run.cinema.push_back(std::chrono::duration<double,std::milli>(Clock::now()-run.start).count());
            if(run.view.game.movieTime==run.lastMovie)++run.repeated;
            run.lastMovie=run.view.game.movieTime;
        }
    }
    if(msg==WM_PAINT && run.phase>=19){
        auto begin=Clock::now();auto rc=windowProc(hwnd,msg,wp,lp);
        run.costs.push_back(std::chrono::duration<double,std::milli>(Clock::now()-begin).count());
        return rc;
    }
    return windowProc(hwnd,msg,wp,lp);
}
// Separate simulation, mixer startup and drawing costs at the cold
// loading-to-dialogue cut. No real profile or visible window is required.
static void entryTiming(){
    View v(std::filesystem::path{});
    HWND w=createWindow(GetModuleHandleW(nullptr),v);check(w!=nullptr,"Entry timing window");
    auto& g=v.game;
    g.profile.mapUnlocked=true;g.profile.cleared=4;
    v.sound.init(w);g.loadDay(5);
    auto start=Clock::now();
    auto elapsed=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
    double worst=0;
    for(int i=0;i<300;i++){
        std::this_thread::sleep_until(start+std::chrono::microseconds(i*1000000LL/60));
        auto begin=Clock::now();
        if(i==245)g.nextLine();
        auto previous=g.scene;
        g.tick(1./60);
        auto ticked=Clock::now();
        v.sound.sync(g);
        auto synced=Clock::now();
        v.spriteCache.beginFrame(true);v.compose(1920,1080);v.spriteCache.endFrame();GdiFlush();
        auto end=Clock::now();
        if(i>0)worst=std::max(worst,elapsed(begin,end));
        if(previous!=g.scene || elapsed(begin,end)>10 || i==245)
            std::cout<<"Frame "<<i<<" simulation "<<elapsed(begin,ticked)<<" ms, audio "<<elapsed(ticked,synced)
                     <<" ms, drawing "<<elapsed(synced,end)<<" ms, scene "<<int(g.scene)<<"\n";
    }
    check(g.scene==Scene::story && g.lines==1,"Entry timing missed Dave and Penny");
    std::cout<<"Slowest frame after first paint "<<worst<<" ms\n";
    DestroyWindow(w);
}
static void pacingBenchmark(bool late=false,bool lesson=false){
    auto path=std::filesystem::temp_directory_path()/(L"pvz2-pacing-"+std::to_wstring(GetCurrentProcessId())+L".dat");
    View v(path);v.game.goHome();PaceSample run{v};
    HWND w=createWindow(GetModuleHandleW(nullptr),v);check(w!=nullptr,"Pacing window creation failed");
    v.sound.init(w);
    std::cout<<(v.sound.hasDevice()?"Live DirectSound mixer active (muted).\n":"No DirectSound device.\n");
    SetPropW(w,L"paceSample",&run);SetWindowLongPtrW(w,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(paceProc));
    SetWindowLongPtrW(w,GWL_EXSTYLE,GetWindowLongPtrW(w,GWL_EXSTYLE)|WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE);
    SetLayeredWindowAttributes(w,0,0,LWA_ALPHA);
    RECT size{0,0,1920,1080};AdjustWindowRectEx(&size,WS_OVERLAPPEDWINDOW,FALSE,GetWindowLongW(w,GWL_EXSTYLE));
    SetWindowPos(w,nullptr,0,0,size.right-size.left,size.bottom-size.top,SWP_NOZORDER|SWP_NOACTIVATE);
    if(late){run.phase=stressPair?20:18;v.game.profile.mapUnlocked=true;v.spriteCache.recordMisses=stressPair;}
    if(lesson){
        run.phase=31;v.game.profile.mapUnlocked=true;v.game.profile.cleared=4;
        v.game.loadDay(5);run.start=Clock::now();
    }
    ShowWindow(w,SW_SHOWNOACTIVATE);SetTimer(w,55,lesson?80:350,nullptr);
    runGame(w,v);
    std::filesystem::remove(path);
    if(lesson){
        check(run.lessonComplete && run.timestamps.size()>900,"Day 2 did not reach the lawn in real time");
        auto& t=run.timestamps;auto& p=run.costs;
        std::vector<double> intervals;
        for(size_t i=1;i<t.size();++i){
            double gap=t[i]-t[i-1];intervals.push_back(gap);
            if((gap>24 || p[i-1]>16.67) && (i<2 || p[i-2]<16.67 || gap>30))std::cout<<"Frame "<<i-1<<", t="<<t[i-1]<<", gap "<<gap<<", paint "<<p[i-1]<<" ms\n";
        }
        std::sort(intervals.begin(),intervals.end());std::sort(p.begin(),p.end());
        std::cout<<"Live Day 2 at 1080p, "<<intervals.size()*1000./(t.back()-t.front())<<" fps, "<<intervals.size()+1
                 <<" frames, p95 gap "<<intervals[intervals.size()*95/100]<<", max gap "<<intervals.back()
                 <<", p95 paint "<<p[p.size()*95/100]<<", max "<<p.back()<<" ms\n";
        return;
    }
    if(!late){
    check(run.timestamps.size()>40,"Paced window did not produce animation frames");
    std::vector<double> intervals;
    for(size_t i=1;i<run.timestamps.size();++i)intervals.push_back(run.timestamps[i]-run.timestamps[i-1]);
    double hz=1000.*intervals.size()/(run.timestamps.back()-run.timestamps.front());
    std::sort(intervals.begin(),intervals.end());
    std::cout<<"1080p live window: "<<hz<<" paints/s, p95 interval "
             <<intervals[size_t(std::ceil(.95*intervals.size()))-1]<<" ms; idle title paints "
             <<run.titlePaints<<", idle paused paints "<<run.pausePaints<<" (700 ms each).\n";
    check(run.titlePaints<3 && run.pausePaints<3,"Idle window repeatedly redrew");
    check(run.dialogue.size()>150,"No dialogue pacing data");
    check(run.cinema.size()>150,"No intro pacing data");
    }
    for(auto [name,sample]:std::initializer_list<std::pair<const char*,const std::vector<double>*>>{
          {"time tunnel",&run.tunnel},{"Egypt lawn",&run.egypt},{"map pan",&run.mapPan},
          {"worlds",&run.selector},{"preview",&run.preview},{"Day 3 Plant Food battle",&run.desert},{"Day 5 Power Zap and sandstorm",&run.powerBattle},
          {"Day 7 final wave",&run.tombBattle},{"Day 8 Mummy Memory",&run.pairs},
          {"Day 9 final wave",&run.pharaoh},{"Day 10 Repeater barrage",&run.twin},{"Day 11 belt and Bloomerang at 1.5x",&run.belt},
          {"Two Threepeater fans",&run.fans},{"Butter storm and Melon-pult volley",&run.melons},{"Last Stand final wave, Bloomerang pair",&run.stand},
          {"Day 2 flower challenge",&run.flowers},{"Day 4 mold challenge",&run.mold},{"Almanac and animated map",&run.guide},
          {"Pyramid full collection",&run.hall},{"Pyramid 12 final wave",&run.challenge},{"Pirate Seas Day 2 final wave",&run.flyers},{"Pirate Seas Day 3 final wave",&run.pirates},{"Pirate Seas Day 5 final wave",&run.gallery},{"Pirate Seas Day 10 final wave",&run.finalSea},{"Cannons Away III final wave",&run.expertSea}}){
        if(stressPair && sample!=&run.belt && sample!=&run.pirates && sample!=&run.flyers && sample!=&run.gallery && sample!=&run.finalSea && sample!=&run.expertSea)continue;
        if(late && sample!=&run.pharaoh && sample!=&run.twin && sample!=&run.belt && sample!=&run.fans && sample!=&run.melons && sample!=&run.stand && sample!=&run.flowers && sample!=&run.mold && sample!=&run.guide && sample!=&run.hall && sample!=&run.challenge && sample!=&run.pirates && sample!=&run.flyers && sample!=&run.gallery && sample!=&run.finalSea && sample!=&run.expertSea)continue;
        check(sample->size()>40,"Insufficient samples for window pacing");
        std::vector<double> delays;
        for(size_t i=1;i<sample->size();++i)delays.push_back((*sample)[i]-(*sample)[i-1]);
        std::sort(delays.begin(),delays.end());
        std::cout<<"1080p live "<<name<<": "
                 <<1000.*delays.size()/(sample->back()-sample->front())<<" paints/s, p95 interval "
                 <<delays[delays.size()*95/100]<<" ms, max "<<delays.back()<<" ms\n";
    }
    if(late)return;
    std::vector<double> intervals,times;
    for(size_t i=1;i<run.cinema.size();++i)times.push_back(run.cinema[i]-run.cinema[i-1]);
    std::sort(times.begin(),times.end());
    std::cout<<"1080p live Egypt: "<<1000.*times.size()/(run.cinema.back()-run.cinema.front())
             <<" paints/s, p95 interval "<<times[times.size()*95/100]<<" ms, max "<<times.back()
             <<" ms, repeated ticks "<<run.repeated<<" of "<<run.cinema.size()<<"\n";
    intervals.clear();
    for(size_t i=1;i<run.dialogue.size();++i)intervals.push_back(run.dialogue[i]-run.dialogue[i-1]);
    std::sort(intervals.begin(),intervals.end());
    std::cout<<"1080p live dialogue: "<<1000.*intervals.size()/(run.dialogue.back()-run.dialogue.front())
             <<" paints/s, p95 interval "<<intervals[intervals.size()*95/100]<<" ms, max "<<intervals.back()<<" ms\n";
}

#include "pyramid_test.h"
#include "pirate_test.h"

int wmain(int argc,wchar_t** argv) {
    SetProcessDPIAware();
    GdiplusStartupInput input;ULONG_PTR token{};
    if(GdiplusStartup(&token,&input,nullptr)!=Ok)return 1;
    int code=0;
    try{
        if(argc==2 && std::wstring_view(argv[1])==L"--benchmark")benchmark();
        else if(argc==2 && std::wstring_view(argv[1])==L"--map-timing")mapTiming();
        else if(argc==2 && std::wstring_view(argv[1])==L"--pyramid")verifyPyramid();
        else if(argc==2 && std::wstring_view(argv[1])==L"--pyramid-ui")pyramidInterface();
        else if(argc==2 && std::wstring_view(argv[1])==L"--mowers")verifyMowers("work");
        else if(argc==2 && std::wstring_view(argv[1])==L"--ra")verifyRa();
        else if(argc==2 && std::wstring_view(argv[1])==L"--cabbage")verifyDesert();
        else if(argc==2 && std::wstring_view(argv[1])==L"--street")verifyStreet();
        else if(argc==2 && std::wstring_view(argv[1])==L"--powers")verifyPowers();
        else if(argc==2 && std::wstring_view(argv[1])==L"--mines")verifyMineFlight();
        else if(argc==2 && std::wstring_view(argv[1])==L"--pirate")verifyPirate();
        else if(argc==2 && std::wstring_view(argv[1])==L"--injuries")injuryFrames();
        else if(argc==2 && std::wstring_view(argv[1])==L"--jaws")verifyJaws();
        else if(argc==2 && std::wstring_view(argv[1])==L"--nut")verifyWallnut();
        else if(argc==2 && std::wstring_view(argv[1])==L"--leaves")verifyLeafMotion();
        else if(argc==2 && std::wstring_view(argv[1])==L"--music")verifyTransport();
        else if(argc==2 && std::wstring_view(argv[1])==L"--voices")verifyVoiceRouting();
        else if(argc==2 && std::wstring_view(argv[1])==L"--scale")lawnFrames(L"work");
        else if(argc==2 && std::wstring_view(argv[1])==L"--pults")pultPreview();
        else if(argc==2 && std::wstring_view(argv[1])==L"--warnings")verifyEgyptReturn();
        else if(argc==2 && std::wstring_view(argv[1])==L"--goals")verifyGoals();
        else if(argc==2 && std::wstring_view(argv[1])==L"--memory")verifyMemory();
        else if(argc==2 && std::wstring_view(argv[1])==L"--orchard")verifyOrchard();
        else if(argc==2 && std::wstring_view(argv[1])==L"--replays")replayTest();
        else if(argc==2 && std::wstring_view(argv[1])==L"--entry-timing")entryTiming();
        else if(argc==2 && std::wstring_view(argv[1])==L"--lesson-pacing")pacingBenchmark(false,true);
        else if(argc==2 && std::wstring_view(argv[1])==L"--pair-pacing"){stressPair=true;pacingBenchmark(true);}
        else if(argc==2 && std::wstring_view(argv[1])==L"--late-pacing")pacingBenchmark(true);
        else if(argc==2 && std::wstring_view(argv[1])==L"--pacing")pacingBenchmark();
        else verify(argc>1?std::filesystem::path(argv[1]):std::filesystem::path{});
    }
    catch(const std::exception& e){std::cerr<<e.what()<<"\n";code=1;}
    GdiplusShutdown(token);return code;
}

