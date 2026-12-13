#pragma once
#include <future>
#include <thread>

// All pixels are premultiplied BGRA. SSE2 is part of the Windows x64 baseline.
struct SpritePixels {
    int width,height;
    std::vector<uint32_t> pixels;
    std::vector<std::pair<int,int>> spans;

    static __m128i unpack(uint32_t pixel) {
        return _mm_unpacklo_epi8(_mm_cvtsi32_si128(pixel),_mm_setzero_si128());
    }
    static __m128i interpolate(__m128i a,__m128i b,int fraction) {
        return _mm_srli_epi16(_mm_add_epi16(_mm_mullo_epi16(a,_mm_set1_epi16(short(256-fraction))),
                                            _mm_mullo_epi16(b,_mm_set1_epi16(short(fraction)))),8);
    }
    struct Sample {int first,second,fraction;};
    static Sample sample(int pos,int source,int target) {
        int fixed=int(std::clamp(((pos+0.5)*source/target-0.5)*256.,0.,(source-1)*256.));
        return {fixed/256,std::min(fixed/256+1,source-1),fixed%256};
    }
    // Horizontal interpolation is reusable across neighboring destination rows.
    // Process the vertical pass in packed BGRA groups without per-pixel gathers.
    static void scale(const uint32_t* source,int sw,int sh,int stride,uint32_t* dest,int w,int h,bool sparse=false) {
        std::vector<Sample> columns(w);
        for(int x=0;x<w;++x)columns[x]=sample(x,sw,w);
        std::vector<uint32_t> rows(size_t(w)*2);
        int current[2]={-1,-1},first[2]={0,0},limit[2]={w,w};
        auto line=[&](int y){
            auto out=rows.data()+(y&1)*w;
            if(current[y&1]!=y){
                auto in=source+size_t(y)*stride;
                int left=0,right=w;
                if(sparse){
                    // Only scale fragments with nonempty source taps. Leave
                    // one tap on either side for the original bilinear edge.
                    int lo=0,hi=sw;
                    while(lo<hi && !in[lo])++lo;
                    while(hi>lo && !in[hi-1])--hi;
                    if(lo==hi){left=w;right=0;}
                    else {
                        left=int(std::lower_bound(columns.begin(),columns.end(),lo,
                            [](Sample c,int v){return c.second<v;})-columns.begin());
                        right=int(std::lower_bound(columns.begin(),columns.end(),hi,
                            [](Sample c,int v){return c.first<v;})-columns.begin());
                    }
                    int i=y&1;
                    if(first[i]<limit[i])std::fill(out+first[i],out+limit[i],0u);
                    first[i]=left;limit[i]=right;
                }
                for(int x=left;x<right;++x){
                    auto c=columns[x];
                    auto pixel=interpolate(unpack(in[c.first]),unpack(in[c.second]),c.fraction);
                    out[x]=_mm_cvtsi128_si32(_mm_packus_epi16(pixel,_mm_setzero_si128()));
                }
                current[y&1]=y;
            }
            return out;
        };
        auto zero=_mm_setzero_si128();
        for(int y=0;y<h;++y,dest+=w){
            auto row=sample(y,sh,h);
            auto a=line(row.first),b=line(row.second);
            int x=std::min(first[row.first&1],first[row.second&1]);
            int end=std::max(limit[row.first&1],limit[row.second&1]);
            for(;x+4<=end;x+=4){
                auto src1=_mm_loadu_si128(reinterpret_cast<const __m128i*>(a+x));
                auto src2=_mm_loadu_si128(reinterpret_cast<const __m128i*>(b+x));
                auto lo=interpolate(_mm_unpacklo_epi8(src1,zero),_mm_unpacklo_epi8(src2,zero),row.fraction);
                auto hi=interpolate(_mm_unpackhi_epi8(src1,zero),_mm_unpackhi_epi8(src2,zero),row.fraction);
                _mm_storeu_si128(reinterpret_cast<__m128i*>(dest+x),_mm_packus_epi16(lo,hi));
            }
            for(;x<end;++x)dest[x]=_mm_cvtsi128_si32(_mm_packus_epi16(interpolate(unpack(a[x]),unpack(b[x]),row.fraction),zero));
        }
    }
    SpritePixels(const Clip& clip,DWORD frame,int w,int h,bool flip):width(w),height(h),spans(h) {
        auto source=clip.decode(frame);
        if(w==int(clip.width) && h==int(clip.height))pixels=std::move(source);
        else {
            pixels.resize(size_t(w)*h);
            // resize zeroes the backing store, so untouched spans stay clear.
            scale(source.data(),clip.width,clip.height,clip.width,pixels.data(),w,h,clip.width>=190);
        }
        for(int y=0;y<h;++y){
            auto row=pixels.data()+size_t(y)*w;
            if(flip)std::reverse(row,row+w);
            int left=0,right=w;
            while(left<right && !(row[left]>>24))++left;
            while(right>left && !(row[right-1]>>24))--right;
            spans[y]={left,right};
        }
    }
    size_t bytes() const {return pixels.size()*4+spans.size()*sizeof(spans[0]);}
    static __m128i blendPairs(__m128i src,__m128i dst) {
        auto alpha=_mm_shufflehi_epi16(_mm_shufflelo_epi16(src,_MM_SHUFFLE(3,3,3,3)),_MM_SHUFFLE(3,3,3,3));
        auto a=_mm_sub_epi16(_mm_set1_epi16(255),alpha);
        auto product=_mm_add_epi16(_mm_mullo_epi16(dst,a),_mm_set1_epi16(128));
        return _mm_add_epi16(src,_mm_srli_epi16(_mm_add_epi16(product,_mm_srli_epi16(product,8)),8));
    }
    static void over(uint32_t* dst,const uint32_t* src,int count) {
        auto zero=_mm_setzero_si128();
        for(;count>=4;count-=4,src+=4,dst+=4){
            auto s=_mm_loadu_si128(reinterpret_cast<const __m128i*>(src));
            if(_mm_movemask_epi8(_mm_cmpeq_epi32(s,zero))==0xffff)continue;
            auto alpha=_mm_srli_epi32(s,24);
            if(_mm_movemask_epi8(_mm_cmpeq_epi32(alpha,_mm_set1_epi32(255)))!=0xffff){
                auto d=_mm_loadu_si128(reinterpret_cast<const __m128i*>(dst));
                auto lo=blendPairs(_mm_unpacklo_epi8(s,zero),_mm_unpacklo_epi8(d,zero));
                auto hi=blendPairs(_mm_unpackhi_epi8(s,zero),_mm_unpackhi_epi8(d,zero));
                s=_mm_packus_epi16(lo,hi);
            }
            _mm_storeu_si128(reinterpret_cast<__m128i*>(dst),s);
        }
        for(int i=0;i<count;++i){
            auto out=blendPairs(unpack(src[i]),unpack(dst[i]));
            dst[i]=_mm_cvtsi128_si32(_mm_packus_epi16(out,zero));
        }
    }
    void draw(Surface& target,int x,int y,RECT clip,bool flash=false,bool frozen=false,int opacity=256,int charge=0) const {
        int top=std::max(0,int(clip.top)-y),bottom=std::min(height,int(clip.bottom)-y);
        for(int row=top;row<bottom;++row) {
            auto [left,right]=spans[row];
            left=std::max(left,int(clip.left)-x);right=std::min(right,int(clip.right)-x);
            if(left>=right)continue;
            auto dst=static_cast<uint32_t*>(target.bits)+size_t(y+row)*target.width+(x+left);
            auto src=pixels.data()+size_t(row)*width+left;
            if(opacity<256){
                const auto amount=_mm_set1_epi16(short(opacity));
                for(int i=0;i<right-left;++i){
                    auto faded=_mm_srli_epi16(_mm_mullo_epi16(unpack(src[i]),amount),8);
                    dst[i]=_mm_cvtsi128_si32(_mm_packus_epi16(blendPairs(faded,unpack(dst[i])),_mm_setzero_si128()));
                }
            } else if(!flash && !frozen && !charge)over(dst,src,right-left);
            else if(charge && !frozen && !flash){
                const auto strength=_mm_set_epi16(0,0,0,0,0,short(charge/5),short(charge),0);
                const auto zero=_mm_setzero_si128();
                for(int i=0;i<right-left;++i){
                    auto color=unpack(src[i]);
                    auto room=_mm_subs_epu16(_mm_shufflelo_epi16(color,255),color);
                    auto tint=_mm_add_epi16(color,_mm_srli_epi16(_mm_mullo_epi16(room,strength),8));
                    dst[i]=_mm_cvtsi128_si32(_mm_packus_epi16(blendPairs(tint,unpack(dst[i])),zero));
                }
            }
            else {
                auto zero=_mm_setzero_si128();
                for(int i=0;i<right-left;++i){
                    auto color=unpack(src[i]);
                    auto fill=_mm_shufflelo_epi16(color,255);
                    if(frozen)fill=_mm_srli_epi16(_mm_mullo_epi16(fill,_mm_set_epi16(0,0,0,0,256,40,184,256)),8);
                    auto bright=_mm_avg_epu16(color,fill);
                    dst[i]=_mm_cvtsi128_si32(_mm_packus_epi16(blendPairs(bright,unpack(dst[i])),zero));
                }
            }
        }
    }
};

