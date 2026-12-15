#pragma once
#include <memory>
#include <cmath>
#include <algorithm>

namespace adventure {
struct SelectorSurface;
// UniverseScrollingArea works in a 600-high canvas. Window input and
// Adventure art meet here at the same 768-high coordinates.
struct WorldSelect {
    std::shared_ptr<SelectorSurface> surface;
    int preview=0,focus=-1,reveal=-1;
    double since=-10,revealed=-10,slideTime=.36;
    float from=0,drag=0;
    static constexpr float center=683,unit=768.f/600,buttonY=598;
    static float pitch(float width){return 176*unit+(width-729*unit)/7;}
    static int dot(float x,float y,int count){
        if(y<681||y>730)return -1;
        int j=int(std::round((x-center)/33+(count-1)*.5f));
        return j>=0&&j<count?j:-1;
    }
    static bool info(float x,float y){return std::abs(x-center)<=85&&y>=buttonY&&y<buttonY+57;}
    static bool dismiss(float x,float y){
        return (x>=1017&&x<=1107&&y>=43&&y<=132)||x<269||x>1097||y<53||y>734;
    }
    float position(double now)const{
        float t=float(std::clamp((now-since)/slideTime,0.,1.));
        return from+(focus-from)*t*t*(3-2*t)+drag;
    }
    void select(int target,double now,bool animate=true){
        from=animate&&focus>=0?position(now):float(target);
        focus=target;drag=0;since=now;
        slideTime=.31+.06*std::min(5.f,std::abs(from-focus));
    }
    void reset(){focus=reveal=-1;preview=0;drag=0;}
};
}