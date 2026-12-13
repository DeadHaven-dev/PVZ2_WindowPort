// Inside Game. Keep the walkthrough's opening arc and cadence through
// Egypt Day 1. The 1.6.2 levels use CollectableSun's three-axis motion.
    static Drop thrownSun(double x,double ground,double height,double vx,double vy,double vz){
        Drop s{x,ground-height,ground};
        s.flying=true;s.dx=vx*boardUnit;s.dy=vy*rowUnit;s.dz=vz*rowUnit;
        return s;
    }
    double initialBloom(Kind kind){
        if(!hasFood())return 6.;
        // 0x40fef8 initializes both Sunflower brains before 0x39e024
        // picks the first action. Subsequent blooms use the full period.
        double limit=kind==Kind::twinSun?gameData::doubleSunMax:gameData::sunPeriod;
        return jitter(limit*.125,limit*.5);
    }
    void flowerDrop(int t,double offsetX,double offsetY){
        if(!hasFood()){
            double y=cy(t)+offsetY;
            plantSun({cx(t)+offsetX,y,cy(t)+11,0,0,(jitter(0,1)<.5?-1:1)*jitter(24,44),y});
            return;
        }
        // 0x410054 launches regular and powered suns from the same action
        // offset. The bottom lane starts farther up and stays in its lane.
        double vx=jitter(-40,40),vz=jitter(170,340);
        bool last=t/9==4;
        plantSun(thrownSun(cx(t)+offsetX,cy(t)-(last?10*rowUnit:0),-offsetY,vx,last?0:5,vz));
    }
    void twinDrop(int t,int side){
        using namespace gameData;
        if(side)flowerDrop(t,secondHeadX,secondHeadY);
        else flowerDrop(t,firstHeadX,firstHeadY);
    }
    static void advanceSun(Drop& s,double dt){
        // 0x1d3434, 0x1d3538. Reflect against the board using the radius
        // from COLLECTABLETYPES. Ground motion is independent of altitude.
        constexpr double west=left+sunRadius*boardUnit,east=left+(600-sunRadius)*boardUnit;
        constexpr double south=top+(600-sunRadius-184)*rowUnit;
        while(dt>1.e-9 && s.flying){
            double step=std::min(dt,1./60),height=s.ground-s.y;
            s.x+=step*s.dx;s.ground+=step*s.dy;
            if(s.x<west){s.x=west;s.dx=std::abs(s.dx);}
            if(s.x>east){s.x=east;s.dx=-std::abs(s.dx);}
            if(s.ground>south){s.ground=south;s.dy=-std::abs(s.dy);}
            height+=step*s.dz;
            if(height<=0 && s.dz<0){
                s.flying=false;s.y=s.ground;s.dx=s.dy=s.dz=0;
            }else{
                s.y=s.ground-height;s.dz-=step*600*rowUnit;
            }
            dt-=step;
        }
        if(!s.flying)s.settled+=std::max(0.,dt);
    }
    void dropFromSky(){
        using namespace gameData;
        // 0x1872cc and 0x50992c. Both margins are in the original
        // board's coordinates. Increment the drop count before the cap,
        // then add jitter independently even after the base reaches it.
        if(hasFood()){
            int x=60+std::uniform_int_distribution<int>(0,9*64-121)(random);
            int y=140+std::uniform_int_distribution<int>(0,5*76-201)(random);
            suns.push_back({left+x*boardUnit,cy(0)+(15-222)*rowUnit,top+y*rowUnit});
            ++skyDrops;
            dropTimer=std::min(skyMax,skyBase+skyDrops*skyIncrease)+jitter(0,skyRange);
        }else{
            suns.push_back({stage==0 && skyDrops==0?545.:jitter(left+36,left+9*cell-36),82,jitter(285,614)});
            dropTimer=lesson==Lesson::defend?std::min(skyMax,skyBase+jitter(0,skyRange)+skyDrops*skyIncrease):
                      lesson==Lesson::flowers?6.:7.;
            ++skyDrops;
        }
    }
    void produceSun(double dt){
        dropTimer-=dt;
        if(dropTimer<=0)dropFromSky();
        for(auto& s:suns){
            s.age+=dt;
            if(s.claimant)continue;
            if(s.flying){advanceSun(s,dt);continue;}
            if(s.drift!=0){
                double u=std::min(1.,s.age/.86);
                s.x+=s.drift*(u-std::max(0.,(s.age-dt)/.86));
                s.y=s.origin+(s.ground-s.origin)*u-208*u*(1-u);
                if(u>=1){s.y=s.ground;s.drift=0;}
            }else s.y=std::min(s.ground,s.y+(hasFood()?67*rowUnit:skySpeed)*dt);
            if(s.y>=s.ground)s.settled+=dt;
        }
        std::erase_if(suns,[](const Drop& s){return s.settled>gameData::sunLifetime;});
    }

