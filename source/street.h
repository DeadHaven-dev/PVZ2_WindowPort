    // PlaceStreetZombies (19002c) builds a count per wave type. The
    // flag carrier is inserted by the wave manager, outside that list.
    struct WaitingZombie {
        int kind,column,row;
        // 18ff38 uses 23x35 cells on the street and a 15-unit odd column step.
        double x() const {return left+(9*64+27.5+column*23)*boardUnit;}
        double y() const {return cy(0)+(192-222+row*35+15*(column&1))*rowUnit+gameData::walkerFoot;}
    };
    std::vector<WaitingZombie> street;
    static int streetType(const gameData::Enemy& e){return e.ra?3:e.armor==15?2:e.armor;}
    void fillStreet(){
        using namespace gameData;
        street.clear();
        if(stage<4 || shootingGallery() || pyramidDay() || memoryDay() || powerDay())return;
        int freq[std::size(streetLayout)+5]{},total=0;
        for(int i=0;i<level().waves;++i){
            auto group=waveAt(i);
            for(int j=0;j<group.count;++j){
                auto& e=waveEnemy(group.first+j);
                if(e.armor!=3){++freq[streetType(e)];++total;}
            }
        }
        if(!total)return;
        // 190ad4: disabled cells start at 5. The first pass reserves a
        // full rectangle for large rigs. The second uses six proportional
        // slots, with at least one copy of every regular type (191178).
        int occupied[9][10]{};
        for(int y=0;y<10;++y)for(int x=0;x<9;++x)
            if((pirateDay()?pirateStreet:egyptStreet)[y]&(1<<x))occupied[x][y]=5;
        auto visual=random; // Looking at the lineup never changes combat RNG.
        for(int pass=0;pass<2;++pass)for(int kind=0;kind<int(std::size(freq));++kind){
            if(!freq[kind])continue;
            auto a=streetLayout[kind>=int(std::size(streetLayout))?0:kind];
            if(kind==12 || kind==13){a.w=a.cw=3;a.h=2;a.ch=1;a.x=-2;a.y=-1;}
            bool large=a.w>2 || a.h>2;
            if(large!=(pass==0))continue;
            int copies=large?1:std::max(1,6*freq[kind]/total);
            for(int j=0;j<copies;++j){
                // 191430 / 19171c. Try a clear full footprint, then allow
                // the outside edge to overlap, then use the critical size.
                std::array<int,90> choices;
                int count=0;
                for(int test=0;test<3 && !count;++test){
                    int w=test==2?a.cw:a.w,h=test==2?a.ch:a.h;
                    for(int x=0;x<=9-w;++x)for(int y=0;y<=10-h;++y){
                        bool ok=true;
                        for(int i=0;i<w && ok;++i)for(int k=0;k<h;++k)
                            if(occupied[x+i][y+k]>int(test!=0)){ok=false;break;}
                        if(ok)choices[count++]=10*x+y;
                    }
                }
                int spot=count?choices[std::uniform_int_distribution<int>(0,count-1)(visual)]:33;
                int x=spot/10,y=spot%10;
                for(int i=0;i<a.w && i+x<9;++i)for(int k=0;k<a.h && k+y<10;++k)
                    occupied[i+x][k+y]=std::max(occupied[i+x][k+y],i<a.cw && k<a.ch?3:1);
                street.push_back({kind,x-a.x,y-a.y});
            }
        }
        std::stable_sort(street.begin(),street.end(),[](const auto& a,const auto& b){return a.y()<b.y();});
    }
