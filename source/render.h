#pragma once
#include <compressapi.h>
#include <cstring>
#include <emmintrin.h>
#include <list>
#include <tuple>

// A top-down DIB can be both a GDI+ pixel buffer and a Win32 blit source.
class Surface {
    HBITMAP dib{};
    HGDIOBJ old{};
    void reset() {
        bitmap.reset();
        if(old)SelectObject(dc,old);
        if(dib)DeleteObject(dib);
        old=nullptr;dib=nullptr;bits=nullptr;
        width=height=0;
    }
public:
    HDC dc=CreateCompatibleDC(nullptr);
    int width=0,height=0;
    void* bits=nullptr;
    std::unique_ptr<Bitmap> bitmap;
    Surface()=default;
    Surface(const Surface&)=delete;
    ~Surface(){reset();if(dc)DeleteDC(dc);}
    void resize(int w,int h) {
        if(w==width && h==height)return;
        reset();
        BITMAPINFO info{};
        info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;
        info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!dc || !dib)throw std::runtime_error("Could not allocate the display surface");
        old=SelectObject(dc,dib);
        bitmap=std::make_unique<Bitmap>(w,h,w*4,PixelFormat32bppPARGB,static_cast<BYTE*>(bits));
        if(bitmap->GetLastStatus()!=Ok)throw std::runtime_error("Could not attach the display surface");
        width=w;height=h;
    }
};

struct Clip {
    float pivotX,pivotY;
    DWORD width,height,fps,count;
    const DWORD *order,*offsets;
    const BYTE* payload;
    // XPRESS decoders have mutable state. Each worker needs its own handle,
    // even when two frames share the same read-only compressed clip.
    struct Decoder {
        DECOMPRESSOR_HANDLE handle{};
        Decoder(){
            if(!CreateDecompressor(COMPRESS_ALGORITHM_XPRESS_HUFF,nullptr,&handle))
                throw std::runtime_error("Could not open animation decoder");
        }
        ~Decoder(){CloseDecompressor(handle);}
    };
    explicit Clip(int id) {
        auto module=GetModuleHandleW(nullptr);
        auto resource=FindResourceW(module,MAKEINTRESOURCEW(id),RT_RCDATA);
        auto length=SizeofResource(module,resource);
        auto header=static_cast<const DWORD*>(LockResource(LoadResource(module,resource)));
        if(!header || length<32)throw std::runtime_error("Missing animation");
        std::memcpy(&pivotX,header,sizeof(float));std::memcpy(&pivotY,header+1,sizeof(float));
        header+=2;length-=8;
        width=header[0];height=header[1];fps=header[2];count=header[3];
        auto unique=header[4];
        size_t words=6ull+count+unique;
        if(!width || !height || !fps || !count || !unique || unique>count || words>length/4)
            throw std::runtime_error("Invalid animation header");
        order=header+5;offsets=order+count;payload=reinterpret_cast<const BYTE*>(header+words);
        if(offsets[0] || offsets[unique]!=length-4*words || !std::is_sorted(offsets,offsets+unique+1) ||
           *std::max_element(order,order+count)>=unique)
            throw std::runtime_error("Invalid animation index");
    }
    Clip(const Clip&)=delete;
    DWORD index(double seconds,bool loop) const {
        auto tick=animationFrame(seconds,fps);
        return order[loop?tick%count:std::min<uint64_t>(tick,count-1)];
    }
    std::vector<uint32_t> decode(DWORD i) const {
        static thread_local Decoder decoder;
        std::vector<uint32_t> pixels(size_t(width)*height);
        SIZE_T actual=0,bytes=pixels.size()*4;
        if(!Decompress(decoder.handle,payload+offsets[i],offsets[i+1]-offsets[i],pixels.data(),bytes,&actual) || actual!=bytes)
            throw std::runtime_error("Could not decode animation frame");
        return pixels;
    }
};

