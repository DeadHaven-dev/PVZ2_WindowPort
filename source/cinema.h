// View methods for the IntroCinemaModule. The expansion supplies the stage and
// rigs. Blocking, cuts and timings here are reconstructed from the walkthrough.
static double easeInOut(double u){
    u=std::clamp(u,0.,1.);
    return u*u*(3.-2.*u);
}
void tint(double opacity,uint32_t color,const Surface* image=nullptr){
    if(opacity<=0)return;
    auto zero=_mm_setzero_si128(),ink=_mm_set1_epi32(color);
    auto tint=_mm_unpacklo_epi8(ink,zero);
    int weight=std::min(256,int(std::lround(opacity*256)));
    for(int y=actorClip.top;y<actorClip.bottom;++y){
        auto row=static_cast<uint32_t*>(framebuffer.bits)+size_t(y)*framebuffer.width;
        auto old=image?static_cast<const uint32_t*>(image->bits)+size_t(y)*image->width:nullptr;
        int x=actorClip.left;
        for(;x+4<=actorClip.right;x+=4){
            auto ptr=reinterpret_cast<__m128i*>(row+x);
            auto src=_mm_loadu_si128(ptr);
            auto target=old?_mm_loadu_si128(reinterpret_cast<const __m128i*>(old+x)):ink;
            auto a=SpritePixels::interpolate(_mm_unpacklo_epi8(src,zero),_mm_unpacklo_epi8(target,zero),weight);
            auto b=SpritePixels::interpolate(_mm_unpackhi_epi8(src,zero),_mm_unpackhi_epi8(target,zero),weight);
            _mm_storeu_si128(ptr,_mm_packus_epi16(a,b));
        }
        for(;x<actorClip.right;++x){
            auto px=SpritePixels::interpolate(SpritePixels::unpack(row[x]),old?SpritePixels::unpack(old[x]):tint,weight);
            row[x]=_mm_cvtsi128_si32(_mm_packus_epi16(px,zero));
        }
    }
}
void loadFlower(Graphics& g,int width,int height,double t,double duration,bool white=false){
    if(white)g.Clear(Color::White);
    else{
        background(backdrop,width,height,loadingGrass,viewport);
        std::memcpy(framebuffer.bits,backdrop.bits,size_t(width)*height*4);
        if(outgoingMenu)tint(1.-easeInOut(t/.4),0,outgoingMenu.get());
    }
    const double u=std::clamp(std::min(t,duration-t)/std::min(1.38,duration*.48),0.,1.);
    if(u<=.005)return;
    double scale=1.02*std::min(1.,u*4);
    actor(loadingPetals,loadingPetalsDuration*u,512,384,false,scale,false);
    actor(loadingFace,t,512,384,false,scale);
}
void egyptBattle(Graphics& g,int width,int height,double t){
    auto& field=fieldSurface(egyptBase,width,height);
    const double scale=viewport.scale*fieldZoom();
    const int shift=int(std::round(104*scale*easeInOut((t+.9)/13.)));
    const double pan=shift/scale;
    auto dst=static_cast<uint32_t*>(framebuffer.bits),src=static_cast<uint32_t*>(field.bits);
    if(actorClip.top || actorClip.left)std::fill_n(dst,size_t(width)*height,0xff171b19);
    for(int y=actorClip.top;y<actorClip.bottom;++y)
        std::memcpy(dst+size_t(y)*width+actorClip.left,src+size_t(y)*field.width+actorClip.left+shift,
                    (actorClip.right-actorClip.left)*4);
    renderingField=true;
    constexpr int garden[][6]={
        {bloomIdle,flowerIdle,flowerIdle,iceIdle,bonkIdle,nutIdle},
        {plantIdle,bloomIdle,flowerIdle,plantIdle,mineReady,bonkIdle},
        {plantIdle,plantIdle,flowerIdle,bloomIdle,torchIdle,0},
        {flowerIdle,bloomIdle,mineReady,mineReady,bonkIdle,0},
        {plantIdle,flowerIdle,iceIdle,bonkIdle,nutIdle,0}
    };
    struct Light {int row,col;double release,drift;};
    constexpr Light lights[]={{3,0,4.90,-32},{4,1,5.23,-41},{1,2,8.34,36},
                              {0,1,9.18,29},{2,2,10.15,40},{0,2,10.67,32}};
    // Start position, rank, clip, fall time. Groups follow the pan into view.
    struct Extra {int row,x,depth,clip;double end;};
    constexpr Extra cast[]={
        {0,803,-7,mummyWalk,4.55},{0,890,6,pharaohWalk,18},{0,1036,-4,mummyCone,16},
        {1,798,-5,mummyCone,2.44},{1,857,9,mummyWalk,4.3},{1,924,-4,mummyBucket,7.8},
        {1,1020,5,mummyWalk,9.57},{1,1132,-4,explorerWalk,16},
        {2,726,-8,mummyCone,2.7},{2,778,7,mummyWalk,4.86},{2,875,0,raWalk,5.55},
        {2,948,-7,mummyBucket,6.18},{2,1030,5,mummyCone,6.69},{2,1086,-5,mummyWalk,7.48},
        {3,672,-8,pharaohWalk,7.02},{3,740,7,explorerWalk,7.06},{3,822,-5,mummyWalk,7.17},
        {3,959,3,mummyCone,10.09},{3,1048,-6,mummyWalk,17},
        {4,741,-6,raWalk,4.95},{4,816,5,mummyCone,8.15},{4,900,-5,explorerWalk,17},
        {4,992,7,mummyBucket,18},{4,1088,-5,mummyWalk,19}
    };
    auto walkX=[&](const Extra& z){
        double age=std::min(t,z.end);
        // Release the walkers from a blocked tile continuously when the plant falls.
        if(z.row==3){
            double x=std::max(666.,z.x-29.*std::min(5.25,age));
            return std::max(536.,x-std::max(0.,age-5.25)*(z.x<780?74.:29.))-pan;
        }
        if(z.row==4){
            age=std::min(age,8.6);
            double speed=z.x<=900?48.:31.;
            double x=std::max(679.,z.x-speed*std::min(4.8,age));
            x=std::max(594.,x-speed*std::clamp(age-4.8,0.,2.1));
            return std::max(496.,x-std::max(0.,age-6.9)*60.)-pan;
        }
        constexpr double stop[]={761,757,645};
        return std::max(stop[z.row],z.x-age*22.)-pan;
    };
    for(int row=0;row<5;++row){
        const double y=Game::cy(row*9);
        auto peaOffset=[&](int col){return row==1?(col==0?.1:.56):row==4?.82:col==1?.26:0.;};
        double front=1200-pan;
        for(auto& z:cast)if(z.row==row && t<z.end){
            double x=walkX(z);
            front=std::min(front,x-19);
            fieldImage(walkerShadow,x,y+34+z.depth,104,38);
        }
        for(int col=0;col<6;++col){
            int id=garden[row][col];if(!id)continue;
            const double x=Game::cx(col)-pan;
            double anim=t+((row+col)%3)*.37;
            bool rapid=row==2 && col==1 && t>=4.45 && t<7.56;
            if(row==3 && col==4 && t>5.25)continue;
            if(row==4 && col==4 && t>4.8)continue;
            if(row==4 && col==3 && t>6.9)continue;
            if(row==3 && id==mineReady && t>=7){
                if(t<7+mineBlastDuration)actor(mineBlast,t-7,x,y+38,false,1.33,false);
                continue;
            }
            if(id==iceIdle && row==4 && t>=8.55){
                if(t<8.55+iceBurstDuration)actor(iceBurst,t-8.55,x,y+29,false,1,false);
                continue;
            }
            fieldImage(plantShadow,x,y+26,104,38);
            if(rapid){id=peaRapid;anim=t-4.45;}
            else if(id==plantIdle){
                double u=std::fmod(t+plantAttackRelease-.36+1.55+peaOffset(col),1.55);
                if(u<plantAttackDuration){id=plantAttack;anim=u;}
            }else if(id==flowerIdle){
                for(auto& s:lights)if(s.row==row && s.col==col){
                    double age=t-s.release+flowerSunRelease;
                    if(age>=0 && age<flowerSunDuration){id=flowerSun;anim=age;}
                }
            }else if(id==bloomIdle){
                double u=std::fmod(t+.19*row,2.14);
                if(u<bloomThrowDuration){id=bloomThrow;anim=u;}
            }else if(id==bonkIdle && front-x<141){
                id=bonkSwing;anim=t;
            }else if(id==nutIdle && t>6)id=nutCrack;
            if(row==2 && col==1 && t>=4.22 && t<7.56+foodEndDuration){
                int clip=t<4.45?foodStart:t<7.56?foodGlow:foodEnd;
                double age=t-(t<4.45?4.22:t<7.56?4.45:7.56);
                actor(clip,age,x,y+62,false,1,clip==foodGlow);
            }
            actor(id,anim,x,y+(garden[row][col]==plantIdle?36:31));
        }
        for(auto& z:cast)if(z.row==row && t<z.end+mummyDieDuration){
            double x=walkX(z),age=t+.25*(z.x%4);
            int id=z.clip;
            bool dead=t>=z.end;
            if(dead){id=mummyDie;age=t-z.end;}
            else if(id==pharaohWalk && row==3 && t>3.8)id=pharaohFree;
            else if(id==mummyWalk && x+pan<=(row==0?762:row==1?758:646))id=mummyEat;
            bool frozen=!dead && row==4 && t>8.6;
            if(frozen)age=8.6+.25*(z.x%4);
            bool flash=!dead && (z.end-t<.09 || (x<front+28 && std::fmod(t+.11*row,.58)<.06));
            actor(id,age,x,y+40+z.depth,false,1,!dead,flash,nullptr,frozen);
        }
        // Launch in field coordinates so that the camera cannot change a shot's speed.
        auto shot=[&](int col,double age){
            if(age<0 || age>2.2)return;
            double x=Game::cx(col)-pan+34+age*530;
            double shotY=y+Game::projectileY;
            if(x>front){
                if(x-front<110)actor(peaSplat,(x-front)/530,front,shotY+17,false,1,false);
            }else if(row==2 && x>Game::cx(4)-pan)actor(fireShot,t,x,shotY+16);
            else fieldShot<peaImage>(x,shotY,29);
        };
        for(int col=0;col<6;++col){
            if(garden[row][col]==plantIdle){
                double age=std::fmod(t+1.55-.36+peaOffset(col),1.55);
                if(row!=2 || col!=1 || t-age<4.45 || t-age>7.56)shot(col,age);
            }else if(garden[row][col]==bloomIdle){
                double u=std::fmod(t+.19*row+2.14-.47,2.14)/2.14;
                double origin=Game::cx(col)-pan;
                actor(bloomShot,t,origin+38+(1040-pan-origin)*4*u*(1-u),y-17-24*std::sin(6.283*u));
            }
        }
        if(row==2)for(int n=0;n<13;++n)shot(1,t-4.74-n*.21);
    }
    for(auto& s:lights){
        double age=t-s.release;
        if(age<0 || age>=2.05)continue;
        double u=std::min(1.,age/.86);
        double x=Game::cx(s.col)-pan+flowerSunX+s.drift*u;
        double y=Game::cy(s.row*9)+std::lerp(flowerSunY,11.,u)-208*u*(1-u);
        sunSprite(age,x,y,Game::sunZoom,1.-easeInOut((age-1.75)/.30));
    }
    renderingField=false;
    if(t>2.21 && t<2.84){
        tint(.46*std::sin(3.14159*(t-2.21)/.63),0xff98ff6e);
    }
    double age=t-(Game::logoAt-Game::battleStart);
    if(age>0){
        float u=float(age<.66?1.-std::exp(-age*7.5)*std::cos(age*11):1.);
        overlay(introLogo,{512-194*u,143-117*u,388*u,234*u});
    }
}
double tunnelZoom(){
    auto& clip=clips.try_emplace(timeTunnel,timeTunnel).first->second;
    return std::max((1024.+2*fieldShift())/(clip.width-4),768./(clip.height-4));
}
void cinema(Graphics& g,int width,int height){
    const double t=game.movieTime;
    if(game.scene==Scene::outro){
        g.Clear(Color::White);
        double zoom=tunnelZoom();
        // During the white flash the first frame is invisible. Queue it if
        // the player advanced through the previous line before it painted.
        if(t<1./60){prepareActor(timeTunnel,zoom);return;}
        auto& clip=clips.at(timeTunnel);
        actor(timeTunnel,t,512,384+zoom*clip.height/2,false,zoom,false,false,&dialogueFrames[timeTunnel]);
        if(t>timeTunnelDuration-.45){
            prepareActor(daveArrive,daveZoom);
            prepareActor(pennyArrive,pennyZoom);
        }
        tint(1-easeInOut(t/.22)*easeInOut((timeTunnelDuration-t)/.3),0xffffffff);
    }else if(game.scene!=Scene::intro){
        loadFlower(g,width,height,t,Game::loadDuration,false);
    }else if(t<4.){
        loadFlower(g,width,height,t,4.);
        tint(easeInOut((t-3.35)/.65),0xff000000);
    }else if(t<Game::battleStart){
        g.Clear(Color::Black);
        Font credit(&daveLettering.family,47,daveLettering.style,UnitPixel);
        StringFormat format;format.SetAlignment(StringAlignmentCenter);format.SetLineAlignment(StringAlignmentCenter);
        SolidBrush ink(Color(BYTE(255*easeInOut((t-4.)/.64)*easeInOut((Game::battleStart-t)/.51)),255,255,255));
        g.DrawString(L"PopCap Games Presents",-1,&credit,RectF(0,307,1024,154),&format,&ink);
        if(!fields.contains(egyptBase))fieldSurface(egyptBase,width,height);
    }else if(t<Game::battleEnd){
        egyptBattle(g,width,height,t-Game::battleStart);
        tint(1-easeInOut((t-Game::battleStart)/.39)*easeInOut((Game::battleEnd-t)/.57),0xff000000);
    }else{
        loadFlower(g,width,height,t-Game::battleEnd,Game::introDuration-Game::battleEnd);
        tint(1-easeInOut((t-Game::battleEnd)/.36),0xff000000);
    }
}
