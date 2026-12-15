// Inside Game. Aim in Android lawn units. Y is the ground position and
// Z is elevation. Only the projected point (X, Y - Z) goes to the renderer.
struct LobAim {int id;double x,y,z;};
static int gridTarget(const Grave& g){return -2-9*g.r-g.c;}
BodyRect graveZone(const Grave& g)const{
    if(g.kind>=5||world==4||world==5||world==10)return {209+64*g.c,159+76*g.r,46,76};
    auto box=graveRect;box.x+=64*g.c;box.y+=76*g.r;return box;
}
double walkSpeed(const Enemy& e)const{
    return (e.reverse?1:-1)*64*e.b->speed*e.rate*jamSpeed*(e.stampede?2.5:1.);
}
double lead(const Enemy& e,double seconds)const{
    if(e.eating||e.freeze>0||e.gas>0||e.stalled>0||e.cube||e.emp>0||e.jamming)return 0;
    return seconds*walkSpeed(e)*(e.chill>0?.5:1.);
}
void throwLob(const Plant& p,LobAim aim,bool powered){
    bool corn=p.k==6,cabbage=p.k==4;
    auto& a=cabbage?(powered?megaCabbage:cabbageArc):
        corn?(powered||p.anim=="attack2"?butterArc:kernelArc):
        p.k==17?(powered?megaMelon:melon):(powered?megaWinter:winter);
    double x=seeds[p.k].dx,z=-seeds[p.k].dy,t=a.seconds,h=a.height;
    if(powered){
        x=corn?0:cabbage?foodCabbageX:p.k==17?foodMelonX:foodWinterX;
        z=corn?40:cabbage?-foodCabbageY:p.k==17?-foodMelonY:-foodWinterY;
    }
    if(cabbage){
        h*=1+roll(0,a.heightSpread);t*=1+roll(0,a.timeSpread);
    }else if(powered){
        h*=1+roll(0,corn?1.:.1);
        t*=corn?roll(.925,1.075):roll(1.,1.1);
    }
    x+=232+64*p.c;
    double y=212+76*p.r;
    // 0x1942e34 sets an acceleration and initial velocity once. The
    // target can move or disappear before the shot reaches that point.
    double gravity=(h-max(z,aim.z))/(.5*t-.125*t*t);
    Shot q{p.k,p.r,viewX(x),viewY(y-z),viewX(x),viewY(y-z),viewX(aim.x),
        (aim.x-x)*cw/64/t,a.damage,0};
    q.lob=&a;q.boost=powered;q.butter=&a==&butterArc;
    q.lobTarget=aim.id;q.ground=y;q.groundSpeed=(aim.y-y)/t;
    q.gravity=gravity*rh/76;
    q.vy=(q.groundSpeed+(z-aim.z)/t-.5*gravity*t)*rh/76;
    shots.push_back(q);
}
void firePult(const Plant& p){
    double x=232+64*p.c,y=222+76*p.r;
    double seconds=p.k==4?megaCabbage.seconds:p.k==6?kernelArc.seconds:
        p.k==17?megaMelon.seconds:megaWinter.seconds;
    LobAim aim{-1,x+(p.k==6?800:600),y-10,0};
    double edgeX=1e6;
    if(boss.inLane(p.r)&&boss.x>=cx(p.c)-42){
        edgeX=boardX(boss.x-boss.halfWidth());aim={-1,boardX(boss.x),y,50};
    }
    for(auto& e:enemies)if(e.row==p.r&&e.targetable()&&e.x<1240&&
            e.x>=cx(p.c)-42&&beachCanHit(e,p.k,false)){
        auto b=zone(e);
        if(b.x>=edgeX)continue;
        edgeX=b.x;
        double gy=y+(e.slide-e.lift)*76/rh;
        aim={-1,double(int(b.x+lead(e,seconds))+b.w/2),gy,gy-b.y-b.h*.333333};
        if(aim.x<x)aim.x=x+32;
    }
    if(edgeX==1e6)for(auto& g:graves)if(g.r==p.r&&g.c>p.c&&g.hp>0){
        auto b=graveZone(g);
        if(b.x>=edgeX)continue;
        edgeX=b.x;
        aim={-1,double(b.x+b.w/2),y,y-b.y-b.h*.333333};
    }
    throwLob(p,aim,false);
    shotSound(p.k==4?"Play_CabbagePult_Throw":p.k==6?"Play_Plant_KernelPult_Attack":
        p.k==17?"Play_Plant_MelonPult_Attack":"Play_Plant_WinterMelon_Attack");
}
void foodVolley(Plant& p,int remaining=1){
    bool corn=p.k==6,melons=p.k==17||p.k==26;
    vector<LobAim> targets;
    auto add=[&](LobAim a){
        if(!melons||find(p.aimed.begin(),p.aimed.end(),a.id)==p.aimed.end())targets.push_back(a);
    };
    double z=corn?40:50;
    if(boss.vulnerable())add({0,boardX(boss.x),222+76*boss.row,z});
    for(auto& e:enemies)if(e.targetable()&&e.x<=1290&&beachCanHit(e,p.k,true))
        add({e.number,boardX(e.x)+(corn?lead(e,kernelArc.seconds):0),
            222+76.*e.row+(e.slide-e.lift)*76/rh,z});
    for(auto& g:graves)if(g.hp>0)
        add({gridTarget(g),232+64.*g.c,222+76.*g.r,p.k==4?25.:z});
    if(corn)shuffle(targets.begin(),targets.end(),rng);
    // Each melon release splits the remaining live targets between the
    // remaining markers. Even an empty volley throws one melon at the lawn.
    int count=int(targets.size())/remaining;
    if(melons&&!count){
        int r=2-stage().lanes/2+pick(stage().lanes);
        throwLob(p,{-1,232.+64*(p.c+pick(9-p.c)),222.+76*r,0},true);
    }
    for(int i=0;i<count;++i){
        if(melons)p.aimed.push_back(targets[i].id);
        throwLob(p,targets[i],true);
    }
    if(remaining==1)p.aimed.clear();
}

