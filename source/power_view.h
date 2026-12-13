// The three sockets in the original frame are 100 pixels apart.
    RectF powerBox(int n) const {
        return {(game.powerDay()?716:586)+fieldShift()+100*n,674,78,78};
    }
    // Rotate a cached frame about its center, keeping the cache independent
    // of mouse movement, swipe angle and the length of a lightning arc.
    void turnedActor(int id,double phase,double x,double y,double ux,double uy,double angle){
        auto& clip=clips.try_emplace(id,id).first->second;
        int w=clip.width,h=clip.height;
        auto& img=spriteCache.get(id,clip,clip.index(phase,true),w,h,false);
        auto origin=onScreen(x,y);
        double scale=fieldZoom()*viewport.scale;
        double px=viewport.x+origin.X*viewport.scale-.5;
        double py=viewport.y+origin.Y*viewport.scale-.5;
        double u=ux*scale,v=uy*scale;
        double c=std::cos(angle),s=std::sin(angle);
        double rx=.5*(std::abs(w*c*u)+std::abs(h*s*v))+1,ry=.5*(std::abs(w*s*u)+std::abs(h*c*v))+1;
        int l=std::max(int(std::floor(px-rx)),int(actorClip.left)),r=std::min(int(std::ceil(px+rx)),int(actorClip.right));
        int t=std::max(int(std::floor(py-ry)),int(actorClip.top)),bottom=std::min(int(std::ceil(py+ry)),int(actorClip.bottom));
        if(l<r && t<bottom)
            samplePose(img.pixels.data(),w,h,px,py,l,t,r,bottom,65536*c/u,65536*s/u,-65536*s/v,65536*c/v,256);
    }
    void drawLightning(){
        double x=game.powerX,y=game.powerY;
        if(game.zapLinked){
            // 47552c stretches the animation along its local X axis.
            double dx=game.zapX-x,dy=game.zapY-y;
            turnedActor(powerBolt,game.zapAge,x+dx*.5,y+dy*.5,std::max(15.,std::hypot(dx,dy))/(.82*118),.78,std::atan2(dy,dx));
            actor(powerTip,game.zapAge,game.zapX,game.zapY+12);
        }
        actor(powerArc,game.zapAge,x,y+57,false,.76);
    }
    void drawPowerActors(){
        for(const auto& f:game.flights)
            turnedActor(f.clip,f.phase+f.age,f.x+f.vx*f.age-9,f.y+f.vy*f.age-68,walkerZoom,walkerZoom,f.angle());
        if(game.zapping())drawLightning();
        if(game.handVisible()){
            auto hand=game.handPose();
            actor(hand.id,hand.time,hand.x-6,Game::cy(18)+walkerFoot-17,false,1,false);
        }
    }
    void drawPowers(Graphics& g){
        if(game.showing){
            if(double pos=game.demoBar();pos>0){
                float top=float(86.*(pos-1.));
                overlay(tutorialDemoBar,{363,top,298,86});
                outlined(g,powerTitle[game.demonstration],{363,top,298,78},34,Color::White);
            }
            return;
        }
        constexpr int sockets[][2]={{powerPinch,powerPinchDown},{powerSweep,powerSweepDown},{powerShock,powerShockDown}};
        auto left=powerBox(0).X-14;
        overlay(powerFrame,{left,676,308,92});
        for(int i=0;i<3;++i){
            RectF r=powerBox(i);
            bool enabled=game.powerLesson()?game.demonstration==i:game.activePower<0 || game.activePower==i;
            overlay(sockets[i][game.activePower==i],r);
            if(!enabled){
                SolidBrush dim(Color(155,22,20,30));g.FillEllipse(&dim,r);
            }else if(game.activePower==i || game.pendingPower==i){
                overlay(powerBorder,r);
            }else if(game.powerLesson() && game.retryWait<=0){
                overlay(lessonArrow,{r.X+4,606+float(std::sin(game.time*6)*6),70,57});
            }
            if(!game.powerDay() && game.activePower<0){
                bool confirm=game.pendingPower==i;
                RectF tag{r.X-2,r.Y+(confirm?-42:59),82,35};
                overlay(powerCost,tag,false);
                overlay(powerCostCoin,{tag.X+2,tag.Y+6,23,23});
                label(g,std::to_wstring(powerRule[i].price),{tag.X+20,tag.Y+1,59,33},23,Color(255,62,44,24));
            }
        }
        if(game.activePower>=0){
            auto& rule=powerRule[game.activePower];
            auto timer=game.powerDay()?354.f:278.f;
            overlay(powerBank,{timer,679,320,57});
            SolidBrush fill(Color(224,rule.red,rule.green,rule.blue));
            g.FillRectangle(&fill,RectF(timer+11,690,297*float(game.powerLeft/rule.duration),31));
            outlined(g,powerTitle[game.activePower],{timer,680,320,49},30,Color::White);
        }
    }
    std::wstring powerHint() const {
        if(game.showing)return L"";
        return game.feedbackTime>0?game.feedback:L"";
    }
    bool powerPress(float x,float y){
        if(game.showing)return true;
        if(game.activePower>=0){
            auto p=onField(x,y);game.powerDown(p.X,p.Y);return true;
        }
        for(int i=0;i<3;++i){
            auto box=powerBox(i);
            if(game.pendingPower==i){box.Y-=42;box.Height+=42;}
            if(within(box,x,y)){game.startPower(i);sync();return true;}
        }
        game.pendingPower=-1;
        return game.powerDay();
    }
    void powerDrag(float x,float y){
        auto p=onField(x,y);game.powerMove(p.X,p.Y);
        if(game.activePower==1 && !game.holding)pressed.reset();
    }
