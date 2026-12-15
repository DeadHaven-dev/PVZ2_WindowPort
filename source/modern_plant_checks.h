// Called after the nine powered attacks on a cleared Ancient Egypt lawn.
    {
        auto savedStats=g.attackRng;
        g.attackRng.seed(515);g.shots.clear();
        expect(g.audio.clips.contains("Play_Repeater_Cannon_Fire"),"Missing giant pea sound");
        for(int k:{0,7,22}){
            auto p=g.makePlant(3,2,k);g.feed(p);
            int frames=k==7?150:120,n=k==7?90:60;
            for(int tick=1;tick<=frames;++tick){
                g.grow(p);
                int count=tick*n/frames+(k==22?tick*90/frames:0);
                expect(int(g.shots.size())==count,"Powered pea release tick");
            }
            int fwd=0,back=0;
            double lo=2,hi=0;
            for(auto& q:g.shots){
                int i=q.speed>0?fwd++:back++;
                double factor=abs(q.speed)/(seeds[k].speed*cw/64);
                lo=min(lo,factor);hi=max(hi,factor);
                expect(abs(q.y-g.shotY(2,seeds[k].dy+15*sin(10.*i)))<1e-6,"Pea stream offset");
            }
            expect(fwd==n&&back==(k==22?90:0)&&lo>=1&&lo<1.3&&hi>1.5&&hi<=1.7,"Powered pea directions or speed");
            if(k!=0){
                int release=int(round(g.lookup(p.key())->release()/dt));
                expect(k==7||(p.anim=="attack3"&&release==28),"Split Pea finisher clip");
                for(int j=1;j<release;++j)g.grow(p);
                expect(int(g.shots.size())==fwd+back,"Premature giant pea");
                g.grow(p);
                expect(g.shots.back().damage==giantDamage&&(g.shots.back().speed<0)==(k==22),"Giant pea marker");
            }
            g.shots.clear();
        }
        for(bool both:{false,true}){
            auto p=g.makePlant(3,2,22);
            p.anim=both?"attack2":"attack3";p.released=false;p.time=0;p.cool=2;
            int release=both?44:28;
            for(int i=1;i<=release;++i){
                g.grow(p);
                expect(int(g.shots.size())==int(both&&i>=32)+2*(i>=release),"Split Pea dual release");
            }
            expect(g.shots.back().speed<0&&abs(g.shots.back().x-g.shots[both?1:0].x-40*cw/64)<1e-6,"Rear pea spacing");
            g.shots.clear();
        }
        g.attackRng=savedStats;
        log<<"Powered Peashooter, Repeater, Split Pea and both giant releases passed.\n";
    }
{
    static_assert(std::size(firstAction)==std::size(seeds));
    expect(seeds[63].initial==15&&seeds[63].recharge==20&&seeds[3].arm==14,"Level-one packet and mine timers");
    expect(seeds[37].hp==300&&seeds[53].hp==300&&seeds[25].damage==10&&seeds[35].damage==40,"Level-one plant stats");
    static_assert(std::size(timedShot)==std::size(seeds));
    g.enemies.clear();g.graves.clear();g.drops.clear();g.plants.clear();g.shots.clear();
    {
        auto state=g.attackRng;auto lanes=g.rng;g.attackRng.seed(77);
        int count=0;
        for(int k=0;k<int(std::size(seeds));++k)if(timedShot[k]){
            ++count;
            double first=firstAction[k],last=seeds[k].hi,low=last,high=first;
            for(int n=0;n<128;++n){
                double delay=g.makePlant(1,2,k).cool;
                expect(delay>=first&&delay<=last,"Initial attack delay out of range");
                low=min(low,delay);high=max(high,delay);
                delay=g.shotDelay(k,false);
                expect(delay>=seeds[k].lo&&delay<=last,"Repeat attack delay out of range");
            }
            expect(high-low>.75*(last-first),"Synchronized first attacks");
        }
        expect(count==33&&firstAction[4]==1&&firstAction[5]==1.5&&firstAction[35]==0&&
               firstAction[76]==0&&!timedShot[38]&&!timedShot[72]&&g.makePlant(1,2,20).cool==0&&
               g.makePlant(1,2,78).cool==0&&g.rng==lanes,"Automatic attack roster or random stream");
        auto p=g.makePlant(1,2,0);
        p.cool=dt;p.ice=1;g.grow(p);
        expect(p.cool==dt,"Frozen Peashooter advanced");
        p.ice=0;g.grow(p);g.grow(p);
        expect(p.anim.empty()&&p.cool>=1.35&&p.cool<=1.5,"An empty lane banked a shot");
        auto blue=g.makePlant(1,2,67);blue.cool=0;g.grow(blue);
        expect(blue.anim.empty()&&blue.cool==1,"Electric Blueberry retry");
        g.spawn("mummy",2,cx(7));
        int wait=int(floor(p.cool/dt));
        for(int n=0;n<wait;++n)g.grow(p);
        expect(p.anim.empty(),"Target entry forced an early attack");
        g.grow(p);
        expect(p.anim=="attack"&&p.time==0&&p.cool>=1.35&&p.cool<=1.5,"Peashooter scan");
        int fireAt=int(ceil(g.lookup(p.key())->release()/dt-1e-7));
        for(int n=1;n<fireAt;++n)g.grow(p);
        expect(g.shots.empty(),"Pea before release");
        g.grow(p);expect(g.shots.size()==1,"Missed pea release");
        auto cab=g.makePlant(1,2,4);
        g.feed(cab);cab.cool=0;
        for(int n=0;n<360&&cab.burst>0;++n)g.grow(cab);
        expect(!cab.burst&&cab.anim.empty()&&cab.cool>=1&&cab.cool<=3,"Cabbage-pult stayed charged after Plant Food");
        g.attackRng=state;g.rng=lanes;g.shots.clear();g.enemies.clear();g.effects.clear();
        log<<"33 automatic attacks passed initial and repeat windows, idle scans, freeze, release and powered recovery.\n";
    }
    for(auto& seed:seeds)for(double timer:{seed.initial,seed.recharge}){
        int ticks=int(ceil(timer/dt-1e-9));
        for(int i=0;i<ticks;++i){
            expect(timer>0,"Packet available early");
            timer=g.tickPacket(timer);
        }
        expect(timer==0,"Packet recharged late");
    }
    log<<"Starting and repeat cooldowns reached zero on the expected tick for all seed packets.\n";
    auto initialSun=[](const Plant& p){return p.cool>=(p.k==84?0:4.5)&&p.cool<=(p.k==84?36:18);};
    int oldCount=g.skyCount;
    g.skyCount=0;
    double delay=g.skyDelay(g.stage());
    expect(g.skyCount==1&&delay>=6.1&&delay<=9.1,"First sky sun interval");
    g.skyCount=60;
    for(int i=0;i<32;++i)delay=max(delay,g.skyDelay(g.stage()));
    expect(delay>12&&delay<=15,"Sky jitter follows timer cap");
    g.skyCount=oldCount;
    g.effects.clear();
    struct ProducerCheck {int k,stage,release,drops,amount;};
    for(auto test:{ProducerCheck{1,0,58,1,50},{16,0,28,2,50},{13,0,48,1,25},
                   {13,1,54,1,50},{13,2,30,1,75},{70,0,38,1,75},{84,0,58,1,25}}){
        auto p=g.makePlant(int(g.plants.size())+1,2,test.k);
        expect(initialSun(p),"First sun window");
        p.growth=test.stage;p.cool=dt;
        g.grow(p);
        expect(p.cool>=32&&p.cool<=36,"Repeat sun window");
        auto first=g.drops.size();
        for(int tick=1;tick<test.release;++tick)g.grow(p);
        expect(g.drops.size()==first,"Sun before animation cue");
        g.grow(p);
        expect(g.drops.size()==first+test.drops,"Sun count at animation cue");
        for(int i=0;i<test.drops;++i){
            auto& d=g.drops[first+i];
            expect(d.value==test.amount&&d.sunRule().value==d.value,"Wrong sun denomination");
            double dx=i?10:seeds[p.k].dx,dy=i?-62:seeds[p.k].dy;
            expect(abs(d.x-cx(p.c)-dx*cw/64)<1e-5&&abs(d.y-cy(p.r)-(14+dy)*rh/76)<1e-5,"Sun release position");
            double y=d.y;
            d.fall();expect(d.y<y&&abs(d.vx)<=40,"Sun trajectory");
            for(int f=1;f<12;++f)d.fall();
            auto landed=d;
            for(int f=0;f<96;++f)landed.fall();
            expect(landed.y==landed.end&&!landed.vz,"Sun missed lawn");
        }
        g.plants.push_back(p);
    }
    capture(g,"sun-garden");
    g.plants.clear();g.drops.clear();
    struct FoodCheck {int k,growth,finish,value;vector<int> ticks;};
    for(auto test:{FoodCheck{1,0,120,50,{36,44,52}},{16,0,130,50,{36,36,44,44,52}},
                   {13,0,232,75,{126,126,126}},{13,1,232,75,{126,126,126}},{13,2,152,75,{46,46,46}},
                   {70,0,162,75,{46,58,70}},{84,0,128,50,{58,58}}}){
        auto p=g.makePlant(2,4,test.k);p.growth=test.growth;p.cool=60;
        g.feed(p);
        for(int tick=1;tick<=test.finish;++tick){
            g.grow(p);
            auto n=count_if(test.ticks.begin(),test.ticks.end(),[&](int t){return t<=tick;});
            expect(int(g.drops.size())==n,"Powered sun release timing");
            expect((p.burst>0)==(tick<test.finish),"Powered sun animation length");
        }
        expect(initialSun(p),"First sun window after Plant Food");
        for(auto& d:g.drops)expect(d.value==test.value&&!d.vy,"Plant Food payout and bottom row");
        g.drops.clear();
    }
    log<<"Five sun producers, seven growth states, sky intervals, arcs, powered releases and cooldown resets passed.\n";
    {
        auto savedAge=g.age;
        g.impactUntil.clear();g.age=0;
        expect(g.impactSound(artPeaDefault)&&!g.impactSound(artThreepeaterPeaDefault),"Peas share an impact cue");
        expect(g.impactSound(artMegaCabbageDefault)&&g.impactSound(artKernelDefault)&&!g.impactSound(artKernelDefault),"Distinct impacts");
        g.age=4*dt;expect(!g.impactSound(artPeaDefault),"Early splat");
        g.age=5*dt;expect(g.impactSound(artPeaDefault),"Late splat");
        g.age=6*dt;expect(!g.impactSound(artMegaCabbageDefault),"Repeated cabbage sound");
        g.age=7*dt;expect(g.impactSound(artMegaCabbageDefault),"Missing cabbage sound");
        g.age=savedAge;
        for(auto& a:{artPeaDefault,artThreepeaterPeaDefault,artCabbageDefault,artMegaCabbageDefault,
                     artBloomerangDefault,artKernelDefault,artButterDefault,artGiantPeaDefault,artPeapodPlantfoodPea,
                     artPrimalPeashooterPea,artPrimalPeashooterPlantfoodPea,artCannonballDefault,artPlantfoodCannonballDefault,
                     artMelonDefault,artMegaMelonDefault,artWinterMelonDefault,artWinterMegaMelonDefault}){
            expect(!*a.flight||g.lookup(a.flight),"Missing projectile track");
            expect(!*a.hit||g.lookup(a.hit),"Missing impact track");
            expect(!*a.cue||g.audio.clips.contains(a.cue),"Missing impact audio");
        }
        expect(string_view(artPeaDefault.hit)=="POPANIM_EFFECTS_T_SPLAT_PEA/animation4","Wrong pea tier");
        g.effects.clear();g.shots.clear();
        auto savedRng=g.rng;
        int lane=0;
        for(int k:{0,4,6,17,26}){
            int r=lane++;
            g.plants.push_back(g.makePlant(0,r,k));
            double y=cy(r)-12;
            Shot q{k,r,cx(3),y,cx(1),y,cx(7),300,20,0};
            if(k==17)q.lob=&melon;
            if(k==26)q.lob=&winter;
            g.turnShot(q);
            float size=q.size,angle=q.angle;
            g.turnShot(q);
            expect(size==q.size&&size>=.95f&&size<=1.05f,"Projectile resized in flight");
            if(k==6)expect(q.spin>=10&&q.spin<=20&&q.angle>angle,"Kernel rotation");
            q.animAge=.15;g.shots.push_back(q);
            g.projectileHit(q,cx(7));
            auto& fx=g.effects.back();fx.age=2./30;
            expect(fx.id==q.art().hit&&fx.x==cx(7)+(q.lob?25*cw/64:0)&&
                   fx.y==y+(q.lob?15*rh/76:0),"Impact offset");
        }
        capture(g,"flight-and-impact");
        g.plants.clear();g.shots.clear();g.effects.clear();
        for(int k:{7,22}){
            auto shooter=g.makePlant(3,2,k);g.fireGiant(shooter);
            auto& q=g.shots.back();int dir=k==7?1:-1;
            expect(q.speed==dir*400*cw/64&&q.x==cx(3)+dir*25*cw/64&&q.y==g.shotY(2,-32),"Giant pea muzzle");
        }
        g.shots.clear();
        g.spawn("mummy",2,cx(5));
        Shot ice{26,2,cx(4),cy(2)-25,cx(1),cy(2),cx(5),300,200,0};
        ice.lob=&megaWinter;g.projectileHit(ice,ice.x,&g.enemies.front());
        auto& iceHit=g.effects.back();
        expect(iceHit.id==artWinterMelonDefault.hit&&iceHit.x==g.enemies.front().x+10*cw/64&&
               abs(iceHit.y-cy(2)-zombieBase+20*rh/76)<1e-5,"Winter Melon impact at feet");
        g.enemies.clear();g.effects.clear();g.impactUntil.clear();g.rng=savedRng;
        log<<"17 projectile records, first-tier flight and impact tracks, sound intervals, rotation and landing points passed.\n";
    }
    {
        auto saved=g.rng;g.rng.seed(695);
        g.graves.clear();g.shots.clear();g.effects.clear();
        auto travel=[&](Shot& q){
            for(int n=1;n<=220;++n)if(g.travel(q))return n;
            throw runtime_error("Lob still airborne");
        };
        expect(g.audio.clips.contains("Play_Plant_KernelPult_Nitro"),"Kernel-pult power cue");
        auto corn=g.makePlant(1,2,6);
        corn.anim="attack2";
        g.fire(corn);
        auto miss=g.shots.back();
        expect(miss.goal==g.viewX(1096)&&travel(miss)==70&&g.effects.back().id==artButterDefault.hit,"Ground contact for missed butter");
        g.shots.clear();g.effects.clear();
        g.spawn("mummy",2,800);
        g.enemies.back().rate=1;
        g.fire(corn);
        expect(g.shots.back().goal==g.viewX(486),"Lead walking target");
        g.enemies.back().reverse=true;
        g.fire(corn);
        expect(g.shots.back().goal==g.viewX(495),"Reverse target lead");
        g.enemies.back().reverse=false;
        g.enemies.back().freeze=1;
        g.fire(corn);
        expect(g.shots.back().goal==g.viewX(501),"A frozen target stood still");
        g.shots.clear();g.enemies.clear();
        for(int k:{4,6,17,26}){
            g.spawn("mummy",2,cx(6));g.enemies.back().eating=true;
            auto p=g.makePlant(1,2,k);
            for(bool power:{false,true})for(int i=0;i<16;++i){
                if(power)g.foodVolley(p);else g.fire(p);
                auto& q=g.shots.back();
                double t=(q.goal-q.origin)/q.speed;
                double lo=k==6&&power?1.11:power&&k>=17?2.:1.2;
                double hi=k==4?(power?1.38:1.32):!power?1.2:k==6?1.29:2.2;
                double h0=q.ground-g.boardY(q.y);
                double h1=power?(k==6?40.:50.):53.333365;
                double h=q.gravity*76/rh*(.5*t-.125*t*t)+max(h0,h1);
                double bound=power?(k>=17?550:700):k==4?385:350;
                expect(t>=lo-1e-6&&t<=hi+1e-6&&h>=q.lob->height-.001&&h<=bound+.001,"Pult trajectory range");
                expect(!power||(q.lobTarget==g.enemies.back().number&&q.boost),"Powered shot lost its target");
                g.shots.clear();
            }
            g.enemies.clear();
        }
        auto cabbage=g.makePlant(1,2,4);
        g.spawn("mummy",2,cx(6));g.foodVolley(cabbage);
        auto aimed=g.shots.front();double goal=aimed.goal;
        g.enemies.front().x=cx(8);
        g.spawn("mummy",2,cx(6));
        auto hp=g.enemies.front().hp;
        int ticks=travel(aimed);
        expect(aimed.goal==goal&&aimed.x>goal&&ticks>72&&g.enemies.front().hp==hp&&g.enemies.back().hp==hp,
            "A powered cabbage steered in midair or hit a different zombie");
        aimed=g.shots.front();g.enemies.front().dead=true;
        travel(aimed);
        expect(g.enemies.back().hp<hp,"Dead target blocked a second contact");
        g.enemies.clear();g.shots.clear();g.effects.clear();
        g.graves.push_back({6,2});
        auto& grave=g.graves.back();auto rect=g.graveZone(grave);
        expect(grave.hp==700&&rect.x==599&&rect.y==311&&rect.w==34&&rect.h==76,"Gravestone footprint");
        for(int k:{4,6}){
            auto p=g.makePlant(1,2,k);
            g.foodVolley(p);auto& q=g.shots.back();
            expect(q.lobTarget==g.gridTarget(grave),"Forgot the gravestone");
            travel(q);g.shots.clear();
        }
        expect(grave.hp==460&&grave.damageStage()==1,"Powered hits and grave wear");
        g.graves.clear();
        for(int r=0;r<5;++r)g.spawn("mummy",r,cx(6));
        auto p=g.makePlant(1,2,26);
        g.feed(p);
        set<int> targets;
        for(int n=1;n<=130;++n){
            g.grow(p);
            expect(g.shots.size()==(n<60?0:n<92?1:n<112?2:n<130?3:5),"Winter Melon release frame");
        }
        for(auto& q:g.shots)targets.insert(q.lobTarget);
        expect(targets.size()==5,"Winter Melon repeated a target");
        g.enemies.clear();g.shots.clear();
        for(int n=4;n>=1;--n)g.foodVolley(p,n);
        expect(g.shots.size()==4,"Empty melon volley");
        for(auto& q:g.shots)expect(q.goal>=cx(1)&&q.goal<=cx(8)&&q.lobTarget==-1&&travel(q)<150,"Missed melon outside the lawn");
        g.shots.clear();g.effects.clear();g.impactUntil.clear();g.rng=saved;
        log<<"Four pults, 128 trajectory samples, swept contacts, target changes, powered volleys and grave wear passed.\n";
    }
    auto nut=g.makePlant(1,2,2);
    g.feed(nut);expect(nut.hp==12000,"Wall-nut shield health");
    auto buster=g.makePlant(2,2,11);
    g.graves.push_back({2,2});
    for(int i=0;i<299;++i)g.grow(buster);
    expect(g.graves.front().hp>0,"Grave Buster ended early");
    g.grow(buster);
    expect(g.graves.front().hp==0&&buster.hp==0,"Grave Buster completion");
    g.graves.clear();
    auto punch=g.makePlant(3,2,8);
    g.spawn("mummy",2,cx(2));g.spawn("mummy",2,cx(4));
    double hp=g.enemies.front().hp;
    punch.anim="attack2";g.fire(punch);
    expect(g.enemies.front().hp==hp-15&&g.enemies.back().hp==hp,"Bonk Choy rear strike");
    auto lettuce=g.makePlant(3,2,9);
    g.feed(lettuce);
    for(int tick=0;tick<45;++tick)g.grow(lettuce);
    expect(g.enemies.front().freeze==15&&g.enemies.back().freeze==15,"Powered Iceberg Lettuce freeze");
    g.enemies.clear();
    expect(lettuce.hp>0,"Powered Iceberg Lettuce lost the end of its animation");
    for(int i=0;i<180;++i)g.grow(lettuce);
    expect(!lettuce.hp,"Iceberg Lettuce survived its powered animation");
    lettuce=g.makePlant(3,2,9);
    g.spawn("mummy",2,cx(3)+10);g.spawn("mummy",2,cx(3));
    for(int i=0;i<45;++i)g.grow(lettuce); // 12-tick scan, then attack marker on PAM frame 17.
    expect(!g.enemies.back().freeze,"Iceberg Lettuce froze before its attack marker");
    g.grow(lettuce);
    expect(!g.enemies.front().freeze&&g.enemies.back().freeze==10&&!g.canFeed(lettuce),"Single-target freeze");
    g.enemies.clear();
    g.spawn("mummy",2,cx(3)+115*cw/64);
    punch.anim="attack";
    expect(g.target(punch)<1500,"Bonk Choy missed a partially overlapping zombie");
    g.fire(punch);
    expect(g.enemies.front().hp==hp-15,"Bonk Choy swing used the zombie pivot");
    g.enemies.clear();
    g.graves.push_back({4,1});g.graves.push_back({5,2});
    g.feed(punch);
    for(int tick=0;tick<300;++tick)g.grow(punch);
    expect(g.graves.front().hp<=0&&g.graves.back().hp==graveHP,"Bonk Choy powered grave range");
    g.graves.clear();
    auto mine=g.makePlant(1,2,3);
    g.feed(mine);
    for(int tick=1;tick<=92;++tick){
        g.grow(mine);
        expect(g.newMines==(tick>=42?2:0),"Potato Mine release frame");
    }
    expect(!mine.burst&&mine.anim.empty(),"Potato Mine repeated its powered intro");
    g.duplicatePlants(3,g.newMines);
    expect(g.plants.size()==2,"Potato Mine duplicate count");
    for(auto& copy:g.plants){
        for(int i=0;i<120;++i)g.grow(copy);
        expect(copy.c>=minePreferred&&copy.age>=seeds[3].arm&&copy.hp>0,"Duplicate mine placement or premature explosion");
    }
    g.plants.clear();g.effects.clear();
    {
        auto snap=g.makePlant(2,2,10);snap.cool=10;
        g.plant(3,3,2);g.plant(4,2,2);
        g.freezePlant(3,3,true);g.freezePlant(4,2,true);
        for(int i=0;i<29;++i)g.grow(snap);
        expect(g.plants.front().ice>0,"Snapdragon warmed too early");
        g.grow(snap);
        expect(!g.plants.front().ice&&g.plants.back().ice>0&&g.warmPlant(snap),"Snapdragon warmth radius");
        g.plants.clear();g.effects.clear();
        g.graves.push_back({4,1});g.graves.push_back({5,2});
        expect(g.target(snap)==cx(4),"Snapdragon missed a grave in an adjacent lane");
        g.fire(snap);
        expect(g.effects.size()==6&&g.effects[1].age==-.2&&g.graves.front().hp==graveHP-30&&
               g.graves.back().hp==graveHP,"Snapdragon breath tiles or reach");
        g.effects.clear();g.feed(snap);
        for(int tick=1;tick<=130;++tick){
            g.grow(snap);
            if(tick==87||tick==88)expect(count_if(g.effects.begin(),g.effects.end(),
                [](auto& e){return e.id=="snapFlare/animation";})==(tick==88?9:0),"Snapdragon flame release");
            expect((g.graves.back().hp<=0)==(tick==130),"Snapdragon Plant Food impact frame");
        }
        g.graves.clear();g.effects.clear();
        log<<"Snapdragon warming, fire tiles, grave contacts and Plant Food impact passed.\n";
    }
    {
        auto rng=g.rng;
        for(auto [k,count]:{pair{0,1},{1,1},{4,2},{8,3},{13,2},{25,4},{30,3},{40,2},{46,2},{67,3}}){
            Plant p{1,2,k,seeds[k].hp};
            g.animateIdle(p);
            expect(p.idleCount==count,"Incorrect idle family");
            for(int i=0;i<12;++i){
                int last=p.idleTake;
                p.time=p.idleUntil;p.age+=dt;
                g.animateIdle(p);
                auto id=p.key();p.idleLabel(id);
                expect(g.lookup(id)&&p.idleUntil>p.time,"Missing plant idle take");
                if(k==8||k==30||k==40)expect(last!=p.idleTake,"Repeated a non-repeating idle");
            }
        }
        expect(g.rng==rng,"Cosmetic idles changed spawn RNG");
        Plant puff{1,2,46,seeds[46].hp};puff.age=puffTime-dt*.5;
        puff.anim="special_stage3";puff.time=.5;g.grow(puff);
        expect(puff.key()=="puffshroom/idle_stage4"&&puff.time==0,"Puff-shroom skipped its final clip");
        g.effects.clear();
        log<<"Plant idle families, non-repeating takes and Puff-shroom expiry passed.\n";
    }
    log<<"Level-one stats, shields, graves, Bonk Choy contacts, both freezes and armed mine copies passed.\n";
}
