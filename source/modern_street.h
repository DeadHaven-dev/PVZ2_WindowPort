// StandardLevelIntro owns the street. Preview actors never enter the simulation,
// consume wave RNG, earn Plant Food, or start a timer on the lawn.
struct Bystander {float x,foot;string key;int gear;double offset;const LawnArt* art;};
vector<Bystander> crowd;
minstd_rand sceneryRng{random_device{}()};
void placeCrowd(){
    auto& plan=stage().street;
    crowd.clear();
    if(plan.skip)return;
    int cells[10][9]{};
    for(int y=0;y<10;++y)for(int x=0;x<9;++x)
        if(plan.blocked[y]&(1<<x))cells[y][x]=5;
    for(auto& type:plan.lineup){
        auto& b=breeds.at(type);
        auto f=b.street;
        Cell anchor{3,3};
        auto fit=[&](int width,int height,int limit){
            Cell slots[90];int count=0;
            for(int r=0;r+height<=10;++r)for(int c=0;c+width<=9;++c){
                bool free=true;
                for(int j=0;j<height&&free;++j)for(int i=0;i<width;++i)
                    if(cells[r+j][c+i]>limit){free=false;break;}
                if(free)slots[count++]={c,r};
            }
            if(count)anchor=slots[uniform_int_distribution<int>(0,count-1)(sceneryRng)];
            return count!=0;
        };
        if(!fit(f.w,f.h,0)&&!fit(f.w,f.h,1))fit(f.cw,f.ch,1);
        for(int j=0;j<f.h&&anchor.r+j<10;++j)for(int i=0;i<f.w&&anchor.c+i<9;++i){
            int& cell=cells[anchor.r+j][anchor.c+i];
            cell=max(cell,i<f.cw&&j<f.ch?3:1);
        }
        int u=anchor.c-f.x,v=anchor.r-f.y;
        float x=float(leftX+cw*(9+(27.5+23*u)/64));
        // Convert the board pivot to the same sole anchor as walking actors.
        float foot=float(topY+(192+35*v+15*(u&1)-160)*rh/76+zombieBase);
        Enemy z{0,0,&b,0,b.hp,b.armor,0,1};
        string key=b.id+(b.id=="modern_balloon"?"/idle_fly":b.id=="modern_newspaper"?"/idle_newspaper":
            b.id=="iceage_weaselhoarder"?"/tree_idle":"/idle");
        if(!lookup(key))key=z.key();
        crowd.push_back({x,foot,key,z.gear(),uniform_real_distribution<double>(0,duration(key))(sceneryRng),&b.art});
    }
    stable_sort(crowd.begin(),crowd.end(),[](auto& a,auto& b){return a.foot<b.foot;});
}

enum class Pan {Off,Out,Frame,Rise,Picking,Hide,Inspect,Show,Dismiss,Wait,Back};
Pan pan=Pan::Off;
double panTime=0,introTime=0;
int streetCalls=0,eye=1;
size_t trayUpload=0;
double eyeTime=0;
bool viewHeld=false;
void restEye(){eyeTime=-uniform_real_distribution<double>(2,6)(sceneryRng);}
bool quickEntry=false,fromHome=false,directFrame=false;
void setPan(Pan next){pan=next;panTime=0;}
float seedScroll=0;
void openChooser(){
    seedScroll=0;
    auto& s=stage();
    page=Page::Chooser;
    placeCrowd();
    introTime=0;trayUpload=0;streetCalls=0;eye=1;restEye();viewHeld=false;
    directFrame=s.exercise=="Banana"&&!done.contains(s.id)&&!retry;
    fromHome=directFrame||s.foodIntro||s.id=="egypt3"||s.exercise=="Cart"||s.exercise=="Grass"||s.exercise=="Tile";
    setPan(Pan::Out);
    if(quickEntry){skipPan();return;}
    audio.play("streetPan",.437f,false,1.155f);
}
void skipPan(){
    streetCalls=6;
    if(stage().choose&&(pan==Pan::Out||pan==Pan::Frame||pan==Pan::Rise)){
        setPan(Pan::Picking);
    }else if(pan==Pan::Hide)setPan(Pan::Inspect);
    else if(pan==Pan::Inspect||pan==Pan::Show)setPan(Pan::Picking);
    else enterBattle();
}
void viewStreet(){
    bool show=pan==Pan::Inspect;
    audio.play("viewRelease");
    setPan(show?Pan::Show:Pan::Hide);
    audio.play(show?"chooserUp":"chooserDown");
}
void crowdVoice(){
    auto key="street"+stage().world;
    if(audio.clips.contains(key))audio.play(key,.11f,false,1.0204f);
    if(world==10||!audio.clips.contains(key))audio.play("streetbasic",.11f,false,1.0204f);
}
void tickPan(){
    auto& s=stage();
    introTime+=dt;panTime+=dt;
    if(pan==Pan::Picking||pan==Pan::Inspect){
        eyeTime+=dt;
        if(eyeTime>=0&&eyeTime>=duration("streetEye/eyemove"+to_string(eye))){
            eye=eye%5+1;restEye();
        }
    }
    if(streetCalls<6&&introTime+1e-8>=1.2+.1*streetCalls){
        crowdVoice();
        ++streetCalls;
    }
    const double t=panTime+1e-8;
    switch(pan){
    case Pan::Out:
        if(t<s.street.out)return;
        if(s.street.skip){enterBattle();return;}
        if(!s.choose){setPan(Pan::Wait);return;}
        if(!directFrame){setPan(Pan::Frame);return;}
        [[fallthrough]];
    case Pan::Frame:
        if(pan==Pan::Frame&&t<1.5)return;
        audio.play("chooserUp");setPan(Pan::Rise);return;
    case Pan::Rise:if(t>=.3)setPan(Pan::Picking);return;
    case Pan::Hide:if(t>=1.5)setPan(Pan::Inspect);return;
    case Pan::Show:if(t>=1.5)setPan(Pan::Picking);return;
    case Pan::Dismiss:if(t>=.3)setPan(Pan::Wait);return;
    case Pan::Wait:if(t>=.2)setPan(Pan::Back);return;
    case Pan::Back:if(t>=s.street.back)enterBattle();return;
    default:return;
    }
}
