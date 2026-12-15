// Inside Game. Resolve the level designers once, using only this zone's run seed.
void zoneEvents(Stage& s,int depth,mt19937& gen){
    int waves=int(s.waves.size());
    if(!waves)return;
    auto draw=[&](int lo,int hi){return uniform_int_distribution<int>(lo,max(lo,hi))(gen);};
    auto rollSpan=[&](TideBand b){return draw(b.low.at(depth),b.high.at(depth));};
    // The shared jam/dinosaur/portal designer rolls both endpoint ranges
    // before interpolating and truncating. Its first wave is a vector index.
    auto eventRoll=[&](ZoneSpan span){
        int a=draw(span.low.lo,span.high.lo),b=draw(span.low.hi,span.high.hi);
        return ZoneRamp{a,b,span.low.first,span.low.last}.at(depth);
    };
    auto index=[&](const auto& list){return draw(0,int(std::size(list))-1);};
    auto take=[&](auto& list){
        int n=index(list);auto item=list[n];list[n]=list.back();list.pop_back();return item;
    };
    auto subset=[&](int total,int count){
        vector<int> ids;
        for(int i=0;i<total;++i)ids.push_back(i);
        while(int(ids.size())>count)take(ids);
        return ids;
    };
    auto cells=[](int first,int last){
        vector<Cell> out;
        for(int c=first;c<=last;++c)for(int r=0;r<5;++r)out.push_back({c,r});
        return out;
    };
    if(s.wi==4){
        s.terrain=zoneFloes[index(zoneFloes)];
        bool occupied[9][5]{};
        for(auto& t:s.terrain)occupied[t.c][t.r]=true;
        int blocks=draw(zoneBlocksMin.at(depth),zoneBlocksMax.at(depth));
        while(blocks-->0){
            bool good=draw(1,100)<=zonePctGoodBlocks.at(depth);
            auto options=good?cells(zonePlantColumnMin.at(depth),zonePlantColumnMax.at(depth)):
                              cells(zoneZombieColumnMin.at(depth),zoneZombieColumnMax.at(depth));
            erase_if(options,[&](Cell p){return occupied[p.c][p.r];});
            if(options.empty())continue;
            auto [c,r]=take(options);occupied[c][r]=true;
            if(good){
                s.init.push_back({c,r,zoneIcePlants[index(zoneIcePlants)]});
                s.terrain.push_back({c,r,"ice",0,0});
            }else s.frozen.push_back({c,r,zoneIceZombies[index(zoneIceZombies)]});
        }
        for(auto& w:s.waves)if(draw(1,100)<=zoneWavePercent.at(depth)){
            w.winds=subset(5,draw(zoneLaneCountMin.at(depth),zoneLaneCountMax.at(depth)));
            if(draw(1,100)<=zoneDoubleBlastPercent.at(depth)){
                auto again=w.winds;w.winds.insert(w.winds.end(),again.begin(),again.end());
            }
        }
    }else if(s.wi==8){
        int available=int(std::size(zoneBand))-(depth<zoneMetalLevel);
        auto genres=subset(available,eventRoll(zoneJamTypes));
        for(int i=eventRoll(zoneFirstJamWaves);i<waves;i+=eventRoll(zoneNextJamWaves)){
            int genre=genres[index(genres)];
            auto& w=s.waves[i];w.genre=jamRules[genre].id;
            auto& band=zoneBand[genre];auto& zombie=band[index(band)];
            vector<int> slots;
            for(int j=0;j<int(w.spawn.size());++j)if(!w.spawn[j].id.ends_with("_flag"))slots.push_back(j);
            for(int n=eventRoll(zoneJamZombiesToReplace);n>0;--n){
                if(slots.empty())w.spawn.push_back({zombie,-1,9,9,0});
                else w.spawn[take(slots)].id=zombie;
            }
        }
    }else if(s.wi==9){
        auto species=subset(int(std::size(zoneDinosaurs)),eventRoll(zoneDinoTypes));
        for(int i=eventRoll(zoneFirstDinoWaves);i<waves;i+=eventRoll(zoneNextDinoWaves)){
            auto type=zoneDinosaurs[species[index(species)]];
            for(int row:subset(5,eventRoll(zoneDinoCountInWave)))
                s.waves[i].dinosaurs.push_back({type,row,0});
        }
    }else if(s.wi==10){
        int minCol=rollSpan(zoneMinimumLilypadColumn),maxCol=rollSpan(zoneMaximumLilypadColumn);
        auto spots=cells(minCol,maxCol);
        for(int n=rollSpan(zoneNumberOfLilypads);n>0&&!spots.empty();--n){
            auto [c,r]=take(spots);s.init.push_back({c,r,zoneLilyPad});
        }
        int low=rollSpan(zoneMinimumTideLevel),high=rollSpan(zoneMaximumTideLevel);
        int minStep=rollSpan(zoneMinimumTideDelta),maxStep=rollSpan(zoneMaximumTideDelta);
        int level=s.tide=rollSpan(zoneStartingTideLevel);
        int first=1;
        for(int flag=0;flag<waves;++flag)if(s.waves[flag].flag||flag==waves-1){
            // Low tides need both a preceding high-water wave and room for a retreat.
            vector<int> slots;
            for(int j=first+1;j<flag;++j)slots.push_back(j);
            for(int n=rollSpan(zoneLowTideEventsPerFlagWave);n>0&&!slots.empty();--n){
                int j=take(slots);
                erase_if(slots,[&](int other){return abs(other-j)<2;});
                int from=rollSpan(zoneLowTideStartLevel),to=max(low,from-rollSpan(zoneLowTideRecedeAmount));
                s.waves[j-1].tide=from;
                auto& w=s.waves[j];w.tide=to;
                int basic=rollSpan(zoneBasicLowTideZombiesPerLowTideEvent);
                int extra=rollSpan(zoneSpecialLowTideZombiesPerLowTideEvent);
                for(int k=0;k<basic+extra;++k)
                    w.spawn.push_back({k<basic?zoneLowBasic:zoneLowSpecial[index(zoneLowSpecial)],-1,
                                       9-from,8-to,0,false,0,true});
            }
            for(int j=first;j<=flag;++j){
                auto& change=s.waves[j].tide;
                if(j==waves-1)change=rollSpan(zoneFinalTideLevel);
                else if(change<0){
                    int delta=draw(minStep,maxStep);
                    bool rise=level-delta<low||(level+delta<=high&&draw(0,1));
                    change=clamp(level+(rise?delta:-delta),low,high);
                }
                level=change;
            }
            first=flag+1;
        }
    }else if(s.wi==11){
        vector<string> types;
        for(auto& [id,rule]:zoneRifts)types.push_back(id);
        int typeCount=eventRoll(zonePortalTypes);
        while(int(types.size())>typeCount)take(types);
        vector<int> lanes;
        for(int i=eventRoll(zoneFirstPortalWaves);i<waves;i+=eventRoll(zoneNextPortalWaves)){
            auto& id=types[index(types)];
            auto& pool=zoneRifts.at(id).pool;
            int count=eventRoll(zonePortalCountInWave);
            if(count>int(lanes.size()))lanes={0,1,2,3,4};
            while(count-->0){
                int row=take(lanes);
                Portal p{eventRoll(zoneColumnToSpawn),row,id};
                int n=eventRoll(zoneZombiesToSpawn),lo=eventRoll(zoneZombieRandomListStart),hi=eventRoll(zoneZombieRandomListEnd);
                while(n-->0)p.roster.push_back(pool[draw(lo,hi)]);
                s.waves[i].portals.push_back(std::move(p));
            }
        }
    }
}