// Sweep the projected rectangle over the tick, including a crossed lane.
// A powered shot can only hit its chosen target while that target is alive.
bool pultFlight(Shot& q){
    auto& a=*q.lob;
    auto& b=shotBounds[q.k];
    int startX=int(boardX(q.x)-b.left),startY=int(boardY(q.y)-b.top);
    int oldRow=q.r;
    q.flight+=dt;
    q.x+=q.speed*dt;q.y+=(q.vy+.5*q.gravity*dt)*dt;q.vy+=q.gravity*dt;
    q.ground+=q.groundSpeed*dt;
    q.r=clamp(int(floor((q.ground-160)/76)),0,4);
    int endX=int(boardX(q.x)-b.left),endY=int(boardY(q.y)-b.top);
    BodyRect path{min(startX,endX),min(startY,endY),
        int(b.left+b.right)+abs(endX-startX),int(b.top+b.bottom)+abs(endY-startY)};
    auto lane=[&](int r){return r>=min(oldRow,q.r)&&r<=max(oldRow,q.r);};
    if(q.lobTarget!=-1){
        int id=q.lobTarget;
        bool live=id==0?boss.vulnerable():id<0?stone((-2-id)%9,(-2-id)/9)!=nullptr:
            any_of(enemies.begin(),enemies.end(),[&](auto& e){return e.number==id&&e.targetable();});
        if(!live)q.lobTarget=-1;
    }
    Enemy* victim=nullptr;
    Grave* grave=nullptr;
    int left=INT_MAX;
    for(auto& e:enemies)if(lane(e.row)&&e.targetable()&&(q.lobTarget==-1||e.number==q.lobTarget)&&beachCanHit(e,q.k,q.boost)){
        auto box=zone(e);
        if(box.x<left&&path.overlaps(box)){victim=&e;left=box.x;}
    }
    for(auto& g:graves)if(lane(g.r)&&g.hp>0&&(q.lobTarget==-1||q.lobTarget==gridTarget(g))){
        auto box=graveZone(g);
        if(box.x<left&&path.overlaps(box)){grave=&g;victim=nullptr;left=box.x;}
    }
    bool direct=(q.lobTarget==-1||!q.lobTarget)&&boss.inLane(q.r)&&
        boardX(boss.x-boss.halfWidth())<left&&abs(boss.x-q.x)<boss.halfWidth()+b.right*cw/64&&
        q.y>=cy(q.r)-110;
    if(direct){victim=nullptr;grave=nullptr;}
    bool landed=q.vy>q.groundSpeed*rh/76&&q.ground-boardY(q.y)<=b.bottom;
    if(!victim&&!grave&&!direct&&!landed)return false;
    if(victim){
        q.r=victim->row;
        if((world==7||world==11)&&juggleCatch(q,*victim))return false;
        if(lostBlocked(*victim,true)){bounceLob(q);return false;}
    }
    if(grave)q.r=grave->r;
    projectileHit(q,q.x,victim);
    // SplashRadius is the squared radius in column widths. Distance
    // is measured to the nearest edge of each hitbox, not its pivot.
    auto splashed=[&](int r,BodyRect box){
        if(!a.splash||abs(r-q.r)>1)return false;
        double x=boardX(q.x),y=198+q.r*76.;
        double dx=x-clamp(x,double(box.x),double(box.x+box.w));
        double dy=y-clamp(y,double(box.y),double(box.y+box.h));
        return dx*dx+dy*dy<=a.radius*64*64;
    };
    if(direct||(a.splash&&boss.vulnerable()&&abs(boss.x-q.x)<=boss.halfWidth()+sqrt(a.radius)*cw&&
                    (boss.covers(q.r)||boss.covers(q.r-1)||boss.covers(q.r+1)))){
        if(q.k==26)boss.chill=winterChill;
        if(q.butter)boss.chill=boss.rule().chill;
        hitBoss(direct?q.damage:a.splash,q.boost);
    }
    if(grave)grave->hp-=q.damage;
    if(a.splash)for(auto& g:graves)if(&g!=grave&&g.hp>0&&splashed(g.r,graveZone(g)))g.hp-=a.splash;
    if(victim){
        if(q.butter){victim->freeze=max(victim->freeze,butterSeconds);victim->buttered=true;}
        if(q.k==26)victim->chill=winterChill;
        hurt(*victim,q.damage);
    }
    if(a.splash)for(auto& e:enemies)if(&e!=victim&&e.targetable()&&splashed(e.row,zone(e))){
        if(q.k==26)e.chill=winterChill;
        hurt(e,a.splash);
    }
    return true;
}
