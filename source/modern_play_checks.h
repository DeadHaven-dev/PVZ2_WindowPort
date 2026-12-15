// Follow first clears through the real map, lesson, chooser, battle and reward
// handlers. Keep the ordinary clock and only issue player inputs during a run.
{
    expect(g.save.empty()&&!g.host.record,"Playthrough needs an isolated test profile");
    g.done.clear();g.pinatas.clear();g.host.wallet={};g.quickEntry=false;
    g.rng.seed(410);g.attackRng.seed(411);g.sceneryRng.seed(412);g.visualRng.seed(413);g.audio.soundRng.seed(414);
    g.go(Page::Worlds);
    g.keyDown(VK_HOME);g.elapsed+=1;click(683,300);
    int retries=0;
    for(int day=1;day<=25;++day){
        if(g.page==Page::Days)g.keyDown(VK_RETURN);
        expect(g.stage().id=="egypt"+to_string(day)&&g.world==1&&!g.done.contains(g.stage().id),"Egypt route");
        int observed=0,planted=0;double fedAt=-20;
        bool fed=false,zapped=false,picked=false;
        for(int tick=0;tick<60*420&&g.page!=Page::Won&&g.page!=Page::Lost;++tick){
            g.elapsed+=dt;g.tick();
            if(g.page==Page::Won||g.page==Page::Lost)break;
            if(g.story){if(tick%60==0)g.keyDown(VK_RETURN);continue;}
            if(g.page==Page::Chooser){
                expect(!g.wave,"Waves before seed selection");
                if(!g.stage().choose||g.pan!=Game::Pan::Picking||tick%10)continue;
                if(!picked)expect(g.deck.empty(),"Automatic seed selection");
                picked=true;
                if(g.deck.size()<g.traySize())g.keyDown('1'+int(g.deck.size()));
                else g.keyDown(VK_RETURN);
                continue;
            }
            if(g.lesson!=Game::Lesson::Off){
                if(g.lesson==Game::Lesson::Feed){
                    g.keyDown('E');lawn(cx(2),cy(2));fed=true;
                }else if(g.lesson==Game::Lesson::Pickup)g.keyDown('C');
                continue;
            }
            expect((picked||g.stage().belt)&&g.page==Page::Play&&g.foodSlots==3+int(day>17&&g.host.gardenUpgrades),"Egypt battle handoff");
            if(g.wave!=observed){
                expect(g.wave==observed+1&&(observed||abs(g.age-g.stage().first)<2*dt),"Skipped or mistimed wave");
                ++observed;
            }
            if(g.age<0||tick%10)continue;
            g.keyDown('C');
            if(day==2&&!zapped&&g.power.kind<0){
                for(auto& z:g.enemies)if(z.targetable()&&z.x<cx(8)){
                    click(1165,720);lawn(z.x,cy(z.row));break;
                }
            }
            if(g.power.kind==Game::Zap&&g.power.left>0)zapped=true;
            if(g.power.kind>=0)continue;
            // Build a back row of Sunflowers and cover the most exposed lane.
            int flowers=0,shooters[5]={};
            for(auto& p:g.plants){
                if(p.k==1)++flowers;
                if(p.k==0||p.k==4||p.k==5||p.k==7)++shooters[p.r];
            }
            int lane=0;double danger=-1e6;
            for(int r=0;r<5;++r){
                double score=-500.*shooters[r]+(day==25&&g.boss.covers(r)?350:0);
                for(auto& z:g.enemies)if(z.row==r&&z.targetable())score+=100+(1300-z.x)*.4;
                if(score>danger){danger=score;lane=r;}
            }
            auto place=[&](int k,int c,int r){
                int slot=int(find(g.deck.begin(),g.deck.end(),k)-g.deck.begin());
                if(slot>=g.deck.size()||g.cooldown[slot]>0||(!g.stage().belt&&g.sun<g.cost(k))||g.at(c,r)||bool(g.stone(c,r))!=(k==11))return false;
                g.keyDown('1'+slot);lawn(cx(c),cy(r));
                if(!g.at(c,r))return false;
                ++planted;return true;
            };
            if(day==25){
                if(g.food&&g.boss.vulnerable())for(auto& p:g.plants)
                    if((p.k==7||p.k==5)&&g.boss.covers(p.r)&&g.canFeed(p)){
                        g.keyDown('E');lawn(cx(p.c),cy(p.r));fedAt=g.age;break;
                    }
                bool made=false;
                for(int i=0;!made&&i<g.deck.size()&&i<8;++i){
                    int k=g.deck[i],start=k==8?5:k==2||k==9?4:0;
                    for(int n=0;n<5&&!made;++n)for(int c=start;c<9&&!made;++c)
                        made=place(k,c,(lane+n)%5);
                }
                continue;
            }
            if(day==24&&g.planning){
                // Keep the formation intact when a grave blocks the intended square.
                constexpr int order[]={4,5,5,2};
                int col=planted/5;
                bool made=false;
                if(col<std::size(order))for(int c=col;c<9&&!made;++c)
                    made=place(order[col],c,planted%5);
                if(!made)click(680,47);
                continue;
            }
            if(g.planning){
                if(g.sun<100){click(680,47);continue;}
                bool made=false;
                for(int c=0;c<5&&!made;++c)
                    made=place(c?5:4,c,lane)||place(4,c,lane);
                if(!made)click(680,47);
                continue;
            }
            if(day>=4&&g.food>0&&(day!=24||((g.wave>=8||g.food==4)&&g.age-fedAt>6))&&(day!=22||g.age-fedAt>8)&&(g.enemies.size()>=3||g.wave==g.stage().waves.size())){
                for(auto& p:g.plants)if((p.k==4||(day>=8&&p.k==5&&find(g.deck.begin(),g.deck.end(),4)==g.deck.end()))&&g.canFeed(p)){
                    g.keyDown('E');lawn(cx(p.c),cy(p.r));fedAt=g.age;break;
                }
            }
            if(g.stage().plantLimit>=0&&g.plantCount()>=g.stage().plantLimit)continue;
            bool built=false;
            if(g.stage().belt){
                if(g.deck.empty())continue;
                int k=g.deck[0];
                int start=k==2||k==3||k==6?4:0;
                for(int n=0;n<5&&!built;++n)for(int c=start;c<8&&!built;++c)built=place(k,c,(lane+n)%5);
                continue;
            }
            // Protect the four exposed Sunflowers before filling the back rows.
            if(day==20&&g.age>24&&shooters[lane]&&lane!=2)
                built=place(2,4,lane);
            if(flowers<5&&(flowers==0||danger<180))
                for(int r=0;r<5&&!built;++r)built=place(1,day==22?1:0,r);
            if(day==22){
                if(!built&&danger>250&&shooters[lane]>0)built=place(2,5,lane)||place(2,6,lane);
                for(int c=2;c<5&&!built;++c)built=place(5,c,lane)||place(4,c,lane)||place(0,c,lane);
            }else for(int c=1;c<5&&!built;++c)built=place(5,c,lane)||place(0,c,lane)||place(4,c,lane);
        }
        if(g.page==Page::Lost&&day>=22&&retries++<5){
            log<<"Retrying Egypt Day "<<day<<" after reaching wave "<<observed<<".\n";click(680,420);--day;continue;
        }
        retries=0;
        log<<"Egypt Day "<<day<<" via gameplay at "<<g.age<<" s, "<<observed<<" waves, "<<planted<<" player placements.\n";
        expect(g.page==Page::Won&&g.firstClear&&planted>0&&observed==g.stage().waves.size(),"Egypt full battle");
        expect((day!=1||fed)&&(day!=2||zapped),"Missed lesson or power");
        expect(g.done.contains(g.stage().id)&&(day==25?g.nextWorld():g.hasNextDay()),"Egypt progression");
        awaitReward();
        for(int tick=0;tick<60*20&&(g.story||g.payout>0);++tick){
            g.elapsed+=dt;g.tick();
            if(g.story&&tick%60==0)g.keyDown(VK_RETURN);
        }
        expect(!g.story&&g.payout<=0,"Egypt reward stalled");
        if(g.stage().reward.starts_with("pinata_")){
            click(680,420);
            for(int t=0;t<180;++t){g.elapsed+=dt;g.tick();}
            expect(g.page==Page::Won&&g.showingPrize&&g.prizesReady()&&g.pinatas.contains(g.stage().id),"Missing pinata");
            if(day==6)capture(g,"egypt6-packets");
            g.keyDown(VK_RETURN);continue;
        }
        click(680,day==25?520:420);
    }
    expect(g.world==2&&g.page==Page::Days,"Pirate Seas handoff");
    log<<"Pirate Seas map reached through Next world.\n";
}
