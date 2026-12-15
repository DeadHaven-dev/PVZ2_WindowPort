// Inside Game. Dinosaurs arrive on wave events and cannot be targeted as zombies.
struct Dino {
    string id,clip;
    int row;
    double x,age=0,time=0,cool=0;
    int uses=0,target=0,leaveAt=0;
    bool charmed=false,leaving=false,acted=false;
    void play(string next){clip=std::move(next);time=0;acted=false;}
    string key()const{return id+"/"+clip;}
};
vector<Dino> dinos;
void jurassicSounds(const string& key,double from,double till){
    double len=duration(key),t=fmod(max(0.,from),len),end=t+till-from;
    for(auto& cue:jurassicCues)if((t<=cue.time&&cue.time<end||cue.time+len<end)&&key==cue.clip)audio.play(cue.event);
}
void drawDinos(int row,bool flying){
    for(auto& d:dinos)if(flying?d.id=="ptero"&&d.clip!="enter_idle"&&!d.clip.starts_with("idle"):
        d.row==row&&(d.id!="ptero"||d.clip=="enter_idle"||d.clip.starts_with("idle"))){
        pose(d.key(),d.time,d.x,cy(d.row)+39);
    }
}
void sendDino(string id,int row,int waves=0){
    if(row<0||row>4)row=pick(5);
    int until=waves>0?wave+waves:0;
    for(auto& d:dinos)if(d.row==row&&d.id==id&&!d.leaving){
        d.age=0;d.uses=0;d.leaveAt=until;return;
    }
    if(id=="raptor")dinos.push_back({id,"walk_left",row,1410});
    else if(id=="stego")dinos.push_back({id,"head_enter",row,cx(9)});
    else if(id=="ptero")dinos.push_back({id,"enter_idle",row,cx(9)});
    else if(id=="ankylo"||id=="tyranno")dinos.push_back({id,"enter",row,cx(9)});
    else return;
    dinos.back().leaveAt=until;
}
bool dinoExpired(const Dino& d,double timeout)const{return d.leaveAt?wave>=d.leaveAt:d.age>=timeout;}
bool hasDino(int row)const{
    for(auto& d:dinos)if(d.row==row&&!d.charmed&&!d.leaving)return true;
    return false;
}
void charmDinos(int row){
    for(auto& d:dinos)if(d.row==row&&!d.charmed&&!d.leaving){
        d.charmed=true;d.uses=0;d.age=d.cool=0;
        if(d.id=="raptor")d.play("charmed_activate_left");
        else if(d.id=="tyranno")d.play("charmed_activate");
        else if(d.id=="ankylo")d.play("idle_1_charmed_activate");
        else if(d.id=="stego")d.play(d.clip.starts_with("tail")?"tail_charmed_enter":"head_charmed_activate");
        else if(d.clip=="grab"||d.clip=="fly"||d.clip=="drop")d.clip+="_charmed";
        else d.play("charm_activate");
    }
}
Enemy* dinoPrey(const Dino& d,double lo,double hi){
    Enemy* target=nullptr;
    for(auto& z:enemies)if(z.row==d.row&&z.targetable()&&!z.reverse&&z.x>=lo&&z.x<=hi&&
        (d.id!="ptero"||z.b->id=="dino"||z.b->id=="dino_bully")&&(!target||z.x<target->x))target=&z;
    return target;
}
Enemy* dinoVictim(const Dino& d){
    for(auto& z:enemies)if(z.number==d.target&&!z.dead)return &z;
    return nullptr;
}
void dinoToss(Enemy& z,double dest,int row,double seconds,double height){
    z.perform("");z.stampede=false;
    z.impFrom=z.x;z.impTo=dest;z.impHeight=height;
    z.tossLeft=z.landing=seconds;z.tossLane=z.row;z.row=row;
}
bool dinoFlight(Enemy& e){
    if(e.carried){e.time+=dt;return true;}
    if(!e.tossLeft)return false;
    e.tossLeft=max(0.,e.tossLeft-dt);
    e.x=e.impTo+(e.impFrom-e.impTo)*e.tossLeft/e.landing;
    if(!e.tossLeft){
        if(e.x>1360){hurt(e,50000);e.time=duration(e.key());return true;}
        if(e.ramColumn>=0){
            // The struck plant pushes its neighbours back one square, house end first.
            int end=e.ramColumn;
            while(end>0&&at(end-1,e.row))--end;
            for(int c=end;c<=e.ramColumn;++c)if(auto p=at(c,e.row);p&&p->hp>0){
                if(p->burst>0||p->k==68||p->k==27)break;
                if(!c)p->hp=0;
                else if(!at(c-1,e.row)&&!stone(c-1,e.row)){p->toss=.6;p->tossFrom=c;--p->c;}
            }
            e.ramColumn=-1;
        }
        checkMower(e);
    }
    return true;
}
void raptorTick(Dino& d,bool done,bool strike){
    if(d.clip.starts_with("kick_")){
        if(strike)if(auto z=dinoVictim(d);z&&z->targetable()&&z->row==d.row){
            double landing=max(cx(raptorLeftMostKickGridX),z->x+raptorTossDistance*cw/64);
            dinoToss(*z,d.charmed?1440:landing,d.row,raptorTossTime,raptorTossHeight*.64);
            ++d.uses;
        }
        if(done)d.play(d.charmed?"idle_right_charmed":"idle_left");
        return;
    }
    if(d.clip.starts_with("charmed_")||d.clip.starts_with("turn_")){
        if(done)d.play(d.charmed?"walk_right_charmed":"walk_right");
        return;
    }
    if(d.leaving){
        d.x+=raptorSpeed*raptorExitSpeedup*cw*dt;return;
    }
    if(dinoExpired(d,raptorTimeout)||d.uses>=raptorMaxKicks){
        d.leaving=true;d.play(d.charmed?"walk_right_charmed":"turn_lft_to_rt");return;
    }
    // Approach the activation column, then kick passing zombies. Do not
    // follow a kicked zombie through the plants for another kick.
    double offset=raptorKickRectFudgeFactor*cw/64;
    double line=cx(raptorActivationGridX);
    auto z=dinoPrey(d,line-offset,cx(8)+cw*.5);
    double goal=z?max(line,z->x+(d.charmed?-offset:offset)):line;
    double step=raptorSpeed*cw*dt;
    d.x+=clamp(goal-d.x,-step,step);
    string clip;
    if(z&&abs(d.x-goal)<offset*.8){
        d.target=z->number;clip=d.charmed?"kick_right_charmed":"kick_left";
    }else if(abs(d.x-goal)<step)clip=d.charmed?"idle_right_charmed":"idle_left";
    else if(d.x<goal)clip=d.charmed?"walk_right_charmed":"walk_right";
    else clip=d.charmed?"walk_left_charmed":"walk_left";
    if(d.clip!=clip)d.play(clip);
}
void stegoTick(Dino& d,bool done,bool strike){
    if(d.clip=="tail_flip"||d.clip=="tail_smash_charmed"){
        if(strike){
            ++d.uses;
            if(d.charmed){
                for(auto& z:enemies)if(z.targetable()&&abs(z.row-d.row)<=stegoTailDamageRadius&&
                    abs(z.x-cx(stegoActivationGridX))<=cw*(stegoTailDamageRadius+.5))
                    hurt(z,z.row==d.row?stegoTailSmashDamage:stegoTailAOEDamage);
            }else{
                for(int i=0;i<stegoNumZombiesToFling;++i){
                    auto z=dinoPrey(d,cx(stegoActivationGridX)-cw*1.5,cx(9));if(!z)break;
                    double dist=roll(stegoTossDistanceMin,stegoTossDistanceMax)+i*stegoZombieTailStaggerX;
                    int row=clamp(d.row+pick(3)-1,0,4);
                    dinoToss(*z,z->x-dist*cw/64,row,stegoTossTime,stegoTossHeight*.64);
                }
            }
        }
        if(done){d.cool=stegoTossReadyUpTime;d.play(d.charmed?"tail_idle_charmed":"tail_idle");}
        return;
    }
    bool tail=d.clip.starts_with("tail");
    if(dinoExpired(d,stegoTimeout)||d.uses>=stegoNumTimesToToss){
        d.leaving=true;d.play(tail?(d.charmed?"tail_exit_charmed":"tail_exit"):(d.charmed?"exit_charmed":"head_exit"));return;
    }
    if(d.clip=="annoyed"||d.clip=="annoyed_charmed"){
        if(done){d.x=cx(8);d.play(d.charmed?"tail_charmed_enter":"tail_enter");}
    }else if(d.clip=="head_enter"||d.clip=="head_charmed_activate"){
        if(done)d.play(d.charmed?"head_idle_charmed":"idle_head1");
    }else if(d.clip=="tail_enter"||d.clip=="tail_charmed_enter"){
        if(done)d.play(d.charmed?"tail_idle_charmed":"tail_idle");
    }else if(!tail){
        if(dinoPrey(d,cx(5),cx(stegoZombieAnnoyingGridX)+cw*.5))d.play(d.charmed?"annoyed_charmed":"annoyed");
        else if(done)d.play(d.charmed?"head_idle_charmed":"idle_head"+to_string(1+pick(3)));
    }else if(d.cool<=0&&dinoPrey(d,leftX+stegoActivationGridRangeStartX*cw,cx(stegoActivationGridX)+stegoActivationGridRangeWidth*cw)){
        d.play(d.charmed?"tail_smash_charmed":"tail_flip");
    }
}
void pteroTick(Dino& d,bool done){
    double step=pteroMovementSpeed*cw/64*dt;
    if(d.clip=="enter_idle"||d.clip=="charm_activate"){
        if(done)d.play(d.charmed?"idle_charmed_offscreen":"idle_1");
        return;
    }
    if(d.clip.starts_with("idle")){
        if(dinoExpired(d,pteroTimeout)||d.uses>=pteroNumZombiesToCarry){
            d.leaving=true;d.play("exit_idle");return;
        }
        if(d.cool<=0)if(auto z=dinoPrey(d,cx(pteroMinimumX),cx(pteroMaximumX)+cw*.5)){
            d.target=z->number;d.play(d.charmed?"fly_charmed":"fly");return;
        }
        if(done)d.play(d.charmed?"idle_charmed_offscreen":"idle_"+to_string(1+pick(6)));
        return;
    }
    auto z=dinoVictim(d);
    if(d.clip.starts_with("drop")){
        if(done){d.target=0;d.play(d.charmed?"fly_charmed":"fly");}
    }else if(!z||(!z->carried&&(!z->targetable()||z->row!=d.row||z->reverse))){
        d.target=0;d.x=min(cx(9),d.x+step);
        if(d.x>=cx(9))d.play(d.charmed?"idle_charmed_offscreen":"idle_1");
    }else if(d.clip.starts_with("grab")){
        z->impY=110*min(1.,d.time/duration(d.key()));
        if(done){z->perform("grab_idle");d.play(d.charmed?"fly_charmed":"fly");}
    }else if(!z->carried){
        d.x+=clamp(z->x-d.x,-step,step);
        if(abs(d.x-z->x)<=pteroGrabbingRangeError){
            d.play(d.charmed?"grab_charmed":"grab");
            z->perform("grab");z->carried=true;z->stampede=false;z->impY=0;
        }
    }else{
        double goal=d.charmed?1470:cx(0)-20;
        d.x+=clamp(goal-d.x,-step,step);z->x=d.x;
        if(d.x==goal){
            d.play(d.charmed?"drop_charmed":"drop");
            z->carried=false;z->impY=0;
            if(d.charmed){hurt(*z,50000);z->time=duration(z->key());}
            else{z->reverse=true;z->perform("drop");}
            d.cool=pteroNumSecondsToCooldownAfterCarryingZombie;++d.uses;
        }
    }
}
void ankyloTick(Dino& d,bool done,bool strike){
    string idle=d.charmed?"idle_1_charmed":"idle_1";
    if(d.clip=="enter"||d.clip=="idle_1_charmed_activate"){if(done)d.play(idle);return;}
    if(d.clip.starts_with("attack")){
        if(strike)if(auto z=dinoVictim(d);z&&z->targetable()&&z->row==d.row){
            ++d.uses;
            double to=max(cx(ankyloAttackRangeMinX),z->x-cw*ankyloMaxGridDistanceToFling);
            if(!d.charmed){
                for(auto& p:plants)if(p.r==d.row&&p.hp>0&&!neonHidden(p)&&cx(p.c)<z->x&&cx(p.c)>=to){
                    to=cx(p.c)+20;z->ramColumn=p.c;
                }
            }
            dinoToss(*z,d.charmed?1440:to,d.row,raptorTossTime,38);
        }
        if(done){d.play(idle);d.cool=ankyloPauseBetweenAttacks;}
        return;
    }
    if(dinoExpired(d,ankyloTimeout)||d.uses>=ankyloMaxZombiesToFling){d.leaving=true;d.play("exit");return;}
    if(d.cool<=0)if(auto z=dinoPrey(d,cx(ankyloActivationGridX)-cw*.5,cx(9))){
        d.target=z->number;d.play(d.charmed?"attack_charmed":"attack");return;
    }
    if(done)d.play(!d.charmed&&pick(2)?"idle_2":idle);
}
void tyrannoTick(Dino& d,bool done,bool strike){
    string idle=d.charmed?"idle_charmed":"idle";
    if(d.clip=="enter"||d.clip=="charmed_activate"){
        if(done){d.play(idle);d.cool=d.charmed?0:tyrannoRoarDelay;}
    }else if(d.clip=="roar"||d.clip=="eat_charmed"){
        if(strike){
            ++d.uses;
            if(d.charmed){
                if(auto z=dinoVictim(d);z&&z->targetable()&&z->row==d.row){
                    hurt(*z,50000);z->time=duration(z->key());
                }
            }else for(auto& z:enemies)if(z.row==d.row&&z.targetable()&&!z.eating&&!z.reverse)z.stampede=true;
        }
        if(done){d.play(idle);d.cool=d.charmed?tyrannoEatCooldown:tyrannoCooldown;}
    }else if(dinoExpired(d,tyrannoTimeout)||(d.uses>=(d.charmed?tyrannoMaxZombiesToEat:tyrannoMaxTimesToRoar)&&d.cool<=0)){
        d.leaving=true;d.play(d.charmed?"exit_charmed":"exit");
    }else if(d.cool<=0){
        if(auto z=dinoPrey(d,d.charmed?cx(tyrannoEatGridX)-cw*.5:leftX,cx(tyrannoActivationGridX)+cw*1.5)){
            d.target=z->number;d.play(d.charmed?"eat_charmed":"roar");
        }else if(done)d.play(idle+(pick(2)?"2":"3"));
    }
}
void jurassicTick(){
    for(auto& d:dinos){
        auto key=d.key();auto track=lookup(key);
        if(!track)throw runtime_error("Missing Jurassic creature animation "+key);
        double speed=!d.leaving||d.id=="raptor"?1:d.id=="stego"?stegoExitSpeedup:
            d.id=="ankylo"?ankyloExitSpeedup:d.id=="ptero"?pteroExitSpeedup:tyrannoExitSpeedup;
        double prev=d.time;
        d.time+=dt*speed;d.cool-=dt;d.age+=dt;
        jurassicSounds(key,prev,d.time);
        if(d.leaving&&d.id!="raptor")continue;
        bool done=d.time>=track->duration();
        bool strike=!d.acted&&track->trigger>=0&&d.time>=track->release();
        if(strike)d.acted=true;
        if(d.id=="raptor")raptorTick(d,done,strike);
        else if(d.id=="stego")stegoTick(d,done,strike);
        else if(d.id=="ptero")pteroTick(d,done);
        else if(d.id=="ankylo")ankyloTick(d,done,strike);
        else if(d.id=="tyranno")tyrannoTick(d,done,strike);
    }
    erase_if(dinos,[&](Dino& d){return d.leaving&&(d.id=="raptor"?d.x>1550:d.time>=duration(d.key()));});
}
bool jurassicAction(Enemy& e){
    auto& id=e.b->id;
    if(id=="dino_bully"||id=="dino_gargantuar")jurassicSounds(e.key(),e.time-dt,e.time);
    if(id=="dino_imp"&&e.action=="fly"&&e.landing>0){
        double f=min(1.,e.time/e.landing);
        e.x=e.impFrom+(e.impTo-e.impFrom)*f;
        if(f>=1)e.perform("land");
        return true;
    }
    if(e.stampede&&!e.eating&&e.action.empty())e.time+=dt*1.5;
    if(id!="dino_gargantuar")return false;
    if(e.action.empty()){
        if(!e.released&&e.hp<=e.b->hp*dinoThrowHP&&e.x>leftX+(dinoMinPosXThrowImp-200)*cw/64){
            e.perform("fire");return true;
        }
        if(auto barrier=holoShield(e.x,biteReach(e))){
            e.smashColumn=barrier->c;e.perform("eat");return true;
        }
        return false;
    }
    if(e.time<duration(e.key()))return true;
    if(e.action=="eat"){
        if(auto barrier=holoShield(e.x,e.x-cx(e.smashColumn)))damageHolo(*barrier,dinoSmashDamage);
        else if(auto p=at(e.smashColumn,e.row);p&&p->burst<=0)p->hp-=p->k==68?primalSmash:dinoSmashDamage;
        e.perform("smash_left");
    }else if(e.action=="fire"){e.perform("cannon_fire");e.released=true;++e.impsPending;}
    else e.perform("");
    return true;
}
void jurassicRelease(size_t i){
    auto& e=enemies[i];
    if(e.b->id!="dino_gargantuar")return;
    double from=e.x+dinoImpX*.64;
    spawn("dino_imp",e.row,from);
    auto& imp=enemies.back();imp.perform("fly");
    imp.impFrom=from;imp.impTo=cx(dinoImpTargetColumn);imp.impY=dinoImpZ*.64;
    imp.impHeight=dinoImpApex*.64;imp.landing=dinoImpFlightTime;
}
