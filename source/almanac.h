// The Almanac is a modal part of the world map. Keep the camera, music
// and selected profile in place while the three tabs are open.
    struct Almanac {
        bool visible=false;
        int tab=0;
        std::array<int,3> selected{4,0,0};
        int count() const {return tab==0?int(std::size(bookPlants)):tab==1?int(std::size(bookZombies)):3;}
        int item() const {return selected[tab];}
        int path() const {
            if(tab==2)return 3+item();
            if(tab==0 && item()>=8)return std::min(item()-8,2);
            return -1;
        }
    } book;
    Surface pages;
    ScaledPicture bookBase;
    static void makeBookBase(ScaledPicture& base,int width,int height){
        if(base.width==width && base.height==height)return;
        base.width=width;base.height=height;
        base.data.resize(size_t(width)*height);
        Bitmap canvas(width,height,width*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(base.data.data()));
        Graphics g(&canvas);quality(g);g.Clear(Color(0,0,0,0));position(g,Layout(width,height));
        shade(g,161);
        panel(g,{20,100,984,630},Color(255,179,122,72),Color(255,132,79,45),Color(255,51,32,24),27,5);
    }
    void warmPacket(){
        // One cost label per map tick, reusing the lawn's packet cache.
        for(int i=0;i<int(std::size(bookPlants));++i){
            int state=earnedPlant(i)?0:2;
            if(seedArt[i][state].scale!=viewport.scale){packetImage(i,state);return;}
        }
    }
    using PageKey=std::tuple<int,int,int,int,int,int,int,bool,bool>;
    int upgradeArt(int i) const {return i==2?shovelIcon:i?bonusSunIcon:extraFoodIcon;}
    const wchar_t* upgradeName(int i) const {return i==2?L"Shovel Bonus":bookBonuses[2*i];}
    bool hasUpgrade(int i) const {return i==2?game.profile.medal(2):game.profile.prize(3+i);}
    std::optional<PageKey> pageKey;
    enum PageAction { bookOpen=200,bookClose,bookLocate,bookTab=210,bookEntry=220 };
    bool hasBook() const {return game.profile.progress()>=2;}
    RectF bookBox() const {return {109-fieldShift(),686,73,60};}
    static RectF bookTabBox(int index){return {51.f+274*index,47,270,79};}
    static RectF bookCloseBox(){return {880,48,88,70};}
    static RectF locateBox(){return {683,366,242,63};}
    RectF entryBox(int i) const {
        if(book.tab==0)return {54.f+102*(i%9),530.f+83*(i/9),97,64};
        if(book.tab==1)return {76.f+73*(i%12),507.f+98*(i/12),65,92};
        return {80.f+302*i,528,260,161};
    }
    int bookHit(float x,float y) const {
        if(bookCloseBox().Contains(x,y))return bookClose;
        for(int i=0;i<3;++i)if(bookTabBox(i).Contains(x,y))return bookTab+i;
        for(int i=0;i<book.count();++i)if(entryBox(i).Contains(x,y))return bookEntry+i;
        if(book.tab==2 && locateBox().Contains(x,y))return bookLocate;
        return nothing;
    }
    void bookAction(int target){
        static constexpr Cue sounds[]={Cue::bookPlant,Cue::bookZombie,Cue::bookUpgrade};
        if(target==bookOpen && hasBook()){
            book.visible=true;game.cues.push_back(Cue::bookUp);
        }else if(target==bookClose || target==bookLocate){
            book.visible=false;game.cues.push_back(Cue::bookCloseUp);
            if(target==bookLocate){
                int path=book.path();
                if(path==5 && !game.profile.pirateUnlocked){showWorld(1);return;}
                focusWorld(path==5?1:0,false);
                for(int i=0;i<region().count;++i){
                    auto& n=region().nodes[i];
                    if(n.branch==path && n.kind==((path==5?hasCannons():game.profile.gate(path))?NodeKind::upgrade:NodeKind::key_gate)){
                        atlas.panX=float(n.x);atlas.panY=n.y-56.f;limitCamera();
                        if(!hasUpgrade(path-3))atlas.selected=i;
                        break;
                    }
                }
            }
        }else if(target>=bookTab && target<bookTab+3){
            book.tab=target-bookTab;game.cues.push_back(sounds[book.tab]);
        }else if(target>=bookEntry && target<bookEntry+book.count()){
            book.selected[book.tab]=target-bookEntry;
            game.cues.push_back(Cue::bookSelect);
        }
    }
    void bookKey(WPARAM key){
        int n=book.count(),i=book.item();
        if(key==VK_ESCAPE || key=='A')bookAction(bookClose);
        else if(key==VK_TAB)bookAction(bookTab+(book.tab+((GetKeyState(VK_SHIFT)<0)?2:1))%3);
        else if(key>='1' && key<='3')bookAction(bookTab+int(key-'1'));
        else if(key==VK_LEFT || key==VK_RIGHT || key==VK_UP || key==VK_DOWN){
            int stride=(key==VK_UP || key==VK_DOWN)?(book.tab==0?9:book.tab==1?12:1):1;
            bookAction(bookEntry+(i+n+(key==VK_LEFT || key==VK_UP?-stride:stride))%n);
        }else if(key==VK_RETURN && book.tab==2)bookAction(bookLocate);
        sync();
    }
    static Color bookInk(){return Color(255,68,46,29);}
    void bookTabs(Graphics& g){
        static constexpr int up[]={bookTabsPlantsActive,bookTabsZombiesActive,bookTabsUpgradesActive};
        static constexpr int down[]={bookTabsPlantsDown,bookTabsZombiesDown,bookTabsUpgradesDown};
        for(int i=0;i<3;++i){
            auto r=bookTabBox(i);
            bool active=book.tab==i;
            float shift=atlas.pressed==bookTab+i?5.f:0.f;
            overlayOn(pages,active?up[i]:down[i],{r.X,r.Y+shift,r.Width,(active?104:80)-shift},false);
            outlined(g,bookLabels[i],{r.X,r.Y+shift,r.Width,77},34,active?Color::White:Color(255,233,228,205));
        }
        auto r=bookCloseBox();float dy=atlas.pressed==bookClose?4.f:0.f;
        overlayOn(pages,bookTabsCloseTab,{r.X,r.Y+dy,r.Width,r.Height-dy},false);
    }
    bool earnedPlant(int plant) const {
        return game.earnedPlant(plant);
    }
    void catalog(Graphics& g){
        overlayOn(pages,bookShelf,{38,505,948,201},false);
        for(int i=0;i<book.count();++i){
            bool selected=book.item()==i,pressed=atlas.pressed==bookEntry+i;
            auto r=entryBox(i);if(pressed)r.Y+=3;
            if(!book.tab){
                stampPacket(pages,packetImage(i,earnedPlant(i)?0:2,true),r.X,r.Y);
                if(selected)overlayOn(pages,bookPlantSelectPkt,r,false);
            }else if(book.tab==1){
                overlayOn(pages,selected?bookPacketsZombiesSelected:bookPacketsZombiesReady,r,false);
                overlayOn(pages,bookZombies[i].packet,{r.X+5,r.Y+6,r.Width-10,r.Height-12});
            }else{
                panel(g,r,Color(255,122,90,56),Color(255,66,50,39),selected?Color(255,255,212,80):Color(255,29,21,19),14,4);
                overlayOn(pages,upgradeArt(i),{r.X+74,r.Y+10,112,97});
                title(g,upgradeName(i),{r.X+5,r.Y+105,r.Width-10,49},28);
                if(hasUpgrade(i))fit(g,goalSuccess,{r.GetRight()-53,r.Y+12,39,39});
            }
        }
    }
    void bookCopy(Graphics& g,const wchar_t* text,RectF r,int size,Color ink){
        if(!*text)return;
        StringFormat format;format.SetAlignment(StringAlignmentNear);
        format.SetLineAlignment(StringAlignmentCenter);
        for(;size>=14;--size){
            auto& font=fonts[{true,float(size)}];
            if(!font)font=std::make_unique<Font>(&lettering.family,float(size),lettering.style,UnitPixel);
            RectF measured;
            g.MeasureString(text,-1,font.get(),RectF(0,0,r.Width,1500),&format,&measured);
            if(measured.Height<=r.Height || size==14){
                SolidBrush brush(ink);g.DrawString(text,-1,font.get(),r,&format,&brush);break;
            }
        }
    }
    void bookBody(Graphics& g){
        int i=book.item();
        if(book.tab==2){
            title(g,upgradeName(i),{66,166,477,63},42);
            label(g,hasUpgrade(i)?(game.profile.gardenUpgrades?L"Collected":L"Off in Options"):i==2?L"Pirate Seas":L"Ancient Egypt",{586,166,345,62},33);
            auto description=i==2?L"Earn all three Cannons Away medals. Dig up a plant to recover 25% of the sun you spent on it.":bookBonuses[2*i+1];
            label(g,description,{295,267,358,201},27,bookInk(),true,StringAlignmentCenter,true);
            overlayOn(pages,upgradeArt(i),{742,258,125,97});
            if(i==2)overlayOn(pages,shovelIcon,{85,276,165,164});
            mapButton(g,locateBox(),bookLabels[3],bookLocate);
            return;
        }
        const auto& entry=book.tab==1?bookZombies[i]:bookPlants[i];
        title(g,entry.name,{61,155,381,78},wcslen(entry.name)>15?34:42);
        bookCopy(g,entry.summary,{457,152,488,82},25,Color::White);
        for(int j=0;j<entry.count;++j){
            auto& stat=entry.stats[j];
            float y=365+68*(j-(entry.count-1)*.5f);
            overlayOn(pages,stat.image,{261,y-24,48,48});
            label(g,stat.name,{319,y-32,142,31},19,Color(255,134,84,41),true,StringAlignmentNear);
            label(g,stat.value,{319,y-6,153,36},25,bookInk(),true,StringAlignmentNear);
        }
        float top=262;
        if(*entry.food){
            overlayOn(pages,foodCursor,{474,262,49,48});
            bookCopy(g,entry.food,{529,257,419,54},21,Color(255,57,103,28));top+=56;
        }
        if(*entry.notes){
            float h=wcschr(entry.notes,L'\n')?47.f:27.f;
            bookCopy(g,entry.notes,{476,top,472,h},19,Color(255,135,61,17));top+=h+3;
        }
        bool locked=book.tab==0 && !earnedPlant(i);
        bookCopy(g,entry.flavor,{476,top,472,(locked?441:475)-top},20,bookInk());
        if(locked){
            std::wstring goal;
            if(i<8){
                constexpr int days[]={2,5,8,9};
                goal=L"Clear Ancient Egypt - Day "+std::to_wstring(days[i-4])+L".";
            }else if(i<11){
                goal=L"Collect the sprout behind the "+std::to_wstring(gateCosts[i-8])+L"-key gate.";
            }else if(i>=int(Kind::snap) || i==int(Kind::kernel)){
                int day=i==int(Kind::kernel)?1:i==int(Kind::snap)?2:i==int(Kind::spike)?3:i==int(Kind::coco)?5:7;
                goal=L"Clear Pirate Seas - Day "+std::to_wstring(day)+L".";
            }else goal=L"Earn a star in "+std::wstring(presetNames[Game::trialFor(i)-19])+L".";
            bookCopy(g,goal.c_str(),{476,442,472,33},21,Color(255,42,100,25));
        }
        // Wide accessories (flags, torches, stalks) extend outside the foot contact.
        // Keep each shadow fixed while the idle pose sways over it.
        static constexpr int stalk[]={-19,-7,0,-2,24,0,1,-16,5,-4,-4,-3,18,30,0,0,0,0};
        static constexpr int heel[]={20,20,20,24,21,20,20,44,43,0,50,24,16,14,14,14,22,8,0,0,0,0,0,0};
        if(book.tab==1 && i==9){
            for(int col=-1;col<=1;++col)overlayOn(pages,plantShadow,{115.f+54*col,418,100,29});
        }else{
            float dx=float(book.tab==1?heel[i]:stalk[i]);
            overlayOn(pages,plantShadow,{86+dx,420,158,47});
        }
    }
    void bookActor(){
        int i=book.item();
        if(book.tab==2 && i==2)return;
        static constexpr int plants[]={plantIdle,flowerIdle,nutIdle,mineReady,cabbageIdle,icePlantIdle,
            choyIdle,twinIdle,boomerIdle,busterStart,doubleSunIdle,threeIdle,kernelIdle,melonIdle,snapIdle,spikeIdle,cocoIdle,beanIdle};
        static constexpr int zombies[]={zombieIdle,coneIdle,bucketIdle,tutorialFlagIdle,mummyIdle,mummyConeIdle,
            bucketMummyIdle,egyptFlagIdle,raIdle,camelHeadNormIdle,explorerIdle,raiserIdle,pharaohIdle,
            deckIdle,deckConeIdle,deckBucketIdle,deckFlagIdle,swashIdle,gullIdle,rollerIdle,impIdle,boatIdle,skipperIdle,birdFly};
        static_assert(std::size(plants)==std::size(bookPlants) && std::size(zombies)==std::size(bookZombies));
        if(book.tab==1 && i==9){
            actor(camelTailNormIdle,game.time,219,430,false,.91);
            actor(camelHumpNormIdle,game.time,165,430,false,.91);
            actor(camelHeadNormIdle,game.time,111,430,false,.91);return;
        }
        int id=book.tab==0?plants[i]:book.tab==1?zombies[i]:i?bonusSunFlag:extraFoodFlag;
        auto& clip=clips.try_emplace(id,id).first->second;
        double scale=std::min(182./clip.width,186./clip.height);
        double x=165+(clip.pivotX-.5*clip.width)*scale;
        double baseline=book.tab==2?445:book.tab==0 && i==5?465:book.tab==0 && i==9?457:448;
        double feet=baseline+(clip.pivotY-clip.height)*scale;
        if(id==cabbageIdle)id=cabbageRest(game.time);
        actor(id,game.time,x,feet,false,scale,book.tab!=0 || i!=9);
    }
    void drawBook(){
        PageKey key{book.tab,book.item(),atlas.pressed,game.profile.progress(),game.profile.prizes,game.profile.sideStars,game.profile.pirateCleared,game.profile.medal(2),game.profile.gardenUpgrades};
        if(pageKey!=key || pages.width!=framebuffer.width || pages.height!=framebuffer.height){
            pages.resize(framebuffer.width,framebuffer.height);
            makeBookBase(bookBase,pages.width,pages.height);
            std::memcpy(pages.bits,bookBase.data.data(),bookBase.data.size()*4);
            Graphics g(pages.bitmap.get());quality(g);position(g,viewport);
            overlayOn(pages,book.tab==0?bookPlantCard:book.tab==1?bookZombieCard:bookUpgradesCard,{38,135,948,355},false);
            bookTabs(g);bookBody(g);catalog(g);
            pageKey=key;
        }
        compositeMapLayer(pages);
        bookActor();
    }
