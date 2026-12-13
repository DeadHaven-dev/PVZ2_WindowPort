    void memoryRow(int row,double cy){
        using P=Game::Panel;
        for(const auto& c:game.cards)if(c.row==row && c.rise>=0){
            double base=cy+walkerFoot;
            if(c.pose!=P::falling || c.dazed)fieldImage(walkerShadow,c.x,cy+36,68,25);
            double u=std::min(1.,c.rise/Game::MemoryCard::riseTime);
            double foot=base+120*Game::rowUnit*(1-u)*(1-u);
            auto saved=actorClip.bottom;
            if(u<1)actorClip.bottom=std::min(saved,std::lround(viewport.y+onScreen(c.x,base+1).Y*viewport.scale));
            if(c.pose==P::hidden)actor(camelClips[c.part][0][0],c.step,c.x,foot,false,walkerZoom);
            else {
                if(c.dazed)actor(mummyIdle,c.age,c.x,foot,false,walkerZoom);
                else if(c.pose!=P::falling)actor(memoryLegs,c.step,c.x,foot,false,walkerZoom);
                int clip=c.pose==P::opening?cardShow[c.part][c.symbol]:
                         c.pose==P::closing?cardHide[c.part][c.symbol]:
                         c.pose==P::matched?cardSolve[c.symbol]:
                         c.pose==P::falling?cardBreak[c.symbol]:cardFace[c.symbol];
                if(c.pose!=P::falling || c.age*30<cardBreakFrames)actor(clip,c.age,c.x,foot,false,walkerZoom,false);
            }
            actorClip.bottom=saved;
            if(c.rise*30<camelDirtFrames)actor(camelDirt,c.rise,c.x,base+10,false,.85,false);
        }
    }

