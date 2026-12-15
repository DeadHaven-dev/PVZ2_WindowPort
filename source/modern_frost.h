// Frostbite weather, destructible ice and time-based conveyor limits.
vector<int> delivered;
vector<double> blockedUntil;
struct Gust {int row,next=8;double x=1230;};
struct Melt {int c,r;double time;};
vector<Gust> winds;
vector<Melt> melts;
int iceDamage(double hp)const{
    double life=hp/iceHP;
    return 1+(life<.9)+(life<.75)+(life<.6)+(life<.4)+(life<.2);
}
void breakIce(double x,int r){
    effects.push_back({"iceBreak/animation",x,cy(r)+27});
    audio.play("Play_Zomb_Egypt_Grave_Crumble");
}
void thaw(int c,int r){
    if(auto p=at(c,r)){
        if(p->ice>0)breakIce(cx(c),r);
        p->ice=p->frost=0;
    }
}
void freezePlant(int c,int r,bool solid=false){
    auto p=at(c,r);
    if(!p||warmPlant(*p)||p->ice>0||p->burst>0)return;
    if(!solid&&!p->frost){p->frost=1;return;}
    p->frost=0;p->ice=iceHP;p->frozenAt=age;
    audio.play("Play_Plant_IceBlock_Freeze");
}
bool cubeAt(int c,int r)const{
    return any_of(enemies.begin(),enemies.end(),[&](auto& e){
        return !e.dead&&e.row==r&&e.cube>0&&abs(e.x-cx(c))<cw/2;
    });
}
bool canThaw(int c,int r){
    for(auto& m:melts)if(m.c==c&&m.r==r)return false;
    if(auto p=at(c,r);p&&p->ice>0)return true;
    return cubeAt(c,r)||(world==4&&stone(c,r));
}
void hotPotato(int c,int r){
    effects.push_back(Effect::plantAction(28,"attack",cx(c),r));
    effects.push_back({"potatoSteam/animation",cx(c),cy(r)});
    melts.push_back({c,r,lookup("hotpotato/attack")->release()});
    audio.play("Play_Plant_HotPotato_Attack");
}
void startWind(const vector<int>& lanes){
    audio.play("Play_Amb_IceAge_ChillWind");
    for(int r:lanes)winds.push_back({r});
}
void tickFrost(){
    erase_if(melts,[&](Melt& m){
        if((m.time-=dt)>0)return false;
        effects.push_back({"steam/animation",cx(m.c),cy(m.r)});
        effects.push_back({"puddle/animation",cx(m.c),cy(m.r)});
        effects.push_back({"puddle/animation3",cx(m.c),cy(m.r),-duration("puddle/animation")});
        thaw(m.c,m.r);
        if(auto g=stone(m.c,m.r))g->hp=0;
        for(auto& e:enemies)if(e.row==m.r&&e.cube>0&&abs(e.x-cx(m.c))<cw/2)hurt(e,e.cube);
        return true;
    });
    erase_if(winds,[&](Gust& w){
        w.x-=dt*465;
        if(w.next>=0&&w.x<=cx(w.next))freezePlant(w.next--,w.row);
        return w.x<320;
    });
}
