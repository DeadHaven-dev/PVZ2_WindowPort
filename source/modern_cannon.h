// Pirate Seas Day 12. Distances and control points are in the module's board units.
    bool gallery=false;
    int cannonScore=0,cannonShots=0,comboKills=0,comboPoints=0;
    double comboX=0,comboY=0,comboAge=0;
    bool cannonMode()const{return gallery;}
    double flyY(const Enemy& e)const{return e.flightY;}
    bool shootCannon(int r){
        if(!gallery||page!=Page::Play||age<0||r<0||r>=5)return false;
        auto p=at(1,r);
        if(!p||p->k!=20||p->cool>1e-7||p->burst>0)return false;
        p->anim="attack";p->time=0;p->released=false;p->cool=seeds[20].lo;
        ++cannonShots;return true;
    }
    struct FlightPoint{double x,y,d;};
    static const vector<FlightPoint>& flightPath(int lane){
        // Uniform clamped cubic splines. Solve the two tridiagonal systems once
        // and sample by distance so the bends do not change flight speed.
        static const auto paths=[](){
            array<vector<FlightPoint>,5> result;
            for(int r=0;r<5;++r){
                auto& p=flightPoints[r];
                int n=int(p.size());
                vector<double> diag(n,4),dx(n),dy(n);
                for(int i=1;i<n-1;++i){
                    dx[i]=3.*(p[i+1].c-p[i-1].c);dy[i]=3.*(p[i+1].r-p[i-1].r);
                    if(i>1){
                        diag[i]-=1/diag[i-1];dx[i]-=dx[i-1]/diag[i-1];dy[i]-=dy[i-1]/diag[i-1];
                    }
                }
                for(int i=n-2;i>0;--i){
                    dx[i]=(dx[i]-dx[i+1])/diag[i];dy[i]=(dy[i]-dy[i+1])/diag[i];
                }
                auto& out=result[r];
                FlightPoint prev{double(p[0].c),double(p[0].r),0};
                out.push_back(prev);
                double next=10;
                for(int i=0;i<n-1;++i)for(int j=1;j<=64;++j){
                    double t=j/64.,u=1-t;
                    auto coord=[&](double a,double b,const vector<double>& v){
                        return a+(b-a)*t*t*(3-2*t)+t*u*(u*v[i]-t*v[i+1]);
                    };
                    double x=coord(p[i].c,p[i+1].c,dx),y=coord(p[i].r,p[i+1].r,dy);
                    double d=prev.d+hypot(x-prev.x,y-prev.y);
                    while(next<=d){
                        double f=(next-prev.d)/(d-prev.d);
                        out.push_back({prev.x+f*(x-prev.x),prev.y+f*(y-prev.y),next});next+=10;
                    }
                    prev={x,y,d};
                }
                if(prev.d-out.back().d>1e-6)out.push_back(prev);
            }
            return result;
        }();
        return paths[lane];
    }
    void placeGull(Enemy& e){
        const auto& path=flightPath(e.row);
        double d=e.flightD,x=path.front().x-d,y=path.front().y;
        if(d>=0){
            size_t i=min(size_t(d/10),path.size()-2);
            auto a=path[i],b=path[i+1];
            double t=(d-a.d+max(0.,d-path.back().d))/(b.d-a.d);
            x=a.x+t*(b.x-a.x);y=a.y+t*(b.y-a.y);
            e.reverse=b.x>a.x;
        }
        e.x=leftX+(x-200)*cw/64;e.flightY=cy(0)+(y-222)*rh/76;
    }
    void queueGull(Enemy& e){
        e.flightD=-flightBuffer;
        for(auto it=enemies.rbegin()+1;it!=enemies.rend();++it)if(!it->dead&&it->row==e.row){
            e.flightD=it->flightD<0?it->flightD-flightBuffer:-3*flightBuffer;
            break;
        }
        placeGull(e);
    }
    void flyGull(Enemy& e){
        e.time+=dt;
        const double length=flightPath(e.row).back().d;
        double& front=flockFront[e.row];
        if(front-e.flightD>=flightBuffer){
            auto smooth=[](double t){return t*t*(3-2*t);};
            double f=smooth(smooth(clamp(1-e.flightD/length,0.,1.)));
            e.flightD+=dt*(flightSlow+(flightSpeed-flightSlow)*f);
            if(e.flightD>length+75){e.dead=true;e.time=duration(e.key());return;}
            placeGull(e);
        }
        front=e.flightD;
    }
    array<double,5> flockFront{};
    void awardCannon(int hits,double x,double y){
        if(!hits)return;
        const CannonBonus* bonus=nullptr;
        for(auto& b:cannonBonuses)if(hits>=b.kills)bonus=&b;
        comboPoints=hits*cannonKill*(bonus?bonus->multiplier:1);
        comboX=x;comboY=y;comboAge=1.5;comboKills=hits;
        cannonScore+=comboPoints;
        if(bonus)audio.play(bonus->cue);
    }
