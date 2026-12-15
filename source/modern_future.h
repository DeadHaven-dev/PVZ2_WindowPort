// Inside Game. A pulse keeps its destination and delay, never a pointer to a plant.
struct Pulse {int c,r;string group;double left;};
vector<Pulse> pulses;
int turnips=0,seedFocus=-1;
int cost(int k)const{
    if(match&&match->prices.contains(k))return match->prices.at(k);
    if(k!=54)return int(seeds[k].cost);
    if(turnips<turnipFree)return 0;
    return int(turnipPrice*pow(turnipFactor,min(20.,turnips-turnipFree)));
}
int plantCount()const{
    return int(count_if(plants.begin(),plants.end(),[](auto& p){return p.hp>0;}));
}
static const char* toolLink(int k){return k==56?"linkalpha":k==57?"linkbeta":k==91?"linkgamma":"linkepsilon";}
string_view linkAt(int c,int r)const{
    for(auto& t:tilesOnBoard)if(t.c==c&&t.r==r&&t.id.starts_with("link"))return t.id;
    return {};
}
bool canPlaceLink(int c,int r,int k){
    if(stone(c,r))return false;
    for(auto& t:tilesOnBoard)if(t.c==c&&t.r==r)return false;
    for(auto& e:effects)if(e.id=="powerplant/attack"&&e.x==cx(c)&&e.y==cy(r)+plantBase)return false;
    return true;
}
void placeLink(int c,int r,int k){
    if(k==54){
        ++turnips;effects.push_back(Effect::plantAction(k,"attack",cx(c),r));
        audio.play("Play_Plant_Power_Plant_Spawn");
    }else tilesOnBoard.push_back({c,r,toolLink(k),0,0});
}
void activateLinks(int c,int r){
    auto group=linkAt(c,r);
    if(group.empty())return;
    audio.play("Play_UI_Future_PowerTile_Nitro_Activate");
    for(auto& t:tilesOnBoard)if(t.id==group&&(t.c!=c||t.r!=r)){
        pulses.push_back({t.c,t.r,t.id,t.delay});
        effects.push_back({"connect/connect_on",(cx(c)+cx(t.c))/2,(cy(r)+cy(t.r))/2,0,cx(t.c)-cx(c),cy(t.r)-cy(r)});
    }
}
void tickLinks(){
    if(turnips)for(auto& e:effects)if(e.id=="powerplant/attack"&&e.age<turnipRelease&&e.age+dt>=turnipRelease)
        tilesOnBoard.push_back({int((e.x-leftX)/cw),int((e.y-plantBase-topY)/rh),toolLink(54),0,0});
    bool transferred=false;
    erase_if(pulses,[&](Pulse& t){
        if((t.left-=dt)>1e-8)return false;
        if(linkAt(t.c,t.r)==t.group)if(auto p=at(t.c,t.r)){
            if(canFeed(*p)){feed(*p);transferred=true;}
        }
        return true;
    });
    if(transferred)audio.play("Play_UI_Future_PowerTile_Nitro_Transfer");
}
void detonate(Pickup d){
    auto& b=stage().bomb;
    auto distance=[&](double x,int r){return hypot((d.x-x)*64/cw,(d.end-cy(r))*76/rh);};
    for(auto& p:plants)if(!p.burst&&distance(cx(p.c),p.r)<=b.plantRadius)p.hp-=b.plantDamage;
    for(auto& e:enemies)if(e.targetable()&&distance(e.x,e.row)<=b.zombieRadius)hurt(e,b.zombieDamage);
    effects.push_back({"bombSun/attack",d.x,d.end});
    audio.play("Play_Zomb_Future_SunBomb_Attack_Explo");
}
void launchMower(int r){
    mower[r]=372;lanes[r].mowerAt=age;
    audio.play(world==11?"Play_UI_Game_Mower_Modern_TurnOn":world==10?"Play_UI_Game_Mower_Beach_TurnOn":world==9?"Play_UI_Game_Mower_Dino_TurnOn":world==8?"Play_UI_Game_Mower_Eighties_TurnOn":world==7?"Play_UI_Game_Mower_DarkAges_TurnOn":world==6?"Play_UI_Game_Mower_Future_TurnOn":
               world==5?"Play_UI_Game_Mower_LostCity_TurnOn":world==4?"Play_UI_Game_Mower_IceAge_TurnOn":"mower");
}
