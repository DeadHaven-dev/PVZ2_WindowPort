// Drive the same card prompts, world gates, chooser and save paths as the mouse.
{
    g.done.clear();g.zones.clear();g.quickEntry=true;g.rematch=nullptr;
    g.host.wallet.balance=zonePrice;
    for(int wi=1;wi<=11;++wi){
        g.world=wi;
        expect(g.zoneParent()==-1,"Zone accessible before parent clear");
        for(auto& s:stages)if(s.wi==wi)g.done.insert(s.id);
        auto clears=g.done;
        g.go(Page::Days);
        int parent=g.zoneParent();
        log<<"Endless "<<wi<<" parent "<<parent<<"\n";
        expect(parent>=0,"Missing zone parent");
        click(130,703);
        expect(g.page==Page::Zone&&g.zoneCards.size()>=3,"Missing zone cards");
        g.elapsed+=1;
        capture(g,"zone-"+to_string(wi));g.open(window);
        auto offer=g.zoneCards;
        g.keyDown(VK_ESCAPE);click(130,703);
        expect(g.page==Page::Zone&&g.zoneCards==offer,"Zone rerolled");
        int balance=g.host.wallet.balance;
        if(offer.size()==4){
            g.host.wallet.balance=zonePrice-1;
            g.keyDown('4');
            expect(g.zonePrompt<0&&!g.zoneReady(),"Overdrawn zone payment");
            g.host.wallet.balance=balance;
            g.keyDown('4');
            expect(g.zonePrompt==3,"Missing paid card confirmation");
            g.keyDown(VK_ESCAPE);
            expect(!g.zoneReady()&&balance==g.host.wallet.balance,"Canceled card payment");
        }
        g.keyDown('1');
        expect(g.zones.at(wi).pick==0&&balance==g.host.wallet.balance,"Free card");
        g.keyDown(VK_RETURN);
        expect(g.inZone&&g.page==Page::Chooser&&g.deck.empty()&&!g.available.empty(),"Endless seed selection");
        int slots=g.traySize();
        expect(slots<=int(g.available.size()),"Insufficient zone seeds");
        for(int j=0;j<slots;++j)g.pickSeed(g.available[j]);
        g.beginBattle();
        expect(g.inZone&&g.page==Page::Play,"Endless battle");
        g.age=2;g.sendWave();
        for(int i=0;i<120;++i)g.tick();
        expect(g.wave>0&&!g.enemies.empty(),"Endless spawn");
        g.mower[0]=1400;g.food=2;g.finish(true);
        auto result=g.zones.at(wi);
        expect(g.page==Page::Won&&!g.payout&&g.done==clears&&result.depth==2&&result.food==2&&result.mowers==30,"Endless carry over");
        click(680,420);
        expect(g.page==Page::Zone,"Return from endless battle");
        g.keyDown('1');g.keyDown(VK_RETURN);
        for(int j=0;j<g.traySize();++j)g.pickSeed(g.available[j]);
        g.beginBattle();
        expect(g.page==Page::Play&&g.food==g.zones.at(wi).food,"Endless second lawn");
        g.finish(false);
        expect(g.zones.at(wi).lives==result.lives-1&&g.done==clears,"Endless loss");
        g.enterZone();
        int payout=g.zonePayout();
        balance=g.host.wallet.balance;
        g.keyDown('C');g.keyDown(VK_RETURN);
        expect(g.page==Page::Days&&g.host.wallet.balance==balance+payout&&payout>0&&g.zonePayout()==0,"Zone cash out");
        for(int depth:{1,3,5,10,20}){
            auto run=result;run.depth=depth;g.zones[wi]=run;
            g.makeZone(parent);
            auto& s=g.zoneStage;
            int flags=0;
            for(auto& w:s.waves){
                expect(!w.spawn.empty(),"Empty zone wave");
                for(auto& b:w.spawn)expect(breeds.contains(b.id),"Unknown zone spawn");
                flags+=w.flag;
            }
            expect(flags==s.markers&&flags>0&&s.waves.size()%flags==0,"Zone flags");
        }
    }
    log<<"Endless gates, cards, 22 battles, carry-over, losses, cash-outs and 55 generated stages passed.\n";
}
