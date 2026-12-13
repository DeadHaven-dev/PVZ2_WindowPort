// Included inside Game. Keep the same pose for collisions and rendering.
    static int mummyType(const Zombie& z){
        return z.pharaoh?5:z.raiser?4:z.explorer?3:z.ra?2:z.armor==3?1:0;
    }
    static double bodyHealth(const Zombie& z){
        using namespace gameData;
        return z.pharaoh?pharaohHp:z.raiser?raiserHp:z.explorer?explorerHp:z.formation?camelHp:zombieHealth;
    }
    static const gameData::DamagedMummy* damagedPose(const Zombie& z){
        using namespace gameData;
        if(z.pirate){
            int id=intactClip(z);
            if(auto pose=voyagePose(id))return pose;
            return deckPose(id);
        }
        if(!z.egypt || z.camelPart>=0 || z.emerging)return nullptr;
        if(z.armLost || z.headless){
            if(!z.headless && mummyType(z)==0)return &damagedMummies[0][z.eating];
            return injuryFrame(intactClip(z),z.headless);
        }
        if((z.armor!=1 && z.armor!=2) || z.hp<=zombieHealth)return nullptr;
        // Three helmet states. ARM 0x5e0750 truncates remaining HP / (total / 3).
        double total=z.armor==1?coneHealth:bucketHealth;
        int state=std::clamp(2-int(3*(z.hp-zombieHealth)/total),0,2);
        return state?&damagedMummies[2*(z.armor-1)+state][z.eating]:nullptr;
    }
    static int walkerClip(const Zombie& z){
        if(auto pose=damagedPose(z))return pose->clip;
        return intactClip(z);
    }
    gameData::HeadPoint headAnchor(const Zombie& z) const {
        bool idle=powerLesson() || z.surprise>0;
        double phase=z.surprise>0?gameData::camelSurprise-z.surprise:z.phase;
        return gameData::headAt(idle?gameData::mummyIdle:intactClip(z),animationFrame(phase,30));
    }
    void breakParts(Zombie& z,double before){
        using namespace gameData;
        if(!z.egypt || z.camelPart>=0 || z.crew!=Zombie::regular)return;
        auto drop=[&](int image,bool head){
            auto a=headAnchor(z);
            double lift=liftHeight(z);
            debris.push_back({z.row,z.x,head,0,image,head?a.x+12.:0.,(head?a.y+101.:0.)-lift});
        };
        if((z.armor==1 || z.armor==2) && before>zombieHealth && z.hp<=zombieHealth)
            drop(z.armor==1?lostCone:lostBucket,true);
        // Zombie::damage (0x5e11d0, 0x5e124c) compares the body HP
        // separately from the helm. Both tests are strictly below.
        static constexpr int sailors[][2]={{deckArm,deckHead},{deckFlagArm,deckFlagHead},{swashArm,swashHead},{gullArm,gullHead}};
        const auto& parts=z.pirate?sailors[z.gull?3:z.swash?2:z.armor==3]:looseEgypt[mummyType(z)];
        double maxHp=bodyHealth(z);
        if(!z.armLost && z.hp<maxHp*2./3){
            z.armLost=true;drop(parts[0],false);cues.push_back(Cue::limb);
        }
        if(z.gull && z.hp<maxHp/3.){z.hp=0;return;}
        if(!z.headless && (z.hp<maxHp/3. || (inStorm(z) && z.hp<=maxHp/3.))){
            z.headless=true;drop(parts[1],true);cues.push_back(Cue::limb);
            if(z.eating || z.castingLeft || z.spell>=0)z.phase=0;
            z.eating=false;z.spell=-1;z.castingLeft=0;z.boneTarget=-1;
        }
    }
    void ageImpacts(double dt){
        for(auto& e:impacts){
            auto from=animationFrame(e.age,30);
            e.age+=dt;
            if(e.death && e.clip()==gameData::mummyDie && from<gameData::mummyFallAt &&
               animationFrame(e.age,30)>=gameData::mummyFallAt)cues.push_back(Cue::mummyFall);
        }
        std::erase_if(impacts,[](const Effect& e){return e.finished();});
    }
