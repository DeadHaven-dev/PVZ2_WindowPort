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
        packetFace(*this,"seed"+id,x-123*scale,y-77.5f*scale,scale*246/119);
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
// A perforated paper edge and a day label distinguish stamps from playable cards.
void plantStamp(const WorldStamp& stamp,float x,float y,bool owned){
    box(x-80,y-56,160,118,0x231328,8,.63f);
    unsigned paper=owned?0xffefbb:0x98877b;
    for(int i=-7;i<=7;++i)for(int side:{-1,1})disk(x+i*10.f,y+side*54.f,4,5,paper);
    for(int i=-5;i<=5;++i)for(int side:{-1,1})disk(x+side*75.f,y+i*10.f,5,4,paper);
    box(x-76,y-55,152,110,paper,3);
    box(x-69,y-48,138,96,owned?0x268688:0x453732,3);
    if(owned)spin("rays",x,y,118,float(6*elapsed),.27f);
    pic(string("seed")+stamp.plant,x-66,y-45,132,90,owned?1.f:.35f);
}
// The receipt is saved by finish(). Closing the overlay or skipping the
// animation can never lose a reward or pay it a second time.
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
    auto& album=*stampSet(stage().id);
    int count=prizeCards();
    int index=0;
    for(int i=0;i<count;++i){
        double time=prizeTime-cardTime(i);
        if(time<0)break;
        float x=683+(i-(count-1)*.5f)*252;
        float y=279+float(95*pow(max(0.,1-time/.25),2));
        bool reveal=time<duration("prizeReveal/prize_reveal");
        pose(reveal?"prizeReveal/prize_reveal":"prizeReveal/prize_idle",time,x,y+94,.94f);
        if(time<.13)break;
        if(i==0){
            pic("prizeCard",x-83,y-104,166,207);
            pic("coinBank",x-48,y-68,96,96);
            text(L"+"+to_wstring(p.coins),x-80,y+23,160,54,31,0xffeb82);
            text(L"Coins",x-124,y+103,248,53,22);
        }else{
            while(stage().id!=album.members[index].day)++index;
            auto& stamp=album.members[index++];
            plantStamp(stamp,x,y-12,true);
            text(L"World stamp",x-119,y+52,238,43,21,0xffeb82);
            text(pinataNames.at(stamp.plant),x-124,y+103,248,53,21);
        }
    }
    if(prizesReady()){
        box(308,474,750,117,0x111629,23,.88f);
        text(wstring(album.title)+L"    "+to_wstring(album.owned(pinatas))+L" / "+to_wstring(album.members.size()),320,477,726,54,30);
        text(p.setBonus?L"Set complete!   +"+to_wstring(p.setBonus)+L" coins":
              L"Complete this set for "+to_wstring(album.bonus())+L" coins",320,528,726,53,25,0xffdc5d);
        btn(479,614,408,84,L"Continue","green",34);
        if(alternativeExit())btn(940,618,270,76,L"World map","purple",28);
    }
}
int packetPage=-1;
int lastPacketPage()const{return int(std::size(stampSets))-1;}
void showCollection(){
    packetPage=0;
    for(int i=0;i<=lastPacketPage();++i){
        auto& album=stampSets[i];
        if(album.world!=world)continue;
        packetPage=i;
        if(album.owned(pinatas)<int(album.members.size()))break;
    }
    audio.play("click");
}
void packetScreen(){
    auto& album=stampSets[packetPage];
    int count=int(album.members.size()),have=album.owned(pinatas);
    box(0,0,W,H,0x051126,0,.78f);
    panel(101,40,1164,688);
    text(wstring(worldName(album.world))+L"   /   World stamps",170,62,1026,50,25,0xffdc5d);
    text(album.title,198,106,970,66,42);
    int columns=count>5?(count+1)/2:count;
    for(int i=0;i<count;++i){
        auto& m=album.members[i];
        string id=m.day;
        bool owned=pinatas.contains(id);
        int row=i/columns,n=min(columns,count-row*columns);
        float x=683+211.f*(i%columns-(n-1)*.5f),y=(count>5?245.f:341.f)+190*row;
        plantStamp(m,x,y,owned);
        auto& name=pinataNames.at(m.plant);
        text(name,x-104,y+57,208,36,name.size()>15?16:19,owned?0xfff9d5:0xd8c8b0);
        text(owned?L"Collected":mapDay(album.world,stoi(id.substr(id.find_first_of("0123456789")))),
             x-104,y+89,208,31,17,owned?0xa6ef91:0xffdc5d);
    }
    box(248,561,870,52,0x281a18,18,.65f);
    text(to_wstring(have)+L" / "+to_wstring(count)+(have==count?L"      Set complete!  +":L"      Finish the set for ")+
         to_wstring(album.bonus())+L" coins",256,560,854,52,25,0xffdc5d);
    if(packetPage>0)pic("prev",167,618,79,73);
    if(packetPage<lastPacketPage())pic("next",1120,618,79,73);
    text(to_wstring(packetPage+1)+L" / "+to_wstring(lastPacketPage()+1),250,617,150,73,25);
    btn(518,617,330,76,L"Back","green",31);
}
