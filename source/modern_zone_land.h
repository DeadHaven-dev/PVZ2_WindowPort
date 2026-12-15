// Inside Game. Generate a board from its run seed without advancing combat RNG.
void zoneLand(Stage& s,int depth,mt19937& gen){
    auto draw=[&](int lo,int hi){return uniform_int_distribution<int>(lo,max(lo,hi))(gen);};
    auto amount=[&](const LandCurve* b){return draw(b[0].at(depth),b[1].at(depth));};
    auto take=[&](auto& items){
        int i=draw(0,int(items.size())-1);
        auto value=items[i];items[i]=items.back();items.pop_back();return value;
    };
    auto span=[](int lo,int hi){
        vector<int> values;for(int i=lo;i<=hi;++i)values.push_back(i);return values;
    };
    int wi=s.wi;
    if(wi==1||wi==7){
        auto& rule=wi==1?landEgypt:landDark;
        int count=rule.count.at(depth),last=rule.end.at(depth)-1;
        int first=min(rule.start.at(depth)-1,last-(count-1)/5);
        vector<Cell> cells;
        for(int c=first;c<=last;++c)for(int r=0;r<5;++r)cells.push_back({c,r});
        while(count-->0&&!cells.empty()){
            auto p=take(cells);s.graves.push_back({p.c,p.r,0});
        }
    }else if(wi==2){
        auto rows=landPlanks[draw(0,int(std::size(landPlanks))-1)];
        for(int r=0;r<5;++r)if(rows[r]=='1')s.planks.push_back(r);
    }else if(wi==3){
        auto columns=span(0,8);
        int carts=landCarts.at(depth);
        while(carts>0){
            int col=take(columns);
            // Each digit is a separate rail, including the split 11022 layout.
            string_view layout;
            do layout=landRails[draw(0,int(std::size(landRails))-1)];
            while(carts==1&&layout.find('2')!=string_view::npos);
            for(char id='1';layout.find(id)!=string_view::npos;++id){
                int lo=int(layout.find(id)),hi=int(layout.rfind(id));
                s.terrain.push_back({col,draw(lo,hi),"cart",lo,hi});--carts;
            }
        }
        return;
    }else if(wi==5){
        int count=amount(landGold);
        vector<int> options;
        for(int i=0;i<int(landGoldPatterns.size());++i)
            if(int(landGoldPatterns[i].size())>=count)options.push_back(i);
        auto cells=landGoldPatterns[take(options)];
        for(int i=0;i<count;++i){
            auto p=take(cells);s.terrain.push_back({p.c,p.r,"goldtile",0,0});
        }
    }else if(wi==6){
        static constexpr const char* groups[]={"linkalpha","linkbeta","linkgamma"};
        bool used[9][5]{};
        for(int group=0;group<landSets.at(depth);++group){
            struct Option {int layout,x,y;};
            vector<Option> free;
            for(int i=0;i<int(landLinks.size());++i)
                for(int c=0;c<landLinkColumns;++c)for(int r=0;r<5;++r){
                    auto fits=[&](Cell p){return p.c+c<9&&p.r+r<5&&!used[p.c+c][p.r+r];};
                    if(all_of(landLinks[i].begin(),landLinks[i].end(),fits))free.push_back({i,c,r});
                }
            if(free.empty())break;
            auto [layout,x,y]=take(free);
            for(auto p:landLinks[layout]){
                used[p.c+x][p.r+y]=true;
                s.terrain.push_back({p.c+x,p.r+y,groups[group],0,0});
            }
        }
    }else return;

    if(wi==7){
        int first=0;
        for(int i=0;i<int(s.waves.size());++i)if(s.waves[i].flag){
            auto slots=span(first,i);
            first=i+1;
            int graves=amount(landGraveEvents),rises=amount(landRiseEvents);
            while(graves-->0&&!slots.empty()){
                NightWave a{};
                for(int c=landStoneColumns[0].at(depth)-1;c<landStoneColumns[1].at(depth);++c)
                    for(int r=0;r<5;++r)a.positions.push_back({c,r});
                int n=amount(landStoneCount),bonus=min(n,amount(landBonus));
                a.kinds.resize(n);
                for(int j=0;j<bonus;++j)a.kinds[j]=draw(1,100)<=landLeafPercent?2:1;
                s.waves[take(slots)].night.push_back(std::move(a));
            }
            while(rises-->0&&!slots.empty()){
                // Match Adventure's warning, wait and eligible grave types.
                NightWave a{{},{0,1,2},vector<string>(amount(landRisers),landRiser),1};
                s.waves[take(slots)].night.push_back(std::move(a));
            }
        }
        return;
    }

    auto& raid=wi==1?landStorm:wi==2?landParty:wi==5?landPilots:landSpiders;
    auto slots=span(raid.first-1,int(s.waves.size())-1);
    int events=raid.count.at(depth),size=raid.size.at(depth);
    if(wi==1){
        // Storm count is capped independently in each flag interval.
        slots.clear();
        int first=raid.first-1;
        for(int i=0;i<int(s.waves.size());++i)if(s.waves[i].flag){
            auto pool=span(first,i);
            for(int j=0;j<landStormLimit&&!pool.empty();++j)slots.push_back(take(pool));
            first=max(first,i+1);
        }
        events=draw(min(events,int(landStormMin*depth)),events);
    }
    while(events-->0&&!slots.empty()){
        auto& wave=s.waves[take(slots)];
        int group=1+int(wave.spawn.size());
        int n=wi==1?draw(min(size,1+int(landStormSizeMin*depth)),size):size;
        for(int j=0;j<n;++j){
            // Designer counts come from the zone. The entries use the same
            // animation, fall, spacing and warning paths as Adventure waves.
            Spawn z{raid.zombie,-1,9,9,0};
            if(wi==1){
                z.lo=landStormStart.at(depth)-1;z.hi=landStormEnd.at(depth)-1;
                z.storm=true;z.delay=(j/2)*3.;z.group=group;
            }else if(wi==2)z.delay=j/3;
            else{
                z.lo=4;z.hi=7;z.fall=1.5;z.delay=min(1.,(j/2)*.2);z.group=group;
            }
            wave.spawn.push_back(std::move(z));
        }
    }
}
