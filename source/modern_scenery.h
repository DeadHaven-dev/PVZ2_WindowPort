#pragma once

// One independent timeline per placement. The visual clock never draws
// numbers from the simulation RNG or advances in response to a repaint.
struct SceneryPlayer {
    const Island* piece=nullptr;
    unsigned tile=0,seed=1;
    vector<const Track*> clips;
    size_t take=0;
    double start=0,next=0,rest=0;
    double randomUnit(){
        seed=1664525u*seed+1013904223u;
        return (seed>>8)*(1./16777216.);
    }
    void schedule(){
        const auto& m=mapMotions[piece->motion];
        rest=m.delayMin+(m.delayMax-m.delayMin)*randomUnit();
        next=start+clips[take]->duration()+rest;
    }
    void bind(const Island& p,const Paint& paint,unsigned index){
        piece=&p;
        if(p.motion<0){
            tile=paint.images.at(p.key);
            return;
        }
        const auto& m=mapMotions[p.motion];
        for(auto name:m.clips){
            auto clip=paint.lookup(name);
            if(!clip||clip->following.empty())throw runtime_error("Missing map animation. Rebuild the 13.6.3 art pack.");
            clips.push_back(clip);
        }
        if(clips.empty())throw runtime_error("Missing map idle.");
        if(m.afterBoss)return;
        seed=(index+1u)*2654435761u;
        take=size_t(randomUnit()*clips.size());
        schedule();
        // Stagger repeated elements even when several share the same PAM.
        start=-randomUnit()*next;
        next+=start;
    }
    const Track* sample(double clock,bool defeated,double& time){
        const auto& m=mapMotions[piece->motion];
        if(m.afterBoss){
            if(!defeated)return nullptr;
            double duration=clips.front()->duration();
            time=clock<duration?clock:clock-duration;
            return clock<duration?clips.front():clips.back();
        }
        if(clips.size()==1&&m.delayMax==0){
            time=clock-start;
            return clips.front();
        }
        while(clock>=next){
            start=next;
            take=(take+1)%clips.size();
            schedule();
        }
        auto t=clips[take];
        // Hold the last frame through the authored pause. This keeps the
        // solid ground visible even when a snow or lightning effect stops.
        time=clamp(clock-start,0.,t->duration()-1./t->fps);
        if(!rest)time=clock-start;
        return t;
    }
};

struct WorldScenery {
    int id=-1;
    double entered=0;
    vector<SceneryPlayer> players;
    void load(int world,double now,const Paint& paint){
        players.clear();id=world;entered=now;
        for(size_t i=0;i<std::size(pieces);++i){
            auto& p=pieces[i];
            if(p.world==world)players.emplace_back().bind(p,paint,unsigned(i));
        }
    }
    // The world editor places layer 10 at the center of its 4:3 viewport
    // (x around 410 from the left edge). The game view adds space on both
    // sides on a widescreen display. Only camera travel scales by depth.
    static D2D1_POINT_2F position(const Island& p,float cameraX,float cameraY,float cx,float cy){
        double speed=parallaxSpeeds[p.depth+4];
        double origin=mapLeft[p.world]+409.6;
        return D2D1::Point2F(float(p.x+cameraX+(cx-cameraX-origin)*(1-speed)),
                             float(p.y+cameraY+(cy-cameraY-307.2)*(1-speed)));
    }
    void draw(Paint& paint,double now,float cameraX,float cameraY,float cx,float cy,bool defeated,double defeatAge){
        auto original=paint.screen;
        double clock=max(0.,now-entered);
        for(auto& player:players){
            auto& p=*player.piece;
            auto pos=position(p,cameraX,cameraY,cx,cy);
            float x=pos.x,y=pos.y;
            if(x<-900||x>W+900||y<-1100||y>H+900)continue;
            auto pivot=pos;
            const Track* track=nullptr;
            double time=0;
            if(p.motion>=0){
                bool wreck=mapMotions[p.motion].afterBoss;
                double age=wreck?(defeatAge<0?player.clips.front()->duration()+clock:defeatAge):clock;
                track=player.sample(age,defeated,time);
                if(wreck&&track==player.clips.back())time=fmod(time,track->duration());
                if(!track)continue;
            }else{
                auto& im=paint.tiles[player.tile];
                if(p.rate)pivot.y+=float(im.h*p.sy*.5);
            }
            float angle=float(fmod(p.degrees+p.rate*clock,360.));
            paint.screen=D2D1::Matrix3x2F::Scale(float(p.flip?-p.sx:p.sx),float(p.sy),pos)
                *D2D1::Matrix3x2F::Rotation(angle,pivot)*original;
            if(track){
                paint.drawPose(*track,time,x,y,1,0,1,false,(player.clips.size()==1&&!player.rest)||(mapMotions[p.motion].afterBoss&&track==player.clips.back()));
            }else{
                auto& im=paint.tiles[player.tile];
                if(!paint.visible(paint.screen,float(im.w),float(im.h),x-im.w*.5f,y))continue;
                paint.rt->SetTransform(paint.screen);
                paint.rt->DrawBitmap(paint.texture(player.tile),D2D1::RectF(x-im.w*.5f,y,x+im.w*.5f,y+im.h));
            }
        }
        paint.screen=original;paint.rt->SetTransform(original);
    }
};
