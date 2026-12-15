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
        {L"Dec 15, 2026  \u00b7  Packets from home",{{
            L"World colors",L"Each plant brings its own world's seed packet to the lawn. Premium plants keep their gold trim when picked."},{
            L"Room to grow",L"Scroll through five full-size packets per row. Portraits and costs line up in the tray. Bowling Bulbs sit centered on the conveyor."},{
            L"Quiet in the tomb",L"Fast hits still knock on the coffin. The Pharaoh only calls out occasionally, and his voice no longer repeats over itself."}}},
        {L"Dec 15, 2026  \u00b7  Ready to plant",{{
            L"Pick a packet early",L"Click a recharging packet or press its number. It stays selected until you plant, switch or cancel. You still need enough sun."},{
            L"Put out the torch",L"Iceberg Lettuce freezes an Explorer before he can burn it. His torch stays out when he thaws."},{
            L"Going underground",L"Protect Grave Buster as he sinks the grave. Zombies can eat him before he finishes."}}},
        {L"Dec 15, 2026  \u00b7  World stamps",{{
            L"Fill your album",L"Crack pi\u00f1atas for coins and plant stamps. Open World stamps on the map to see which days fill a set and earn bonus coins."},{
            L"On tour",L"Dave and Penny get closer. Egypt shows one pepper. Listen for new zombie voices, special battle tracks and a quieter conveyor."},{
            L"Start fresh",L"Choose Reset Progress in Options. Pick one player, then confirm or cancel. Your other two players keep their progress."}}},
        {L"Dec 15, 2026  \u00b7  Through the time portal",{{
            L"Worlds in motion",L"Drag the islands, use the arrows or pick a dot. Each world has its own sky and drifting effects around the animated time portal."},{
            L"Plan your next trip",L"Check the peppers for difficulty. Choose Preview or Review to see the lawn, featured plants and what you need to unlock the world."},{
            L"Sounds of time travel",L"Listen for the wind between worlds and new sounds as the map opens up. Sharktronic Submarine's fin now twangs and splashes."}}},
        {L"Dec 14, 2026  \u00b7  Victory on the lawn",{{
            L"Pick up your prize",L"Click the reward where it lands. Watch it zoom in as your unused mowers turn into coins, then see what you earned."},{
            L"Catch a bouncing leaf",L"Plant Food drops match a regular sun in size. Catch them mid-bounce or wait for them to land. Plants, zombies and effects use sharper art."},{
            L"Endless Zones",L"Unlock each world's challenge on the Adventure map. Choose a card, build your team and carry unused mowers and Plant Food into the next round."}}},
        {L"Dec 14, 2026  \u00b7  Follow the sun",{{
            L"Beat the staff",L"Ra turns sun red and tugs it toward his staff. Grab it on the way or defeat him to get it back. Listen for the wand and the crack of Pharaoh armor."},{
            L"On the lawn",L"Street zombies match their size in battle. Plant Food glows move with plants. Grave Buster chews through dirt, and Pharaoh stays visible as the shell breaks."},{
            L"Boss battles",L"Watch the Zombots take damage in stages. Pirate cannon blasts and giant eye lasers follow their targets. Bosses resist power attacks and bite back against allies."}}},
        {L"Dec 14, 2026  \u00b7  Keys and saves",{{
            L"Adventure rewards",L"Zomboss hands over the key to your next world. Pirate Seas, Wild West and Frostbite Caves now show their Danger Room keys on the right days."},{
            L"Taking your progress along",L"Moving a standalone profile brings along earned coins and rewards. You can reopen it without collecting the same prizes twice."},{
            L"Keep playing",L"If an update needs files you moved, the launcher lets you play your installed game. A successful rebuild remembers the new locations."}}},
        {L"Dec 14, 2026  \u00b7  Carts and riders",{{
            L"All aboard",L"Get a seed packet every round in the Wild West corral. Clear the zombies, then plant on an empty minecart to start the next wave."},{
            L"Bug landing",L"A bug drops its armored rider when it falls. A big blast takes out both. Powered Bonk Choy punches now reach the top of the Lost City airship."},{
            L"Across worlds",L"Dodos jump later. Ice tiles catch zombies at their edges. Mowers hit frozen and stunned zombies. Modern Day 4, 7 and 9 bring back pop, rap and punk moves."}}},
        {L"Dec 14, 2026  \u00b7  On the conveyor",{{
            L"Catch a packet",L"Pick cards as they ride up the belt. The others slide into the gap when you plant. Watch for a free boosted Magnet-shroom on Dark Ages Day 20."},{
            L"Feel the heat",L"Snapdragon warms nearby plants. Its flames spread across the lawn, and you can hear the wingbeat and blast when you use Plant Food."},{
            L"Stop an ambush",L"Break a grave during the warning to keep zombies from rising there. Some graves in the Dark Ages give you very little time."}}},
        {L"Dec 14, 2026  \u00b7  Crack a pi\u00f1ata",{{
            L"Open your prize",L"Break open world pi\u00f1atas for coins and seed packets. Replay a day you cleared before this update to collect its missing prize once."},{
            L"See your collection",L"Select Seed packets on the day map to check each plant's total. Adventure plants keep their original stats."},{
            L"On the lawn",L"Iceberg Lettuce freezes one zombie or the board with Plant Food. Bonk Choy lands punches on contact. Sound choices no longer affect spawns."}}},
        {L"Dec 14, 2026  \u00b7  Storm riders",{{
            L"Watch the horizon",L"Sandstorms and snowstorms sweep in over seven seconds. Listen for the warning and watch the gusts ease to a stop."},{
            L"Catch them on the way in",L"Peashooters can fire at zombies still riding a storm once they reach the lawn."},{
            L"Feed your peas",L"Powered peas fan out at different speeds. Repeater and Split Pea wind up and fire their giant pea with a cannon blast."}}},
        {L"Dec 14, 2026  \u00b7  Match bonuses",{{
            L"Collect the sun",L"Match three for one sun, four for two, or five for five. Chains drop extra sun. Check the seed bank for clearer upgrade prices."},{
            L"Power up a plant",L"Swap a plant into a line of four or more to trigger Plant Food. Crossing two lines powers the plant where they meet."},{
            L"Watch the pack",L"Each zombie rolls its own walking speed. The parts of a camel keep the same pace so the formation stays together."}}},
        {L"Dec 14, 2026  \u00b7  Beghouled",{{
            L"Mind the gaps",L"Eaten plants leave craters. Plants can fall past a hole, but you cannot swap a plant into one."},{
            L"Spend sun on upgrades",L"Each puzzle offers its own plant upgrades. Days 13 and 22 now leave Pepper-pult out of the seed bank."},{
            L"Try the power tray",L"Turn on Assist to spend coins on Shuffle, Shovel or Zap. Power Shovel can fill a crater or remove a plant."}}},
        {L"Dec 14, 2026  \u00b7  First shots",{{
            L"Stagger the volley",L"Plant two Peashooters side by side and watch each one take its own time to wind up."},{
            L"Watch the lane",L"Shooters look for targets at regular intervals, even on a quiet lawn. Electric Blueberry checks again after a second if it misses."},{
            L"After Plant Food",L"Once the burst ends, your shooters take a fresh windup before their next attack."}}},
        {L"Dec 14, 2026  \u00b7  Over the wall",{{
            L"Lead the target",L"Cabbages, kernels and melons aim ahead of walking zombies. Watch the shots fall past a zombie that changes course."},{
            L"Make it rain",L"Plant Food sends butter and cabbages toward zombies and graves. Melon-pult and Winter Melon split their targets across four throws."},{
            L"Crack a tombstone",L"Standard tombstones take 700 damage to break. Chips appear as you wear them down, and you can hear them crumble."}}},
        {L"Dec 14, 2026  \u00b7  Watch them fly",{{
            L"Follow the shot",L"Watch kernels and butter spin in the air. Cabbages and melons keep their full size as they sail over the lawn."},{
            L"Listen for the landing",L"Kernel-pult and Cabbage-pult have their own impact sounds. A volley of peas makes a series of splats without stacking every sound at once."},{
            L"Aim both ways",L"Split Pea fires its giant pea from the rear mouth. Winter Melon's powered shots burst at the zombies' feet."}}},
        {L"Dec 14, 2026  \u00b7  Here comes the sun",{{
            L"Watch the sky",L"Falling suns follow each day's schedule. Sunflowers take a little longer to get going on some lawns."},{
            L"Catch a sun",L"Suns rise from the plant that made them and drift back down. A large sun gives 75. A young Sun-shroom gives 25."},{
            L"Feed your garden",L"Twin Sunflower releases two pairs and a final sun. A young Sun-shroom grows to full size before its big burst."}}},
        {L"Dec 14, 2026  \u00b7  Finding their feet",{{
            L"Line up your garden",L"Plants keep their natural size as they grow and attack. The placement preview shows where each plant will sit."},{
            L"Follow the action",L"Pea Pod fires from each head. Watch the Fisherman's line follow his rod and the pirate parrot lift a plant."},{
            L"Look underfoot",L"Zombies stand on their own shadows. A chicken casts a tiny one and the bull casts a wide one as it charges."}}},
        {L"Dec 14, 2026  \u00b7  Teeth and peas",{{
            L"Take aim",L"Shots meet the edges of each zombie. A wide camel panel and a small Imp now catch peas in different places."},{
            L"Watch the first bite",L"Zombies have to reach a plant before they eat. Health drains steadily while they chew and stops when you freeze them."},{
            L"Listen on the lawn",L"Plant bites and zombie scuffles have different sounds. Listen for the camel panels crunching through your defenses."}}},
        {L"Dec 14, 2026  \u00b7  A little help",{{
            L"Choose Assist in Settings",L"Keep Adventure free of purchases or turn on Assist to spend coins on powers. The Ancient Egypt Day 2 trial stays free."},{
            L"Learn with Dave and Penny",L"With Assist on, try a free leaf on Egypt Day 3 and see the power tray on Day 5. After Day 3, click the plus or press B to buy Plant Food."},{
            L"Light up Frostbite Caves",L"Drag Power Flame over frozen plants to thaw them. Zombies take damage as they cross the burning tiles."}}},
        {L"Dec 14, 2026  \u00b7  Coins on the lawn",{{
            L"Listen for the clink",L"Zombies can drop silver and gold coins in Adventure. Click a coin or press C to collect it before it fades."},{
            L"Save your mowers",L"Each mower still in place when you win earns 10 coins. Any loose coins on the lawn go straight into your bank."},{
            L"Check your balance",L"Your coin total travels with you across all eleven worlds. Each player keeps a separate bank."}}},
        {L"Dec 14, 2026  \u00b7  Here they come!",{{
            L"Watch the wave meter",L"The meter moves as you hurt zombies. Flags rise when the horde arrives. A lone bucket no longer holds up the next wave."},{
            L"Listen for the siren",L"Hear the crowd answer the first warning. Watch for storm and ambush messages, then listen for the siren as a huge wave arrives."},{
            L"Make every second count",L"Clearing a wave quickly can bring the next flag sooner. In Far Future, wandering Disco-trons stick to the middle lanes."}}},
        {L"Dec 14, 2026  \u00b7  Scout the street",{{
            L"See who's coming",L"The camera sweeps over the street. Watch for the camel signs and the Pharaoh's coffin, and listen for each world's crowd."},{
            L"Take a closer look",L"Use the eye button or Tab to hide your seed tray. Take another look at the crowd, then return with your picks intact."},{
            L"Ready, Set, Plant!",L"Click or press Enter to skip the sweep. Your lawn and the first wave wait while you pick your team."}}},
        {L"Dec 14, 2026  \u00b7  Hands-on lessons",{{
            L"One gull, one cannon",L"Try a practice shot on Pirate Seas Day 12. The score starts with five fresh cannons after you hit the gull."},{
            L"Rails and Power Tiles",L"Drag a mine cart in Wild West. In Far Future, try linked Peashooters on Day 1 and spend sun to fire Magnifying Grass on Day 17."},{
            L"Aim a Banana Launcher",L"Practice on Big Wave Beach Day 23. Click twice or drag to a target. Plant Food now sends four strikes half a second apart."}}},
        {L"Dec 14, 2026  \u00b7  Adventure stories",{{
            L"Catch up with the crew",L"Dave and Penny explain new challenges as you travel. Watch for messages from Dr. Zomboss before and after battles."},{
            L"Take your time",L"The lawn waits while you read. Click or press Enter for the next line, or choose Skip. Trying again skips the introduction."},{
            L"Back to the map",L"After a boss fight, return to the map or head to the next world. Replays skip the first victory scene."}}},
        {L"Dec 14, 2026  \u00b7  Free powers in Egypt",{{
            L"Meet Penny and Crazy Dave",L"Catch up with Penny and Dave on Ancient Egypt Days 1 and 2. Click or press Enter to continue their conversation."},{
            L"Snowballs and lightning",L"Try all three powers for free on Day 2. Hold the mouse button and aim at a zombie to throw snowballs or zap it."},{
            L"Send mummies flying",L"Swipe across a mummy to toss it into the air. Swipe right over it again before it lands to fling it off the lawn."}}},
        {L"Dec 14, 2026  \u00b7  Plant Food and zombie lanes",{{
            L"Feed your Peashooter",L"Try Plant Food before choosing seeds on Egypt Day 1. Drag a leaf onto the Peashooter, then collect the glowing mummy's leaf."},{
            L"Watch the lanes",L"Random waves spread across the lawn. On pirate decks, watch the gaps for Seagulls and Swashbucklers."},{
            L"Choose your challenge",L"Turn off Garden upgrades to play without bonus sun, shovel refunds or the extra leaf slot. Clear Jurassic Marsh Day 4 to earn Primal Wall-nut."}}},
        {L"Dec 14, 2026  \u00b7  Pirate Seas Day 12",{{
            L"Coconut Cannon challenge",L"Five cannons are ready on deck. Click one or use keys 1 to 5 to fire down its row."},{
            L"Line up a combo",L"Watch the gulls turn and cross paths. Hit three or more with one shot for a score multiplier."},{
            L"Aim for 3,000",L"Reach the target across twelve waves. Letting one gull get away won't cost you the level."}}},
        {L"Dec 14, 2026  \u00b7  Starting lawns and waves",{{
            L"Choose your plants",L"Egypt Day 1 starts clear of Wall-nuts. Pick your own team on Day 7. Borrowed plants stay with their level."},{
            L"Check the objectives",L"Guard the Sunflowers on Egypt Days 15 and 20. Watch the planting limits and Pirate Seas goals as you play."},{
            L"Incoming waves",L"Zombies spread out as they enter. Swashbucklers arrive in groups, and the next wave responds to damage dealt to the current one."}}},
        {L"Dec 14, 2026  \u00b7  Adventure battles",{{
            L"Watch the lawn",L"Conveyor battles start faster. A warning gives you five seconds to prepare for a huge wave."},{
            L"Plant timing",L"Seed packets recharge on time. Kernel-pult butter lasts eight seconds, and Twin Sunflower releases its suns in sequence."},{
            L"Zombies and bosses",L"Gargantuars throw Imps in Egypt and Pirate Seas. Interrupt the Dark Dragon with Plant Food before it launches a firebomb."}}},
        {L"Dec 14, 2026  \u00b7  Plant Food and upgrades",{{
            L"Three slots to start",L"Clear Ancient Egypt Day 17 to earn your fourth Plant Food slot. The bank only shows slots you own."},{
            L"Watch for green zombies",L"Carriers glow green and spark. Dropped leaves last longer and fly into the bank when collected."},{
            L"Powered attacks",L"Bloomerang fires in four directions, Repeater finishes with a giant pea and Bonk Choy lands repeated punches."}}},
        {L"Dec 13, 2026  \u00b7  Adventure sound and motion",{{
            L"More voices on the lawn",L"Zombie calls and impacts now vary between takes. Spikeweed gets its Plant Food sound."},{
            L"Plant Food",L"Spikeweed drags zombies onto its saw. Look for new lightning, plasma and Pepper-pult effects."},{
            L"Zomboss",L"Pirate missiles, the Sharktronic Sub's turbine and the Neon Mixtape Tour transformations now use their own effects."}}},
        {L"Dec 13, 2026  \u00b7  Adventure effects",{{
            L"Zomboss rematches",L"Rotobaga can float through changing tides. Plant Food attacks now interrupt more boss actions on the right hit."},{
            L"Across all eleven worlds",L"Look for new mower impacts, shovel debris, electrical shocks and scorch marks. Projectiles animate from the moment they launch."},{
            L"Adventure soundtrack",L"Seed selection now follows the world. Ancient Egypt has its own wave music, and more sound effects play during battles."}}},
        {L"Dec 13, 2026  \u00b7  Modern Day",{{
            L"Back on the lawn",L"Face zombies from eight eras through time rifts. Earn Moonflower, Nightshade, Shadow-shroom, Dusk Lobber and Grimrose."},{
            L"Beghouled",L"Swap neighboring plants on Days 8, 13, 22 and 27. Chain matches to earn sun and upgrade the board."},{
            L"Days 32 to 34",L"Take on three Zomboss rematches drawn from ten earlier worlds. Each fight has its own conveyor and phase changes."}}},
        {L"Dec 13, 2026  \u00b7  Big Wave Beach",{{
            L"Days 1 to 31",L"Watch the tide line, rescue plants with Lily Pads and roll bulbs down the beach on Days 8 and 24."},{
            L"Plant rewards",L"Clear Days 1, 6, 11, 19 and 27 to earn Lily Pad, Tangle Kelp, Bowling Bulb, Guacodile and Banana Launcher."},{
            L"Day 32",L"Feed Tangle Kelp to the Sharktronic Sub's fan or interrupt it with Plant Food. Win the trophy to open Modern Day."}}},
        {L"Dec 13, 2026  \u00b7  Jurassic Marsh",{{
            L"Days 1 to 31",L"Watch the right side of the lawn for five kinds of dinosaur. Use Perfume-shroom to turn them against the zombies."},{
            L"Primal plants",L"Win Days 1, 4, 17 and 23 for the four Primal plants. Day 8 unlocks Perfume-shroom. Challenge loans stay on their own lawn."},{
            L"Day 32",L"Dodge rockets and interrupt the Mechasaur's laser with Plant Food. Win the trophy to open Big Wave Beach."}}},
        {L"Dec 13, 2026  \u00b7  Neon Mixtape Tour",{{
            L"Days 1 to 31",L"Listen for the change of song. Punk speeds up the crowd, pop slows it down and an 8-bit jam wakes up the arcade cabinets."},{
            L"Six new plants",L"Earn Phat Beet, Celery Stalker, Thyme Warp, Garlic, Spore-shroom and Intensive Carrot as you clear the tour."},{
            L"Day 32",L"Break the speakers and face Zomboss through five songs. Win the trophy to open Jurassic Marsh."}}},
        {L"Dec 13, 2026  \u00b7  Dark Ages",{{
            L"Nights 1 to 19",L"Break glowing graves for sun and Plant Food. Watch for potions, shielded knights, spinning Jesters and the Wizard's sheep."},{
            L"Night garden",L"Grow Sun-shrooms, refresh Puff-shrooms with Plant Food and use Magnet-shrooms to strip metal armor."},{
            L"Night 20",L"Take on the Dark Dragon. Interrupt its fire breath with Plant Food and win the trophy to open Neon Mixtape Tour."}}},
        {L"Dec 13, 2026  \u00b7  Far Future",{{
            L"Days 2 to 25",L"Chain Plant Food across matching tiles, detonate falling sun and face the Tomorrow-tron. Win Day 20 to launch mowers by hand."},{
            L"Earn your garden",L"Win the marked days to unlock plants. Challenge loans stay on that lawn. The menu now plays the 13.6.3 opening music."},{
            L"Keyboard controls",L"Choose with arrows and Space. Press Enter to start. On the lawn, use 1-9 for seeds, Q for the shovel, E for Plant Food and F for speed."}}},
        {L"Dec 13, 2026  \u00b7  Lost City",{{
            L"Days 1 to 31",L"Plant on Gold Tiles for extra sun. Watch for parachuting pilots, Imp Porters and their tents."},{
            L"Five new plants",L"Unlock Red Stinger, A.K.E.E., Endurian, Stallia and Gold Leaf as you explore the ruins."},{
            L"Day 32",L"Use the boulder traps against the Aerostatic Gondola's reinforcements. Win the trophy to open Far Future."}}},
        {L"Dec 13, 2026  \u00b7  Frostbite Caves",{{
            L"Days 1 to 29",L"Follow the ice slides, fend off weasels and keep your defenses warm. Watch for Hunters and Dodo Riders."},{
            L"New plants",L"Melt ice with Hot Potato, warm nearby plants with Pepper-pult and cover diagonal lanes with Rotobaga."},{
            L"Day 30",L"Break the Tuskmaster's ice armor and hit Zomboss while he's exposed. Win the trophy to open Lost City."}}},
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
            L"Day 21",L"Your first win adds 25 starting sun to regular Adventure battles."},{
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