class SpriteCache {
    using Key=std::tuple<int,DWORD,int,int,bool>;
    using Entry=std::pair<Key,SpritePixels>;
    std::list<Entry> recent;
    std::map<Key,std::list<Entry>::iterator> index;
    size_t bytes=0;
    using Request=std::pair<Key,const Clip*>;
    std::vector<Request> upcoming;
    using Batch=std::future<std::list<Entry>>;
    std::array<Batch,2> batches;
    unsigned workerLimit=std::thread::hardware_concurrency()>=6?2:1;
    bool parallel=std::thread::hardware_concurrency()>=4;
    bool predict=false;
    void inserted(){
        index.emplace(recent.front().first,recent.begin());bytes+=recent.front().second.bytes();
        while(bytes>96*1024*1024 && recent.size()>1) {
            bytes-=recent.back().second.bytes();index.erase(recent.back().first);recent.pop_back();
        }
    }
public:
#ifdef PORT_TEST
    bool checkProportions=false;
    size_t proportionChecks=0;
    size_t demand=0,called=0;
    bool recordMisses=false;
    std::map<int,std::pair<int,double>> missById;
    double demandMs=0;
#endif
    // Only use a second worker for crowded frames. Never block on the
    // previous prediction or mutate the
    // cache from a worker. The main thread can still draw any pose on demand.
    void beginFrame(bool active){
        predict=false;
        if(!parallel)return;
        for(auto& batch:batches)if(batch.valid()){
            if(batch.wait_for(std::chrono::seconds(0))!=std::future_status::ready)continue;
            auto ready=batch.get();
            while(!ready.empty()){
                if(index.contains(ready.front().first)){ready.pop_front();continue;}
                recent.splice(recent.begin(),ready,ready.begin());
                inserted();
            }
        }
        predict=active && (!batches[0].valid() || (workerLimit==2 && !batches[1].valid()));
    }
    void anticipate(int id,const Clip& clip,double time,bool loop,int w,int h,bool flip){
        // The rope spans almost the whole screen but most of its pixels are
        // transparent. Predict its frames on the worker along with the walkers.
        bool swing=id==gameData::swashSwing || id==gameData::swashFall;
        bool debris=id==gameData::tombBreak || id==gameData::tombCracks ||
                    id==gameData::tombChips || id==gameData::tombChunks;
        if(!predict || upcoming.size()>=24 || size_t(w)*h>(swing?1800000:debris?640000:160000) || clip.count<2)return;
        DWORD frame=clip.index(time+1./clip.fps,loop);
        Key key{id,frame,w,h,flip};
        if(index.contains(key))return;
        for(auto& r:upcoming)if(r.first==key)return;
        upcoming.emplace_back(key,&clip);
    }
    void endFrame(){
        predict=false;
        if(upcoming.empty())return;
        auto submit=[](std::vector<Request>& pending){
            return std::async(std::launch::async,[work=std::move(pending)]{
                std::list<Entry> result;
                for(auto& [key,clip]:work){
                    auto [id,frame,w,h,flip]=key;
                    result.emplace_back(std::piecewise_construct,std::forward_as_tuple(key),
                                        std::forward_as_tuple(*clip,frame,w,h,flip));
                }
                return result;
            });
        };
        try{
            if(workerLimit==2 && !batches[0].valid() && !batches[1].valid() && upcoming.size()>=8){
                // Balance by pixel area so a large tomb effect cannot hold up
                // all the smaller walkers behind it in the queue.
                auto area=[](const Request& r){return std::get<2>(r.first)*std::get<3>(r.first);};
                std::sort(upcoming.begin(),upcoming.end(),[&](auto& a,auto& b){return area(a)>area(b);});
                std::vector<Request> jobs[2];
                int load[2]{};
                for(auto& frame:upcoming){
                    int slot=load[1]<load[0];
                    load[slot]+=area(frame);
                    jobs[slot].push_back(frame);
                }
                batches[0]=submit(jobs[0]);batches[1]=submit(jobs[1]);
            }else batches[batches[0].valid()?1:0]=submit(upcoming);
        }catch(const std::system_error&){parallel=false;}
        upcoming.clear();
    }
    const SpritePixels& get(int id,const Clip& clip,DWORD frame,int w,int h,bool flip) {
#ifdef PORT_TEST
        if(checkProportions){
            // Integer target dimensions may each round by half a pixel.
            if(2*std::abs(double(w)*clip.height-double(h)*clip.width)>clip.width+clip.height)
                throw std::runtime_error("Stretched sprite in lawn capture");
            ++proportionChecks;
        }
#endif
        Key key{id,frame,w,h,flip};
#ifdef PORT_TEST
        ++called;
#endif
        auto it=index.find(key);
        if(it!=index.end()){
            recent.splice(recent.begin(),recent,it->second);
            return it->second->second;
        }
#ifdef PORT_TEST
        ++demand;auto started=std::chrono::steady_clock::now();
#endif
        recent.emplace_front(std::piecewise_construct,std::forward_as_tuple(key),
                             std::forward_as_tuple(clip,frame,w,h,flip));
        inserted();
#ifdef PORT_TEST
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
        demandMs+=ms;
        if(recordMisses){auto& m=missById[id];++m.first;m.second+=ms;}
#endif
        return recent.front().second;
    }
};

// A dialogue pose fills much of the screen and is rarely reused. Keep just the
// current and upcoming poses per speaker. Only the render thread touches the DIB.
class DialogueFrames {
    using Key=std::tuple<int,DWORD,int,int>;
    Key active{},pending{};
    std::unique_ptr<SpritePixels> pixels;
    std::future<std::unique_ptr<SpritePixels>> next;
public:
    void prepare(int id,const Clip& clip,DWORD frame,int w,int h) {
        Key wanted{id,frame,w,h};
        if(wanted==active || (next.valid() && wanted==pending))return;
        if(next.valid())next.get(); // one decompressor per clip
        pending=wanted;
        next=std::async(std::launch::async|std::launch::deferred,[&clip,frame,w,h]{
            return std::make_unique<SpritePixels>(clip,frame,w,h,false);
        });
    }
    const SpritePixels& get(int id,const Clip& clip,double time,int w,int h) {
        auto frame=clip.index(time,true);
        Key wanted{id,frame,w,h};
        if(wanted!=active){
            prepare(id,clip,frame,w,h);
            pixels=next.get();active=wanted;
        }
        prepare(id,clip,clip.index(time+1./clip.fps,true),w,h);
        return *pixels;
    }
};

