// Native title controls. Keep destinations explicit, outside the drawing and input code.
    static constexpr wchar_t discordInvite[]=L"https://discord.gg/48GDFhjRft";
    static constexpr wchar_t githubPage[]=L"https://github.com/DeadHaven-dev/PVZ2_WindowPort";
    static bool openTitleLink(const wchar_t* url,std::wstring* capture){
        if(capture){*capture=url;return true;}
        return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",url,nullptr,nullptr,SW_SHOWNORMAL))>32;
    }
    struct ChangeNote {const wchar_t* heading;const wchar_t* text;};
    struct Update {const wchar_t* title;ChangeNote notes[3];};
    // Newest first. Each update has its own page in the hammer menu.
    static constexpr Update updates[]={
#if defined(PVZ_JOINED) || defined(PVZ_MODERN)
        {L"Dec 13, 2026  \u00b7  Wild West Days 8 to 25",{{
            L"Showdown on the rails",L"Stack Pea Pods on moving carts. Watch for Gargantuars, charging bulls and Chicken Wranglers."},{
            L"New upgrades",L"Day 11 adds another 25% shovel refund. Repair damaged nuts after Day 15 and refresh seeds with Plant Food after Day 20."},{
            L"Day 25",L"Dodge the War Wagon's rockets with your minecarts. Win the trophy to open Frostbite Caves."}}},
        {L"Dec 13, 2026  \u00b7  From ship to frontier",{{
            L"Pirate Seas Day 25",L"Interrupt the Plank Walker's cannon before six Imps land on deck. Win the trophy to open Wild West."},{
            L"Adventure progress",L"Win each day to unlock the next one. Replay your victories or check a locked day to see where to go."},{
            L"Wild West",L"Move plants on minecarts and watch for Prospectors. The Corral and Last Stand each have their own music."}}},
        {L"Dec 13, 2026  \u00b7  Zomboss at the pyramids",{{
            L"Ancient Egypt Day 25",L"Interrupt the Sphinx-inator's charge to stun it. Win the trophy and press Continue to sail to Pirate Seas."},{
            L"Conveyor belts",L"The mix and timing of packets now respond to your defenses and the packets waiting on the belt."},{
            L"Pirate Seas",L"Face Imp Cannons from Day 10. Bounce pirates with Spring Bean and click Coconut Cannon to fire."}}},
        {L"Dec 13, 2026  \u00b7  Ancient Egypt",{{
            L"Last Stand",L"Plan your defenses on Days 18 and 24. The shovel refunds all sun until you start the onslaught."},{
            L"Day 21",L"Try Twin Sunflower and Melon-pult. Your first win adds 25 starting sun to regular Adventure battles."},{
            L"Sandstorms",L"Watch for mummies riding in on sandstorms. Tombstones now vary within each day's marked columns."}}},
        {L"Dec 13, 2026  \u00b7  Lawn and rewards",{{
            L"On the lawn",L"Hits now land at first contact. Ground traps ignore flying zombies, and bites keep a steady rhythm."},{
            L"Plant Food",L"Egypt Day 17 adds a fourth slot. Using Plant Food again during a burst no longer wastes a leaf."},{
            L"Choosing plants",L"Preview a seed to see its shortcut and recharge time. First wins show the map, trophy or pi\u00f1ata for that day."}}},
#endif
        {L"Dec 13, 2026  \u00b7  GitHub shortcut",{{
            L"Project page",L"Click GitHub on the main menu to open the Windows port repository in your browser."},{
            L"Report a bug",L"Check Issues on GitHub for existing reports. Include your world and day when reporting a level problem."},{
            L"Browser trouble",L"If Windows cannot open the link, the game shows the full address so you can enter it yourself."}}},
#if defined(PVZ_JOINED) || defined(PVZ_MODERN)
        {L"Dec 13, 2026  \u00b7  Main menu",{{
            L"Title art",L"The main menu now uses the full illustration and logo from your 13.6.3 game files."},{
            L"Wide screens",L"The artwork keeps its original proportions and the logo stays above the player controls."},{
            L"Shortcuts",L"Use the hammer for updates, the wrench for options and Play to continue your adventure."}}},
        {L"Dec 13, 2026  \u00b7  Adventure routes",{{
            L"Camera",L"Long trips across all eleven maps now start where you are. Day markers animate when you arrive."},{
            L"First wins",L"Return to the map after a first win to follow the route to the next uncleared day."},{
            L"Pirate Seas",L"The wreck appears after the boss falls and stays in place on later visits."}}},
        {L"Dec 13, 2026  \u00b7  Simpler menus",{{
            L"Worlds",L"Each island now shows a single Adventure counter. Select an island to open its day map."},{
            L"Launcher",L"The launcher opens with your saved 13.6.3 files when both versions are available. The version switch is gone."},{
            L"Your garden",L"Existing saves and story progress are unchanged."}}},
        {L"Dec 13, 2026  \u00b7  Adventure maps",{{
            L"One map for each world",L"Select any island to open its 13.6.3 map. Ancient Egypt and Pirate Seas now open directly on their day routes."},{
            L"Follow your progress",L"The counter under each island shows days cleared on that map. Open a world to see your stars along the route."},{
            L"Classic routes",L"With both versions installed, choose Classic beneath Egypt or Pirate Seas for the earlier story. Its progress stays separate."}}},
#endif
        {L"Dec 13, 2026  \u00b7  Worlds in motion",{{
            L"Depth on every route",L"Scroll through all eleven worlds. Distant islands stay on the horizon while foreground rocks drift past."},{
            L"More to spot",L"Watch for desert sparkles, Wild West details and flashes over the Dark Ages. Each decoration keeps its own rhythm."},{
            L"Map reactions",L"Day markers react to selection. Cleared rewards open, and the boss hologram cycles through more animations."}}},
        {L"Dec 13, 2026  \u00b7  Pick your plants",{{
            L"An empty tray",L"Pick your own plants in order. Click a packet again to remove it. Retrying opens a fresh tray."},{
            L"Explore every map",L"With 13.6.3 imported, browse all eleven worlds. Follow the rewards to each boss. Preview days show where future battles belong."},{
            L"Smoother motion",L"Watch the islands drift and plants sway between animation frames. Use the arrows to travel to the next day."}}},
        {L"Dec 13, 2026  \u00b7  One Adventure",{{
#ifdef PVZ_JOINED
            L"One Play button",L"After the tutorial, Play opens Worlds. Use the arrows or mouse wheel to browse all eleven islands."},{
            L"Extra battles",L"With both games imported, find the extra battles on the Ancient Egypt and Pirate Seas maps under Challenges."},{
            L"Your garden",L"Keep your wins and last world on one profile. Find five extra lessons in Options > Tutorial replays > Lawn practice."}}},
#else
            L"One Play button",L"Play starts or resumes the tutorial. After you finish or skip it, Play takes you straight to Worlds."},{
            L"Your progress",L"When both versions are imported, the game brings your earlier battle wins into your player profile."},{
            L"Island maps",L"With both versions imported, visit all eleven islands in Worlds. Find Challenges in Ancient Egypt and Pirate Seas."}}},
