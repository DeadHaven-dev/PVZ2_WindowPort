// Included in View. The same hit boxes drive mouse release, keyboard
// navigation and the card lift, even while the artwork is turning over.
    RectF pyramidCard(int i) const {
        return {425+(i+.5f-.5f*game.hall.cards.size())*197,220,174,275};
    }
    std::vector<Button> pyramidButtons() const {
        using A=Action;using R=PyramidRun;
        const auto& run=game.profile.run;
        const auto& h=game.hall;
        if(h.dialogue)return {{A::doomTalk,{-fieldShift(),0,1024+2*fieldShift(),768},L""}};
        if(h.retiring)return {{A::doomReturn,{252,445,247,66},L"Cancel"},{A::doomGo,{525,445,247,66},doomTextButtonRetire}};
        bool draft=run.state==R::draft;
        const wchar_t* go=run.state==R::idle?doomTextButtonStart:draft?doomTextButtonAccept:
                          run.state==R::cleared?doomTextButtonNextLevel:run.state==R::failed?doomTextButtonRetry:
                          run.state==R::over?L"CASH OUT":doomTextButtonPickedReward;
        std::vector<Button> buttons={{A::doomGo,{598,634,284,69},go,!draft || h.choice>=0},
                                     {A::doomReturn,{142,634,248,69},doomTextButtonBacktomap}};
        if(draft)for(int i=0;i<int(h.cards.size());++i)
            buttons.push_back({A(int(A::doomCard0)+i),pyramidCard(i),L""});
        if(run.state!=R::idle && run.state!=R::over)
            buttons.push_back({A::doomRetire,{405,639,178,59},doomTextButtonRetire});
        return buttons;
    }
    std::optional<Cue> pyramidSound(Action a,bool up){
        if(a==Action::doomGo){
            if(game.hall.retiring || game.profile.run.state==PyramidRun::over)return up?Cue::doomCashUp:Cue::doomCashDown;
            if(game.profile.run.state==PyramidRun::draft)return up?Cue::doomAcceptUp:Cue::doomAcceptDown;
            if(game.profile.run.state==PyramidRun::cleared)return up?Cue::doomNextUp:Cue::doomNextDown;
            return up?Cue::doomStartUp:Cue::doomStartDown;
        }
        if(a==Action::doomReturn || a>=Action::doomQuit || a==Action::doomRetire)return up?Cue::doomQuitUp:Cue::doomQuitDown;
        return {};
    }
    void doomPress(Action a){if(auto sound=pyramidSound(a,false))game.cues.push_back(*sound);}
    void pyramidAct(Action a){
        using A=Action;
        auto s=pyramidSound(a,true);
        if(game.scene==Scene::pyramidHall){
            if(a==A::doomTalk)game.speakNext();
            else if(a==A::doomGo)game.hallPrimary();
            else if(a==A::doomReturn){
                if(game.hall.retiring)game.hall.retiring=false;
                else openAtlas(atlas.parent);
            }else if(a==A::doomRetire)game.hall.retiring=true;
            else if(a>=A::doomCard0 && a<=A::doomCard3 && !game.hall.retiring)game.pickCard(int(a)-int(A::doomCard0));
        }else if(game.scene==Scene::lawn && game.pyramidDay() && game.paused){
            if(a==A::doomQuit)game.leavePyramid=true;
            if(a==A::doomCancel)game.leavePyramid=false;
            if(a==A::doomConfirm && game.leavePyramid){
                game.profile.run.lose();game.showPyramid();openAtlas(atlas.parent);
            }
        }
        if(s)game.cues.push_back(*s);
        focus=0;drag=false;sync();
    }
    void pyramidPreview(int i,double x,double y,double age){
        // Keep the camel's three panels together in front of the lineup.
        int id=i==5?0:game.pyramid.pool[i];
        for(int j=1;j<4;++j)if(game.pyramid.pool[j]==1){
            if(i==4)id=1;
            else if(i==j)id=game.pyramid.pool[4];
        }
        if(i==5 && std::find(game.pyramid.pool.begin(),game.pyramid.pool.end(),1)!=game.pyramid.pool.end())return;
        auto z=doomTypes[id];
        if(z.armor==4){
            constexpr int panels[]={camelHeadNormIdle,camelHumpNormIdle,camelTailNormIdle};
            for(int j=0;j<3;++j){
                auto px=x-10+j*camelGap;
                fieldImage(walkerShadow,px,y+38,64,24);
                actor(panels[j],age+1+j*camelPhase,px,y+43,false,walkerZoom);
            }
        }else{
            fieldImage(walkerShadow,x,y-5,95,34);
            actor(z.armor==1?mummyConeIdle:z.armor==2?bucketMummyIdle:z.armor==5?explorerIdle:
                  z.armor==7?raiserIdle:z.armor==8?pharaohIdle:z.ra?raIdle:mummyIdle,age+i*.37,x,y,false,walkerZoom);
        }
    }
    void pyramidStrip(Graphics& g,int id,RectF r){
        float inset=float(get(id)->GetWidth());
        overlay(id,{r.X,r.Y,inset,r.Height},false);
        overlay(id+1,{r.X+inset-1,r.Y,r.Width-2*inset+2,r.Height},false);
        overlay(id+2,{r.GetRight()-inset,r.Y,inset,r.Height},false);
    }
    // Compose each card on a small transparent surface at the current
    // resolution. Only its width changes during the flip.
    struct HallArt : PacketArt {int variant=-1;std::wstring text;};
    std::array<HallArt,5> pyramidCards;
    std::array<HallArt,3> pyramidKeys;
    std::vector<uint32_t> turningPixels;
    void blitCard(HallArt& base,float cx,float y,float fx,float fy){
        int w=std::max(1,int(std::lround(base.width*fx))),h=std::max(1,int(std::lround(base.height*fy)));
        int left=int(std::lround(viewport.x+cx*viewport.scale))-w/2,top=int(std::lround(viewport.y+(y-6*fy)*viewport.scale));
        auto pixels=static_cast<uint32_t*>(base.bits);
        if(w!=base.width || h!=base.height){
            turningPixels.resize(size_t(w)*h);
            SpritePixels::scale(pixels,base.width,base.height,base.width,turningPixels.data(),w,h);
            pixels=turningPixels.data();
        }
        int l=std::max(0,int(actorClip.left)-left),r=std::min(w,int(actorClip.right)-left);
        if(l>=r)return;
        for(int j=std::max(0,int(actorClip.top)-top);j<std::min(h,int(actorClip.bottom)-top);++j)
            SpritePixels::over(static_cast<uint32_t*>(framebuffer.bits)+size_t(top+j)*framebuffer.width+(left+l),
                               pixels+size_t(j)*w+l,r-l);
    }
    void pyramidButton(const Button& b,int i){
        if(b.action==Action::doomTalk || (b.action>=Action::doomCard0 && b.action<=Action::doomCard3))return;
        auto& layer=pyramidKeys[std::min(i,2)];
        bool hot=b.enabled && (keyboard?focus==i:within(b.box,mouseX,mouseY));
        int variant=int(b.action)*8+int(b.enabled)*4+int(hot)*2+int(hot && pressed==b.action);
        auto r=b.box;
        auto w=int(std::ceil((r.Width+8)*viewport.scale)),h=int(std::ceil((r.Height+8)*viewport.scale));
        if(layer.variant!=variant || layer.width!=w || layer.height!=h || layer.scale!=viewport.scale || layer.text!=b.text){
            layer.text=b.text;layer.variant=variant;layer.scale=viewport.scale;
            layer.resize(w,h);Graphics canvas(layer.bitmap.get());quality(canvas);canvas.Clear(Color(0,0,0,0));
            canvas.ScaleTransform(layer.scale,layer.scale);canvas.TranslateTransform(4-r.X,4-r.Y);
            button(canvas,b,i);
        }
        stampPacket(framebuffer,layer,r.X-4,r.Y-4);
    }
    // Avoid the GDI+ PNG stretch inside a transformed card. Pixels are
    // premultiplied and the same face is reused across all four choices.
    void cardPicture(HallArt& base,int id,RectF box,bool preserve=true){
        auto& image=*pictures.try_emplace(id,id).first->second.image;
        if(preserve){
            float f=std::min(box.Width/image.GetWidth(),box.Height/image.GetHeight());
            float w=image.GetWidth()*f,h=image.GetHeight()*f;
            box={box.X+(box.Width-w)*.5f,box.Y+(box.Height-h)*.5f,w,h};
        }
        int x=int(std::lround((93+box.X)*base.scale)),y=int(std::lround((6+box.Y)*base.scale));
        int w=std::min(base.width-x,int(std::max(1L,std::lround(box.Width*base.scale))));
        int h=std::min(base.height-y,int(std::max(1L,std::lround(box.Height*base.scale))));
        if(x<0 || y<0 || w<=0 || h<=0)return;
        auto& decoded=art[id];decoded.scale(image,w,h);
        for(int j=0;j<h;++j)SpritePixels::over(static_cast<uint32_t*>(base.bits)+size_t(y+j)*base.width+x,
                                               decoded.data.data()+size_t(j)*w,w);
    }
    void drawPyramidCard(int i){
        auto& h=game.hall;
        auto r=pyramidCard(i);
        int k=h.cards[i];
        bool active=h.choice==i;
        bool hot=!h.retiring && !h.dialogue && (keyboard?focus==i+2:within(r,mouseX,mouseY));
        double t=h.age-h.slide-i*.045;
        float deal=float(std::clamp(t/.34,0.,1.));
        float turn=float(std::clamp((t-.30)/.29,0.,1.));
        float sx=std::max(.028f,std::abs(std::cos(3.14159265f*turn)));
        float rise=active?float(std::sin(std::min(1.,(h.age-h.flip)/.16)*1.5707963)*17):hot?6.f:0;
        if(deal<=0)return;
        auto& base=pyramidCards[turn<.5f?4:i];
        int variant=turn<.5f?0:4*(k+4)+(active?2:hot?1:0);
        if(variant!=base.variant || base.scale!=viewport.scale){
            base.scale=viewport.scale;base.variant=variant;
            base.resize(int(std::ceil(186*base.scale)),int(std::ceil(290*base.scale)));
            Graphics g(base.bitmap.get());quality(g);g.Clear(Color(0,0,0,0));
            g.ScaleTransform(base.scale,base.scale);g.TranslateTransform(93,6);
            GraphicsPath path;rounded(path,{-85,7,174,275},15);
            SolidBrush drop(Color(121,25,11,2));g.FillPath(&drop,&path);
            cardPicture(base,turn<.5f?doomCardBack:doomCardFace,{-87,0,174,275},false);
            if(turn>=.5f){
                const auto brown=Color(255,86,45,19);
                auto name=k>=0?names[k]:k==Game::moreSun?L"Sun":k==Game::moreFood?L"Plant Food":L"Lawn Mower";
                label(g,name,{-80,49,160,32},k==8 || k==10 || k==5 || k==4?18:21,brown);
                cardPicture(base,k>=0?portraits[k]:k==Game::moreSun?doomCardSun:k==Game::moreFood?doomCardPlantfood:doomCardMower,{-68,83,136,100});
                if(k>=0){
                    cardPicture(base,doomCardSun,{-42,189,35,35});
                    label(g,std::to_wstring(Game::seed(k).cost),{-7,188,58,37},25,brown);
                }else label(g,L"+"+std::to_wstring(k==Game::moreSun?Game::sunReward:1),{-69,189,138,35},26,brown);
                label(g,std::to_wstring(i+1),{44,15,28,30},19,Color(220,132,69,16));
                if(active || hot){
                    if(active){
                        GraphicsPath trim;rounded(trim,{-89,-2,178,279},12);Pen glow(Color(245,255,239,69),5);g.DrawPath(&glow,&trim);
                    }
                    for(int corner=0;corner<4;++corner){
                        auto box=g.Save();
                        g.TranslateTransform(corner==1 || corner==2?91.f:-91.f,corner<2?-4.f:279.f);
                        g.RotateTransform(corner*90.f);drawImage(g,doomActiveState,0,0,43,41);
                        g.Restore(box);
                    }
                }
            }
        }
        blitCard(base,512+(r.X+87-512)*deal*(2-deal),r.Y-rise+235*(1-deal)*(1-deal),sx*(.7f+.3f*deal),.7f+.3f*deal);
    }
    // The panel, status numbers and seed bank only change between turns.
    // Keep these pixels separate from the cards and the moving prize.
    struct PyramidBackdrop {
        int width,height;
        PyramidRun run;
        bool hasSpeech,record,sunBonus;
        bool operator==(const PyramidBackdrop&) const = default;
    };
    ScaledPicture pyramidBase;
    std::array<ScaledPicture,11> collection;
    static void makePyramidBase(ScaledPicture& base,int width,int height){
        if(base.width==width && base.height==height)return;
        base.width=width;base.height=height;
        base.data.resize(size_t(width)*height);
        Bitmap canvas(width,height,width*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(base.data.data()));
        Graphics g(&canvas);quality(g);g.Clear(Color(0,0,0,0));position(g,Layout(width,height));
        shade(g,105);
        wood(g,{62,43,900,686});
        panel(g,{89,116,846,502},Color(255,103,66,38),Color(255,66,38,23),Color(255,90,47,21),17,4);
    }
    void pyramidPacket(int id,RectF r){
        int w=std::max(1L,std::lround(r.Width*viewport.scale)),h=std::max(1L,std::lround(r.Height*viewport.scale));
        auto& item=collection[id];
        if(item.width!=w || item.height!=h){
            auto& packet=packetImage(id,0);
            item.width=w;item.height=h;item.data.resize(size_t(w)*h);
            SpritePixels::scale(static_cast<uint32_t*>(packet.bits),packet.width,packet.height,packet.width,item.data.data(),w,h);
        }
        int x=std::lround(viewport.x+r.X*viewport.scale),y=std::lround(viewport.y+r.Y*viewport.scale);
        int l=std::max(int(actorClip.left)-x,0),end=std::min(w,int(actorClip.right)-x);
        if(l>=end)return;
        for(int row=std::max(0,int(actorClip.top)-y);row<std::min(int(actorClip.bottom)-y,h);++row)
            SpritePixels::over(static_cast<uint32_t*>(framebuffer.bits)+size_t(y+row)*framebuffer.width+(x+l),item.data.data()+size_t(row)*w+l,end-l);
    }
    Surface pyramidPanel;
    std::optional<PyramidBackdrop> previousPyramid;
    void paintPyramidPanel(Graphics& g){
        using R=PyramidRun;
        auto& h=game.hall;
        auto& run=game.profile.run;
        makePyramidBase(pyramidBase,framebuffer.width,framebuffer.height);
        SpritePixels::over(static_cast<uint32_t*>(framebuffer.bits),pyramidBase.data.data(),framebuffer.width*framebuffer.height);
        auto heading=run.state==R::idle?doomTextEgyptTitleWelcome:run.state==R::draft?doomTextTitlePickReward:
                     run.state==R::failed?doomTextTitleLevelFailed:run.state==R::cleared?doomTextTitleLevelComplete:
                     run.state==R::over?doomTextTitleGameOver:doomTextTitleStartLevel;
        title(g,game.pyramidText(heading),{86,53,852,61},run.state==R::draft?34:39);
        auto stat=[&](float x,int id,const wchar_t* word,int value){
            overlay(id,{x,139,44,43});
            label(g,word,{x+46,134,140,25},18,Color(255,255,214,144),true,StringAlignmentNear);
            title(g,std::to_wstring(value),{x+43,155,54,33},26);
        };
        stat(129,doomRedX,doomTextLivesLeft,run.lives);
        stat(328,doomMower,doomTextMowersLeft,std::popcount(unsigned(run.mowers)));
        stat(527,doomPlantfoodIcon,doomTextPlantfood,run.leaves);
        stat(726,doomMilestoneIcon,doomTextHighest,run.record);
        overlay(doomDivider,{113,194,798,2},false);
        if(run.state!=R::draft){
            bool paid=run.state==R::over || run.state==R::cleared;
            std::wstring line=run.state==R::over?doomTextYourReward:
                run.state==R::cleared && run.round%doomLevelsPerCheckpoint==0?doomTextMilestoneReached:
                run.state==R::cleared && h.freshRecord?doomTextNewHighestLevelReached:
                run.state==R::cleared?doomTextYouHaveBeenRewarded:game.levelName();
            title(g,line,{413,223,464,57},30);
            pyramidStrip(g,doomRewardBackgroundLeft,{447,295,396,108});
            auto ink=Color(255,100,50,16);
            if(paid){
                overlay(doomCoinMidsize,{533,315,68,68});
                label(g,std::to_wstring(run.payout()),{596,307,166,78},47,ink);
            }else{
                overlay(doomCardSun,{483,316,66,65});
                label(g,std::to_wstring(50+run.bonus+(game.profile.extraSun()?originalSun:0)),{552,309,86,76},37,ink);
                overlay(doomCardPlantfood,{649,316,75,65});
                label(g,std::to_wstring(run.leaves),{737,309,64,76},37,ink);
            }
            int checkpoint=(run.completed()/doomLevelsPerCheckpoint+1)*doomLevelsPerCheckpoint;
            label(g,std::wstring(doomTextNextMilestone)+L"  "+std::to_wstring(checkpoint),
                  {440,416,410,52},24,Color(255,255,211,115));
        }
        if(!h.dialogue){
            pyramidStrip(g,doomChooserSeedbankBackgroundLeft,{111,511,802,90});
            float w=std::min(105.f,769.f/run.packets());
            for(int j=0;j<run.packets();++j){
                RectF box{512+(j-run.packets()*.5f)*w+1,556-w*.31f,w-2,w*.62f};
                pyramidPacket(run.packet(j),box);
            }
        }
    }
    void drawPyramid(Graphics& g){
        using R=PyramidRun;
        auto& h=game.hall;
        auto& run=game.profile.run;
        PyramidBackdrop now{framebuffer.width,framebuffer.height,run,h.dialogue!=0,h.freshRecord,game.profile.extraSun()};
        const size_t bytes=size_t(now.width)*now.height*4;
        if(!previousPyramid || *previousPyramid!=now){
            std::memcpy(framebuffer.bits,backdrop.bits,bytes);
            paintPyramidPanel(g);
            pyramidPanel.resize(now.width,now.height);
            std::memcpy(pyramidPanel.bits,framebuffer.bits,bytes);previousPyramid=now;
        }else std::memcpy(framebuffer.bits,pyramidPanel.bits,bytes);
        if(run.state==R::draft){
            for(int i=0;i<int(h.cards.size());++i)drawPyramidCard(i);
            if(h.choice>=0 && h.cards[h.choice]<0 && !h.dialogue){
                int item=h.cards[h.choice];
                std::wstring desc=item==Game::moreSun?doomTextRewardSunDesc:
                     item==Game::moreFood?doomTextRewardPlantfoodDescSingular:doomTextRewardMowerDescSingular;
                auto at=desc.find(L"%d");
                if(at!=std::wstring::npos)desc.replace(at,2,std::to_wstring(Game::sunReward));
                panel(g,{207,467,610,39},Color(255,100,66,37),Color(255,65,38,22),Color(255,238,181,66),10,2);
                label(g,desc,{213,467,598,39},20,Color(255,255,240,184));
            }
        }else{
            bool paid=run.state==R::over || run.state==R::cleared;
            int art=paid?doomTreasureChest:run.state==R::failed?lostBrain:pyramidActivator;
            float lift=float(std::sin(h.age*2.75)*3);
            overlay(art,{164,229+lift,242,236});
        }
        if(h.dialogue){
            narrator(g);
        }
        if(h.retiring){
            shade(g,163);card(g,{208,181,608,368});
            title(g,doomTextExitHeader,{235,205,554,66},36);
            label(g,doomTextExitBody,{260,268,504,91},24,Color::White,true,StringAlignmentCenter,true);
            pyramidStrip(g,doomCoinrewardBackgroundLeft,{414,373,196,40});
            fit(g,doomCoinMidsize,{400,367,50,50});
            label(g,std::to_wstring(run.payout()),{442,367,165,46},28,Color(255,100,50,16));
        }
    }
