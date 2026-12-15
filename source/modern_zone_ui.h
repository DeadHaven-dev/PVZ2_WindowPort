// Included in Front. All cards use the 13.6.3 DangerRoom canvas at 768p.
double zoneOpened=-1,zonePicked=-1,zoneFlipped=-1;
int zoneFocus=-1,zoneHeld=-1,zonePrompt=-1,zoneOffset=-1;
static constexpr int zoneSave=4,zoneCash=5,zoneStart=6,zoneCancel=7,zoneConfirm=8;
bool zoneReady()const{return zones.at(world).pick>=0||zoneCards.empty();}
float zoneX(int i)const{return 831.f+219*(i-(int(zoneCards.size())-1)*.5f);}
int zoneTarget(){
    if(zonePrompt>=0)return inside(434,413,232,72)?zoneCancel:inside(700,413,232,72)?zoneConfirm:-1;
    if(inside(43,658,274,77))return zoneSave;
    if(inside(356,658,289,77)&&zonePayout()>0)return zoneCash;
    if(inside(1019,658,289,77)&&zoneReady())return zoneStart;
    if(!zoneReady())for(int i=0;i<int(zoneCards.size());++i)
        if(inside(zoneX(i)-87,166,174,284))return i;
    return -1;
}
void zoneButtonCue(int id,bool down){
    if(id==zoneCash&&zonePrompt<0){if(!down)audio.play("click");return;}
    if(id==zoneConfirm)id=zonePrompt;
    if(id==zoneCancel){if(!down)audio.play("click");return;}
    if(id<zoneSave){
        if(id==3&&zonePrompt==3)audio.play(down?"Play_UI_MiniGame_Card_Accept_Press":"Play_UI_MiniGame_Card_Accept_Release");
        else if(!down)audio.play("Play_UI_MiniGame_Card_Select");
        return;
    }
    string button=id==zoneCash?"CashOut":id==zoneSave?"SaveQuit":zones.at(world).depth==1?"StartGame":"Continue";
    audio.play("Play_UI_Danger_"+button+"_Button_"+(down?"Press":"Release"));
}
bool zonePress(){
    zoneHeld=zoneTarget();
    if(zoneHeld<0)return false;
    zoneButtonCue(zoneHeld,true);return true;
}
void zoneRelease(){
    int id=zoneHeld;zoneHeld=-1;
    if(id>=0&&id==zoneTarget())zoneClick();
}
void zoneActivate(int id){
    if(id<0)return;
    if(id==3&&host.wallet.balance<zonePrice){zoneFocus=3;return;}
    const bool confirm=id==zoneConfirm;
    zoneButtonCue(id,false);
    if(confirm)id=zonePrompt;
    zonePrompt=-1;zoneFocus=-1;
    if(id==zoneCancel)return;
    if(!confirm&&(id==3||id==zoneCash)){zonePrompt=id;return;}
    if(id<zoneSave){
        zoneChoose(id);
        if(zoneReady()){zonePicked=elapsed;zoneOffset=-1;audio.play("Play_UI_Danger_CardFlip_Back");}
        return;
    }
    zoneOffset=-1;zonePicked=-1;
    audio.play("Play_UI_Danger_CardSlide_Back");
    if(id==zoneStart)zonePlay();
    else if(id==zoneCash)zoneCashOut();
    else zoneExit();
}
void zoneScroll(int dir){
    int last=max(0,int(zones.at(world).deck.size())-8);
    zoneOffset=clamp((zoneOffset<0?last:zoneOffset)+dir*8,0,last);
}
void zoneClick(){
    if(zonePrompt<0&&(inside(365,521,54,76)||inside(1243,521,54,76)))zoneScroll(mx<830?-1:1);
    else zoneActivate(zoneTarget());
}
void zoneKey(int key){
    if(zonePrompt>=0){
        if(key==VK_ESCAPE||key==VK_BACK)zoneActivate(zoneCancel);
        if(key==VK_RETURN)zoneActivate(zoneConfirm);
        return;
    }
    if(key==VK_ESCAPE){zoneActivate(zoneSave);return;}
    if(key=='C'&&zonePayout()>0){zoneActivate(zoneCash);return;}
    if(key==VK_PRIOR||key==VK_NEXT){zoneScroll(key==VK_NEXT?1:-1);return;}
    if(zoneReady()){if(key==VK_RETURN||key==VK_SPACE)zoneActivate(zoneStart);return;}
    int n=int(zoneCards.size());
    if(key>='1'&&key<'1'+n)zoneActivate(key-'1');
    else if(key==VK_LEFT||key=='A')zoneFocus=zoneFocus<=0?n-1:zoneFocus-1;
    else if(key==VK_RIGHT||key=='D')zoneFocus=(zoneFocus+1)%n;
    else if((key==VK_RETURN||key==VK_SPACE)&&zoneFocus>=0)zoneActivate(zoneFocus);
}
void zoneCard(int i,int pick,double t){
    int k=zoneCards[i];
    float x=zoneX(i);
    bool kept=pick==i,hot=pick<0&&(zoneFocus==i||zoneTarget()==i);
    double slide=1-clamp((t-.045*i)/.33,0.,1.);
    float y=175+float(422*slide*slide)-(hot||kept?9:0);
    double flip=clamp((t-.19-.045*i)/.19,0.,1.);
    if(pick>=0&&!kept)flip=zonePicked<zoneOpened?0:1-clamp((elapsed-zonePicked)/.19,0.,1.);
    auto saved=screen;
    screen=D2D1::Matrix3x2F::Scale(max(.01f,float(abs(cos(flip*3.14159)))),1,D2D1::Point2F(x,y))*saved;
    auto card=screen;
    rt->SetTransform(screen);
    if(flip<.5)pic("zoneBack",x-87,y,174,275,pick<0?1.f:.65f);
    else{
        pic("zoneFace",x-87,y,174,275);
        if(kept||hot)for(int corner=0;corner<4;++corner){
            float cx=x+(corner==0||corner==3?-88:88),cy=y+(corner<2?0:275);
            rt->SetTransform(D2D1::Matrix3x2F::Rotation(90.f*corner,D2D1::Point2F(cx,cy))*screen);
            pic("zoneActive",cx,cy,43,41);
        }
        rt->SetTransform(screen);
        wstring label=k>=0?names[k]:k==-1?L"Lawn Mower":k==-2?L"Plant Food":L"Sun";
        text(label,x-73,y+35,146,60,label.size()>13?17:20,0x533419,false);
        if(k>=0){
            screen=D2D1::Matrix3x2F::Translation(x-292,y+146-646)*screen;
            rt->SetTransform(screen);plantPortrait(k);
            screen=card;rt->SetTransform(screen);
        }else pic(k==-1?"zoneMower":k==-2?"zoneLeaf":"zoneSun",x-62,y+94,124,105);
        if(i==3&&!kept){
            pic("zoneCoin",x-48,y+211,35,35);
            text(to_wstring(zonePrice),x-14,y+210,65,36,20,host.wallet.balance<zonePrice?0xa33922:0x533419,false);
        }else text(kept?L"Added":L"Free",x-65,y+208,130,42,22,0x386418,false);
        if(pick<0)text(to_wstring(i+1),x-70,y+9,33,32,19,0x703b07,false);
    }
    screen=saved;rt->SetTransform(screen);
}
void zoneScreen(){
    auto& z=zones.at(world);
    double t=elapsed-zoneOpened;
    backdrop();worldBar(zoneNames[world]);coinBank(1144,host.wallet.balance);
    text(worldName(world),32,13,300,52,26);
    pic(string("map")+zoneRules[world-1].world,30,106+float(5*sin(elapsed*1.6)),299,450);
    text(L"Level "+to_wstring(z.depth),38,75,286,63,36,0xffdb62);
    strip("counter",57,526,245,51);
    text(L"Best   "+to_wstring(z.best),57,522,245,53,25);
    text(L"Lives",49,582,99,48,24);
    for(int i=0;i<3;++i)pic(i<z.lives?"daveFlower":"zoneX",148+49*i,584,47,43);
    panel(338,90,987,548);
    bool poor=!zoneReady()&&host.wallet.balance<zonePrice&&(zoneFocus==3||zoneTarget()==3);
    text(poor?L"Not enough coins. Choose a free card.":zoneReady()?L"Ready to play!":L"Choose one card",383,107,896,49,32,0xffe598);
    if(t>=.27&&zoneOpened!=zoneFlipped&&!zoneCards.empty()){
        zoneFlipped=zoneOpened;
        if(!zoneReady())audio.play("Play_UI_Danger_CardFlip");
    }
    for(int i=0;i<int(zoneCards.size());++i)zoneCard(i,z.pick,t);
    if(zoneCards.empty()){
        pic("glow",673,155,316,305,.75f);
        pic("daveFlower",739,213,184,156);
        text(L"Take your plants into the next wave!",426,365,810,59,25);
    }
    int mowers=0;for(int m=z.mowers;m;m>>=1)mowers+=m&1;
    int count=int(z.deck.size()),start=clamp(zoneOffset<0?count-8:zoneOffset,0,max(0,count-8));
    text(L"Your plants   "+to_wstring(count),405,464,242,44,23);
    pic("zoneSmallMower",726,470,41,35);text(to_wstring(mowers),767,464,53,44,23);
    pic("zoneSmallLeaf",894,470,32,34);text(to_wstring(z.food),927,464,58,44,23);
    pic("sun",1052,465,44,44);text(L"+"+to_wstring(z.sun),1098,464,94,44,23);
    frame("zoneBg",424,518,816,85,11);
    if(start>0)pic("prev",365,533,54,54);
    if(start+8<count)pic("next",1243,533,54,54);
    for(int j=0;j<8&&start+j<count;++j){
        float x=434+100*j;
        pic("ready",x,530,95,60);pic("seed"+seeds[z.deck[start+j]].id,x+6,532,77,54);
    }
    btn(43,658,274,77,L"Save & Quit","brown",28);
    if(zonePayout()>0)btn(356,658,289,77,L"Cash Out   "+to_wstring(zonePayout()),"purple",25);
    if(zoneReady())btn(1019,658,289,77,L"Let's Rock!","green",32);
    else text(L"Pick a card to continue",1010,658,315,77,23);
    text(L"Esc to save    "+wstring(zoneReady()?L"Enter to play":L"Number keys to pick"),635,667,378,59,18);
    if(zonePrompt>=0){
        box(0,0,W,H,0x091226,0,.68f);
        panel(376,254,614,270);
        bool cash=zonePrompt==zoneCash;
        text(cash?L"Cash out and end this run?":L"Buy this card?",406,281,554,62,29,0xffec9e);
        text(cash?L"Collect "+to_wstring(zonePayout())+L" coins and start over.":
            L"Spend "+to_wstring(zonePrice)+L" coins instead of picking a free card.",405,339,556,56,21);
        btn(434,413,232,72,L"Cancel","brown");btn(700,413,232,72,cash?L"Cash Out":L"Buy","green");
    }
}
