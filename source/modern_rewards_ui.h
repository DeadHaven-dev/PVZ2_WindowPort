// Drop at the last defeated enemy, in the same viewport as the board.
// The hit test follows the visible card rather than a fixed continue button.
float rewardLeft()const{return float(1195+(rewardX-1195)*fieldZoom);}
float rewardTop()const{return float(672+(rewardY-672)*fieldZoom);}
float rewardBob()const{return float(5*sin(4*max(0.,rewardAge-victory.drop)));}
bool overReward()const{
    return abs(mx-rewardLeft())<=135*victory.smallScale&&abs(my-rewardTop()-rewardBob())<=110*victory.smallScale;
}
void drawAward(float x,float y,float scale){
    auto& id=stage().reward;
    auto image=[&](const string& name,float w,float h,float dx=0,float dy=0){
        pic(name,x+(dx-w*.5f)*scale,y+(dy-h*.5f)*scale,w*scale,h*scale);
    };
    if(!firstClear||id.empty())image("victoryBag",194,161);
    else if(id.starts_with("pinata_")&&lookup(id+"/idle"))pose(id+"/idle",elapsed,x,y+72*scale,scale);
    else if(images.contains("seed"+id)){
        image("ready",246,155);
        image("seed"+id,200,136);
    }else if(id=="giftbox")pose("gift/idle",elapsed,x,y+72*scale,scale);
    else if(id=="taco"){
        image("rewardtaco",219,140,-21);
        image("hotSauce",108,105,79,15);
    }else if(images.contains("reward"+id))image("reward"+id,212,152);
    else image("star",162,160);
}
void lawnReward(){
    double t=rewardZoom();
    float x=rewardLeft(),y=rewardTop(),size=float(victory.smallScale);
    float progress=0;
    if(rewardWaiting()){
        double fall=min(1.,rewardAge/victory.drop);
        y+=float(-114*(1-fall*fall)-55*sin(fall*3.141593))+rewardBob();
        x-=float(35*(1-fall));
        if(fall>=1)size+=overReward()?.043f:0;
    }else{
        double q=clamp(t/(shower.start+shower.time+shower.flight),0.,1.);
        progress=float(q*q*(3-2*q));
        x+=(683-x)*progress;y+=(359-y)*progress;
        size+=float((victory.full-victory.smallScale)*progress+
            victory.bump*sin(3.141593*min(1.,t/victory.span)));
        box(0,0,W,H,0x061330,0,.46f*progress);
    }
    spin("rays",x,y,464*size,float(18*elapsed),.54f);
    spin("rays",x,y,355*size,float(-12*elapsed),.38f);
    drawAward(x,y,size);
    if(rewardWaiting()&&rewardAge>victory.drop+1.)
        pic("prev",x+72+float(6*sin(5*elapsed)),y-26,57,52);
}
// The receipt is saved by finish(). Closing the overlay or skipping the
// animation can never lose packets or run the draw a second time.
void prizeScreen(){
    auto& id=stage().reward;
    auto& p=pinatas.at(stage().id);
    double since=prizeTime-burstTime();
    box(0,0,W,H,0x051135,0,.82f);
    spin("rays",683,340,935,float(elapsed*11),.36f);
    text(prizeTitle(),214,40,938,87,54,0xffdc5d);
    coinBank(1130,host.wallet.balance);
    if(since<0){
        if(prizeTime<0){
            pose(id+"/idle",elapsed,683,365+float(sin(elapsed*3)*5),1.48f);
            btn(479,393,408,84,L"Open","green",36);
        }else{
            float t=float(prizeTime/burstTime());
            pose(id+"/explode",prizeTime,683,365+124*t*t*(3-2*t),1.48f);
        }
        return;
    }
    auto clip=id+"/tap_pile";
    if(since>=duration(clip))clip=id+"/idle_pile";
    pose(clip,since,683,489,1.48f);
    int count=prizeCards();
    float stride=min(218.f,1260.f/count);
    for(int i=0;i<count;++i){
        double time=prizeTime-cardTime(i);
        if(time<0)break;
        int k=i-(p.coins>0);
        auto& key=k<0?id:p.packets[k].first;
        float x=683+(i-(count-1)*.5f)*stride;
        float y=279+float(95*pow(max(0.,1-time/.25),2));
        bool reveal=time<duration("prizeReveal/prize_reveal");
        pose(reveal?"prizeReveal/prize_reveal":"prizeReveal/prize_idle",time,x,y+94,.94f);
        if(time<.13)continue;
        pic("prizeCard",x-83,y-104,166,207);
        if(k<0)pic("coinBank",x-48,y-68,96,96);
        else pic("seed"+key,x-68,y-70,136,97);
        text(L"+"+to_wstring(k<0?p.coins:p.packets[k].second),x-80,y+23,160,54,31,0xffeb82);
        auto label=k<0?wstring(L"Coins"):pinataNames.at(key);
        text(label,x-stride/2,y+103,stride,53,label.size()>15?17:21);
        if(k>=0)text(L"Total  "+to_wstring(packetCount(key)),x-80,y+149,160,35,19,0xa6ef91);
    }
    if(prizesReady()){
        btn(479,614,408,84,L"Continue","green",34);
        if(alternativeExit())btn(940,618,270,76,L"World map","purple",28);
    }
}

int packetPage=-1;
vector<pair<string,int>> collection;
int lastPacketPage()const{return (int(collection.size())-1)/12;}
void showCollection(){
    map<string,int> totals;
    for(auto& [day,p]:pinatas)
        for(auto& [id,n]:p.packets)if(pinataNames.contains(id))totals[id]+=n;
    collection.assign(totals.begin(),totals.end());
    sort(collection.begin(),collection.end(),[](auto& a,auto& b){return pinataNames.at(a.first)<pinataNames.at(b.first);});
    if(!collection.empty())packetPage=0;
    audio.play("click");
}
float packetInset()const{return collection.size()>8?0.f:collection.size()>4?71.f:142.f;}
void packetScreen(){
    float inset=packetInset();
    box(0,0,W,H,0x051126,0,.78f);
    panel(101,40+inset,1164,688-2*inset);
    text(L"Seed packets",286,67+inset,794,64,45,0xffdc5d);
    text(L"Adventure plants keep their original stats.",286,126+inset,794,41,23);
    for(int slot=0;slot<12&&packetPage*12+slot<int(collection.size());++slot){
        auto& [id,n]=collection[packetPage*12+slot];
        int row=slot/4;
        int cols=min(4,int(collection.size())-packetPage*12-row*4);
        float x=158+267.f*(slot%4)+133.5f*(4-cols),y=182+inset+143.f*row;
        box(x,y,249,133,0x281a18,18,.65f);
        pic("seed"+id,x+17,y+9,123,83);
        text(L"\u00d7"+to_wstring(n),x+139,y+10,100,79,30,0xa6ef91);
        text(pinataNames.at(id),x+4,y+88,241,40,21);
    }
    if(packetPage>0)pic("prev",167,618,79,73);
    if(packetPage<lastPacketPage())pic("next",1120,618,79,73);
    if(lastPacketPage())text(to_wstring(packetPage+1)+L" / "+to_wstring(lastPacketPage()+1),250,617,150,73,25);
    btn(518,617-inset,330,76,L"Back","green",31);
}