#endif
        {L"Dec 13, 2026  \u00b7  Straight to Worlds",{{
            L"Play your way",L"Start or resume the tutorial, or skip it to visit Worlds. Once you finish or skip, Play takes you directly to Worlds."},{
            L"On the lawn",L"More Worlds now shows animated surf, ice around frozen plants, new seed packet art and a preview of where your plant will go."},{
            L"After the battle",L"Look for new pause and reward screens in More Worlds. Find the original lawn lessons under Options > Tutorial replays."}}},
        {L"Dec 13, 2026  \u00b7  It's About Time",{{
            L"The original title",L"The launcher and game use the complete illustrated title from your original campaign files, including the It's About Time logo."},{
            L"Floating islands",L"Use the arrows or mouse wheel to explore More Worlds. Select a numbered marker to start a battle."},{
            L"Garden music",L"Find 16 tracks from the newer adventure in the Soundtrack menu when both versions are imported."}}},
        {L"Dec 13, 2026  \u00b7  Back to Adventure",{{
            L"Welcome back",L"With both game versions imported, Play opens your original garden, story, tutorials and campaign maps."},{
            L"More worlds",L"Choose More Worlds to explore the 13.6.3 battles. Back returns you to the same garden and menu."},{
            L"Three gardens",L"Each player keeps separate battle clears. Your previous 13.6.3 wins stay with the first player."}}},
        {L"Dec 13, 2026  \u00b7  13.6.3 on Windows",{{
            L"Back on the lawn",L"Build from the 13.6.3 APK and main.1072 OBB. Play the five lawn lessons, including Potato Mine practice."},{
            L"Across time",L"Choose a world to try its available battles with new music, animations and Plant Food. Progress is separate from 1.6.2."},{
            L"Launcher updates",L"The launcher checks for updates on opening. Use Check for updates to look again. The launcher closes when the game starts."}}},
        {L"Dec 13, 2026  \u00b7  Game file check",{{
            L"Check a newer copy",L"Drop the North America 13.6.3 APK and main.1072 OBB onto the launcher. Choose Check 13.6.3 files."},{
            L"Explore the expansion",L"Open Build log to see how many level files the launcher found for each world. The new worlds are still in development."},{
            L"Keep your garden",L"Choose Play 1.6.2 to start your existing Windows build. Checking the new files leaves your game and saves alone."}}},
        {L"Dec 13, 2026  \u00b7  Cannons Away",{{
            L"Three optional medals",L"Clear Pirate Seas Day 5, then click Cannons or press C on the map. Beat all three scores to earn the Shovel Bonus."},{
            L"Fight with what you earn",L"Plant Food still drops in battle. To spend coins on extra leaves or powers, turn on Assist in Options for your garden."},{
            L"Know your crew",L"Choose Practice on Pirate Seas Days 2, 4 and 7. Stop a flock, break a barrel or save a plant from the parrot."}}},
        {L"Dec 13, 2026  \u00b7  Pirate Seas polish",{{
            L"Set sail after Day 11",L"The three stars from the main Egypt route open Pirate Seas. Gardens that already crossed get five stars back."},{
            L"Choose your challenge",L"Turn off Garden upgrades in Options to play without bonus sun or the extra Plant Food slot. Keep all your plants."},{
            L"All hands on deck!",L"Watch the parrot's target ring and feed the plant to save it. Listen for Dave's combos on Day 5 and the victory music on Days 5 and 10."}}},
        {L"Dec 13, 2026  \u00b7  Windows launcher",{{
            L"Build from your copy",L"Open Start.cmd in the source folder. Drop your 1.6.2 North America APK and main.7 OBB into the launcher."},{
            L"Keep your files local",L"The launcher checks both files and prepares the game and its music on your PC. Watch progress in the build log."},{
            L"Play again",L"Choose Play to start pvz2-windows.exe. After a source update, choose Rebuild to keep your current gardens."}}},
        {L"Dec 13, 2026  \u00b7  Pirate Seas - Days 4 to 10",{{
            L"Barrels and boarding parties",L"Bring Spikeweed for the Barrel Rollers. Watch out for Imp Cannons and the Captain's parrot."},{
            L"Cannons Away!",L"Click a Coconut Cannon to fire on Day 5. Catch several Seagulls in one blast to score a combo."},{
            L"All hands on deck",L"Bounce pirates into the sea with Spring Bean. Read the map on Day 9 and survive the final conveyor."}}},
        {L"Dec 13, 2026  \u00b7  Pirate Seas - Days 2 and 3",{{
            L"Watch the skies",L"Seagull Zombies can fly across the gap on Day 2. A pat of butter brings them down."},{
            L"Two flags",L"Face Buckethead Pirates and Swashbucklers on Day 3. Listen for the music change at the first flag."},{
            L"New plants",L"Win Snapdragon on Day 2 and Spikeweed on Day 3. Try Plant Food for a burst of fire or a row of spikes."}}},
        {L"Dec 13, 2026  \u00b7  Pirate Seas - Day 1",{{
            L"All aboard!",L"Cross the Star Gate and choose Day 1. Keep an eye on the open water between the planks."},{
            L"Incoming pirates",L"Swashbucklers swing onto the deck. Listen for the ropes and changing pirate voices as the crew grows."},{
            L"Kernel-pult",L"Finish Day 1 to keep Kernel-pult in your seed selection. Replay the day for a bag of coins."}}},
        {L"Dec 13, 2026  \u00b7  Ancient Egypt polish",{{
            L"The first day",L"The opening lineup now follows the first day's waves. The mummies leave space around the edge of the street."},{
            L"Flag zombies",L"The tutorial and Egyptian flag zombies use their own idle animations in the Almanac."},{
            L"Music",L"Each Egyptian level now selects its music directly from the original level settings, including the side paths."}}},
        {L"Dec 13, 2026  \u00b7  Plant colors and pults",{{
            L"Eyes and mouths",L"Repeater, Threepeater and Twin Sunflower have their dark features back. The glints in their eyes stay bright."},{
            L"Between shots",L"Cabbage-pult blinks again. All three pults settle back into their own idle animations after firing."},{
            L"From the sling",L"Cabbages, kernels, butter and melons keep their shape as they leave the basket and fly across the lawn."}}},
        {L"Dec 13, 2026  \u00b7  Lawn and adventure",{{
            L"On the lawn",L"Zombies stand taller and plants are centered at their roots. Both keep their original proportions."},{
            L"New seed choices",L"Win Locked and Loaded II for Threepeater. Win III for Kernel-pult and Melon-pult. Past wins count too!"},{
            L"Egyptian Keys",L"Earn a key on your first clear of Days 3 through 11 and each side level, up to 17 keys. Zombies still drop extras."}}},
        {L"Dec 12, 2026  \u00b7  Ancient Egypt and audio",{{
            L"Ancient Egypt",L"Replay earlier days with your unlocked plants. Collect a coin bag or take on a star challenge."},{
            L"The zombies are coming!",L"Listen for the original warning on the first wave. Dave and Penny now use sharper artwork."},{
            L"Fast-forward",L"Click the arrows beside Pause or press F to switch between normal and 1.5x speed."}}}
    };
