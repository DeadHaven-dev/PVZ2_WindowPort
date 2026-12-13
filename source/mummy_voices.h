#pragma once

// Play_Zomb_Switch_Vox_Groan is independent of the six Play_FinalWave posts.
// The switch changes on the count of the four stage types (ARM 4e3648..4e3894).
// Advance on the mixer's clock so double-speed play never cuts a sample short.
template<const auto& Layers,const auto& Durations>
class LawnVoices {
    struct Channel {
        double remaining=0;
        int recent[3]={-1,-1,-1};
        int choose(const auto& layer,std::mt19937& rng){
            int avoid=std::min({layer.avoid,layer.size-1,3});
            int choices[std::size(Durations)],n=0;
            for(int i=0;i<layer.size;++i){
                int index=layer.takes[i];
                if(std::find(recent,recent+avoid,index)==recent+avoid)choices[n++]=index;
            }
            int result=choices[std::uniform_int_distribution<int>(0,n-1)(rng)];
            recent[2]=recent[1];recent[1]=recent[0];recent[0]=result;
            return result;
        }
    };
    std::array<Channel,std::size(Layers)> channels{};
    std::array<double,std::size(Durations)> until{};
    int group=0;
    double pending=0;
public:
    static int basicCount(const Game& g){
        return int(std::count_if(g.zombies.begin(),g.zombies.end(),[](const Zombie& z){
            return z.hp>0 && !z.headless && !z.powerKill && z.camelPart<0 && !z.explorer && !z.pharaoh && !z.ra && !z.raiser && !z.swash && !z.gull && z.crew==Zombie::regular;
        }));
    }
    static int switchValue(int count){
        int value=0;
        for(size_t i=0;i<std::size(Layers);++i)if(count>=Layers[i].count)value=Layers[i].count;
        return value;
    }
    bool active() const {return group!=0;}
    template<class Play> void advance(int count,double dt,std::mt19937& rng,Play play){
        int selected=switchValue(count);
        if(!selected){group=0;until.fill(0);return;}
        // The play action fires once, four seconds after the count first
        // goes above zero. At that point evaluate the latest switch value.
        if(!group){group=-1;pending=gameData::groanLead;return;}
        if(group<0){
            pending-=dt;
            if(pending>1e-8)return;
        }
        for(auto& cooldown:until)cooldown=std::max(0.,cooldown-dt);
        for(size_t i=0;i<channels.size();++i){
            const auto& layer=Layers[i];
            if(layer.count!=selected)continue;
            auto& track=channels[i];
            if(group!=selected)track.remaining=layer.lead+(group<0?pending:0.);
            else track.remaining-=dt;
            if(track.remaining>1e-8)continue;
            int index=track.choose(layer,rng);
            // An outgoing layer can still be audible during a switch.
            if(until[index]>0){track.remaining=until[index];continue;}
            play(index);
            until[index]=Durations[index];
            track.remaining=until[index]+layer.delay+std::uniform_real_distribution<double>(0.,layer.spread)(rng);
        }
        group=selected;
    }
};
using MummyVoices=LawnVoices<gameData::mummyLayers,gameData::mummyLength>;
using PirateVoices=LawnVoices<gameData::pirateLayers,gameData::deckLength>;

