#pragma once

struct Album {
    struct Song {
        std::filesystem::path path;
        std::wstring group,title;
        int length;
    };
    std::vector<Song> songs;
    static constexpr int rows=5;
    int page=0,current=0,requested=-1;
    bool playing=false,failed=false;
    Sound::Recording audio;
    std::future<Sound::Recording> loading;

    static std::filesystem::path location(){
        wchar_t path[32768]{};
        DWORD size=GetModuleFileNameW(nullptr,path,DWORD(std::size(path)));
        if(!size || size>=std::size(path))return {};
        auto root=std::filesystem::path(path).parent_path();
#ifdef PVZ_JOINED
        if(!std::filesystem::exists(root/L"Soundtrack"/L"Soundtrack.m3u8"))
            return root.parent_path().parent_path()/L"build"/L"Release"/L"Soundtrack";
#endif
        return root/L"Soundtrack";
    }
    explicit Album(const std::filesystem::path& root=location()){
        if(root.empty())return;
        // Only read the two-level local filenames emitted by export_score.py.
        // Never pass playlist entries to a shell, URL handler or media player.
        std::ifstream input(root/L"Soundtrack.m3u8");
        std::string line;
        int duration=0;
        while(songs.size()<256 && std::getline(input,line)){
            if(line.starts_with("#EXTINF:")){
                duration=0;
                for(char c:line.substr(8)){
                    if(c<'0' || c>'9' || duration>999)break;
                    duration=duration*10+c-'0';
                }
                continue;
            }
            auto slash=line.find('/');
            if(!duration || line.size()>180 || slash==line.npos || slash<4 || slash+9>line.size() ||
               !line.ends_with(".wav") || line.find('/',slash+1)!=line.npos ||
               line.substr(0,line.size()-4).find_first_not_of(" /-0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ")!=line.npos ||
               !std::isdigit((unsigned char)line[0]) || !std::isdigit((unsigned char)line[slash+1]))continue;
            std::wstring name(line.begin(),line.end());
            songs.push_back({root/name,name.substr(3,slash-3),name.substr(slash+4,name.size()-slash-8),duration});
            duration=0;
        }
#ifdef PVZ_JOINED
        static constexpr const wchar_t* extra[][2]={
            {L"title",L"Main Menu"},{L"space",L"Worlds"},{L"tutorial",L"Player's House"},
            {L"egypt",L"Ancient Egypt"},{L"pirate",L"Pirate Seas"},{L"pirateFlag",L"Pirate Seas - Wave"},
            {L"pirateFinal",L"Pirate Seas - Finale"},{L"cowboy",L"Wild West"},
            {L"iceage",L"Frostbite Caves"},{L"lostcity",L"Lost City"},{L"future",L"Far Future"},
            {L"dark",L"Dark Ages"},{L"eighties",L"Neon Mixtape Tour"},{L"dino",L"Jurassic Marsh"},
            {L"beach",L"Big Wave Beach"},{L"modern",L"Modern Day"}};
        for(auto& track:extra){
            auto path=std::filesystem::path(L"content")/(std::wstring(track[0])+L".wav");
            std::ifstream stream(path,std::ios::binary);
            DWORD rate=0;
            if(stream.seekg(28).read(reinterpret_cast<char*>(&rate),4) && rate)
                songs.push_back({path,L"13.6.3",track[1],int(std::filesystem::file_size(path)/rate)});
        }
#endif
    }
    int pages() const {return (int(songs.size())+rows-1)/rows;}
    static std::wstring stamp(int t){
        return std::to_wstring(t/60)+(t%60<10?L":0":L":")+std::to_wstring(t%60);
    }
    void close(){
        if(audio.buffer)audio.buffer->Stop();
        audio={};playing=failed=false;
        // A pending read can finish in the background. It cannot start playback.
    }
    void start(int index){
        close();current=(index+int(songs.size()))%int(songs.size());page=current/rows;
        playing=true;
    }
    void toggle(){
        if(!audio.buffer){
            if(playing)playing=false;
            else start(current);
            return;
        }
        if(playing)audio.buffer->Stop();
        else if(FAILED(audio.buffer->Play(0,0,0))){close();failed=true;return;}
        playing=!playing;
    }
    void update(Sound& sound){
        if(!playing)return;
        if(audio.buffer){
            if(audio.playing())return;
            if(current+1==int(songs.size())){close();return;}
            start(current+1);
        }
        if(loading.valid()){
            if(loading.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
            auto ready=loading.get();
            if(requested==current){
                audio=std::move(ready);
                if(!audio.buffer || FAILED(audio.buffer->Play(0,0,0))){close();failed=true;}
                return;
            }
        }
        requested=current;
        loading=sound.loadRecording(songs[current].path);
    }
};
