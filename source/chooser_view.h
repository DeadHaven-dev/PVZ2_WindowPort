// Included in View. UI_ANDROID has a vertical SeedBankNew and a single
// tapped area per packet. Reuse the lawn's packet art without stretching it.
    float chooserLeft() const {return 135-.70f*fieldShift();}
    RectF chooserBox(int i) const {
        if(game.seedChoices()>16)return {chooserLeft()+20+106*(i%5),154.f+84*(i/5),93,59};
        if(game.seedChoices()>12)return {chooserLeft()+41+127*(i%4),154.f+84*(i/4),93,59};
        return {chooserLeft()+28+127*(i%4),167.f+108*(i/4),119,75};
    }
    RectF rockBox() const {return {530+fieldShift(),6,140,62};}
    bool choiceHit(const Button& b,float x,float y) const {
        if(b.action<Action::seed0 || b.action>Action::seed17)return false;
        int i=int(b.action)-int(Action::seed0);
        int slot=game.packetSlot(game.seedAt(i));
        return slot>=0 && within(seedBox(slot),x,y);
    }
    struct ChoiceKey {
        int day,tier,sun,coins,focus,down,choices,bank;
        decltype(Game::packetOrder) order;
        std::array<int,int(Kind::shovel)> available{};
        bool replay=false;
        bool operator==(const ChoiceKey&) const = default;
    };
    std::optional<ChoiceKey> lastChoice;
    Surface choiceLayer;
    struct DeckTip {Kind plant;const wchar_t* title;const wchar_t* advice;};
    DeckTip threat() const {
        if(!game.deckReplay)switch(game.pirateIndex()){
        case 0:return {Kind::nut,L"Swashbucklers",L"Pirates swing over the water. Put a Wall-nut where they land on the deck."};
        case 1:return {Kind::kernel,L"Seagull Zombies",L"Gulls fly across gaps. Kernel-pult's butter brings them down. Feed it to hit the flock."};
        case 2:return {Kind::snap,L"Buckethead Pirates",L"Stack fire with peas. A Snapdragon covers its own lane and the two beside it."};
        case 3:return {Kind::spike,L"Barrel Rollers",L"Spikeweed breaks a barrel. Cover both lanes beside it for the Imps that jump out."};
        case 5:return {Kind::coco,L"Imp Cannons",L"Fire a Coconut Cannon down the plank. Destroy the Imp Cannon before its final volley."};
        case 6:return {Kind::kernel,L"The Captain's parrot",L"Feed the marked plant to save it, or use Kernel-pult's butter to stop the parrot."};
        case 7:return {Kind::bean,L"Spring Bean",L"Plant by the water to bounce a pirate overboard. Cover the lane while the bean sleeps."};
        }
        return {Kind::none,nullptr,nullptr};
    }
    void choiceInfo(Graphics& g,float x,int seed,bool inspecting){
        // The green title cap and paper share a three-slice source image.
        buttonSkin(g,choiceCard,{x+23,493,511,141});
        Color ink(255,65,45,29);
        auto tip=threat();
        if(!inspecting && tip.title && game.earnedPlant(int(tip.plant))){
            title(g,tip.title,{x+29,493,498,44},25);
            fit(g,portraits[int(tip.plant)],{x+37,545,95,73});
            bookCopy(g,tip.advice,{x+142,541,379,82},20,ink);
        }else if(game.replayStar()){
            title(g,starAdvice[3],{x+29,493,498,44},24);
            float h=85.f/game.goals().size(),y=539;
            for(auto& spec:game.goals()){
                fit(g,emptyStar,{x+40,y+(h-24)/2,24,24});
                bookCopy(g,spec.text,{x+72,y,440,h},21,ink);
                y+=h;
            }
        }else if(game.protectDay() || game.standDay()){
            title(g,starAdvice[3],{x+29,493,498,44},24);
            label(g,game.sideGoal(),{x+36,538,484,49},22,ink,true,StringAlignmentCenter,true);
            label(g,protectText[1],{x+36,587,484,35},20,Color(255,156,68,32),true,StringAlignmentCenter,true);
        }else{
            auto& plant=bookPlants[seed];
            title(g,plant.name,{x+29,493,498,44},26);
            fit(g,portraits[seed],{x+37,545,95,73});
            bookCopy(g,plant.summary,{x+147,542,365,77},22,ink);
        }
    }
    int choicePass=0;
    void chooserArt(Graphics& g,const ChoiceKey& key,int pass){
        auto& layer=choiceLayer;
        float x=chooserLeft(),d=fieldShift();
        if(pass==0){
            overlayOn(layer,choicePanel,{x,70,557,585},false);
            title(g,choosePlants,{x+82,85,441,64},37);
            return;
        }
        if(pass==1){
            bool complete=key.bank==game.requiredPackets(),down=key.down==int(Action::plantNow);
            auto rock=rockBox();
            buttonSkin(g,down?standPlayDown:standPlay,rock);
            label(g,standText[2],{rock.X,rock.Y+(down?3.f:0.f),rock.Width,rock.Height-5},22,
                  complete?Color::White:Color(255,176,157,174));
            if(!complete){GraphicsPath path;rounded(path,rock,11);SolidBrush dim(Color(95,20,15,20));g.FillPath(&dim,&path);}
            if(key.focus==0){GraphicsPath path;rounded(path,rock,11);Pen pen(Color(255,255,233,133),3);g.DrawPath(&pen,&path);}
            overlayOn(layer,key.down==int(Action::back)?backArrowDown:backArrow,{x+25,89,54,54});
            buttonSkin(g,hudBack,{11-d,10,154,46});
            overlayOn(layer,hudSun,{sunBank().X-34,0,68,68});
            label(g,std::to_wstring(key.sun),{66-d,11,94,44},30);
            buttonSkin(g,hudBack,{695+d,16,155,43});
            overlayOn(layer,hudCoin,{682+d,14,55,55});
            label(g,std::to_wstring(key.coins),{726+d,16,117,44},key.coins>999999?22.f:30.f);
            return;
        }
        if(pass==3){
            bool inspecting=key.focus>0 && key.focus<=key.choices;
            choiceInfo(g,x,key.available[inspecting?key.focus-1:0],inspecting);return;
        }
        for(int i=0;i<game.requiredPackets();++i){
            auto r=seedBox(i);
            if(i<key.bank)stampPacket(layer,packetImage(key.order[i],0),r.X-3,r.Y-3);
            else overlayOn(layer,emptyPacket,r,false);
        }
        for(int i=0;i<key.choices;++i){
            int seed=key.available[i];
            bool chosen=game.packetSlot(seed)>=0,hover=key.focus==i+1;
            RectF r=chooserBox(i);
            const bool compact=key.choices>12;
            stampPacket(layer,packetImage(seed,chosen?2:hover?3:0,compact),r.X-3,r.Y-3);
            if(hover){
                overlayOn(layer,packetCorners,r,false);
            }
            label(g,names[seed],{r.X+(r.Width-(key.choices>16?105:125))/2,r.GetBottom(),key.choices>16?105.f:125.f,compact?22.f:27.f},key.choices>16?14:17);
        }
    }
    void drawChooser(){
        if(game.presentingChoices() && game.choiceAge<game.panOut()-.35)return;
        auto list=buttons();int hot=-1;
        for(int i=0;i<int(list.size());++i)
            if(list[i].enabled && (keyboard?i==focus:buttonAt(list[i],mouseX,mouseY))){hot=i;break;}
        int held=hot>=0 && pressed==list[hot].action?int(*pressed):-1;
        ChoiceKey key{game.stage,game.objective.tier,game.sun,game.shownCoins(),hot,held,
                      game.seedChoices(),game.packetCount,game.packetOrder};
        key.replay=game.deckReplay;
        for(int i=0;i<key.choices;++i)key.available[i]=game.seedAt(i);
        auto& layer=choiceLayer;
        if(!lastChoice || *lastChoice!=key || layer.width!=framebuffer.width || layer.height!=framebuffer.height){
            layer.resize(framebuffer.width,framebuffer.height);
            choicePass=0;lastChoice=key;
        }
        // During the camera sweep distribute the first render over four
        // frames. An early click still brings up the complete panel.
        if(choicePass<4){
            Graphics g(layer.bitmap.get());
            if(!choicePass)g.Clear(Color(0,0,0,0));
            quality(g);position(g,viewport);
            if(game.presentingChoices() && game.choiceAge<game.panOut()){
                chooserArt(g,key,choicePass++);return;
            }
            while(choicePass<4)chooserArt(g,key,choicePass++);
        }
        const double fraction=game.presentingChoices()?std::clamp((game.choiceAge-game.panOut())/Game::choiceSlide,0.,1.):1.;
        if(fraction<=0.)return;
        const double outside=1.-easeInOut(fraction);
        auto from=static_cast<const uint32_t*>(layer.bits);
        auto to=static_cast<uint32_t*>(framebuffer.bits);
        int bottom=std::min(int(actorClip.bottom),int(std::ceil(viewport.y+658*viewport.scale)));
        int right=int(std::ceil(viewport.x+(chooserLeft()+559)*viewport.scale));
        int split=std::lround(viewport.y+70*viewport.scale);
        int bankEnd=std::lround(viewport.x+(chooserLeft()-3)*viewport.scale);
        auto move=[&](int x0,int y0,int x1,int y1,int dx,int dy){
            x0=std::max(x0,int(actorClip.left)-dx);y0=std::max(y0,int(actorClip.top)-dy);
            x1=std::min(x1,int(actorClip.right)-dx);y1=std::min(y1,int(actorClip.bottom)-dy);
            if(x0>=x1)return;
            for(int y=y0;y<y1;++y){
                SpritePixels::over(to+size_t(y+dy)*layer.width+(x0+dx),
                                   from+size_t(y)*layer.width+x0,x1-x0);
            }
        };
        // Top bar, packet bank and chooser are separately anchored widgets.
        move(actorClip.left,actorClip.top,actorClip.right,split,0,-std::lround(outside*(split-actorClip.top)));
        move(actorClip.left,split,bankEnd,bottom,-std::lround(outside*(bankEnd-actorClip.left)),0);
        move(bankEnd,split,right,bottom,0,std::lround(outside*(actorClip.bottom-split)));
    }

