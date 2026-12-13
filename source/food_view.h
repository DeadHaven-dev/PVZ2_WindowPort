// Included inside View. The bank lives in screen coordinates, pickups on the board.
    // ARM 4234f8 and 42249c. Only the unlocked sockets are drawn.
    RectF foodBox() const {return {5-fieldShift(),675,206.f-24.f*(5-game.foodCapacity()),88};}
    std::wstring lessonHint() const {
        if(game.practice==Game::Practice::carrier)
            return game.leaves.empty()?foodAdvice[3]:game.food?L"":foodAdvice[4];
        if(game.practice==Game::Practice::aim)return foodAdvice[0];
        if(game.food)return game.practice==Game::Practice::bucket?foodAdvice[2]:foodAdvice[1];
        return {};
    }
    RectF plusBox() const {
        auto tray=foodBox();
        return {tray.X+tray.Width+2,tray.Y+16,57,57};
    }
    RectF priceBox() const {
        auto btn=plusBox();
        return {btn.X-34,btn.Y-146,125,146};
    }
    void drawFood(Graphics& g){
        auto r=foodBox();
        bool held=game.selected==Kind::food;
        int tone=game.food && !game.planning?256:128;
        overlayOn(framebuffer,game.foodCapacity()==3?foodTray3:foodTray4,r,false,tone);
        if(game.foodShop() && !game.planning){
            bool pressed=game.confirmFood || (down && within(plusBox(),mouseX,mouseY));
            overlayOn(framebuffer,pressed?buyCoinDown:buyCoin,plusBox(),false,
                      game.food<game.foodCapacity() && (!game.buyDrill() || game.giftReady())?256:128);
            if(game.freeLesson){
                // ARM 17b940 spreads five coin_gold_fake from (240,400,0)
                // through 180 degrees. 1d30b8 supplies a one-second curve 3.
                if(!game.giftReady()){
                    double t=game.giftAge;
                    double u=std::min(1.,t/Game::giftFan),f=u*(2-u);
                    double v=std::max(0.,(t-Game::giftFan)/(Game::giftEnd-Game::giftFan)),bank=v*(2-v);
                    for(int i=1;i<=5;++i){
                        double angle=(.5+i/6.)*3.14159265359;
                        auto q=onScreen(Game::left+(40+100*f*std::sin(angle))*Game::boardUnit,
                                        (400+100*f*std::cos(angle))*Game::rowUnit);
                        actor(goldCoin,t,std::lerp(double(q.X),710.+fieldShift(),bank),
                              std::lerp(double(q.Y),62.,bank),false,.78*std::lerp(double(fieldZoom()),1.,bank));
                    }
                }else if(!game.confirmFood){
                    auto b=plusBox();overlay(lessonArrow,{b.X-5,b.Y-58+float(std::sin(game.time*6)*5),65,50});
                }
            }
            if(game.confirmFood){
                auto b=priceBox();overlay(foodBuyConfirmation,b);
                label(g,L"1,000",{b.X+40,b.Y+94,72,32},23,Color(255,82,51,16));
            }
        }
        // +f8 is a count of pending pickups, used as a boolean in
        // 421b88. Only the last active socket shows the hollow ring.
        bool pending=game.fillingBank();
        for(int i=0;i<game.food;++i){
            bool filling=pending && i==game.food-1;
            float sx=r.X+75.f+24*i,sy=r.Y+32.f;
            if(filling)overlay(foodBankFillingSlot,{sx-3,sy-2,30,30});
            else overlay(foodBankFilledSlot,{sx,sy,25,25});
        }
        if(int alpha=game.leafFlash())overlayOn(framebuffer,foodBankCollect,{r.X+1,r.Y+1,80,80},false,256,alpha);
        if(held)overlay(foodButtonDown,{r.X+12,r.Y+12,61,64});
        else overlayOn(framebuffer,foodButton,{r.X+17,r.Y+17,53,56},false,tone);
        for(auto& leaf:game.leaves){
            if(leaf.travel>=0 && leaf.slot<0)continue;
            auto q=onScreen(leaf.x,leaf.y);
            double v=leaf.progress();
            double x=std::lerp(double(q.X),r.X+87.+24*std::max(0,leaf.slot),v);
            double y=std::lerp(double(q.Y),r.Y+44.,v);
            double alpha=leaf.opacity(game.practicing());
            double size=fieldZoom();
            actor(leafPickup,leaf.age,x,y+101*size,false,size,true,false,nullptr,false,int(alpha*256));
            if(game.practicing() && leaf.travel<0)
                overlay(lessonArrow,{q.X-34,q.Y-105+float(std::sin(game.time*7)*6),68,53});
        }
        if(game.practicing() && game.food && !game.paused && game.practice!=Game::Practice::carrier){
            auto p=held?onScreen(Game::cx(Game::demoTile),Game::cy(Game::demoTile)-40):PointF(r.X+44,r.Y);
            overlay(lessonArrow,{p.X-34,p.Y-61+float(std::sin(game.time*7)*6),68,53});
        }
        if(held && !game.paused){
            auto p=keyboard?onScreen(Game::cx(cursorTile),Game::cy(cursorTile)):PointF(mouseX,mouseY);
            overlay(foodCursor,{p.X-28,p.Y-32,56,59});
        }
    }
    void boostedPlant(const Plant& p,int t,int& id,double& anim){
        if(p.boost<0){
            if(p.shield>0)id=Game::nutArmorPose(p.shield);
            else if(p.fading>0 && p.kind==Kind::nut){id=nutOff;anim=nutOffFrames/30.-p.fading;}
            if(p.fading>0)actor(foodEnd,foodEndDuration-p.fading,Game::cx(t),Game::cy(t)+59,false,1,false);
            return;
        }
        int fx=p.boost<foodStartDuration?foodStart:foodGlow;
        actor(fx,fx==foodStart?p.boost:p.boost-foodStartDuration,Game::cx(t),Game::cy(t)+59);
        anim=p.boost;
        auto sequence=[&](int intro,int main,int tail,int first,double length){
            if(anim<first/30.)id=intro;
            else if((anim-=first/30.)<length)id=main;
            else{id=tail;anim-=length;}
        };
        switch(p.kind){
        case Kind::twinSun:sequence(doubleSunStart,doubleSunFood,doubleSunEnd,int(doubleSunStartDuration*30),doubleSunSeconds);break;
        case Kind::coco:id=cocoFood;break;
        case Kind::bean:id=beanFood;break;
        case Kind::snap:id=snapFood;break;
        case Kind::spike:{
            id=spikeFood;
            double x=Game::cx(t),y=Game::cy(t)+18;
            for(int c=0;c<9;++c)if(c!=t%9){
                double wave=anim-std::abs(c-t%9)*.07;
                if(wave>=0)actor(spikeTrail,wave,Game::cx(t/9*9+c),y);
            }
            if(anim<spikeUpDuration)actor(spikeUp,anim,x,y,false,1,false);
            else if(anim<spikeBoost-spikeDownDuration)actor(spikeSaw,anim-spikeUpDuration,x,y);
            else actor(spikeDown,anim-spikeBoost+spikeDownDuration,x,y,false,1,false);
            break;
        }
        case Kind::kernel:id=kernelFood;break;
        case Kind::melon:id=melonFood;break;
        case Kind::three:id=threeFood;break;
        case Kind::pea:id=peaRapid;break;
        case Kind::bloomerang:
            if(anim<boomerOnFrames/30.)id=boomerOn;
            else if(anim<(boomerOnFrames+boomerFoodFrames)/30.){id=boomerFood;anim-=boomerOnFrames/30.;}
            else if(anim<Game::burstEnd){id=boomerHold;anim-=(boomerOnFrames+boomerFoodFrames)/30.;}
            else {id=boomerOff;anim-=Game::burstEnd;}
            break;
        case Kind::repeater:
            if(anim+1e-7<twinSeconds)id=twinBoost;
            else {id=twinFinish;anim=std::max(0.,anim-twinSeconds);}
            break;
        case Kind::flower:sequence(flowerOn,flowerBoost,flowerOff,flowerOnFrames,flowerSeconds);break;
        case Kind::mine:sequence(mineOn,mineBoost,mineOff,mineOnFrames,mineBoostFrames/30.);break;
        case Kind::nut:
            if(anim<nutOnFrames/30.)id=nutOn;
            else {id=nutArmor1;anim-=nutOnFrames/30.;}
            break;
        case Kind::iceberg:id=icePlantBoost;break;
        case Kind::bonk:sequence(choyPlantfoodOn,choyPlantfood,choyPlantfoodOff,choyPlantfoodOnFrames,
                                flurryRepeat*choyPlantfoodFrames/30.);break;
        case Kind::cabbage:id=cabbageBoost;break;
        default:break;
        }
    }
    void graveArt(int tile){
        if(game.graves[tile]<=0)return;
        int ids[]{tomb0,tomb1,tomb2,tomb3,tomb4};
        double x=Game::cx(tile),y=Game::cy(tile);
        fieldImage(plantShadow,x,y+33,94,38);
        double left=game.rising[tile]/Game::riseDuration;
        double bury=game.plants[tile].kind==Kind::buster?easeInOut(game.plants[tile].age/busterTime):0.;
        actor(ids[Game::graveState(game.graves[tile])],0,x,y+35+bury*9,false,(1-.92*left*left)*(1-.38*bury),false,game.graveFlash[tile]>0,nullptr,false,
              int(256*std::clamp((1.-bury)*6,0.,1.)));
    }
    void sandArt(const Zombie& z,bool front){
        bool intro=z.wind+1.e-8<Game::stormIntro;
        int id=intro?(front?sandTopIntro:sandRearIntro):(front?sandTopLoop:sandRearLoop);
        actor(id,intro?z.wind:std::max(0.,z.wind-Game::stormIntro),z.x,Game::cy(z.row*9)+43,false,1,!intro);
    }
    void sandAfter(int row,bool front){
        for(const auto& s:game.sandFades)if(s.row==row)
            actor(front?sandTopOutro:sandRearOutro,s.age,s.x,Game::cy(row*9)+43,false,1,false);
    }
    // A Plant Food burst can put dozens of spinning missiles on screen.
    // Sample each original sprite once per destination pixel. A one-pixel
    // transparent border keeps bilinear filtering smooth at the silhouette.
    std::map<int,ScaledPicture> missiles;
    template<int id> void spinShot(double x,double y,double width,double angle){
        fieldSpin(id,x,y,width,shotHeight<id>(width),angle);
    }
    void fieldSpin(int id,double x,double y,double w,double h,double angle){
        auto center=onScreen(x,y);
        double px=viewport.x+center.X*viewport.scale-.5,py=viewport.y+center.Y*viewport.scale-.5;
        double scale=fieldZoom()*viewport.scale;
        w*=scale;h*=scale;
        if(w<.5 || h<.5)return;
        double c=std::cos(angle),s=std::sin(angle);
        double dx=.5*(std::abs(w*c)+std::abs(h*s))+1,dy=.5*(std::abs(w*s)+std::abs(h*c))+1;
        int l=std::max(int(std::floor(px-dx)),int(actorClip.left)),r=std::min(int(std::ceil(px+dx)),int(actorClip.right));
        int t=std::max(int(std::floor(py-dy)),int(actorClip.top)),b=std::min(int(std::ceil(py+dy)),int(actorClip.bottom));
        if(l>=r || t>=b)return;
        auto& source=missiles[id];
        if(!source.width){
            auto& bitmap=*pictures.try_emplace(id,id).first->second.image;
            int sw=int(bitmap.GetWidth()),sh=int(bitmap.GetHeight());
            ScaledPicture pic;pic.scale(bitmap,sw,sh);
            source.width=sw+2;source.height=sh+2;
            source.data.resize(size_t(sw+2)*(sh+2));
            for(int row=0;row<sh;++row)
                std::copy_n(pic.data.data()+row*sw,sw,source.data.data()+(row+1)*(sw+2)+1);
        }
        double du=(source.width-2)*65536./w,dv=(source.height-2)*65536./h;
        samplePose(source.data.data(),source.width,source.height,px,py,l,t,r,b,c*du,s*du,-s*dv,c*dv,256);
    }
    // Inverse 16.16 affine map, centered on the source bitmap.
    void samplePose(const uint32_t* src,int stride,int height,double px,double py,
                    int l,int t,int r,int b,double ax,double ay,double bx,double by,int alpha){
        int xstep=int(std::lround(ax)),ystep=int(std::lround(bx));
        const auto zero=_mm_setzero_si128();
        for(int row=t;row<b;++row){
            auto dst=static_cast<uint32_t*>(framebuffer.bits)+size_t(row)*framebuffer.width;
            int u=(stride-1)*32768+int(std::lround((l-px)*ax+(row-py)*ay));
            int v=(height-1)*32768+int(std::lround((l-px)*bx+(row-py)*by));
            for(int i=l;i<r;++i,u+=xstep,v+=ystep){
                if(unsigned(u>>16)>=unsigned(stride-1) || unsigned(v>>16)>=unsigned(height-1))continue;
                auto p=src+(v>>16)*stride+(u>>16);
                auto a=_mm_loadl_epi64(reinterpret_cast<const __m128i*>(p));
                auto b=_mm_loadl_epi64(reinterpret_cast<const __m128i*>(p+stride));
                auto vertical=SpritePixels::interpolate(_mm_unpacklo_epi8(a,zero),_mm_unpacklo_epi8(b,zero),(v>>8)&255);
                auto pixel=SpritePixels::interpolate(vertical,_mm_srli_si128(vertical,8),(u>>8)&255);
                if(alpha<256)pixel=_mm_srli_epi16(_mm_mullo_epi16(pixel,_mm_set1_epi16(short(alpha))),8);
                auto out=SpritePixels::blendPairs(pixel,SpritePixels::unpack(dst[i]));
                dst[i]=_mm_cvtsi128_si32(_mm_packus_epi16(out,zero));
            }
        }
    }
    void mowerKnockdown(const MowerImpact& hit){
        using namespace gameData;
        unsigned frame=animationFrame(hit.age,30);
        if(frame>=std::size(mowerPoses))return;
        const auto& p=mowerPoses[frame];
        if(!p.alpha)return;
        auto& clip=clips.try_emplace(hit.clip,hit.clip).first->second;
        double scale=fieldZoom()*viewport.scale;
        int w=std::max(2,int(std::lround(clip.width*walkerZoom*scale)));
        int h=std::max(2,int(std::lround(clip.height*walkerZoom*scale)));
        auto& victim=spriteCache.get(hit.clip,clip,clip.index(hit.phase,true),w,h,false);
        // Place the rig in the PAM's 125x202 slot, keeping its feet registered
        // to the live walk pose at contact. One source unit is 0.6 lawn units.
        auto foot=onScreen(hit.x,Game::cy(hit.row*9)+walkerFoot);
        constexpr double slotX=62.5,slotY=202.;
        auto& first=mowerPoses[0];
        double x=(clip.width*.5-clip.pivotX)*walkerZoom+.6*slotX;
        double y=(clip.height*.5-clip.pivotY)*walkerZoom+.6*slotY;
        double px=viewport.x+foot.X*viewport.scale-.5+
            scale*(p.a*x+p.b*y+.6*(p.x-first.x-first.a*slotX-first.b*slotY));
        double py=viewport.y+foot.Y*viewport.scale-.5+
            scale*(p.c*x+p.d*y+.6*(p.y-first.y-first.c*slotX-first.d*slotY));
        double dx=.5*(std::abs(p.a*w)+std::abs(p.b*h))+1,dy=.5*(std::abs(p.c*w)+std::abs(p.d*h))+1;
        int l=std::max(int(std::floor(px-dx)),int(actorClip.left)),r=std::min(int(std::ceil(px+dx)),int(actorClip.right));
        int t=std::max(int(std::floor(py-dy)),int(actorClip.top)),b=std::min(int(std::ceil(py+dy)),int(actorClip.bottom));
        if(l>=r || t>=b)return;
        double q=65536./(p.a*p.d-p.b*p.c);
        samplePose(victim.pixels.data(),w,h,px,py,l,t,r,b,p.d*q,-p.b*q,-p.c*q,p.a*q,p.alpha);
    }
    // The 95-unit launch height is a gameplay coordinate. Start the visible
    // shot at the cup on the PAM release frame, easing into the original arc
    // over its first quarter. Plant Food uses separate launch poses.
    static void fromSling(double& x,double& y,double u,Kind plant){
        if(u>=.25)return;
        const auto& look=lawnPlants[int(plant)];
        // Cup centers relative to the imported idle pivot, before lawn scale.
        double dx=plant==Kind::melon?48.:46.;
        double dy=plant==Kind::cabbage?-85.:plant==Kind::kernel?-120.:-90.;
        double weight=(1.-4*u)*(1.-4*u);
        x+=(look.offset+dx*look.zoom-15*Game::boardUnit)*weight;
        y+=(look.foot+dy*look.zoom-26+95*Game::rowUnit)*weight;
    }
    void drawLobs(){
        for(const auto& b:game.flyingBones){
            double u=std::clamp(b.age/Game::boneTime,0.,1.);
            double x=std::lerp(b.x,Game::cx(b.tile),u),y=std::lerp(b.y,Game::cy(b.tile)+23,u);
            fieldImage(peaShadow,x,y+33*(1-u),33,12);
            spinShot<boneShot>(x,y-4*163*u*(1-u),18,b.spin*b.age-.7330382858376184);
        }
        for(const auto& m:game.missiles){
            using K=Game::Payload;
            double u=std::clamp(m.age/m.flight,0.,1.);
            double x=std::lerp(m.x,m.endX,u),y=std::lerp(m.y,m.endY,u);
            if(m.kind!=K::heavy && m.kind!=K::storm)fromSling(x,y,u,m.melon()?Kind::melon:Kind::kernel);
            double scale=m.scale;
            fieldImage(peaShadow,x,std::lerp(m.ground,Game::cy(m.row*9)+26,u),m.melon()?46:24,m.melon()?15:8);
            y-=m.arc*u*(1-u);
            if(y<-36)continue;
            double angle=m.angle+m.spin*m.age;
            if(m.melon())spinShot<melonMissile>(x,y,49*scale,angle);
            else if(m.kind==K::kernel)spinShot<kernelMissile>(x,y,19*scale,angle);
            else spinShot<butterMissile>(x,y,27*scale,angle);
        }
        for(const auto& a:game.cabbages){
            double u=std::clamp(a.age/a.flight,0.,1.);
            double x=std::lerp(a.x,a.destX,u),y=a.heightAt(u);
            if(!a.heavy)fromSling(x,y,u,Kind::cabbage);
            fieldImage(peaShadow,x,std::lerp(a.ground,a.endGround,u),42,13);
            if(y<-60)continue;
            if(a.heavy)actor(heavyCabbage,a.age,x,y+47);
            else spinShot<cabbageBall>(x,y,34,a.angle+a.age*a.spin);
        }
        for(auto& d:game.smashes){
            if(d.clip==tossStroke)turnedActor(d.clip,d.age,d.x,d.y,.39,.39,d.angle);
            else if(d.clip==electrocute && d.age*30+1e-6>=electrocuteFrames)
                actor(ashFall,std::max(0.,d.age-electrocuteFrames/30.),d.x,d.y,false,1,false);
            else actor(d.clip,d.age,d.x,d.y,false,1,false,false,nullptr,false,d.clip==boneRise?167:256);
        }
    }
    void drawSprouts(){
        for(auto& m:game.sprouts){
            double u=std::clamp(m.age/Game::sproutTime,0.,1.);
            double x=std::lerp(Game::cx(m.source),Game::cx(m.tile),u);
            double y=std::lerp(Game::cy(m.source),Game::cy(m.tile),u);
            fieldImage(plantShadow,x,y+26,66,22);
            // Plant::Draw at 0x3a0d60. Spin is built into plantfood3.
            actor(mineFly,m.age,x,y+31-Game::sproutPeak*std::sin(3.141592653589793*u),false,1,false);
        }
    }