#ifndef PVZ_MODERN
    int updatePage=0;
    std::wstring* captureLink=nullptr;
    void openService(Action which){
        updatePage=0;
        service=which;
        auto url=which==Action::discord?discordInvite:which==Action::github?githubPage:L"";
        if(*url&&openTitleLink(url,captureLink))return;
        game.scene=Scene::service;
    }

    // Vector silhouettes let the icons stay sharp when the window is resized.
    static void communityMark(Graphics& g,bool discord){
        GraphicsPath path;
        if(discord){
            path.AddBezier(5,6,8,4,12,3,16,2);
            path.AddLine(16,2,18,6);
            path.AddBezier(18,6,22,5,26,5,30,6);
            path.AddLine(30,6,32,2);
            path.AddBezier(32,2,36,3,40,4,43,6);
            path.AddBezier(43,6,49,15,51,26,50,35);
            path.AddBezier(50,35,46,39,41,41,35,43);
            path.AddLine(35,43,32,38);
            path.AddBezier(32,38,34,37,37,36,38,35);
            path.AddLine(38,35,36,34);
            path.AddBezier(36,34,28,38,20,38,12,34);
            path.AddLine(12,34,10,35);
            path.AddBezier(10,35,11,36,14,37,16,38);
            path.AddLine(16,38,13,43);
            path.AddBezier(13,43,7,41,2,39,-2,35);
            path.AddBezier(-2,35,-3,26,-1,15,5,6);
            path.CloseFigure();
            path.AddEllipse(10,17,9,12);path.AddEllipse(29,17,9,12);
        }else{
            path.AddBezier(16,46,5,42,0,34,0,24);
            path.AddBezier(0,24,0,11,10,0,24,0);
            path.AddBezier(24,0,38,0,48,11,48,24);
            path.AddBezier(48,24,48,34,43,42,32,46);
            path.AddBezier(32,46,31,46,30,46,30,44);
            path.AddBezier(30,44,30,39,31,35,28,33);
            path.AddBezier(28,33,38,32,40,27,40,21);
            path.AddBezier(40,21,40,18,39,16,37,14);
            path.AddBezier(37,14,38,12,38,10,37,7);
            path.AddBezier(37,7,34,7,31,9,29,10);
            path.AddBezier(29,10,26,9,22,9,19,10);
            path.AddBezier(19,10,16,8,13,7,11,7);
            path.AddBezier(11,7,10,10,10,12,11,14);
            path.AddBezier(11,14,9,16,8,18,8,21);
            path.AddBezier(8,21,8,27,10,32,20,33);
            path.AddBezier(20,33,19,34,18,35,18,36);
            path.AddBezier(18,36,12,38,13,31,7,31);
            path.AddBezier(7,31,5,31,6,32,7,33);
            path.AddBezier(7,33,12,35,9,42,18,40);
            path.AddLine(18,40,18,44);
            path.AddBezier(18,44,18,46,17,46,16,46);
            path.CloseFigure();
        }
        auto saved=g.Save();
        g.TranslateTransform(1,2);
        SolidBrush shade(Color(200,36,18,27));g.FillPath(&shade,&path);
        g.Restore(saved);
        SolidBrush white(Color(255,255,253,245));g.FillPath(&white,&path);
    }
    static void hammerMark(Graphics& g){
        auto saved=g.Save();
        g.TranslateTransform(25,23);g.RotateTransform(40);
        Pen line(Color(255,40,28,32),2.4f);line.SetLineJoin(LineJoinRound);
        GraphicsPath handle;
        handle.AddPolygon(std::array<Point,6>{{{-5,-11},{5,-11},{4,20},{6,31},{-6,31},{-4,20}}}.data(),6);
        LinearGradientBrush wood(Rect(-6,0,13,30),Color(255,255,201,99),Color(255,132,52,21),LinearGradientModeHorizontal);
        g.FillPath(&wood,&handle);g.DrawPath(&line,&handle);
        Pen shine(Color(255,255,229,152),1.7f);g.DrawLine(&shine,-2,0,-2,26);
        GraphicsPath head;
        Point corners[]={{-23,-21},{-14,-21},{-12,-18},{-9,-18},{-7,-21},{4,-21}};
        head.AddLines(corners,int(std::size(corners)));
        head.AddBezier(4,-21,17,-21,23,-16,26,-7);
        head.AddBezier(26,-7,18,-13,15,-12,10,-9);
        Point base[]={{10,-9},{7,-4},{-8,-4},{-10,-8},{-13,-8},{-15,-5},{-23,-5}};
        head.AddLines(base,int(std::size(base)));head.CloseFigure();
        LinearGradientBrush steel(Rect(-25,-22,52,20),Color(255,238,243,255),Color(255,75,76,109),LinearGradientModeVertical);
        g.FillPath(&steel,&head);g.DrawPath(&line,&head);
        Pen glint(Color(255,255,255,255),2);g.DrawLine(&glint,-20,-18,-20,-9);g.DrawLine(&glint,-6,-18,6,-18);
        g.Restore(saved);
    }
    void titleShortcut(Graphics& g,const Button& b,bool hot,bool down){
        auto r=b.box;
        RectF base{r.X,r.Y+5,r.Width,r.Height-10};
        buttonSkin(g,buttonBrown,base);
        if(hot){
            Color wash=down?Color(77,30,16,0):Color(43,255,236,147);
            panel(g,base,wash,wash,Color(255,255,233,144),10,3);
        }
        auto saved=g.Save();
        float k=b.action==Action::changes?1.22f:(b.action==Action::github?1.01f:.93f);
        if(down)k*=.93f;
        g.TranslateTransform(r.X+r.Width/2-24*k,r.Y+r.Height/2-23*k+(down?2:0));
        g.ScaleTransform(k,k);
        if(b.action==Action::changes)hammerMark(g);
        else communityMark(g,b.action==Action::discord);
        g.Restore(saved);
        if(hot){
            RectF caption{r.X-24,r.Y-43,136,38};
            panel(g,caption,Color(245,76,60,40),Color(245,41,32,22),Color(255,242,201,126),9);
            label(g,b.text,caption,21);
        }
    }
    void serviceWindow(Graphics& g){
        shade(g);
        if(service==Action::changes){
            const auto& entry=updates[updatePage];
            card(g,{150,64,724,640});
            title(g,L"Changelog",{270,76,484,64},43);
            label(g,entry.title,{206,137,612,42},26,Color(255,255,229,167));
            for(int i=0;i<3;++i){
                float y=196+127.f*i;
                label(g,entry.notes[i].heading,{204,y,616,37},28,Color(255,245,203,112),true,StringAlignmentNear);
                label(g,entry.notes[i].text,{204,y+36,616,79},23,Color::White,true,StringAlignmentNear,true);
            }
            label(g,std::to_wstring(updatePage+1)+L" / "+std::to_wstring(std::size(updates)),{427,600,170,57},25);
        }else{
            card(g,{258,208,508,286});
            title(g,service==Action::github?L"GitHub":L"Discord",{325,230,395,64},37);
            label(g,L"Open in your browser",{295,307,434,58},27);
            label(g,service==Action::discord?discordInvite:githubPage,{272,365,480,70},18,
                  Color::White,false,StringAlignmentCenter,true);
        }
    }
#endif
