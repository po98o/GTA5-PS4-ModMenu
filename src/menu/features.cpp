#include "menu/features.hpp"

#include <cstdio>
#include <cstring>

#include "menu/menu_ui.hpp"
#include "natives/invoker.hpp"
#include "natives/natives.hpp"

extern void RequestMenuUnhook();

// libkernel calls used by the update check (asm names avoid clashing with SDK headers).
extern "C" {
int MksrLoadModule(const char* path, size_t args, const void* argp, uint32_t flags, const void* opt, int* result)
    __asm__("sceKernelLoadStartModule");
int MksrDlsym(int handle, const char* symbol, void** address) __asm__("sceKernelDlsym");
const char* MksrSandboxWord() __asm__("sceKernelGetFsSandboxRandomWord");
int MksrThreadCreate(void** thread, const void* attr, void* (*entry)(void*), void* arg, const char* name)
    __asm__("scePthreadCreate");
}

namespace Features {

namespace {

Settings g_settings{};
Natives::Vehicle g_last_spawned_veh = 0;
Natives::Hash    g_pending_veh_model = 0;
int              g_pending_veh_ticks = 0;
int g_frozen_hour = 12;
int g_rainbow_tick = 0;

struct VehicleEntry {
    const char* display;
    const char* model;
};

struct VehicleCategory {
    const char* name;
    const VehicleEntry* items;
    int count;
};

constexpr VehicleEntry kCat0[] = {
    { "Adder", "adder" },
    { "Autarch", "autarch" },
    { "Banshee2", "banshee2" },
    { "Bullet", "bullet" },
    { "Cheetah", "cheetah" },
    { "Cyclone", "cyclone" },
    { "Deveste", "deveste" },
    { "Emerus", "emerus" },
    { "Entityxf", "entityxf" },
    { "Entity2", "entity2" },
    { "Fmj", "fmj" },
    { "Furia", "furia" },
    { "Gp1", "gp1" },
    { "Infernus", "infernus" },
    { "Italigtb", "italigtb" },
    { "Italigtb2", "italigtb2" },
    { "Krieger", "krieger" },
    { "Le7b", "le7b" },
    { "Nero", "nero" },
    { "Nero2", "nero2" },
    { "Osiris", "osiris" },
    { "Penetrator", "penetrator" },
    { "Pfister811", "pfister811" },
    { "Prototipo", "prototipo" },
    { "Reaper", "reaper" },
    { "S80", "s80" },
    { "Sc1", "sc1" },
    { "Sheava", "sheava" },
    { "Sultanrs", "sultanrs" },
    { "T20", "t20" },
    { "Taipan", "taipan" },
    { "Tempesta", "tempesta" },
    { "Tezeract", "tezeract" },
    { "Thrax", "thrax" },
    { "Tigon", "tigon" },
    { "Turismor", "turismor" },
    { "Tyrant", "tyrant" },
    { "Tyrus", "tyrus" },
    { "Vacca", "vacca" },
    { "Vagner", "vagner" },
    { "Visione", "visione" },
    { "Voltic", "voltic" },
    { "Xa21", "xa21" },
    { "Zentorno", "zentorno" },
    { "Zorrusso", "zorrusso" },
    { "Champion", "champion" },
    { "Ignus", "ignus" },
    { "Zeno", "zeno" },
    { "Torero2", "torero2" },
    { "Lm87", "lm87" },
    { "Entity3", "entity3" },
    { "Virtue", "virtue" },
};

constexpr VehicleEntry kCat1[] = {
    { "Alpha", "alpha" },
    { "Banshee", "banshee" },
    { "Bestiagts", "bestiagts" },
    { "Blista2", "blista2" },
    { "Blista3", "blista3" },
    { "Buffalo", "buffalo" },
    { "Buffalo2", "buffalo2" },
    { "Buffalo3", "buffalo3" },
    { "Carbonizzare", "carbonizzare" },
    { "Comet2", "comet2" },
    { "Comet3", "comet3" },
    { "Comet4", "comet4" },
    { "Comet5", "comet5" },
    { "Coquette", "coquette" },
    { "Drafter", "drafter" },
    { "Elegy", "elegy" },
    { "Elegy2", "elegy2" },
    { "Feltzer2", "feltzer2" },
    { "Flashgt", "flashgt" },
    { "Furoregt", "furoregt" },
    { "Fusilade", "fusilade" },
    { "Futo", "futo" },
    { "Gb200", "gb200" },
    { "Hotring", "hotring" },
    { "Infernus2", "infernus2" },
    { "Issi7", "issi7" },
    { "Italigto", "italigto" },
    { "Jester", "jester" },
    { "Jester2", "jester2" },
    { "Jester3", "jester3" },
    { "Khamelion", "khamelion" },
    { "Kuruma", "kuruma" },
    { "Kuruma2", "kuruma2" },
    { "Locust", "locust" },
    { "Lynx", "lynx" },
    { "Massacro", "massacro" },
    { "Massacro2", "massacro2" },
    { "Neo", "neo" },
    { "Neon", "neon" },
    { "Ninef", "ninef" },
    { "Ninef2", "ninef2" },
    { "Omnis", "omnis" },
    { "Pariah", "pariah" },
    { "Penumbra", "penumbra" },
    { "Raiden", "raiden" },
    { "Rapidgt", "rapidgt" },
    { "Rapidgt2", "rapidgt2" },
    { "Raptor", "raptor" },
    { "Revolter", "revolter" },
    { "Ruston", "ruston" },
    { "Schafter3", "schafter3" },
    { "Schafter4", "schafter4" },
    { "Schlagen", "schlagen" },
    { "Schwarzer", "schwarzer" },
    { "Sentinel3", "sentinel3" },
    { "Seven70", "seven70" },
    { "Specter", "specter" },
    { "Specter2", "specter2" },
    { "Streiter", "streiter" },
    { "Sugoi", "sugoi" },
    { "Sultan", "sultan" },
    { "Sultan2", "sultan2" },
    { "Surano", "surano" },
    { "Tampa2", "tampa2" },
    { "Tropos", "tropos" },
    { "Verlierer2", "verlierer2" },
    { "Vstr", "vstr" },
    { "Zr380", "zr380" },
    { "Paragon", "paragon" },
    { "Imorgon", "imorgon" },
    { "Komoda", "komoda" },
    { "Penumbra2", "penumbra2" },
    { "Coquette4", "coquette4" },
    { "Italirsx", "italirsx" },
    { "Jester4", "jester4" },
    { "Calico", "calico" },
    { "Futo2", "futo2" },
    { "Rt3000", "rt3000" },
    { "Sultan3", "sultan3" },
    { "Growler", "growler" },
    { "Comet6", "comet6" },
    { "Remus", "remus" },
    { "Vectre", "vectre" },
    { "Cypher", "cypher" },
    { "Euros", "euros" },
    { "Zr350", "zr350" },
    { "Tailgater2", "tailgater2" },
    { "Comet7", "comet7" },
    { "Corsita", "corsita" },
    { "Sm722", "sm722" },
    { "Omnisegt", "omnisegt" },
    { "Rhinehart", "rhinehart" },
    { "Tenf", "tenf" },
    { "Panthere", "panthere" },
    { "R300", "r300" },
};

constexpr VehicleEntry kCat2[] = {
    { "Ardent", "ardent" },
    { "Btype", "btype" },
    { "Btype2", "btype2" },
    { "Btype3", "btype3" },
    { "Casco", "casco" },
    { "Cheburek", "cheburek" },
    { "Cheetah2", "cheetah2" },
    { "Coquette2", "coquette2" },
    { "Deluxo", "deluxo" },
    { "Dynasty", "dynasty" },
    { "Fagaloa", "fagaloa" },
    { "Feltzer3", "feltzer3" },
    { "Gt500", "gt500" },
    { "Jb700", "jb700" },
    { "Jb7002", "jb7002" },
    { "Mamba", "mamba" },
    { "Manana", "manana" },
    { "Michelli", "michelli" },
    { "Monroe", "monroe" },
    { "Nebula", "nebula" },
    { "Peyote", "peyote" },
    { "Pigalle", "pigalle" },
    { "Rapidgt3", "rapidgt3" },
    { "Retinue", "retinue" },
    { "Retinue2", "retinue2" },
    { "Savestra", "savestra" },
    { "Stinger", "stinger" },
    { "Stingergt", "stingergt" },
    { "Stirlinggt", "stirlinggt" },
    { "Swinger", "swinger" },
    { "Torero", "torero" },
    { "Tornado", "tornado" },
    { "Tornado2", "tornado2" },
    { "Tornado3", "tornado3" },
    { "Tornado4", "tornado4" },
    { "Tornado5", "tornado5" },
    { "Tornado6", "tornado6" },
    { "Turismo2", "turismo2" },
    { "Viseris", "viseris" },
    { "Z190", "z190" },
    { "Zion3", "zion3" },
    { "Ztype", "ztype" },
    { "Toreador", "toreador" },
};

constexpr VehicleEntry kCat3[] = {
    { "Blade", "blade" },
    { "Buccaneer", "buccaneer" },
    { "Buccaneer2", "buccaneer2" },
    { "Chino", "chino" },
    { "Chino2", "chino2" },
    { "Clique", "clique" },
    { "Coquette3", "coquette3" },
    { "Deviant", "deviant" },
    { "Dominator", "dominator" },
    { "Dominator2", "dominator2" },
    { "Dominator3", "dominator3" },
    { "Dominator4", "dominator4" },
    { "Dukes", "dukes" },
    { "Dukes2", "dukes2" },
    { "Dukes3", "dukes3" },
    { "Ellie", "ellie" },
    { "Faction", "faction" },
    { "Faction2", "faction2" },
    { "Faction3", "faction3" },
    { "Gauntlet", "gauntlet" },
    { "Gauntlet2", "gauntlet2" },
    { "Gauntlet3", "gauntlet3" },
    { "Gauntlet4", "gauntlet4" },
    { "Gauntlet5", "gauntlet5" },
    { "Hermes", "hermes" },
    { "Hotknife", "hotknife" },
    { "Hustler", "hustler" },
    { "Impaler", "impaler" },
    { "Imperator", "imperator" },
    { "Lurcher", "lurcher" },
    { "Moonbeam", "moonbeam" },
    { "Moonbeam2", "moonbeam2" },
    { "Nightshade", "nightshade" },
    { "Peyote2", "peyote2" },
    { "Phoenix", "phoenix" },
    { "Picador", "picador" },
    { "Ratloader", "ratloader" },
    { "Ratloader2", "ratloader2" },
    { "Ruiner", "ruiner" },
    { "Ruiner2", "ruiner2" },
    { "Sabregt", "sabregt" },
    { "Sabregt2", "sabregt2" },
    { "Slamvan", "slamvan" },
    { "Slamvan2", "slamvan2" },
    { "Slamvan3", "slamvan3" },
    { "Stalion", "stalion" },
    { "Stalion2", "stalion2" },
    { "Tampa", "tampa" },
    { "Tampa3", "tampa3" },
    { "Tulip", "tulip" },
    { "Vamos", "vamos" },
    { "Vigero", "vigero" },
    { "Virgo", "virgo" },
    { "Virgo2", "virgo2" },
    { "Virgo3", "virgo3" },
    { "Voodoo", "voodoo" },
    { "Voodoo2", "voodoo2" },
    { "Yosemite", "yosemite" },
    { "Yosemite2", "yosemite2" },
    { "Yosemite3", "yosemite3" },
    { "Vigero2", "vigero2" },
    { "Buffalo4", "buffalo4" },
    { "Greenwood", "greenwood" },
    { "Ruiner4", "ruiner4" },
    { "Weevil2", "weevil2" },
};

constexpr VehicleEntry kCat4[] = {
    { "Bfinjection", "bfinjection" },
    { "Bifta", "bifta" },
    { "Blazer", "blazer" },
    { "Blazer2", "blazer2" },
    { "Blazer3", "blazer3" },
    { "Blazer4", "blazer4" },
    { "Blazer5", "blazer5" },
    { "Bodhi2", "bodhi2" },
    { "Brawler", "brawler" },
    { "Bruiser", "bruiser" },
    { "Brutus", "brutus" },
    { "Caracara", "caracara" },
    { "Caracara2", "caracara2" },
    { "Dloader", "dloader" },
    { "Dubsta3", "dubsta3" },
    { "Dune", "dune" },
    { "Dune2", "dune2" },
    { "Dune3", "dune3" },
    { "Dune4", "dune4" },
    { "Dune5", "dune5" },
    { "Everon", "everon" },
    { "Freecrawler", "freecrawler" },
    { "Hellion", "hellion" },
    { "Insurgent", "insurgent" },
    { "Insurgent2", "insurgent2" },
    { "Insurgent3", "insurgent3" },
    { "Kalahari", "kalahari" },
    { "Kamacho", "kamacho" },
    { "Marshall", "marshall" },
    { "Menacer", "menacer" },
    { "Mesa3", "mesa3" },
    { "Monster", "monster" },
    { "Nightshark", "nightshark" },
    { "Outlaw", "outlaw" },
    { "Rancherxl", "rancherxl" },
    { "Rebel", "rebel" },
    { "Rebel2", "rebel2" },
    { "Riata", "riata" },
    { "Sandking", "sandking" },
    { "Sandking2", "sandking2" },
    { "Technical", "technical" },
    { "Technical2", "technical2" },
    { "Technical3", "technical3" },
    { "Trophytruck", "trophytruck" },
    { "Trophytruck2", "trophytruck2" },
    { "Vagrant", "vagrant" },
    { "Zhaba", "zhaba" },
    { "Winky", "winky" },
    { "Verus", "verus" },
    { "Yosemite3", "yosemite3" },
    { "Patriot3", "patriot3" },
    { "Draugur", "draugur" },
};

constexpr VehicleEntry kCat5[] = {
    { "Baller", "baller" },
    { "Baller2", "baller2" },
    { "Baller3", "baller3" },
    { "Baller4", "baller4" },
    { "Baller5", "baller5" },
    { "Baller6", "baller6" },
    { "Bjxl", "bjxl" },
    { "Cavalcade", "cavalcade" },
    { "Cavalcade2", "cavalcade2" },
    { "Contender", "contender" },
    { "Dubsta", "dubsta" },
    { "Dubsta2", "dubsta2" },
    { "Fq2", "fq2" },
    { "Granger", "granger" },
    { "Gresley", "gresley" },
    { "Habanero", "habanero" },
    { "Huntley", "huntley" },
    { "Landstalker", "landstalker" },
    { "Landstalker2", "landstalker2" },
    { "Mesa", "mesa" },
    { "Mesa2", "mesa2" },
    { "Novak", "novak" },
    { "Patriot", "patriot" },
    { "Patriot2", "patriot2" },
    { "Radi", "radi" },
    { "Rebla", "rebla" },
    { "Rocoto", "rocoto" },
    { "Seminole", "seminole" },
    { "Seminole2", "seminole2" },
    { "Serrano", "serrano" },
    { "Squaddie", "squaddie" },
    { "Toros", "toros" },
    { "Xls", "xls" },
    { "Xls2", "xls2" },
    { "Astron", "astron" },
    { "Baller7", "baller7" },
    { "Iwagen", "iwagen" },
    { "Jubilee", "jubilee" },
    { "Granger2", "granger2" },
};

constexpr VehicleEntry kCat6[] = {
    { "Asea", "asea" },
    { "Asterope", "asterope" },
    { "Cog55", "cog55" },
    { "Cognoscenti", "cognoscenti" },
    { "Emperor", "emperor" },
    { "Emperor2", "emperor2" },
    { "Fugitive", "fugitive" },
    { "Glendale", "glendale" },
    { "Glendale2", "glendale2" },
    { "Ingot", "ingot" },
    { "Intruder", "intruder" },
    { "Premier", "premier" },
    { "Primo", "primo" },
    { "Primo2", "primo2" },
    { "Regina", "regina" },
    { "Romero", "romero" },
    { "Schafter2", "schafter2" },
    { "Stafford", "stafford" },
    { "Stanier", "stanier" },
    { "Stratum", "stratum" },
    { "Stretch", "stretch" },
    { "Superd", "superd" },
    { "Surge", "surge" },
    { "Tailgater", "tailgater" },
    { "Warrener", "warrener" },
    { "Washington", "washington" },
    { "Cinquemila", "cinquemila" },
    { "Deity", "deity" },
};

constexpr VehicleEntry kCat7[] = {
    { "Cogcabrio", "cogcabrio" },
    { "Exemplar", "exemplar" },
    { "F620", "f620" },
    { "Felon", "felon" },
    { "Felon2", "felon2" },
    { "Jackal", "jackal" },
    { "Oracle", "oracle" },
    { "Oracle2", "oracle2" },
    { "Sentinel", "sentinel" },
    { "Sentinel2", "sentinel2" },
    { "Windsor", "windsor" },
    { "Windsor2", "windsor2" },
    { "Zion", "zion" },
    { "Zion2", "zion2" },
    { "Previon", "previon" },
};

constexpr VehicleEntry kCat8[] = {
    { "Asbo", "asbo" },
    { "Blista", "blista" },
    { "Brioso", "brioso" },
    { "Brioso2", "brioso2" },
    { "Club", "club" },
    { "Dilettante", "dilettante" },
    { "Issi2", "issi2" },
    { "Issi3", "issi3" },
    { "Kanjo", "kanjo" },
    { "Panto", "panto" },
    { "Prairie", "prairie" },
    { "Rhapsody", "rhapsody" },
    { "Weevil", "weevil" },
    { "Brioso3", "brioso3" },
};

constexpr VehicleEntry kCat9[] = {
    { "Akuma", "akuma" },
    { "Avarus", "avarus" },
    { "Bagger", "bagger" },
    { "Bati", "bati" },
    { "Bati2", "bati2" },
    { "Bf400", "bf400" },
    { "Carbonrs", "carbonrs" },
    { "Chimera", "chimera" },
    { "Cliffhanger", "cliffhanger" },
    { "Daemon", "daemon" },
    { "Daemon2", "daemon2" },
    { "Deathbike", "deathbike" },
    { "Defiler", "defiler" },
    { "Diablous", "diablous" },
    { "Diablous2", "diablous2" },
    { "Double", "double" },
    { "Enduro", "enduro" },
    { "Esskey", "esskey" },
    { "Faggio", "faggio" },
    { "Faggio2", "faggio2" },
    { "Faggio3", "faggio3" },
    { "Fcr", "fcr" },
    { "Fcr2", "fcr2" },
    { "Gargoyle", "gargoyle" },
    { "Hakuchou", "hakuchou" },
    { "Hakuchou2", "hakuchou2" },
    { "Hexer", "hexer" },
    { "Innovation", "innovation" },
    { "Lectro", "lectro" },
    { "Manchez", "manchez" },
    { "Manchez2", "manchez2" },
    { "Nemesis", "nemesis" },
    { "Nightblade", "nightblade" },
    { "Oppressor", "oppressor" },
    { "Oppressor2", "oppressor2" },
    { "Pcj", "pcj" },
    { "Ratbike", "ratbike" },
    { "Ruffian", "ruffian" },
    { "Sanchez", "sanchez" },
    { "Sanchez2", "sanchez2" },
    { "Sanctus", "sanctus" },
    { "Shotaro", "shotaro" },
    { "Sovereign", "sovereign" },
    { "Stryder", "stryder" },
    { "Thrust", "thrust" },
    { "Vader", "vader" },
    { "Vindicator", "vindicator" },
    { "Vortex", "vortex" },
    { "Wolfsbane", "wolfsbane" },
    { "Zombiea", "zombiea" },
    { "Zombieb", "zombieb" },
    { "Reever", "reever" },
    { "Shinobi", "shinobi" },
};

constexpr VehicleEntry kCat10[] = {
    { "Bmx", "bmx" },
    { "Cruiser", "cruiser" },
    { "Fixter", "fixter" },
    { "Scorcher", "scorcher" },
    { "Tribike", "tribike" },
    { "Tribike2", "tribike2" },
    { "Tribike3", "tribike3" },
};

constexpr VehicleEntry kCat11[] = {
    { "Bison", "bison" },
    { "Bison2", "bison2" },
    { "Bison3", "bison3" },
    { "Bobcatxl", "bobcatxl" },
    { "Boxville", "boxville" },
    { "Boxville2", "boxville2" },
    { "Boxville3", "boxville3" },
    { "Boxville4", "boxville4" },
    { "Burrito", "burrito" },
    { "Burrito2", "burrito2" },
    { "Burrito3", "burrito3" },
    { "Burrito4", "burrito4" },
    { "Burrito5", "burrito5" },
    { "Camper", "camper" },
    { "Gburrito", "gburrito" },
    { "Gburrito2", "gburrito2" },
    { "Journey", "journey" },
    { "Minivan", "minivan" },
    { "Minivan2", "minivan2" },
    { "Paradise", "paradise" },
    { "Pony", "pony" },
    { "Pony2", "pony2" },
    { "Rumpo", "rumpo" },
    { "Rumpo2", "rumpo2" },
    { "Rumpo3", "rumpo3" },
    { "Speedo", "speedo" },
    { "Speedo2", "speedo2" },
    { "Speedo4", "speedo4" },
    { "Surfer", "surfer" },
    { "Surfer2", "surfer2" },
    { "Taco", "taco" },
    { "Youga", "youga" },
    { "Youga2", "youga2" },
    { "Youga3", "youga3" },
};

constexpr VehicleEntry kCat12[] = {
    { "Ambulance", "ambulance" },
    { "Fbi", "fbi" },
    { "Fbi2", "fbi2" },
    { "Firetruk", "firetruk" },
    { "Lguard", "lguard" },
    { "Pbus", "pbus" },
    { "Police", "police" },
    { "Police2", "police2" },
    { "Police3", "police3" },
    { "Police4", "police4" },
    { "Policeb", "policeb" },
    { "Policeold1", "policeold1" },
    { "Policeold2", "policeold2" },
    { "Policet", "policet" },
    { "Pranger", "pranger" },
    { "Riot", "riot" },
    { "Riot2", "riot2" },
    { "Sheriff", "sheriff" },
    { "Sheriff2", "sheriff2" },
};

constexpr VehicleEntry kCat13[] = {
    { "Apc", "apc" },
    { "Barracks", "barracks" },
    { "Barracks2", "barracks2" },
    { "Barracks3", "barracks3" },
    { "Barrage", "barrage" },
    { "Chernobog", "chernobog" },
    { "Crusader", "crusader" },
    { "Halftrack", "halftrack" },
    { "Khanjali", "khanjali" },
    { "Rhino", "rhino" },
    { "Scarab", "scarab" },
    { "Thruster", "thruster" },
    { "Trailersmall2", "trailersmall2" },
    { "Minitank", "minitank" },
    { "Vetir", "vetir" },
};

constexpr VehicleEntry kCat14[] = {
    { "Benson", "benson" },
    { "Biff", "biff" },
    { "Hauler", "hauler" },
    { "Hauler2", "hauler2" },
    { "Mule", "mule" },
    { "Mule2", "mule2" },
    { "Mule3", "mule3" },
    { "Mule4", "mule4" },
    { "Packer", "packer" },
    { "Phantom", "phantom" },
    { "Phantom2", "phantom2" },
    { "Phantom3", "phantom3" },
    { "Pounder", "pounder" },
    { "Pounder2", "pounder2" },
    { "Stockade", "stockade" },
    { "Stockade3", "stockade3" },
    { "Terbyte", "terbyte" },
    { "Cerberus", "cerberus" },
};

constexpr VehicleEntry kCat15[] = {
    { "Bulldozer", "bulldozer" },
    { "Cutter", "cutter" },
    { "Dump", "dump" },
    { "Flatbed", "flatbed" },
    { "Guardian", "guardian" },
    { "Handler", "handler" },
    { "Mixer", "mixer" },
    { "Mixer2", "mixer2" },
    { "Rubble", "rubble" },
    { "Tiptruck", "tiptruck" },
    { "Tiptruck2", "tiptruck2" },
};

constexpr VehicleEntry kCat16[] = {
    { "Airbus", "airbus" },
    { "Brickade", "brickade" },
    { "Bus", "bus" },
    { "Coach", "coach" },
    { "Rallytruck", "rallytruck" },
    { "Rentalbus", "rentalbus" },
    { "Taxi", "taxi" },
    { "Tourbus", "tourbus" },
    { "Trash", "trash" },
    { "Trash2", "trash2" },
    { "Wastelander", "wastelander" },
};

constexpr VehicleEntry kCat17[] = {
    { "Airtug", "airtug" },
    { "Caddy", "caddy" },
    { "Caddy2", "caddy2" },
    { "Caddy3", "caddy3" },
    { "Docktug", "docktug" },
    { "Forklift", "forklift" },
    { "Mower", "mower" },
    { "Ripley", "ripley" },
    { "Sadler", "sadler" },
    { "Sadler2", "sadler2" },
    { "Scrap", "scrap" },
    { "Towtruck", "towtruck" },
    { "Towtruck2", "towtruck2" },
    { "Tractor", "tractor" },
    { "Tractor2", "tractor2" },
    { "Tractor3", "tractor3" },
    { "Utillitruck", "utillitruck" },
    { "Utillitruck2", "utillitruck2" },
    { "Utillitruck3", "utillitruck3" },
    { "Slamtruck", "slamtruck" },
};

constexpr VehicleEntry kCat18[] = {
    { "Alphaz1", "alphaz1" },
    { "Avenger", "avenger" },
    { "Besra", "besra" },
    { "Blimp", "blimp" },
    { "Blimp2", "blimp2" },
    { "Blimp3", "blimp3" },
    { "Bombushka", "bombushka" },
    { "Cargoplane", "cargoplane" },
    { "Cuban800", "cuban800" },
    { "Dodo", "dodo" },
    { "Duster", "duster" },
    { "Howard", "howard" },
    { "Hydra", "hydra" },
    { "Jet", "jet" },
    { "Lazer", "lazer" },
    { "Luxor", "luxor" },
    { "Luxor2", "luxor2" },
    { "Mammatus", "mammatus" },
    { "Microlight", "microlight" },
    { "Miljet", "miljet" },
    { "Mogul", "mogul" },
    { "Molotok", "molotok" },
    { "Nimbus", "nimbus" },
    { "Nokota", "nokota" },
    { "Pyro", "pyro" },
    { "Rogue", "rogue" },
    { "Seabreeze", "seabreeze" },
    { "Shamal", "shamal" },
    { "Starling", "starling" },
    { "Strikeforce", "strikeforce" },
    { "Stunt", "stunt" },
    { "Titan", "titan" },
    { "Tula", "tula" },
    { "Velum", "velum" },
    { "Velum2", "velum2" },
    { "Vestra", "vestra" },
    { "Volatol", "volatol" },
    { "Alkonost", "alkonost" },
};

constexpr VehicleEntry kCat19[] = {
    { "Akula", "akula" },
    { "Annihilator", "annihilator" },
    { "Buzzard", "buzzard" },
    { "Buzzard2", "buzzard2" },
    { "Cargobob", "cargobob" },
    { "Cargobob2", "cargobob2" },
    { "Cargobob3", "cargobob3" },
    { "Cargobob4", "cargobob4" },
    { "Frogger", "frogger" },
    { "Frogger2", "frogger2" },
    { "Havok", "havok" },
    { "Hunter", "hunter" },
    { "Maverick", "maverick" },
    { "Polmav", "polmav" },
    { "Savage", "savage" },
    { "Seasparrow", "seasparrow" },
    { "Skylift", "skylift" },
    { "Supervolito", "supervolito" },
    { "Supervolito2", "supervolito2" },
    { "Swift", "swift" },
    { "Swift2", "swift2" },
    { "Valkyrie", "valkyrie" },
    { "Volatus", "volatus" },
    { "Annihilator2", "annihilator2" },
    { "Seasparrow2", "seasparrow2" },
    { "Conada", "conada" },
};

constexpr VehicleEntry kCat20[] = {
    { "Dinghy", "dinghy" },
    { "Dinghy2", "dinghy2" },
    { "Dinghy3", "dinghy3" },
    { "Dinghy4", "dinghy4" },
    { "Jetmax", "jetmax" },
    { "Marquis", "marquis" },
    { "Predator", "predator" },
    { "Seashark", "seashark" },
    { "Seashark2", "seashark2" },
    { "Seashark3", "seashark3" },
    { "Speeder", "speeder" },
    { "Speeder2", "speeder2" },
    { "Squalo", "squalo" },
    { "Submersible", "submersible" },
    { "Submersible2", "submersible2" },
    { "Suntrap", "suntrap" },
    { "Toro", "toro" },
    { "Toro2", "toro2" },
    { "Tropic", "tropic" },
    { "Tropic2", "tropic2" },
    { "Tug", "tug" },
    { "Avisa", "avisa" },
    { "Kosatka", "kosatka" },
    { "Longfin", "longfin" },
    { "Patrolboat", "patrolboat" },
};

constexpr VehicleCategory kVehicleCategories[] = {
    { "Super", kCat0, 52 },
    { "Sports", kCat1, 95 },
    { "Sports Classics", kCat2, 43 },
    { "Muscle", kCat3, 65 },
    { "Off-Road", kCat4, 52 },
    { "SUVs", kCat5, 39 },
    { "Sedans", kCat6, 28 },
    { "Coupes", kCat7, 15 },
    { "Compacts", kCat8, 14 },
    { "Motorcycles", kCat9, 53 },
    { "Cycles", kCat10, 7 },
    { "Vans", kCat11, 34 },
    { "Emergency", kCat12, 19 },
    { "Military", kCat13, 15 },
    { "Commercial", kCat14, 18 },
    { "Industrial", kCat15, 11 },
    { "Service", kCat16, 11 },
    { "Utility", kCat17, 20 },
    { "Planes", kCat18, 38 },
    { "Helicopters", kCat19, 26 },
    { "Boats", kCat20, 25 },
};

struct TeleportSpot {
    const char* name;
    float x, y, z;
};

constexpr TeleportSpot kTeleportSpots[] = {
    { "Maze Bank Tower Roof", -75.01f,  -818.21f, 326.17f },
    { "Mount Chiliad Summit", 501.77f,  5604.85f, 797.91f },
    { "LSIA Runway",         -1336.00f,-3044.00f,  13.94f },
    { "Fort Zancudo",        -2047.40f, 3132.10f,  32.81f },
    { "Michael's House",      -813.60f,  179.47f,  72.15f },
    { "Franklin's House",        7.12f,  536.61f, 176.03f },
    { "Trevor's Trailer",     1972.61f, 3817.04f,  33.43f },
    { "Del Perro Pier",      -1850.12f,-1231.75f,  13.02f },
};

constexpr const char* kAllWeaponNames[] = {
    "WEAPON_UNARMED", "WEAPON_KNIFE", "WEAPON_NIGHTSTICK", "WEAPON_BAT", "WEAPON_CROWBAR",
    "WEAPON_PISTOL", "WEAPON_COMBATPISTOL", "WEAPON_APPISTOL", "WEAPON_PISTOL50", "WEAPON_HEAVYPISTOL",
    "WEAPON_MICROSMG", "WEAPON_SMG", "WEAPON_ASSAULTSMG", "WEAPON_COMBATPDW",
    "WEAPON_ASSAULTRIFLE", "WEAPON_CARBINERIFLE", "WEAPON_ADVANCEDRIFLE", "WEAPON_SPECIALCARBINE",
    "WEAPON_MG", "WEAPON_COMBATMG",
    "WEAPON_PUMPSHOTGUN", "WEAPON_ASSAULTSHOTGUN", "WEAPON_HEAVYSHOTGUN",
    "WEAPON_SNIPERRIFLE", "WEAPON_HEAVYSNIPER", "WEAPON_MARKSMANRIFLE",
    "WEAPON_RPG", "WEAPON_GRENADELAUNCHER", "WEAPON_MINIGUN", "WEAPON_HOMINGLAUNCHER", "WEAPON_RAILGUN",
    "WEAPON_GRENADE", "WEAPON_STICKYBOMB", "WEAPON_MOLOTOV", "GADGET_PARACHUTE"
};

void GiveAllWeapons(Natives::Ped ped) {
    for (const char* name : kAllWeaponNames) {
        WEAPON::GIVE_DELAYED_WEAPON_TO_PED(ped, Natives::Joaat(name), 9999, false);
    }
    MenuUI::Toast("~g~All weapons added.");
}

void MaxUpgradeVehicle(Natives::Vehicle veh) {
    VEHICLE::SET_VEHICLE_MOD_KIT(veh, 0);
    // Performance mod slots: 11 Engine, 12 Brakes, 13 Transmission, 15 Suspension, 16 Armor, 18 Turbo
    const int slots[] = { 11, 12, 13, 15, 16 };
    for (int slot : slots) {
        const int count = VEHICLE::GET_NUM_VEHICLE_MODS(veh, slot);
        if (count > 0) {
            VEHICLE::SET_VEHICLE_MOD(veh, slot, count - 1, false);
        }
    }
    VEHICLE::TOGGLE_VEHICLE_MOD(veh, 18, true);
    VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(veh, false);
}

void QueueVehicleSpawn(const char* model_name) {
    const Natives::Hash model = Natives::Joaat(model_name);
    if (!STREAMING::IS_MODEL_IN_CDIMAGE(model) || !STREAMING::IS_MODEL_A_VEHICLE(model)) {
        MenuUI::Toast("~r~Invalid vehicle model.");
        return;
    }
    STREAMING::REQUEST_MODEL(model);
    g_pending_veh_model = model;
    g_pending_veh_ticks = 0;
}

// ---- Spawn by typing the model name on the PS4 keyboard ----
bool g_typing = false;

void OpenSpawnKeyboard() {
    Natives::Invoker::Invoke<void>(0xCFF30C6181F9B8BCULL, 1, "FMMC_KEY_TIP8", "", "", "", "", "", 30);  // DISPLAY_ONSCREEN_KEYBOARD
    g_typing = true;
    MenuUI::GetState().current_menu = MenuUI::SubmenuId::Closed;  // so typing does not move the menu
}

void UpdateSpawnKeyboard() {
    if (!g_typing) return;
    const int state = Natives::Invoker::Invoke<int>(0x66DA7155B68E7638ULL);  // UPDATE_ONSCREEN_KEYBOARD
    if (state == 0) return;                                                  // still typing
    g_typing = false;
    if (state != 1) return;                                                  // cancelled
    const char* typed = Natives::Invoker::Invoke<const char*>(0x43FB09E8020180EAULL);
    if (!typed) return;
    char name[32];
    int n = 0;
    for (; *typed && n < 31; ++typed) {
        if (*typed != ' ') name[n++] = *typed;  // "Banshee " and "t 20" still work
    }
    name[n] = '\0';
    if (n > 0) QueueVehicleSpawn(name);
}

void ProcessPendingVehicleSpawn() {
    if (!g_pending_veh_model) return;

    if (!STREAMING::HAS_MODEL_LOADED(g_pending_veh_model)) {
        STREAMING::REQUEST_MODEL(g_pending_veh_model);
        if (++g_pending_veh_ticks > 180) {
            g_pending_veh_model = 0;
            MenuUI::Toast("~r~Vehicle model timed out.");
        }
        return;
    }

    const Natives::Hash model = g_pending_veh_model;
    g_pending_veh_model = 0;

    if (g_settings.delete_prev_veh && ENTITY::DOES_ENTITY_EXIST(g_last_spawned_veh)) {
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(g_last_spawned_veh, true, true);
        VEHICLE::DELETE_VEHICLE(&g_last_spawned_veh);
        g_last_spawned_veh = 0;
    }

    const Natives::Ped ped = PLAYER::PLAYER_PED_ID();
    // Inside a vehicle: replace it in place.
    const bool replace = PED::IS_PED_IN_ANY_VEHICLE(ped, false);
    Natives::Vehicle old_veh = replace ? PED::GET_VEHICLE_PED_IS_IN(ped, false) : 0;
    const Natives::Vector3 pos = replace
        ? ENTITY::GET_ENTITY_COORDS(old_veh, true)
        : ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ped, 0.0f, 5.0f, 0.5f);
    const float heading = ENTITY::GET_ENTITY_HEADING(replace ? old_veh : ped);
    if (replace) {
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(old_veh, true, true);
        VEHICLE::DELETE_VEHICLE(&old_veh);
    }

    Natives::Vehicle veh = VEHICLE::CREATE_VEHICLE(model, pos.x, pos.y, pos.z, heading, true, false);
    if (ENTITY::DOES_ENTITY_EXIST(veh)) {
        g_last_spawned_veh = veh;
        if (g_settings.spawn_maxed) {
            MaxUpgradeVehicle(veh);
        }
        if (replace || g_settings.spawn_inside) {
            PED::SET_PED_INTO_VEHICLE(ped, veh, -1);
        }
        VEHICLE::SET_VEHICLE_ENGINE_ON(veh, true, true, false);
    }
    STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);
}

void TeleportEntity(Natives::Entity ent, float x, float y, float z) {
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(ent, x, y, z, false, false, false);
}

void TeleportToWaypoint() {
    const Natives::Blip blip = HUD::GET_FIRST_BLIP_INFO_ID(8); // 8 = Waypoint
    if (!HUD::DOES_BLIP_EXIST(blip)) {
        MenuUI::Toast("~y~Set a waypoint on the map first.");
        return;
    }

    const Natives::Vector3 wp = HUD::GET_BLIP_INFO_ID_COORD(blip);
    const Natives::Ped ped = PLAYER::PLAYER_PED_ID();
    Natives::Entity target = PED::IS_PED_IN_ANY_VEHICLE(ped, false) ? PED::GET_VEHICLE_PED_IS_IN(ped, false) : ped;

    float ground_z = wp.z;
    bool found = false;
    for (float test_z = 1000.0f; test_z >= 0.0f; test_z -= 50.0f) {
        TeleportEntity(target, wp.x, wp.y, test_z);
        if (MISC::GET_GROUND_Z_FOR_3D_COORD(wp.x, wp.y, test_z, &ground_z, false)) {
            found = true;
            break;
        }
    }
    TeleportEntity(target, wp.x, wp.y, found ? (ground_z + 1.5f) : 150.0f);
    MenuUI::Toast("~g~Teleported to waypoint.");
}

void AddStoryModeCash(int amount) {
    const char* cash_stats[] = { "SP0_TOTAL_CASH", "SP1_TOTAL_CASH", "SP2_TOTAL_CASH" };
    for (const char* stat : cash_stats) {
        const Natives::Hash h = Natives::Joaat(stat);
        int cur = 0;
        if (STATS::STAT_GET_INT(h, &cur, -1)) {
            STATS::STAT_SET_INT(h, cur + amount, true);
        }
    }
    MenuUI::Toast("~g~Added Story Mode cash.");
}

void ApplyPerFramePlayerMods(Natives::Player player, Natives::Ped ped) {
    if (g_settings.god_mode) {
        PLAYER::SET_PLAYER_INVINCIBLE(player, true);
        ENTITY::SET_ENTITY_INVINCIBLE(ped, true);
    }

    if (g_settings.never_wanted) {
        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(player);
        PLAYER::SET_MAX_WANTED_LEVEL(0);
    }

    if (g_settings.super_jump)      MISC::SET_SUPER_JUMP_THIS_FRAME(player);
    if (g_settings.explosive_melee) MISC::SET_EXPLOSIVE_MELEE_THIS_FRAME(player);
    if (g_settings.inf_stamina)     PLAYER::RESET_PLAYER_STAMINA(player);

    if (g_settings.fast_run)   PLAYER::SET_RUN_SPRINT_MULTIPLIER_FOR_PLAYER(player, 1.49f);
    if (g_settings.fast_swim)  PLAYER::SET_SWIM_MULTIPLIER_FOR_PLAYER(player, 1.49f);
    if (g_settings.invisible)  ENTITY::SET_ENTITY_VISIBLE(ped, false, false);
    if (g_settings.no_ragdoll) PED::SET_PED_CAN_RAGDOLL(ped, false);
}

void ApplyPerFrameWeaponMods(Natives::Player player, Natives::Ped ped) {
    const Natives::Hash cur_wep = WEAPON::GET_SELECTED_PED_WEAPON(ped);
    if (g_settings.inf_ammo)  WEAPON::SET_PED_INFINITE_AMMO(ped, true, cur_wep);
    if (g_settings.no_reload) WEAPON::SET_PED_INFINITE_AMMO_CLIP(ped, true);

    if (g_settings.explosive_ammo) MISC::SET_EXPLOSIVE_AMMO_THIS_FRAME(player);
    if (g_settings.fire_ammo)      MISC::SET_FIRE_AMMO_THIS_FRAME(player);

    if (g_settings.one_hit_kill) {
        PLAYER::SET_PLAYER_WEAPON_DAMAGE_MODIFIER(player, 999.0f);
        PLAYER::SET_PLAYER_MELEE_WEAPON_DAMAGE_MODIFIER(player, 999.0f);
    }

    if (g_settings.rapid_fire && PAD::IS_CONTROL_PRESSED(0, 24 /* RT/R2 */)) {
        Natives::Vector3 start = PED::GET_PED_BONE_COORDS(ped, 0xDEAD /* SKEL_R_Hand */, 0.0f, 0.0f, 0.0f);
        Natives::Vector3 dir   = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ped, 0.0f, 150.0f, 0.0f);
        MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS(start.x, start.y, start.z, dir.x, dir.y, dir.z, 250, true, cur_wep, ped, true, false, 1500.0f);
    }

    // Vehicle gun: each shot throws a different vehicle.
    if (g_settings.vehicle_gun) {
        static constexpr const char* kShots[] = { "adder", "bus", "taxi", "police", "monster",
            "firetruk", "ambulance", "bmx", "dump", "rhino", "zentorno", "faggio", "tractor", "stretch" };
        constexpr int kCount = static_cast<int>(sizeof(kShots) / sizeof(kShots[0]));
        static int next = 0;
        const Natives::Hash model = Natives::Joaat(kShots[next]);
        STREAMING::REQUEST_MODEL(model);  // loaded before the shot is fired
        if (PED::IS_PED_SHOOTING(ped) && STREAMING::HAS_MODEL_LOADED(model)) {
            const Natives::Vector3 pos = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ped, 0.0f, 7.0f, 1.0f);
            Natives::Vehicle v = VEHICLE::CREATE_VEHICLE(model, pos.x, pos.y, pos.z, ENTITY::GET_ENTITY_HEADING(ped), true, false);
            if (ENTITY::DOES_ENTITY_EXIST(v)) {
                VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, 70.0f);
                Natives::Invoker::Invoke<void>(0x68298CA6191CDFDBULL, &v);  // let the game clean it up
                STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(model);
                next = (next + 5) % kCount;
            }
        }
    }

    if (PED::IS_PED_SHOOTING(ped)) {
        if (g_settings.teleport_gun) {
            Natives::Vector3Out impact{};
            if (PED::GET_PED_LAST_WEAPON_IMPACT_COORD(ped, &impact)) {
                TeleportEntity(ped, impact.x, impact.y, impact.z + 1.0f);
            }
        }
        if (g_settings.delete_gun) {
            Natives::Entity aimed = 0;
            if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(player, &aimed) && ENTITY::DOES_ENTITY_EXIST(aimed)) {
                ENTITY::SET_ENTITY_AS_MISSION_ENTITY(aimed, true, true);
                ENTITY::DELETE_ENTITY(&aimed);
            }
        }
    }
}

bool g_flying = false;  // fly mode (L3 + Square)
bool g_cruise = false;  // cruise control

void ApplyPerFrameVehicleMods(Natives::Ped ped) {
    PED::SET_PED_CONFIG_FLAG(ped, 32 /* PED_FLAG_CAN_FLY_THRU_WINDSCREEN */, !g_settings.seatbelt);

    if (!PED::IS_PED_IN_ANY_VEHICLE(ped, false)) return;
    const Natives::Vehicle veh = PED::GET_VEHICLE_PED_IS_IN(ped, false);
    if (!ENTITY::DOES_ENTITY_EXIST(veh)) return;

    ENTITY::SET_ENTITY_INVINCIBLE(veh, g_settings.veh_god_mode);
    VEHICLE::SET_VEHICLE_GRAVITY(veh, !g_settings.no_veh_gravity);

    // Cruise control: X locks the current speed, X again releases. L2, R1 or a crash releases too.
    static float held = 0.0f;
    static Natives::Vehicle held_veh = 0;
    if (!g_cruise || g_flying || veh != held_veh) { held = 0.0f; held_veh = veh; }
    if (g_cruise && !g_flying && MenuUI::GetState().current_menu == MenuUI::SubmenuId::Closed) {
        const float now = ENTITY::GET_ENTITY_SPEED(veh);
        PAD::DISABLE_CONTROL_ACTION(0, 73, true);  // X no longer ducks
        if (PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, 201)) {
            if (held > 0.0f) {
                held = 0.0f;
                MenuUI::Toast("~y~Cruise off.");
            } else if (now > 5.0f) {
                held = now;
                MenuUI::Toast("~g~Cruise on.");
            }
        }
        if (held > 0.0f) {
            if (PAD::IS_CONTROL_PRESSED(0, 72 /* L2 */) || PAD::IS_CONTROL_PRESSED(0, 76 /* R1 */) ||
                now < held - 8.0f /* crash */) {
                held = 0.0f;
                MenuUI::Toast("~y~Cruise off.");
            } else if (!PAD::IS_CONTROL_PRESSED(0, 71 /* R2 */)) {
                VEHICLE::SET_VEHICLE_FORWARD_SPEED(veh, held);
            }
        }
    }

    // The L3 press used to fly or land never boosts; release L3 to arm it again.
    static bool horn_blocked = false;
    const bool horn = PAD::IS_CONTROL_PRESSED(0, 86 /* L3 Horn */);
    if (g_flying || PAD::IS_DISABLED_CONTROL_PRESSED(0, 203 /* Square */)) horn_blocked = true;
    else if (!horn) horn_blocked = false;
    if (g_settings.horn_boost && horn && !horn_blocked) {
        VEHICLE::SET_VEHICLE_FORWARD_SPEED(veh, 65.0f);
    }

    if (g_settings.rainbow_paint) {
        g_rainbow_tick = (g_rainbow_tick + 3) % 765;
        auto wave = [](int phase) -> int {
            const int x = phase % 765;
            if (x < 255) return x;
            if (x < 510) return 510 - x;
            return 0;
        };
        const int r = wave(g_rainbow_tick);
        const int g = wave(g_rainbow_tick + 255);
        const int b = wave(g_rainbow_tick + 510);
        VEHICLE::SET_VEHICLE_CUSTOM_PRIMARY_COLOUR(veh, r, g, b);
        VEHICLE::SET_VEHICLE_CUSTOM_SECONDARY_COLOUR(veh, r, g, b);
    }

    if (g_settings.speedometer) {
        const float kph = ENTITY::GET_ENTITY_SPEED(veh) * 3.6f;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.0f KM/H", kph);
        MenuUI::DrawText(buf, 0.90f, 0.88f, 0.55f, {255, 220, 80, 255}, 4, false, false);
    }
}

template <typename... A>
void Call(uint64_t hash, A... args);
bool Pressed(int control);
bool JustPressed(int control);

// ---- Player model, walk style, traffic, clock and drone ----
constexpr const char* kModels[] = { "player_zero", "player_one", "player_two", "a_m_m_afriamer_01", "a_m_m_beach_01", "a_m_m_beach_02", "a_m_m_bevhills_01", "a_m_m_bevhills_02", "a_m_m_business_01", "a_m_m_eastsa_01", "a_m_m_eastsa_02", "a_m_m_farmer_01", "a_m_m_genfat_01", "a_m_m_golfer_01", "a_m_m_hasjew_01", "a_m_m_hillbilly_01", "a_m_m_indian_01", "a_m_m_ktown_01", "a_m_m_malibu_01", "a_m_m_mexcntry_01", "a_m_m_og_boss_01", "a_m_m_paparazzi_01", "a_m_m_polynesian_01", "a_m_m_rurmeth_01", "a_m_m_salton_01", "a_m_m_skater_01", "a_m_m_skidrow_01", "a_m_m_socenlat_01", "a_m_m_soucent_01", "a_m_m_tennis_01", "a_m_m_tourist_01", "a_m_m_tramp_01", "a_m_m_tranvest_01",
    "a_m_y_beach_01", "a_m_y_beachvesp_01", "a_m_y_bevhills_01", "a_m_y_breakdance_01", "a_m_y_busicas_01", "a_m_y_business_01", "a_m_y_business_02", "a_m_y_business_03", "a_m_y_cyclist_01", "a_m_y_downtown_01", "a_m_y_eastsa_01", "a_m_y_epsilon_01", "a_m_y_gay_01", "a_m_y_genstreet_01", "a_m_y_golfer_01", "a_m_y_hipster_01", "a_m_y_hipster_02", "a_m_y_hipster_03", "a_m_y_indian_01", "a_m_y_jetski_01", "a_m_y_juggalo_01", "a_m_y_ktown_01", "a_m_y_latino_01", "a_m_y_methhead_01", "a_m_y_mexthug_01", "a_m_y_motox_01", "a_m_y_musclbeac_01", "a_m_y_polynesian_01", "a_m_y_runner_01", "a_m_y_salton_01", "a_m_y_skater_01", "a_m_y_soucent_01", "a_m_y_stbla_01", "a_m_y_stlat_01", "a_m_y_stwhi_01", "a_m_y_sunbathe_01", "a_m_y_surfer_01", "a_m_y_vindouche_01", "a_m_y_vinewood_01", "a_m_y_yoga_01", "g_m_y_ballaeast_01", "g_m_y_ballaorig_01", "g_m_y_famca_01", "g_m_y_famdnf_01", "g_m_y_famfor_01", "g_m_y_korean_01", "g_m_y_lost_01", "g_m_y_mexgoon_01", "g_m_y_salvagoon_01", "g_m_y_azteca_01", "g_m_m_armboss_01", "g_m_m_chiboss_01", "g_m_m_mexboss_01", "s_m_y_cop_01", "s_m_y_sheriff_01", "s_m_y_hwaycop_01", "s_m_y_swat_01", "s_m_y_ranger_01", "s_m_y_fireman_01", "s_m_m_paramedic_01", "s_m_m_doctor_01", "s_m_m_pilot_01", "s_m_y_pilot_01", "s_m_y_marine_01", "s_m_y_blackops_01", "s_m_m_security_01", "s_m_m_bouncer_01", "s_m_y_clown_01", "s_m_m_movalien_01", "s_m_m_movspace_01", "s_m_y_mime", "s_m_y_construct_01", "s_m_y_dealer_01", "s_m_y_prisoner_01", "s_m_y_valet_01", "s_m_y_waiter_01", "s_m_m_chemsec_01", "s_m_m_highsec_01", "s_m_m_gardener_01", "s_m_m_trucker_01", "u_m_y_zombie_01", "u_m_y_imporage", "u_m_y_rsranger_01", "u_m_y_pogo_01", "u_m_y_babyd", "u_m_y_juggernaut_01", "u_m_y_hippie_01", "u_m_m_jesus_01", "u_m_y_abner", "u_m_y_mani", "u_m_y_militarybum", "ig_lamardavis", "ig_lestercrest", "ig_jimmydisanto", "ig_davenorton", "ig_stevehains", "ig_wade", "ig_nervousron", "ig_trevor", "mp_m_freemode_01" };
struct Walk { const char* name; const char* set; };
constexpr Walk kWalks[] = { { "Normal", "" }, { "Drunk", "move_m@drunk@verydrunk" }, { "Slightly Drunk", "move_m@drunk@slightlydrunk" }, { "Gangster", "move_m@gangster@var_e" }, { "Gangster 2", "move_m@gangster@ng" }, { "Brave", "move_m@brave" }, { "Confident", "move_m@confident" }, { "Posh", "move_m@posh@" }, { "Sad", "move_m@sad@a" }, { "Injured", "move_m@injured" }, { "Business", "move_m@business@a" }, { "Hurry", "move_m@hurry@a" }, { "Muscle", "move_m@muscle@a" }, { "Shady", "move_m@shadyped@a" }, { "Fat", "move_m@fat@a" }, { "Hobo", "move_m@hobo@a" }, { "Money", "move_m@money" }, { "Swagger", "move_m@swagger" }, { "Quick", "move_m@quick" } };
Natives::Hash g_pending_model = 0;
const char* g_pending_walk = nullptr;
int g_traffic = 0, g_hour = 12;
bool g_drone = false;
int g_cam = 0;
float g_cx, g_cy, g_cz, g_pitch, g_yaw;

float Axis(int control) { return Natives::Invoker::Invoke<float>(0xF069618D9974EB9DULL, 0, control); }

void UpdateModelAndWalk() {
    if (g_pending_model) {
        if (!STREAMING::HAS_MODEL_LOADED(g_pending_model)) {
            STREAMING::REQUEST_MODEL(g_pending_model);
        } else {
            Call(0x52E0301351FCDEC5ULL, PLAYER::PLAYER_ID(), g_pending_model);
            Call(0x77EFA99E6A8FFC43ULL, PLAYER::PLAYER_PED_ID());
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(g_pending_model);
            g_pending_model = 0;
        }
    }
    if (g_pending_walk) {
        if (!Natives::Invoker::Invoke<bool>(0x60C643DC13B0C72BULL, g_pending_walk)) {
            Call(0xA336AFF285251641ULL, g_pending_walk);
        } else {
            Call(0x4669032A1DFBB449ULL, PLAYER::PLAYER_PED_ID(), g_pending_walk, 1.0f);
            g_pending_walk = nullptr;
        }
    }
}

void UpdateTraffic() {
    if (!g_traffic) return;
    const float d = g_traffic == 1 ? 0.0f : g_traffic == 2 ? 0.3f : 3.0f;
    Call(0xA0265306DFF63938ULL, d);
    Call(0x23D563236A543309ULL, d);
    Call(0x40C1C94D5A5157C5ULL, d);
}

void StopDrone() {
    if (!g_cam) return;
    Call(0xE37AF9002E782BA0ULL, false, false, 0, true, false, 0);
    Call(0x85E6A1E36B5E2E4DULL, g_cam, false);
    Call(0xE3F88173F42C071BULL);
    g_cam = 0;
}

// Free camera for photos; the player stays where he is.
void UpdateDrone() {
    if (!g_drone) { StopDrone(); return; }
    if (g_cam && !Natives::Invoker::Invoke<bool>(0x78411E34CF90EA8CULL, g_cam)) g_cam = 0;
    if (!g_cam) {
        const Natives::Vector3 c = Natives::Invoker::Invoke<Natives::PaddedVector3>(0xCF141FCD0940B0A3ULL).ToVec3();
        const Natives::Vector3 r = Natives::Invoker::Invoke<Natives::PaddedVector3>(0xD84A545408A3099AULL, 2).ToVec3();
        g_cx = c.x; g_cy = c.y; g_cz = c.z + 3.0f; g_pitch = r.x; g_yaw = r.z;
        g_cam = Natives::Invoker::Invoke<int>(0x69D23632E4288DBDULL, "DEFAULT_SCRIPTED_CAMERA", true);
        Call(0x4CBC5D1BC117616BULL, g_cam, true);
        Call(0xE37AF9002E782BA0ULL, true, false, 0, true, false, 0);
        MenuUI::Toast(Natives::Invoker::Invoke<bool>(0x78411E34CF90EA8CULL, g_cam)
            ? "~g~Drone camera created." : "~r~Drone: camera not created.");
    }
    Call(0x4CBC5D1BC117616BULL, g_cam, true);
    Call(0xE37AF9002E782BA0ULL, true, false, 0, true, false, 0);
    Call(0xD4510218399ED105ULL, 0);
    if (MenuUI::GetState().current_menu == MenuUI::SubmenuId::Closed) {
        if (JustPressed(202)) { g_drone = false; StopDrone(); MenuUI::Toast("~y~Drone off."); return; }  // Circle
        g_yaw -= Axis(1) * 3.0f;
        g_pitch -= Axis(2) * 3.0f;
        if (g_pitch > 89.0f) g_pitch = 89.0f;
        if (g_pitch < -89.0f) g_pitch = -89.0f;
        const float speed = Pressed(208) ? 2.0f : 0.4f;
        const float yaw = g_yaw * 0.0174533f, pitch = g_pitch * 0.0174533f;
        const float move = -Axis(31) * speed, side = Axis(30) * speed;
        g_cx += -__builtin_sinf(yaw) * __builtin_cosf(pitch) * move + __builtin_cosf(yaw) * side;
        g_cy += __builtin_cosf(yaw) * __builtin_cosf(pitch) * move + __builtin_sinf(yaw) * side;
        g_cz += __builtin_sinf(pitch) * move + (Pressed(206) ? speed : 0.0f) - (Pressed(205) ? speed : 0.0f);
    }
    Call(0x81AB70B3FE98F1DFULL, g_cam, g_cx, g_cy, g_cz);
    Call(0x5E5CEC33463AD803ULL, g_cam, g_pitch, 0.0f, g_yaw, 2);
    Call(0x2D8D239B3F1D13F9ULL, g_cx, g_cy, g_cz, 0.0f, 0.0f, 0.0f);
}

void RenderModelsMenu() {
    MenuUI::BeginFrame("mksr", "CHARACTERS");
    for (const char* m : kModels) {
        if (MenuUI::Option(m, "Press X to become this character.")) {
            const Natives::Hash h = Natives::Joaat(m);
            if (STREAMING::IS_MODEL_IN_CDIMAGE(h)) {
                STREAMING::REQUEST_MODEL(h);
                g_pending_model = h;
            } else {
                MenuUI::Toast("~r~Model not available.");
            }
        }
    }
    MenuUI::EndFrame(nullptr);
}

void RenderWalkMenu() {
    MenuUI::BeginFrame("mksr", "WALK STYLE");
    for (const Walk& w : kWalks) {
        if (MenuUI::Option(w.name, "Press X to apply.")) {
            if (w.set[0]) g_pending_walk = w.set;
            else {
                g_pending_walk = nullptr;
                Call(0x4A46A67DB6AC487DULL, PLAYER::PLAYER_PED_ID(), 0.25f);
            }
        }
    }
    MenuUI::EndFrame(nullptr);
}

void RenderSelfMenu() {
    MenuUI::BeginFrame("mksr", "SELF / PLAYER");
    const Natives::Player player = PLAYER::PLAYER_ID();
    const Natives::Ped ped       = PLAYER::PLAYER_PED_ID();

    MenuUI::SubmenuLink("Characters", MenuUI::SubmenuId::Models, "Change your character.");
    MenuUI::SubmenuLink("Walk Style", MenuUI::SubmenuId::Walk, "Change how you walk.");
    MenuUI::Toggle("Drone Camera", g_drone, "Close menu. Sticks move, L1/R1 down/up, Circle exits.");
    if (MenuUI::Toggle("God Mode", g_settings.god_mode, "Invulnerable to bullets, falls, and explosions.")) {
        if (!g_settings.god_mode) {
            PLAYER::SET_PLAYER_INVINCIBLE(player, false);
            ENTITY::SET_ENTITY_INVINCIBLE(ped, false);
        }
    }
    if (MenuUI::Toggle("Never Wanted", g_settings.never_wanted, "Clear and lock wanted level at zero.")) {
        if (!g_settings.never_wanted) PLAYER::SET_MAX_WANTED_LEVEL(5);
    }
    if (MenuUI::Option("Clear Wanted Level")) { PLAYER::CLEAR_PLAYER_WANTED_LEVEL(player); }
    if (MenuUI::Option("Set 5-Star Wanted")) {
        PLAYER::SET_PLAYER_WANTED_LEVEL(player, 5, false);
        PLAYER::SET_PLAYER_WANTED_LEVEL_NOW(player, false);
    }
    MenuUI::Toggle("Super Jump", g_settings.super_jump);
    if (MenuUI::Toggle("Fast Run", g_settings.fast_run)) {
        if (!g_settings.fast_run) PLAYER::SET_RUN_SPRINT_MULTIPLIER_FOR_PLAYER(player, 1.0f);
    }
    if (MenuUI::Toggle("Fast Swim", g_settings.fast_swim)) {
        if (!g_settings.fast_swim) PLAYER::SET_SWIM_MULTIPLIER_FOR_PLAYER(player, 1.0f);
    }
    MenuUI::Toggle("Infinite Stamina", g_settings.inf_stamina);
    MenuUI::Toggle("Explosive Melee", g_settings.explosive_melee);
    if (MenuUI::Toggle("Invisibility", g_settings.invisible)) {
        if (!g_settings.invisible) ENTITY::SET_ENTITY_VISIBLE(ped, true, false);
    }
    if (MenuUI::Toggle("Disable Ragdoll", g_settings.no_ragdoll)) {
        if (!g_settings.no_ragdoll) PED::SET_PED_CAN_RAGDOLL(ped, true);
    }
    if (MenuUI::Option("Heal & Max Armor")) {
        ENTITY::SET_ENTITY_HEALTH(ped, ENTITY::GET_ENTITY_MAX_HEALTH(ped));
        PED::SET_PED_ARMOUR(ped, 100);
        MenuUI::Toast("~g~Health & Armor restored.");
    }
    if (MenuUI::Option("Clean Player")) {
        PED::CLEAR_PED_BLOOD_DAMAGE(ped);
        PED::RESET_PED_VISIBLE_DAMAGE(ped);
    }
    if (MenuUI::Option("Add $1,000,000 (Story Mode)")) {
        AddStoryModeCash(1000000);
    }
    MenuUI::EndFrame(nullptr);
}

void RenderWeaponsMenu() {
    MenuUI::BeginFrame("mksr", "WEAPONS");
    const Natives::Ped ped = PLAYER::PLAYER_PED_ID();

    if (MenuUI::Option("Give All Weapons", "Grants all Story Mode weapons with full ammo.")) {
        GiveAllWeapons(ped);
    }
    if (MenuUI::Toggle("Infinite Ammo", g_settings.inf_ammo)) {
        if (!g_settings.inf_ammo) WEAPON::SET_PED_INFINITE_AMMO(ped, false, WEAPON::GET_SELECTED_PED_WEAPON(ped));
    }
    if (MenuUI::Toggle("No Reload", g_settings.no_reload)) {
        if (!g_settings.no_reload) WEAPON::SET_PED_INFINITE_AMMO_CLIP(ped, false);
    }
    MenuUI::Toggle("Explosive Ammo", g_settings.explosive_ammo);
    MenuUI::Toggle("Fire Ammo", g_settings.fire_ammo);
    if (MenuUI::Toggle("One-Hit Kill", g_settings.one_hit_kill)) {
        if (!g_settings.one_hit_kill) {
            const Natives::Player p = PLAYER::PLAYER_ID();
            PLAYER::SET_PLAYER_WEAPON_DAMAGE_MODIFIER(p, 1.0f);
            PLAYER::SET_PLAYER_MELEE_WEAPON_DAMAGE_MODIFIER(p, 1.0f);
        }
    }
    MenuUI::Toggle("Rapid Fire", g_settings.rapid_fire, "Hold R2 to fire continuously.");
    MenuUI::Toggle("Teleport Gun", g_settings.teleport_gun, "Shoot anywhere to teleport to impact.");
    MenuUI::Toggle("Delete Gun", g_settings.delete_gun, "Shoot an entity to delete it.");
    MenuUI::Toggle("Vehicle Gun", g_settings.vehicle_gun, "Every shot throws a random vehicle.");
    MenuUI::EndFrame(nullptr);
}

// ---- Scripts, tint and fly mode (1.56 hashes) ----
bool g_flames = false;
bool g_drift = false;
bool g_car_jump = false;
Natives::Entity g_fly_ent = 0;

template <typename... A>
void Call(uint64_t hash, A... args) { Natives::Invoker::Invoke<void>(hash, args...); }

bool Pressed(int control) { return PAD::IS_DISABLED_CONTROL_PRESSED(0, control); }
bool JustPressed(int control) { return PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, control); }

void TintVehicle() {
    const Natives::Ped ped = PLAYER::PLAYER_PED_ID();
    if (!PED::IS_PED_IN_ANY_VEHICLE(ped, false)) {
        MenuUI::Toast("~y~Get in a vehicle first.");
        return;
    }
    const Natives::Vehicle veh = PED::GET_VEHICLE_PED_IS_IN(ped, false);
    VEHICLE::SET_VEHICLE_MOD_KIT(veh, 0);
    Call(0xFE620ED8E0A3C209ULL, veh, 1);  // SET_VEHICLE_WINDOW_TINT (black)
}

void TintOption() {
    if (MenuUI::Option("Tint Vehicle", "Black tint on all windows.")) TintVehicle();
}

int Rand(int lo, int hi);

void Backfire(Natives::Vehicle veh) {
    Call(0xEBEE7DC21AB44EC9ULL, "core");  // REQUEST_NAMED_PTFX_ASSET
    if (!Natives::Invoker::Invoke<bool>(0x939D49C9FAA8139AULL, "core")) return;
    static constexpr const char* kBones[] = { "exhaust", "exhaust_2", "exhaust_3", "exhaust_4" };
    for (const char* name : kBones) {
        const int bone = Natives::Invoker::Invoke<int>(0x365DC1E8054AF31AULL, veh, name);
        if (bone < 0) continue;
        Call(0xD03F4780B97A39AEULL, "core");  // USE_PARTICLE_FX_ASSET
        Call(0x73F69F74011DDBCAULL, "veh_backfire", veh, 0.0f, 0.0f, 0.0f,
             0.0f, 0.0f, 0.0f, bone, Rand(18, 28) * 0.1f, false, false, false);
    }
}

void SetCollision(Natives::Entity ent, bool on) { Call(0x44C48AC14D3C09EDULL, ent, on, true); }

void UpdateFly(Natives::Ped ped) {
    // L3 (209) + Square (203) toggles flying.
    if ((Pressed(209) && JustPressed(203)) || (Pressed(203) && JustPressed(209))) {
        g_flying = !g_flying;
        if (!g_flying && g_fly_ent) SetCollision(g_fly_ent, true);
        g_fly_ent = 0;
    }
    static bool aiming = false;  // false until the starting direction is captured
    static float aim_pitch = 0.0f, aim_yaw = 0.0f;
    if (!g_flying) { aiming = false; return; }

    const Natives::Entity ent = PED::IS_PED_IN_ANY_VEHICLE(ped, false)
        ? PED::GET_VEHICLE_PED_IS_IN(ped, false) : ped;
    if (ent != g_fly_ent) {
        if (g_fly_ent) SetCollision(g_fly_ent, true);
        g_fly_ent = ent;
    }
    SetCollision(ent, false);

    // We keep the aim ourselves, so the game cannot pull the camera down.
    if (!aiming) {
        const Natives::Vector3 rot =
            Natives::Invoker::Invoke<Natives::PaddedVector3>(0xD84A545408A3099AULL, 2).ToVec3();
        aim_pitch = rot.x;
        aim_yaw = rot.z;
        aiming = true;
    }
    aim_yaw -= Axis(1) * 3.0f;    // right stick
    aim_pitch -= Axis(2) * 2.0f;
    if (aim_pitch > 70.0f) aim_pitch = 70.0f;
    if (aim_pitch < -70.0f) aim_pitch = -70.0f;
    const float pitch = aim_pitch * 0.0174533f;
    const float yaw = aim_yaw * 0.0174533f;
    const float fx = -__builtin_sinf(yaw) * __builtin_cosf(pitch);
    const float fy = __builtin_cosf(yaw) * __builtin_cosf(pitch);
    const float fz = __builtin_sinf(pitch);
    const float speed = Pressed(208) ? 4.0f : 1.0f;  // R2 = faster
    const float move = (Pressed(32) ? speed : 0.0f) - (Pressed(33) ? speed : 0.0f);
    const float side = (Pressed(35) ? speed : 0.0f) - (Pressed(34) ? speed : 0.0f);

    Natives::Vector3 p = ENTITY::GET_ENTITY_COORDS(ent, true);
    p.x += fx * move + __builtin_cosf(yaw) * side;
    p.y += fy * move + __builtin_sinf(yaw) * side;
    p.z += fz * move;
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(ent, p.x, p.y, p.z, true, true, true);
    Call(0x1AB7223AC0702871ULL, ent, 0.0f, 0.0f, 0.0f);          // no velocity
    Call(0xCF39804E8C88080EULL, ent, 0.0f, 0.0f, aim_yaw, 2, true);  // face the aim
    Call(0x64BB72494B9DF6DCULL, 0.0f);             // SET_GAMEPLAY_CAM_RELATIVE_HEADING
    Call(0xD815D4BD1AE9E85AULL, aim_pitch, 1.0f);  // SET_GAMEPLAY_CAM_RELATIVE_PITCH
}

bool g_speedo = false;

// Small speedometer (based on ManoLy Speedometer).
void SpeedoText(const char* text, float x, float y, float scale) {
    HUD::SET_TEXT_FONT(4);
    HUD::SET_TEXT_SCALE(scale, scale);
    HUD::SET_TEXT_COLOUR(255, 255, 255, 255);
    HUD::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    HUD::END_TEXT_COMMAND_DISPLAY_TEXT(x, y);
}

void DrawSpeedometer(Natives::Vehicle veh) {
    const int kmh = static_cast<int>(ENTITY::GET_ENTITY_SPEED(veh) * 3.6f + 0.5f);
    const int heading = static_cast<int>(ENTITY::GET_ENTITY_HEADING(veh) + 0.5f);
    const float alt = Natives::Invoker::Invoke<float>(0x2399A6E4929050EEULL, veh);
    const float vz = Natives::Invoker::Invoke<Natives::PaddedVector3>(0xE5741C6B6539231FULL, veh).ToVec3().z;
    static char speed[24];
    static char info[64];
    std::snprintf(speed, sizeof(speed), "%d KM/H", kmh);
    std::snprintf(info, sizeof(info), "HDG %03d  ALT %d  V/S %d",
                  heading, static_cast<int>(alt), static_cast<int>(vz * 3.6f));

    GRAPHICS::DRAW_RECT(0.915f, 0.905f, 0.12f, 0.062f, 14, 10, 30, 190);
    GRAPHICS::DRAW_RECT(0.915f, 0.872f, 0.12f, 0.004f, 150, 110, 255, 240);
    SpeedoText(speed, 0.861f, 0.875f, 0.42f);
    SpeedoText(info, 0.861f, 0.909f, 0.24f);
}

bool g_speedo_fest = false;

int Rand(int lo, int hi) {
    static uint32_t seed = 0x1234567u;
    seed = seed * 1103515245u + 12345u + static_cast<uint32_t>(MISC::GET_FRAME_COUNT());
    return lo + static_cast<int>((seed >> 16) % static_cast<uint32_t>(hi - lo + 1));
}

// Exhaust pops: short random bursts, mostly when lifting off the gas.
// ---- Custom backfire sounds (WAV files in /data/mksr/Sounds) ----
}  // namespace
extern "C" {
int32_t sceAudioOutInit(void);
int32_t sceAudioOutOpen(int32_t user, int32_t type, int32_t index, uint32_t len, uint32_t freq, uint32_t param);
int32_t sceAudioOutOutput(int32_t handle, const void* ptr);
int scePthreadCreate(void** thread, const void* attr, void* (*entry)(void*), void* arg, const char* name);
int sceKernelUsleep(unsigned int microseconds);
}
namespace {

int Rand(int lo, int hi);

namespace Sound {
constexpr int kCount = 6;            // 0 = burst, 1-3 = pops, 4 = car's own sound
bool g_custom = false;
constexpr int kMaxSamples = 400000;
constexpr int kLongSamples = 1500000;  // about 15 s for the crackle recording
constexpr int kLoopStart = 0;        // frame where the repeating tail begins
int16_t g_long[kLongSamples];  // 2 s, stereo 48 kHz
constexpr int kBlock = 256 * 2;
int16_t g_data[kCount][kMaxSamples];
int g_len[kCount];
// Each voice has its own pitch, volume and slice, so no two pops sound alike.
struct Voice { int index; float pos, end, rate, volume; };
Voice g_queue[8];
volatile unsigned g_head = 0, g_tail = 0;
int g_port = -1;
volatile float g_engine_rate = 1.0f, g_engine_volume = 0.0f;  // slot 5 loops
volatile int g_loop_slot = 0;
volatile bool g_loop_on = false;  // continuous crackle
int g_state = 0;  // 0 = not started, 1 = ready, 2 = failed

void* Thread(void*) {
    static int16_t block[kBlock];
    Voice voices[4] = {};
    int slot = 0;
    float engine_pos = 0.0f;
    int loop_pos = 0;
    float loop_gain = 0.0f;
    for (;;) {
        while (g_tail != g_head) {
            voices[slot] = g_queue[g_tail % 8];
            slot = (slot + 1) % 4;
            g_tail = g_tail + 1;
        }
        const float engine_volume = g_engine_volume;
        const int engine_frames = g_len[5] / 2;
        bool any = engine_volume > 0.0f && engine_frames > 0;
        const int loop_slot = g_loop_slot;
        const int loop_frames = g_len[loop_slot] / 2;
        any = any || (loop_frames > 0 && (g_loop_on || loop_gain > 0.0f));
        for (const Voice& v : voices) any = any || v.pos < v.end;
        if (!any) { sceKernelUsleep(4000); continue; }
        for (int i = 0; i < kBlock; i += 2) {
            float mix = 0.0f;
            for (Voice& v : voices) {
                if (v.pos >= v.end) continue;
                const float left = v.end - v.pos;
                const float fade = left < 2000.0f ? left / 2000.0f : 1.0f;
                mix += g_data[v.index][static_cast<int>(v.pos) * 2] * v.volume * fade;
                v.pos += v.rate;
            }
            if (engine_volume > 0.0f && engine_frames > 0) {
                if (engine_pos >= engine_frames) engine_pos = 0.0f;
                mix += g_data[5][static_cast<int>(engine_pos) * 2] * engine_volume;
                engine_pos += g_engine_rate;
            }
            if (loop_frames > 0) {
                loop_gain += g_loop_on ? 0.002f : -0.0001f;  // fades out in 0.2 s
                if (loop_gain > 0.95f) loop_gain = 0.95f;
                if (loop_gain < 0.0f) loop_gain = 0.0f;
                if (!g_loop_on && loop_gain == 0.0f) loop_pos = 0;  // next time from the start
                if (loop_gain > 0.0f) {
                    const int16_t* src = loop_slot == 0 ? g_long : g_data[loop_slot];
                    if (loop_pos >= loop_frames) {
                        loop_pos = (loop_slot == 0 && loop_frames > kLoopStart) ? kLoopStart : 0;
                    }
                    mix += src[loop_pos * 2] * loop_gain;
                    ++loop_pos;
                }
            }
            if (mix > 32000.0f) mix = 32000.0f;
            if (mix < -32000.0f) mix = -32000.0f;
            block[i] = block[i + 1] = static_cast<int16_t>(mix);
        }
        sceAudioOutOutput(g_port, block);
    }
    return nullptr;
}

bool Start() {
    if (g_state) return g_state == 1;
    g_state = 2;
    static const char* const kFiles[kCount] = { "burst", "pop1", "pop2", "pop3" };
    for (int i = 0; i < 4; ++i) {
        char path[64];
        std::snprintf(path, sizeof(path), "/data/mksr/Sounds/mksr_%s.wav", kFiles[i]);
        std::FILE* f = std::fopen(path, "rb");
        if (!f) { g_state = 0; return false; }  // allow retry after copying
        unsigned char header[44];
        if (std::fread(header, 1, 44, f) == 44) {
            g_len[i] = static_cast<int>(i == 0 ? std::fread(g_long, 2, kLongSamples, f)
                                              : std::fread(g_data[i], 2, kMaxSamples, f));
        }
        std::fclose(f);
        if (g_len[i] <= 0) return false;
    }
    sceAudioOutInit();  // already initialised by the game is fine
    g_port = sceAudioOutOpen(0xFF, 0, 0, 256, 48000, 1);
    void* thread = nullptr;
    if (g_port < 0 || scePthreadCreate(&thread, nullptr, Thread, nullptr, "mksr_snd") != 0) return false;
    g_state = 1;
    return true;
}

// Optional per-car sound: /data/mksr/Sounds/<model>.wav
void LoadForCar(const char* name) {
    g_custom = false;
    if (!name) return;
    char path[96];
    std::snprintf(path, sizeof(path), "/data/mksr/Sounds/%s.wav", name);
    std::FILE* f = std::fopen(path, "rb");
    if (!f) return;
    unsigned char header[44];
    if (std::fread(header, 1, 44, f) == 44) {
        g_len[4] = static_cast<int>(std::fread(g_data[4], 2, kMaxSamples, f));
        g_custom = g_len[4] > 0;
    }
    std::fclose(f);
}
// Own engine recording: <model>_engine.wav, or engine.wav for any car.
bool LoadEngine(const char* name) {
    g_engine_volume = 0.0f;
    g_len[5] = 0;
    if (!Start()) return false;
    char path[96];
    std::snprintf(path, sizeof(path), "/data/mksr/Sounds/%s_engine.wav", name ? name : "car");
    std::FILE* f = std::fopen(path, "rb");
    if (!f) f = std::fopen("/data/mksr/Sounds/engine.wav", "rb");
    if (!f) return false;
    unsigned char header[44];
    if (std::fread(header, 1, 44, f) == 44) {
        g_len[5] = static_cast<int>(std::fread(g_data[5], 2, kMaxSamples, f));
    }
    std::fclose(f);
    return g_len[5] > 0;
}
void Loop(bool on) {
    if (on && !Start()) return;
    g_loop_slot = g_custom ? 4 : 0;
    g_loop_on = on;
}
void Bang(int index) {  // one-shot explosion
    if (!Start()) return;
    g_queue[g_head % 8] = { index, 0.0f, static_cast<float>(g_len[index] / 2), Rand(85, 115) * 0.01f, 1.0f };
    g_head = g_head + 1;
}
void Engine(float rate, float volume) { g_engine_rate = rate; g_engine_volume = volume; }
}  // namespace Sound

const char* ModelName(Natives::Hash model) {
    for (const VehicleCategory& c : kVehicleCategories) {
        for (int i = 0; i < c.count; ++i) {
            if (Natives::Joaat(c.items[i].model) == model) return c.items[i].model;
        }
    }
    return nullptr;
}

bool g_custom_engine = false;


// Pitch follows speed and gear; the game engine is swapped to a quiet electric one.
bool g_limiter = false;  // revs at the top
float g_rev = 0.0f;       // 0 = idle, 1 = limiter

void UpdateEngine(Natives::Vehicle veh) {
    // Revs climb gradually with R2 and drop when released.
    const bool throttle = veh && PAD::IS_CONTROL_PRESSED(0, 71);
    g_rev += throttle ? 0.022f : -0.035f;
    if (g_rev > 1.0f) g_rev = 1.0f;
    if (g_rev < 0.0f) g_rev = 0.0f;
    g_limiter = throttle && g_rev >= 1.0f;
    Sound::g_loop_slot = 0;
    Sound::Loop(g_limiter && (g_flames || g_custom_engine));
    static Natives::Vehicle car = 0;
    static bool loaded = false;
    if (!g_custom_engine || !veh) {
        Sound::g_engine_volume = 0.0f;
        car = 0;
        return;
    }
    if (veh != car) {
        car = veh;
        const Natives::Hash model = static_cast<Natives::Hash>(
            Natives::Invoker::Invoke<int>(0x4B423FAA24E8ABF0ULL, veh));
        loaded = Sound::LoadEngine(ModelName(model));
        if (loaded) Call(0x4294356B761DCABEULL, veh, "voltic");
        else MenuUI::Toast("~r~engine.wav missing in /data/mksr/Sounds");
    }
    if (!loaded) return;
    Sound::Engine(1.0f + g_rev * (1.90f - 1.0f), g_limiter ? 0.0f : 0.75f);
}


void FlamePop(Natives::Vehicle veh) {
    Backfire(veh);
    const Natives::Vector3 p =
        ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(veh, 0.0f, -2.4f, -0.3f);
    Call(0x748651DF4DA0A890ULL, p.x, p.y, p.z, 255, 130, 30, 4.5f, Rand(3, 8) * 1.0f);
}


bool g_flame_on_x = false;

// Gas held: revs rise, then the limiter crackle repeats. Release: fades out.
void UpdatePops(Natives::Vehicle veh) {
    static int held = 0;
    static int next = 0;
    static Natives::Hash car = 0;
    const Natives::Hash model = static_cast<Natives::Hash>(
        Natives::Invoker::Invoke<int>(0x4B423FAA24E8ABF0ULL, veh));
    if (model != car) {  // changed car: look for its own sound
        car = model;
        Sound::LoadForCar(ModelName(model));
    }

    static int bangs = 0, bang_at = 0;
    const bool popping = g_limiter;
    const bool gas = PAD::IS_CONTROL_PRESSED(0, 71);
    const int frame = MISC::GET_FRAME_COUNT();
    if (held && !gas && ENTITY::GET_ENTITY_SPEED(veh) > 5.0f) {  // lifted off
        bangs = Rand(0, 3);
        bang_at = frame + Rand(3, 8);
    }
    held = gas && g_rev > 0.7f ? 1 : 0;
    if (bangs > 0 && frame >= bang_at) {
        FlamePop(veh);
        Sound::Bang(Rand(1, 3));
        --bangs;
        bang_at = frame + Rand(5, 18);
    }
    const int now = MISC::GET_FRAME_COUNT();
    if (g_flame_on_x) {
        static int fire_until = 0, ready_at = 0;
        bool held_x = false;
        if (MenuUI::GetState().current_menu == MenuUI::SubmenuId::Closed) {
            PAD::DISABLE_CONTROL_ACTION(0, 73, true);  // X no longer ducks
            held_x = PAD::IS_DISABLED_CONTROL_PRESSED(0, 201);
            if (popping && now >= ready_at && PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, 201)) {
                fire_until = now + Rand(90, 180);  // at most 3 to 6 seconds
            }
        }
        // Released, too long, or no crackle: stop and cool down before the next one.
        if (fire_until && (!held_x || !popping || now >= fire_until)) {
            fire_until = 0;
            ready_at = now + Rand(60, 120);  // 2 to 4 seconds
        }
        if (!fire_until || now < next) return;
        FlamePop(veh);
        next = now + 3;
        return;
    }
    if (!popping || now < next) return;
    FlamePop(veh);
    next = now + Rand(4, 14);
}

void DialPoint(float deg, float radius, float& x, float& y) {
    const float a = deg * 0.0174533f;
    x = 0.905f + __builtin_sinf(a) * radius * 0.5625f;  // 16:9 screen
    y = 0.845f - __builtin_cosf(a) * radius;
}

void DrawFestSpeedometer(Natives::Vehicle veh) {
    static constexpr float kGear[] = { 0.0f, 40.0f, 75.0f, 115.0f, 160.0f, 215.0f, 400.0f };
    static constexpr const char* kNum[] = { "0","1","2","3","4","5","6","7","8","9" };
    const float kmh = ENTITY::GET_ENTITY_SPEED(veh) * 3.6f;
    int gear = 1;
    while (gear < 6 && kmh >= kGear[gear]) ++gear;
    float revs = 2.0f + 6.0f * (kmh - kGear[gear - 1]) / (kGear[gear] - kGear[gear - 1]);
    if (kmh < 2.0f) revs = 1.0f;
    if (revs > 9.0f) revs = 9.0f;

    constexpr float r = 0.085f;
    constexpr int kSlices = 24;
    for (int i = 0; i < kSlices; ++i) {  // round dark face
        const float dy = -r + (i + 0.5f) * (2.0f * r / kSlices);
        const float w = 2.0f * __builtin_sqrtf(r * r - dy * dy) * 0.5625f;
        GRAPHICS::DRAW_RECT(0.905f, 0.845f + dy, w, 2.0f * r / kSlices, 10, 10, 14, 185);
    }
    float x, y;
    for (int i = 0; i <= 45; ++i) {  // outer arc
        const float v = i * 0.2f;
        const bool lit = v <= revs, red = v >= 7.0f;
        if (!lit && !red) continue;
        DialPoint(-130.0f + v * 28.9f, r * 0.91f, x, y);
        GRAPHICS::DRAW_RECT(x, y, 0.0034f, 0.006f, red ? 225 : 240, red ? 40 : 230,
                            red ? 55 : 40, 255);
    }
    for (int i = 0; i < 10; ++i) {
        DialPoint(-130.0f + i * 28.9f, r * 0.70f, x, y);
        SpeedoText(kNum[i], x - 0.0025f, y - 0.011f, 0.24f);
    }
    static char g[4];
    static char sp[8];
    std::snprintf(g, sizeof(g), "%d", gear);
    std::snprintf(sp, sizeof(sp), "%d", static_cast<int>(kmh + 0.5f));
    const float digits = kmh >= 99.5f ? 3.0f : kmh >= 9.5f ? 2.0f : 1.0f;
    SpeedoText(g, 0.901f, 0.815f, 0.52f);
    SpeedoText(sp, 0.905f - digits * 0.006f, 0.862f, 0.62f);
    SpeedoText("KM/H", 0.896f, 0.903f, 0.20f);
}

// Hazard lights: natural game blink, remembered per vehicle.
struct HazardEntry { Natives::Vehicle veh = 0; bool on = false; };
constexpr int kMaxHazardEntries = 16;
HazardEntry g_hazard_entries[kMaxHazardEntries];

bool GetVehicleHazard(Natives::Vehicle veh) {
    for (const auto& e : g_hazard_entries) if (veh && e.veh == veh) return e.on;
    return false;
}

void ApplyVehicleHazard(Natives::Vehicle veh, bool on) {
    if (!veh || !ENTITY::DOES_ENTITY_EXIST(veh)) return;
    Call(0x78004905636369DFULL, veh, 0, on);
    Call(0x78004905636369DFULL, veh, 1, on);
}

void SetVehicleHazard(Natives::Vehicle veh, bool on) {
    if (!veh) return;
    HazardEntry* slot = nullptr;
    for (auto& e : g_hazard_entries) if (e.veh == veh) slot = &e;
    for (auto& e : g_hazard_entries) if (!slot && !e.veh) slot = &e;
    if (!slot) slot = &g_hazard_entries[0];
    slot->veh = veh;
    slot->on = on;
    ApplyVehicleHazard(veh, on);
}

void UpdateHazard(Natives::Vehicle veh) {
    for (auto& e : g_hazard_entries) {
        if (e.veh && !ENTITY::DOES_ENTITY_EXIST(e.veh)) e = HazardEntry{};
    }
    ApplyVehicleHazard(veh, GetVehicleHazard(veh));
}

bool g_launch = false;    // launch control
bool g_superman = false;  // super punch

bool g_help = true;       // show the instructions box (Settings)
bool g_cam_lock = false;  // R1 keeps the camera from turning with the car

void UpdateCameraLock(Natives::Vehicle) {
    if (!g_cam_lock || !Pressed(206 /* R1 */)) return;
    // The camera ignores how the car turns; the right stick still moves it freely.
    Call(0x29F41DB9F1B4728AULL);  // SET_FOLLOW_CAM_IGNORE_ATTACH_PARENT_MOVEMENT_THIS_UPDATE
}

bool g_lights = false;    // headlights stay on, Right switches low / high

// Tap Right: low / high beam. Hold Right: lights off (tap to bring them back).
void UpdateHeadlights(Natives::Vehicle veh) {
    static Natives::Vehicle last = 0;
    static bool high = false, off = false;
    static int held = 0;
    if (!g_lights) {
        if (last && ENTITY::DOES_ENTITY_EXIST(last)) {  // give the lights back to the game
            Call(0xBA3C1A9AA7FD9616ULL, last, 0);
            Call(0x2F12C305B28C6C59ULL, last, false);
        }
        last = 0;
        high = off = false;
        held = 0;
        return;
    }
    last = veh;
    PAD::DISABLE_CONTROL_ACTION(0, 74, true);  // the game's own headlight button
    if (MenuUI::GetState().current_menu == MenuUI::SubmenuId::Closed) {
        if (PAD::IS_DISABLED_CONTROL_PRESSED(0, 74)) {
            if (held >= 0 && ++held >= 20) { off = true; held = -1; }  // about 0.7 s
        } else {
            if (held > 0) {
                if (off) off = false;
                else high = !high;
            }
            held = 0;
        }
    } else {
        held = 0;
    }
    Call(0xBA3C1A9AA7FD9616ULL, veh, off ? 1 : 2);              // SET_VEHICLE_LIGHTS
    Call(0x2F12C305B28C6C59ULL, veh, !off && high);             // SET_VEHICLE_FULLBEAM
}

// Hold L2 + R2 while stopped, then let go of L2.
void UpdateLaunch(Natives::Vehicle veh) {
    static int armed = 0, boost = 0;
    if (!g_launch) { armed = boost = 0; return; }
    const bool gas = PAD::IS_CONTROL_PRESSED(0, 71), brake = PAD::IS_CONTROL_PRESSED(0, 72);
    if (boost > 0) {
        if (!gas || brake) { boost = 0; return; }
        --boost;
        VEHICLE::SET_VEHICLE_FORWARD_SPEED(veh, 12.0f + (50 - boost) * 0.6f);  // up to about 150 km/h
        if (boost % 5 == 0) FlamePop(veh);
        return;
    }
    if (gas && brake && (armed > 0 || ENTITY::GET_ENTITY_SPEED(veh) < 2.0f)) {
        VEHICLE::SET_VEHICLE_FORWARD_SPEED(veh, 0.0f);
        if (++armed == 45) MenuUI::Toast("~g~Launch ready. Release L2!");
        if (armed % 8 == 0) FlamePop(veh);
        return;
    }
    if (armed >= 45 && gas) boost = 50;
    armed = 0;
}

// Circle on foot throws the people and cars in front of you.
void UpdateSuperman(Natives::Ped ped) {
    if (!g_superman || MenuUI::GetState().current_menu != MenuUI::SubmenuId::Closed) return;
    if (PED::IS_PED_IN_ANY_VEHICLE(ped, false) || !PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, 140)) return;
    const Natives::Vector3 me = ENTITY::GET_ENTITY_COORDS(ped, true);
    const Natives::Vector3 front = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ped, 0.0f, 1.0f, 0.0f);
    const float fx = front.x - me.x, fy = front.y - me.y;
    struct List { int64_t size; int64_t items[16]; };
    for (int cars = 0; cars < 2; ++cars) {
        List list{};
        list.size = 16;
        int n = cars
            ? Natives::Invoker::Invoke<int>(0xD65B4E942A960E26ULL, ped, &list)       // GET_PED_NEARBY_VEHICLES
            : Natives::Invoker::Invoke<int>(0xAA3F0A9E20917995ULL, ped, &list, -1);  // GET_PED_NEARBY_PEDS
        if (n > 16) n = 16;
        for (int i = 0; i < n; ++i) {
            const Natives::Entity e = static_cast<Natives::Entity>(list.items[i]);
            if (!e || e == ped || !ENTITY::DOES_ENTITY_EXIST(e)) continue;
            const Natives::Vector3 p = ENTITY::GET_ENTITY_COORDS(e, true);
            const float dx = p.x - me.x, dy = p.y - me.y, reach = cars ? 7.0f : 4.0f;
            if (dx * dx + dy * dy > reach * reach || dx * fx + dy * fy < 0.0f) continue;
            if (!cars) Call(0xB1C2DC5C115FA50DULL, e, 3000, 3000, 0, false, false, false);  // ragdoll
            const float power = cars ? 40.0f : 60.0f;
            ENTITY::APPLY_FORCE_TO_ENTITY(e, 1, fx * power, fy * power, power * 0.4f, 0.0f, 0.0f, 0.0f,
                                          0, false, true, true, false, true);
        }
    }
}

void ApplyScripts(Natives::Ped ped) {
    UpdateSuperman(ped);
    UpdateFly(ped);
    if (!PED::IS_PED_IN_ANY_VEHICLE(ped, false)) Sound::g_loop_on = false;
    UpdateEngine(PED::IS_PED_IN_ANY_VEHICLE(ped, false) ? PED::GET_VEHICLE_PED_IS_IN(ped, false) : 0);
    if (!PED::IS_PED_IN_ANY_VEHICLE(ped, false)) return;
    const Natives::Vehicle veh = PED::GET_VEHICLE_PED_IS_IN(ped, false);
    UpdateHazard(veh);
    UpdateLaunch(veh);
    UpdateCameraLock(veh);
    UpdateHeadlights(veh);
    if (g_speedo) DrawSpeedometer(veh);
    if (g_speedo_fest) DrawFestSpeedometer(veh);
    // Shift drift: hold L1 to slide, keep R2 to carry the drift.
    // With Shift Drift on, L1 only drifts: no weapon, no shooting, no aim camera.
    if (g_drift) {
        static constexpr int kAim[] = { 25, 68, 91 };
        for (int c : kAim) PAD::DISABLE_CONTROL_ACTION(0, c, true);
        if (Pressed(205)) {
            static constexpr int kFire[] = { 24, 69, 70, 92, 114, 331 };
            for (int c : kFire) PAD::DISABLE_CONTROL_ACTION(0, c, true);
        }
    }
    const bool drifting = g_drift && Pressed(205);
    Call(0xF8EC8E90E8D24CA7ULL, veh, drifting);  // SET_VEHICLE_REDUCE_GRIP
    if (drifting && PAD::IS_CONTROL_PRESSED(0, 71)) {
        const float v = ENTITY::GET_ENTITY_SPEED(veh);
        if (v > 5.0f && v < 40.0f) {  // gentle push so speed does not die
            ENTITY::APPLY_FORCE_TO_ENTITY(veh, 1, 0.0f, 0.22f, 0.0f, 0.0f, 0.0f, 0.0f,
                                          0, true, true, true, false, true);
        }
    }
    if (g_flames) UpdatePops(veh);
    if (g_car_jump && !g_flying && JustPressed(210)) {  // R3
        ENTITY::APPLY_FORCE_TO_ENTITY(veh, 1, 0.0f, 0.0f, 9.0f, 0.0f, 0.0f, 0.0f,
                                      0, false, true, true, false, true);
    }
}

bool g_theft = false, g_slim_jim = false, g_cloner = false;
void SaveSettings();

// ---- Car theft (mksr): locked cars, lock pick, smash, hotwire ----
Natives::Vehicle g_free_cars[24], g_wire_car = 0;
int g_free_next = 0, g_pick = 0;

bool IsFree(Natives::Vehicle v) {
    for (Natives::Vehicle f : g_free_cars) if (f == v) return true;
    return v == g_last_spawned_veh;
}
void MarkFree(Natives::Vehicle v) { g_free_cars[g_free_next++ % 24] = v; }

void TheftHud(const char* text, float progress) {
    GRAPHICS::DRAW_RECT(0.5f, 0.86f, 0.30f, 0.06f, 14, 10, 30, 200);
    SpeedoText(text, 0.365f, 0.838f, 0.36f);
    GRAPHICS::DRAW_RECT(0.365f + progress * 0.135f, 0.884f, progress * 0.27f, 0.006f, 150, 110, 255, 255);
}

void RaiseAlarm(Natives::Vehicle veh) {
    Call(0xD45558BDBDE86734ULL, veh, true);
    Call(0x495F6DB2481DBAEEULL, veh);
    PLAYER::SET_PLAYER_WANTED_LEVEL(PLAYER::PLAYER_ID(), 1, false);
    PLAYER::SET_PLAYER_WANTED_LEVEL_NOW(PLAYER::PLAYER_ID(), false);
}

// Security tier by model: 0 = old, 1 = modern, 2 = high-end with tracker.
int Tier(Natives::Vehicle v) {
    return static_cast<unsigned>(Natives::Invoker::Invoke<int>(0x4B423FAA24E8ABF0ULL, v)) % 3;
}
constexpr int kValue[] = { 4000, 12000, 35000 };
Natives::Vehicle g_stolen = 0;
int g_tracker = 0;

// Prices and timings follow CarTheftVI by Casarm (used with permission).

// Takes money from the character being played; false if he cannot afford it.
bool Pay(int amount) {
    static constexpr const char* kStat[] = { "SP0_TOTAL_CASH", "SP1_TOTAL_CASH", "SP2_TOTAL_CASH" };
    static constexpr const char* kChar[] = { "player_zero", "player_one", "player_two" };
    const Natives::Hash model = static_cast<Natives::Hash>(Natives::Invoker::Invoke<int>(
        0x4B423FAA24E8ABF0ULL, PLAYER::PLAYER_PED_ID()));
    for (int i = 0; i < 3; ++i) {
        if (Natives::Joaat(kChar[i]) != model) continue;
        int cash = 0;
        const Natives::Hash stat = Natives::Joaat(kStat[i]);
        if (STATS::STAT_GET_INT(stat, &cash, -1) && cash >= amount) {
            STATS::STAT_SET_INT(stat, cash - amount, true);
            return true;
        }
    }
    MenuUI::Toast("~r~Not enough money.");
    return false;
}

// Fences are the Los Santos Customs shops: sell, respray, buy tools.
void UpdateFence(Natives::Ped ped, Natives::Vehicle veh) {
    static constexpr float kFence[][2] = { {-337.0f,-136.0f}, {731.0f,-1088.0f},
        {-1155.0f,-2007.0f}, {1175.0f,2640.0f}, {110.0f,6626.0f} };
    const bool stolen = veh == g_stolen;
    if (stolen && g_tracker > 0 && --g_tracker == 0) {
        MenuUI::Toast("~r~A tracker alerted the police. Respray it!");
        PLAYER::SET_PLAYER_WANTED_LEVEL(PLAYER::PLAYER_ID(), 2, false);
        PLAYER::SET_PLAYER_WANTED_LEVEL_NOW(PLAYER::PLAYER_ID(), false);
    }
    const Natives::Vector3 p = ENTITY::GET_ENTITY_COORDS(ped, true);
    for (const auto& f : kFence) {
        const float dx = p.x - f[0], dy = p.y - f[1];
        if (dx * dx + dy * dy > 100.0f || ENTITY::GET_ENTITY_SPEED(veh) > 1.0f) continue;
        PAD::DISABLE_CONTROL_ACTION(0, 22, true);
        TheftHud("Square: sell | Circle: respray $250 | R1: buy tool", 0.0f);
        if (JustPressed(206)) {
            if (!g_slim_jim) { if (Pay(750)) { g_slim_jim = true; SaveSettings(); MenuUI::Toast("~g~Slim Jim bought."); } }
            else if (!g_cloner) { if (Pay(5000)) { g_cloner = true; SaveSettings(); MenuUI::Toast("~g~Key Cloner bought."); } }
            else MenuUI::Toast("You have every tool.");
        } else if (JustPressed(203)) {
            if (!stolen) { MenuUI::Toast("The fence only buys cars you've stolen."); return; }
            if (Natives::Invoker::Invoke<int>(0xE7B45027762DEFE7ULL, PLAYER::PLAYER_ID()) > 0) {
                MenuUI::Toast("~y~Lose the cops first.");
                return;
            }
            AddStoryModeCash(kValue[Tier(veh)]);
            g_stolen = 0;
            g_tracker = 0;
            Natives::Vehicle gone = veh;
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(gone, true, true);
            VEHICLE::DELETE_VEHICLE(&gone);
        } else if (JustPressed(202) && Pay(250)) {
            VEHICLE::SET_VEHICLE_CUSTOM_PRIMARY_COLOUR(veh, Rand(0, 255), Rand(0, 255), Rand(0, 255));
            VEHICLE::SET_VEHICLE_FIXED(veh);
            PLAYER::CLEAR_PLAYER_WANTED_LEVEL(PLAYER::PLAYER_ID());
            g_tracker = 0;
            MenuUI::Toast("~g~Fresh paint. Tracker's gone.");
        }
        return;
    }
}

// Hotwire rings: each stick fills its own ring by rotating.
float g_ring[2], g_angle[2];

// The CarTheftVI pictures (used with Casarm's permission), drawn with the game's smooth
// circle sprite and game text so they stay sharp at any size.
void DrawDisc(float cx, float cy, float r, int red, int green, int blue, int alpha) {
    static const char* kDict = "mpinventory";
    Call(0xD0D00ED689D6CA81ULL, kDict, false);  // REQUEST_STREAMED_TEXTURE_DICT
    if (!Natives::Invoker::Invoke<bool>(0x38D063D8CF6D1967ULL, kDict)) return;
    Call(0xFFA2B456A81EA1EBULL, kDict, "in_world_circle", cx, cy, 2.0f * r * 0.5625f, 2.0f * r,
         0.0f, red, green, blue, alpha, false, 0);  // DRAW_SPRITE
}

void CentredLetter(const char* text, float x, float y, float scale) {
    HUD::SET_TEXT_FONT(0);
    HUD::SET_TEXT_SCALE(scale, scale);
    HUD::SET_TEXT_COLOUR(30, 29, 34, 255);
    Call(0xEAF65721ACB2FDFBULL, true);  // SET_TEXT_CENTRE
    HUD::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    HUD::END_TEXT_COMMAND_DISPLAY_TEXT(x, y);
}

void DrawBadge(float x, float y, float r, const char* letter) {  // badge_L / badge_R
    DrawDisc(x, y, r, 30, 29, 34, 255);
    DrawDisc(x, y, r * 0.84f, 250, 228, 240, 255);
    CentredLetter(letter, x, y - r * 0.62f, r * 13.0f);
}

void DrawAlarmIcon(float x, float y, float r) {
    DrawDisc(x, y, r, 62, 55, 60, 255);
    DrawDisc(x, y, r * 0.63f, 227, 58, 66, 255);
    GRAPHICS::DRAW_RECT(x, y - r * 0.10f, r * 0.08f, r * 0.42f, 255, 255, 255, 255);
    DrawDisc(x, y + r * 0.30f, r * 0.08f, 255, 255, 255, 255);
}

void DrawKeyIcon(float x, float y, float r) {
    DrawDisc(x, y, r, 62, 55, 60, 255);
    DrawDisc(x - r * 0.22f, y, r * 0.26f, 227, 58, 66, 255);
    DrawDisc(x - r * 0.22f, y, r * 0.11f, 62, 55, 60, 255);
    GRAPHICS::DRAW_RECT(x + r * 0.13f, y, r * 0.34f, r * 0.14f, 227, 58, 66, 255);
    GRAPHICS::DRAW_RECT(x + r * 0.16f, y + r * 0.15f, r * 0.05f, r * 0.18f, 227, 58, 66, 255);
    GRAPHICS::DRAW_RECT(x + r * 0.26f, y + r * 0.15f, r * 0.05f, r * 0.18f, 227, 58, 66, 255);
}

void DrawSquareIcon(float x, float y, float r) {  // glyph_square
    DrawDisc(x, y, r, 72, 71, 77, 255);
    DrawDisc(x, y, r * 0.84f, 232, 231, 235, 255);
    GRAPHICS::DRAW_RECT(x, y, r * 0.62f * 0.5625f, r * 0.62f, 30, 29, 34, 255);
    GRAPHICS::DRAW_RECT(x, y, r * 0.42f * 0.5625f, r * 0.42f, 232, 231, 235, 255);
}

// White ring that fills up; the L/R badge travels around it with the stick.
void DrawRing(float cx, float progress, float sx, float sy, const char* label) {
    constexpr int kDots = 72;
    constexpr float cy = 0.5f, r = 0.095f;
    const bool full = progress >= 1.0f;
    for (int i = 0; i < kDots; ++i) {
        const float a = i * 6.2831853f / kDots;
        const bool lit = i < progress * kDots;
        GRAPHICS::DRAW_RECT(cx + __builtin_sinf(a) * r * 0.5625f, cy - __builtin_cosf(a) * r,
                            0.006f, 0.0105f, full && lit ? 110 : 255, 255, full && lit ? 150 : 255,
                            lit ? 255 : 70);
    }
    float a = MISC::GET_FRAME_COUNT() * 0.09f;  // idle: orbit slowly to show the motion
    if (sx * sx + sy * sy > 0.25f) a = __builtin_atan2f(sx, -sy);
    DrawBadge(cx + __builtin_sinf(a) * r * 0.5625f, cy - __builtin_cosf(a) * r, 0.032f, label);
}

bool UpdateHotwire() {
    static constexpr int kAxis[2][2] = { { 30, 31 }, { 1, 2 } };  // left, right stick
    PAD::DISABLE_CONTROL_ACTION(0, 1, true);  // camera stays still
    PAD::DISABLE_CONTROL_ACTION(0, 2, true);
    for (int k = 0; k < 2; ++k) {
        const float x = Axis(kAxis[k][0]), y = Axis(kAxis[k][1]);
        if (x * x + y * y < 0.5f) continue;
        const float angle = __builtin_atan2f(y, x);
        float d = __builtin_fabsf(angle - g_angle[k]);
        if (d > 3.14159f) d = 6.2831853f - d;
        g_angle[k] = angle;
        if (d < 1.6f) g_ring[k] += d / 15.7f;  // two and a half turns
        if (g_ring[k] > 1.0f) g_ring[k] = 1.0f;
    }
    DrawRing(0.42f, g_ring[0], Axis(30), Axis(31), "L");
    DrawRing(0.58f, g_ring[1], Axis(1), Axis(2), "R");
    TheftHud("Hotwire: rotate both sticks", (g_ring[0] + g_ring[1]) * 0.5f);
    return g_ring[0] >= 1.0f && g_ring[1] >= 1.0f;
}

void UpdateTheft(Natives::Ped ped) {
    if (!g_theft) return;
    if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) {  // hotwire a stolen car
        const Natives::Vehicle veh = PED::GET_VEHICLE_PED_IS_IN(ped, false);
        UpdateFence(ped, veh);
        if (veh != g_wire_car) return;
        VEHICLE::SET_VEHICLE_ENGINE_ON(veh, false, true, true);
        if (Tier(veh) > 0 && !g_cloner) {
            TheftHud("Needs a cloned key", 0.0f);
        } else if (UpdateHotwire()) {
            g_wire_car = 0;
            VEHICLE::SET_VEHICLE_ENGINE_ON(veh, true, false, false);
        }
        return;
    }
    const Natives::Vector3 p = ENTITY::GET_ENTITY_COORDS(ped, true);
    const Natives::Vehicle veh = Natives::Invoker::Invoke<Natives::Vehicle>(
        0xF0CA45A211FFDCD9ULL, p.x, p.y, p.z, 3.5f, 0, 70);
    if (!veh || IsFree(veh) ||
        !Natives::Invoker::Invoke<bool>(0xC39AE5D390581AD5ULL, veh, -1, false)) {
        g_pick = 0;
        return;
    }
    Call(0x0B74F181ADFC39BFULL, veh, 2);
    PAD::DISABLE_CONTROL_ACTION(0, 22, true);   // no jump on Square
    PAD::DISABLE_CONTROL_ACTION(0, 140, true);  // no punch on Circle
    static Natives::Vehicle rolled = 0;
    if (veh != rolled) {
        rolled = veh;
        if (Rand(1, 100) <= (Tier(veh) == 0 ? 6 : 0)) {
            Call(0x0B74F181ADFC39BFULL, veh, 1);
            MarkFree(veh);
            g_stolen = veh;
            g_wire_car = veh;
            MenuUI::Toast("~g~It's unlocked.");
            return;
        }
    }
    // Waink-style scan: type, tool, tracker and resale value.
    static constexpr const char* kInfo[] = {
        "OLD $4000 | Square: Slim Jim | Circle: smash",
        "MODERN $12000 | Square: Key Cloner | Circle: smash",
        "HIGH END $35000 TRACKER | Square: Cloner | Circle: smash" };
    static Natives::Vehicle target = 0;
    static int left = 0;  // frames left to finish the tool
    const int tier = Tier(veh);
    if (veh != target) { target = veh; left = 0; g_pick = 0; g_ring[0] = 0.0f; }
    // Circle: turn to the car, swing at the window, then the glass breaks.
    static int swing = 0;
    static bool swung = false;
    static Natives::Vehicle swing_car = 0;
    if (swing && swing_car != veh) swing = 0;
    if (swing == 0 && JustPressed(202)) {
        swing = 45;
        swung = false;
        swing_car = veh;
        const Natives::Vector3 c = ENTITY::GET_ENTITY_COORDS(veh, true);
        const float heading = __builtin_atan2f(-(c.x - p.x), c.y - p.y) * 57.2958f;
        Call(0x5C96CEA06531AB03ULL, ped, heading);  // SET_ENTITY_HEADING
    }
    bool smash = false;
    if (swing) {
        const char* dict = "veh@break_in@0h@p_m_one@";
        Call(0x80813AC549A1E8AEULL, dict);  // REQUEST_ANIM_DICT
        if (!swung && Natives::Invoker::Invoke<bool>(0xE100DD4F82A51BDEULL, dict)) {
            Call(0x10425721983AE158ULL, ped, dict, "low_force_entry_ds", 8.0f, -8.0f, 1300, 0, 0.0f,
                 false, false, false);  // TASK_PLAY_ANIM
            swung = true;
        }
        if (--swing > 12) return;  // wait for the hit
        swing = 0;
        smash = true;
    }
    bool done = false;
    if (!smash) {
        const bool have = tier == 0 ? g_slim_jim : g_cloner;
        if (left == 0) {
            TheftHud(kInfo[tier], 0.0f);
            if (tier == 2) DrawAlarmIcon(0.5f, 0.77f, 0.04f);
            else if (tier == 1) DrawKeyIcon(0.5f, 0.77f, 0.04f);
            else DrawSquareIcon(0.5f, 0.77f, 0.035f);
            if (!JustPressed(203)) return;
            if (!have) { MenuUI::Toast("Buy this tool at a Los Santos Customs fence."); return; }
            left = tier == 0 ? 300 : 360;  // 10 s slim jim, 12 s cloner
            g_pick = 0;
            g_ring[0] = 0.0f;
        }
        if (--left == 0) { MenuUI::Toast("~r~Too slow."); return; }
        if (tier == 0) {  // Slim Jim: two and a half turns of the left stick
            const float x = Axis(30), y = Axis(31);
            if (x * x + y * y > 0.5f) {
                const float angle = __builtin_atan2f(y, x);
                float d = __builtin_fabsf(angle - g_angle[0]);
                if (d > 3.14159f) d = 6.2831853f - d;
                g_angle[0] = angle;
                if (d < 1.6f) g_ring[0] += d / 18.85f;  // three turns
            }
            DrawRing(0.5f, g_ring[0], x, y, "L");
            TheftHud("Slim Jim: rotate left stick", g_ring[0]);
            done = g_ring[0] >= 1.0f;
        } else {  // Key Cloner: keep Square held
            g_pick = Pressed(203) ? g_pick + 1 : 0;
            TheftHud("Cloning key: hold Square", g_pick / 240.0f);
            DrawKeyIcon(0.5f, 0.5f, 0.07f);
            done = g_pick >= 240;
        }
        if (!done) return;
    }
    if (smash) {
        Call(0x62DFD44586348C12ULL, veh, 0);
        RaiseAlarm(veh);
    } else if (Rand(1, 100) <= 55) {
        RaiseAlarm(veh);  // someone saw you
    }
    Call(0x0B74F181ADFC39BFULL, veh, 1);
    MarkFree(veh);
    g_stolen = veh;
    g_tracker = tier == 2 ? 750 : 0;  // 25 seconds
    g_wire_car = (tier == 0 || smash) ? veh : 0;
    if (smash && tier > 0) MenuUI::Toast("This car won't start without a cloned key.");
    left = g_pick = 0;
    g_ring[0] = g_ring[1] = 0.0f;
}

void RenderScriptsMenu() {
    MenuUI::BeginFrame("mksr", "SCRIPTS");
    MenuUI::Toggle("Car Theft", g_theft, "Parked cars are locked. Break in and hotwire.");
    MenuUI::Toggle("Shift Drift", g_drift, "Hold L1 while driving to drift.");
    if (MenuUI::Toggle("Exhaust & Pops", g_flames, "Flames with pop sounds.") && g_flames && !Sound::Start()) {
        MenuUI::Toast("~r~Sound files missing in /data/mksr/Sounds");
    }
    MenuUI::Toggle("Flames on X", g_flame_on_x, "While popping, hold X for fire.");
    if (MenuUI::Toggle("Speedometer", g_speedo, "Small speed HUD while driving.") && g_speedo) g_speedo_fest = false;
    if (MenuUI::Toggle("MotorFest Speedo", g_speedo_fest, "Racing style HUD.") && g_speedo_fest) g_speedo = false;
    MenuUI::Toggle("Car Jump", g_car_jump, "Press R3 to jump.");
    MenuUI::Toggle("Launch Control", g_launch, "Stopped: hold L2+R2, then release L2.");
    MenuUI::Toggle("Camera Lock (R1)", g_cam_lock, "Hold R1: the camera stops chasing the car.");
    MenuUI::Toggle("Headlight Control", g_lights, "Right: low/high beam. Hold Right: off.");
    MenuUI::Toggle("Superman", g_superman, "On foot, press Circle to throw things.");
    MenuUI::EndFrame(nullptr);
}

void RenderVehiclesMenu() {
    MenuUI::BeginFrame("mksr", "VEHICLES");
    const Natives::Ped ped = PLAYER::PLAYER_PED_ID();

    MenuUI::SubmenuLink("Vehicle Spawner", MenuUI::SubmenuId::VehicleSpawner, "Browse and spawn vehicles by class.");
    MenuUI::Toggle("My Engine Sound", g_custom_engine, "Plays your engine.wav file.");
    MenuUI::SubmenuLink("Engine Sound", MenuUI::SubmenuId::Engine, "Change how the car sounds.");
    MenuUI::SubmenuLink("Tuning & Paint", MenuUI::SubmenuId::Tuning, "Parts, color and plate.");
    TintOption();
    {
        const Natives::Vehicle cur = PED::IS_PED_IN_ANY_VEHICLE(ped, false)
            ? PED::GET_VEHICLE_PED_IS_IN(ped, false) : 0;
        bool haz = GetVehicleHazard(cur);
        if (MenuUI::Toggle("Hazard Lights", haz, "Warning flashers.")) {
            if (cur) SetVehicleHazard(cur, haz);
            else MenuUI::Toast("~y~Get in a vehicle first.");
        }
    }
    MenuUI::Toggle("Vehicle God Mode", g_settings.veh_god_mode);
    if (MenuUI::Option("Repair & Wash Vehicle")) {
        if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) {
            const Natives::Vehicle v = PED::GET_VEHICLE_PED_IS_IN(ped, false);
            VEHICLE::SET_VEHICLE_FIXED(v);
            VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, 0.0f);
        }
    }
    if (MenuUI::Option("Max Upgrade Current Vehicle")) {
        if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) {
            MaxUpgradeVehicle(PED::GET_VEHICLE_PED_IS_IN(ped, false));
            MenuUI::Toast("~g~Vehicle maxed.");
        }
    }
    MenuUI::Toggle("Speed Boost (L3)", g_settings.horn_boost, "Press L3 while driving for instant speed.");
    {
        const Natives::Vehicle car = PED::IS_PED_IN_ANY_VEHICLE(ped, false)
            ? PED::GET_VEHICLE_PED_IS_IN(ped, false) : PED::GET_VEHICLE_PED_IS_IN(ped, true);
        struct Part { const char* label; int first, last; };
        static constexpr Part kParts[] = { { "Open / Close Doors", 0, 3 }, { "Open / Close Hood", 4, 4 }, { "Open / Close Trunk", 5, 5 } };
        for (const Part& part : kParts) {
            if (!MenuUI::Option(part.label, "Your current or last car.")) continue;
            if (!ENTITY::DOES_ENTITY_EXIST(car)) { MenuUI::Toast("~y~No vehicle."); continue; }
            const bool open = Natives::Invoker::Invoke<float>(0x7BFB76C576628F3DULL, car, part.first) > 0.05f;
            for (int d = part.first; d <= part.last; ++d) {
                if (open) Call(0x6515021478088FBCULL, car, d, false);          // SET_VEHICLE_DOOR_SHUT
                else Call(0xBFE60A5CC0C835D8ULL, car, d, false, false);        // SET_VEHICLE_DOOR_OPEN
            }
        }
    }
    {
        const bool front = MenuUI::Option("Remove Front Bumper", "Needs the mksr carcols files.");
        const bool rear = MenuUI::Option("Remove Rear Bumper", "Needs the mksr carcols files.");
        const bool both = MenuUI::Option("Remove Bumpers", "Needs the mksr carcols files.");
        const bool restore = MenuUI::Option("Stock Bumpers", "Puts the original bumpers back.");
        if (front || rear || both || restore) {
            if (!PED::IS_PED_IN_ANY_VEHICLE(ped, false)) {
                MenuUI::Toast("~y~Get in a car first.");
            } else {
                const Natives::Vehicle car = PED::GET_VEHICLE_PED_IS_IN(ped, false);
                VEHICLE::SET_VEHICLE_MOD_KIT(car, 0);
                bool done = false;
                for (int type = 1; type <= 2; ++type) {  // 1 front, 2 rear
                    if (restore) {
                        Call(0xC87E4FAD00AEDD4BULL, car, type);  // REMOVE_VEHICLE_MOD
                        done = true;
                        continue;
                    }
                    if ((type == 1 && !front && !both) || (type == 2 && !rear && !both)) continue;
                    // The no-bumper part is added last to each list.
                    const int count = VEHICLE::GET_NUM_VEHICLE_MODS(car, type);
                    if (count > 0) { VEHICLE::SET_VEHICLE_MOD(car, type, count - 1, false); done = true; }
                }
                MenuUI::Toast(done ? "~g~Done." : "~y~No bumper parts for this car.");
            }
        }
    }
    MenuUI::Toggle("Cruise Control", g_cruise, "X locks your speed, X again releases it.");
    if (MenuUI::Option("Delete Vehicle", "Current vehicle, or the last one you used.")) {
        Natives::Vehicle v = PED::GET_VEHICLE_PED_IS_IN(ped, !PED::IS_PED_IN_ANY_VEHICLE(ped, false));
        if (ENTITY::DOES_ENTITY_EXIST(v)) {
            ENTITY::SET_ENTITY_AS_MISSION_ENTITY(v, true, true);
            VEHICLE::DELETE_VEHICLE(&v);
            MenuUI::Toast("~g~Vehicle deleted.");
        } else {
            MenuUI::Toast("~y~No vehicle to delete.");
        }
    }
    MenuUI::Toggle("Rainbow Paint", g_settings.rainbow_paint);
    MenuUI::Toggle("Seatbelt", g_settings.seatbelt, "Prevents flying through windshield.");
    MenuUI::Toggle("No Vehicle Gravity", g_settings.no_veh_gravity);
    MenuUI::EndFrame(nullptr);
}

void RenderVehicleSpawner() {
    MenuUI::BeginFrame("mksr", "VEHICLE SPAWNER");
    if (MenuUI::Option("Spawn by Name", "Type the car name, for example: adder")) OpenSpawnKeyboard();
    MenuUI::Toggle("Spawn Inside Vehicle", g_settings.spawn_inside);
    MenuUI::Toggle("Spawn Max Upgraded", g_settings.spawn_maxed);
    MenuUI::Toggle("Delete Previous Spawned", g_settings.delete_prev_veh);

    const int cat_count = static_cast<int>(sizeof(kVehicleCategories) / sizeof(kVehicleCategories[0]));
    for (int i = 0; i < cat_count; ++i) {
        if (MenuUI::SubmenuLink(kVehicleCategories[i].name, MenuUI::SubmenuId::VehicleSpawnList)) {
            if (MenuUI::GetState().vehicle_cat != i) MenuUI::GetState().option_index = 0;
            MenuUI::GetState().vehicle_cat = i;
        }
    }
    MenuUI::EndFrame(nullptr);
}

// Favorites are saved on the console so they survive restarts.
constexpr const char* kFavPath = "/data/GoldHEN/mksr_favorites.txt";
constexpr int kMaxFav = 700;
constexpr int kFavLen = 32;
char g_fav[kMaxFav][kFavLen];
int  g_fav_count = 0;
bool g_fav_loaded = false;

int FindFavorite(const char* model) {
    for (int i = 0; i < g_fav_count; ++i) {
        if (std::strcmp(g_fav[i], model) == 0) return i;
    }
    return -1;
}

void LoadFavorites() {
    if (g_fav_loaded) return;
    g_fav_loaded = true;
    std::FILE* f = std::fopen(kFavPath, "r");
    if (!f) return;
    char line[kFavLen];
    while (g_fav_count < kMaxFav && std::fgets(line, sizeof(line), f)) {
        line[std::strcspn(line, "\r\n")] = '\0';
        if (line[0] && FindFavorite(line) < 0) {
            std::strcpy(g_fav[g_fav_count++], line);
        }
    }
    std::fclose(f);
}

bool SaveFavorites() {
    std::FILE* f = std::fopen(kFavPath, "w");
    if (!f) return false;
    for (int i = 0; i < g_fav_count; ++i) {
        std::fputs(g_fav[i], f);
        std::fputs("\n", f);
    }
    return std::fclose(f) == 0;
}

void AddFavorite(const char* model) {
    LoadFavorites();
    if (FindFavorite(model) >= 0) {
        MenuUI::Toast("Already in Favorite.");
        return;
    }
    if (g_fav_count >= kMaxFav) {
        MenuUI::Toast("~r~Favorite is full.");
        return;
    }
    std::snprintf(g_fav[g_fav_count++], kFavLen, "%s", model);
    MenuUI::Toast(SaveFavorites() ? "~g~Added to Favorite." : "~r~Added, but could not save.");
}

void RemoveFavorite(int index) {
    for (int i = index; i + 1 < g_fav_count; ++i) {
        std::strcpy(g_fav[i], g_fav[i + 1]);
    }
    --g_fav_count;
    MenuUI::Toast(SaveFavorites() ? "Removed from Favorite." : "~r~Could not save.");
}

bool RowSelected() {
    return MenuUI::GetState().option_count - 1 == MenuUI::GetState().option_index;
}

bool DoublePress(const char* key) {
    static const char* last = nullptr;
    static int last_frame = 0;
    const int now = MISC::GET_FRAME_COUNT();
    const bool twice = last == key && now - last_frame < 30;
    last = twice ? nullptr : key;
    last_frame = now;
    return twice;
}

void RenderFavorites() {
    LoadFavorites();
    MenuUI::BeginFrame("mksr", "FAVORITE");
    TintOption();
    for (int i = 0; i < g_fav_count; ++i) {
        char label[kFavLen];
        std::snprintf(label, sizeof(label), "%s", g_fav[i]);
        if (label[0] >= 'a' && label[0] <= 'z') label[0] -= 32;
        if (MenuUI::Option(label, "X: Spawn | Left x2: Remove")) {
            QueueVehicleSpawn(g_fav[i]);
        }
        if (RowSelected() && MenuUI::GetState().just_pressed_left && DoublePress(g_fav[i])) {
            RemoveFavorite(i);
            break;
        }
    }
    if (g_fav_count == 0) {
        MenuUI::Option("Empty", "In any vehicle list press Right twice to add.");
    }
    MenuUI::EndFrame(nullptr);
}

void RenderVehicleSpawnList() {
    const int cat_count = static_cast<int>(sizeof(kVehicleCategories) / sizeof(kVehicleCategories[0]));
    int cat = MenuUI::GetState().vehicle_cat;
    if (cat < 0 || cat >= cat_count) cat = 0;

    MenuUI::BeginFrame("mksr", kVehicleCategories[cat].name);
    for (int i = 0; i < kVehicleCategories[cat].count; ++i) {
        const auto& entry = kVehicleCategories[cat].items[i];
        if (MenuUI::Option(entry.display, "X: Spawn | Right x2: Favorite")) {
            QueueVehicleSpawn(entry.model);
        }
        if (RowSelected() && MenuUI::GetState().just_pressed_right && DoublePress(entry.model)) {
            AddFavorite(entry.model);
        }
    }
    MenuUI::EndFrame(nullptr);
}

void RenderTeleportMenu() {
    MenuUI::BeginFrame("mksr", "TELEPORT");
    if (MenuUI::Option("Teleport to Waypoint", "Warps to your active map marker.")) {
        TeleportToWaypoint();
    }
    if (MenuUI::Option("Step Forward (+5m)")) {
        const Natives::Ped ped = PLAYER::PLAYER_PED_ID();
        Natives::Entity target = PED::IS_PED_IN_ANY_VEHICLE(ped, false) ? PED::GET_VEHICLE_PED_IS_IN(ped, false) : ped;
        const Natives::Vector3 pos = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(target, 0.0f, 5.0f, 0.0f);
        TeleportEntity(target, pos.x, pos.y, pos.z);
    }

    for (const auto& spot : kTeleportSpots) {
        if (MenuUI::Option(spot.name)) {
            const Natives::Ped ped = PLAYER::PLAYER_PED_ID();
            Natives::Entity target = PED::IS_PED_IN_ANY_VEHICLE(ped, false) ? PED::GET_VEHICLE_PED_IS_IN(ped, false) : ped;
            TeleportEntity(target, spot.x, spot.y, spot.z);
        }
    }
    MenuUI::EndFrame(nullptr);
}

void RenderWeatherMenu() {
    MenuUI::BeginFrame("mksr", "WEATHER");
    static constexpr const char* kAll[] = { "EXTRASUNNY", "CLEAR", "CLOUDS", "SMOG", "FOGGY",
        "OVERCAST", "RAIN", "THUNDER", "CLEARING", "NEUTRAL", "SNOW", "BLIZZARD",
        "SNOWLIGHT", "XMAS", "HALLOWEEN" };
    for (const char* w : kAll) {
        if (MenuUI::Option(w, "Press X to apply.")) MISC::SET_WEATHER_TYPE_NOW_PERSIST(w);
    }
    MenuUI::EndFrame(nullptr);
}

void RenderWorldMenu() {
    MenuUI::BeginFrame("mksr", "WORLD & TIME");

    if (MenuUI::Option("Clean World", "Removes cars, people, cops and objects around you.")) {
        const Natives::Vector3 p = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), true);
        constexpr float r = 500.0f;
        Call(0x60040CDD28AA1BC3ULL, p.x, p.y, p.z, r, false, false, false, false, false, false, 0); // vehicles
        Call(0x55F7AC4B2B875901ULL, p.x, p.y, p.z, r, 1);  // peds
        Call(0x8B0110C1F1D9D177ULL, p.x, p.y, p.z, r, 0);  // cops
        Call(0xBAAB54D57B40765EULL, p.x, p.y, p.z, r, 0);  // objects
        Call(0xEC73DFE5CE55E19CULL, p.x, p.y, p.z, r, 0);  // projectiles
        MenuUI::Toast("~g~World cleaned.");
    }

    {
        static char label[24];
        std::snprintf(label, sizeof(label), "Set Hour < %02d:00 >", g_hour);
        const bool apply = MenuUI::Option(label, "Left/Right: choose, X: apply.");
        if (MenuUI::GetState().option_count - 1 == MenuUI::GetState().option_index) {
            if (MenuUI::GetState().just_pressed_right) g_hour = (g_hour + 1) % 24;
            if (MenuUI::GetState().just_pressed_left) g_hour = (g_hour + 23) % 24;
        }
        if (apply) { g_frozen_hour = g_hour; CLOCK::SET_CLOCK_TIME(g_hour, 0, 0); }
    }
    static constexpr const char* kTraffic[] = { "Normal", "Empty", "Low", "Heavy" };
    MenuUI::ListOption("Traffic", kTraffic, 4, g_traffic);
    if (MenuUI::Option("Advance +1 Hour")) {
        CLOCK::SET_CLOCK_TIME((CLOCK::GET_CLOCK_HOURS() + 1) % 24, 0, 0);
    }
    if (MenuUI::Option("Set Dawn (06:00)"))     { g_frozen_hour = 6;  CLOCK::SET_CLOCK_TIME(6, 0, 0); }
    if (MenuUI::Option("Set Noon (12:00)"))     { g_frozen_hour = 12; CLOCK::SET_CLOCK_TIME(12, 0, 0); }
    if (MenuUI::Option("Set Sunset (19:00)"))   { g_frozen_hour = 19; CLOCK::SET_CLOCK_TIME(19, 0, 0); }
    if (MenuUI::Option("Set Midnight (00:00)")) { g_frozen_hour = 0;  CLOCK::SET_CLOCK_TIME(0, 0, 0); }
    if (MenuUI::Toggle("Freeze Time", g_settings.freeze_time)) {
        if (g_settings.freeze_time) g_frozen_hour = CLOCK::GET_CLOCK_HOURS();
        CLOCK::PAUSE_CLOCK(g_settings.freeze_time);
    }

    MenuUI::SubmenuLink("Weather", MenuUI::SubmenuId::Weather, "All weather types.");

    if (MenuUI::Toggle("World Blackout", g_settings.blackout)) {
        GRAPHICS::SET_ARTIFICIAL_LIGHTS_STATE(g_settings.blackout);
    }

    static constexpr const char* kGravities[] = { "Normal", "Low", "Moon", "Zero" };
    if (MenuUI::ListOption("Gravity Level", kGravities, 4, g_settings.gravity_index)) {
        MISC::SET_GRAVITY_LEVEL(g_settings.gravity_index);
    }

    static constexpr const char* kScales[] = { "1.0x (Normal)", "0.5x (Slow)", "0.25x (Bullet Time)" };
    static constexpr float kScaleVals[]    = { 1.0f, 0.5f, 0.25f };
    if (MenuUI::ListOption("Time Scale", kScales, 3, g_settings.timescale_index)) {
        MISC::SET_TIME_SCALE(kScaleVals[g_settings.timescale_index]);
    }

    MenuUI::EndFrame(nullptr);
}

// ---- Saved settings ----
}  // namespace
extern "C" int sceKernelMkdir(const char* path, uint16_t mode);
namespace {
constexpr const char* kSettingsPath = "/data/mksr/settings.txt";
struct Saved { const char* key; bool* flag; int* number; };

int SavedList(Saved* out) {
    Settings& c = g_settings;
    MenuUI::State& m = MenuUI::GetState();
    const Saved all[] = {
#define F(x) { #x, &c.x, nullptr }
        F(god_mode), F(never_wanted), F(super_jump), F(fast_run), F(fast_swim), F(inf_stamina),
        F(explosive_melee), F(invisible), F(no_ragdoll), F(inf_ammo), F(no_reload),
        F(explosive_ammo), F(fire_ammo), F(one_hit_kill), F(rapid_fire), F(teleport_gun),
        F(delete_gun), F(vehicle_gun), F(veh_god_mode), F(horn_boost), F(rainbow_paint),
        F(seatbelt), F(no_veh_gravity), F(spawn_inside), F(spawn_maxed), F(delete_prev_veh),
        F(freeze_time), F(blackout),
#undef F
        { "flames", &g_flames, nullptr }, { "drift", &g_drift, nullptr },
        { "flame_x", &g_flame_on_x, nullptr }, { "car_jump", &g_car_jump, nullptr }, { "launch", &g_launch, nullptr }, { "superman", &g_superman, nullptr }, { "lights", &g_lights, nullptr }, { "help", &g_help, nullptr }, { "cam_lock", &g_cam_lock, nullptr }, { "speedo", &g_speedo, nullptr },
        { "speedo_fest", &g_speedo_fest, nullptr },
        { "car_theft", &g_theft, nullptr }, { "slim_jim", &g_slim_jim, nullptr }, { "cloner", &g_cloner, nullptr }, { "traffic", nullptr, &g_traffic }, { "language", nullptr, &m.language }, { "keybind", nullptr, &m.keybind_index },
        { "gravity", nullptr, &c.gravity_index }, { "timescale", nullptr, &c.timescale_index },
    };
    int n = 0;
    for (const Saved& v : all) out[n++] = v;
    return n;
}

void SaveSettings() {
    sceKernelMkdir("/data/mksr", 0777);
    std::FILE* f = std::fopen(kSettingsPath, "w");
    if (!f) { MenuUI::Toast("~r~Could not save settings."); return; }
    Saved list[48];
    const int n = SavedList(list);
    for (int i = 0; i < n; ++i) {
        char line[48];
        std::snprintf(line, sizeof(line), "%s=%d\n", list[i].key,
                      list[i].flag ? (*list[i].flag ? 1 : 0) : *list[i].number);
        std::fputs(line, f);
    }
    std::fclose(f);
    MenuUI::Toast("~g~Settings saved.");
}

void LoadSettings() {
    std::FILE* f = std::fopen(kSettingsPath, "r");
    if (!f) return;  // first run: God Mode on, Pop Sound off
    Saved list[48];
    const int n = SavedList(list);
    char line[48];
    while (std::fgets(line, sizeof(line), f)) {
        char* eq = line;
        while (*eq && *eq != '=') ++eq;
        if (!*eq) continue;
        *eq = '\0';
        int value = 0;
        for (const char* d = eq + 1; *d >= '0' && *d <= '9'; ++d) value = value * 10 + (*d - '0');
        for (int i = 0; i < n; ++i) {
            if (std::strcmp(list[i].key, line) != 0) continue;
            if (list[i].flag) *list[i].flag = value != 0;
            else if (value < 4) *list[i].number = value;
        }
    }
    std::fclose(f);
    if (g_settings.blackout) GRAPHICS::SET_ARTIFICIAL_LIGHTS_STATE(true);
    if (g_settings.gravity_index) MISC::SET_GRAVITY_LEVEL(g_settings.gravity_index);
    if (g_settings.timescale_index) MISC::SET_TIME_SCALE(g_settings.timescale_index == 1 ? 0.5f : 0.25f);
    if (g_settings.freeze_time) { g_frozen_hour = CLOCK::GET_CLOCK_HOURS(); CLOCK::PAUSE_CLOCK(true); }
}

// ---- Vehicle tuning, paint and plate ----
struct ModSlot { const char* name; int type; };
constexpr ModSlot kMods[] = { {"Spoiler",0}, {"Front Bumper",1}, {"Rear Bumper",2}, {"Side Skirts",3},
    {"Exhaust",4}, {"Grille",6}, {"Hood",7}, {"Fenders",8}, {"Roof",10}, {"Engine",11},
    {"Brakes",12}, {"Transmission",13}, {"Suspension",15}, {"Armor",16}, {"Wheels",23} };
struct Paint { const char* name; int r, g, b; };
constexpr Paint kPaints[] = { {"Black",0,0,0}, {"White",245,245,245}, {"Silver",150,155,160},
    {"Gray",70,72,76}, {"Red",200,10,20}, {"Dark Red",90,0,8}, {"Orange",245,110,0},
    {"Yellow",250,210,0}, {"Lime",120,230,20}, {"Green",0,130,40}, {"Cyan",0,220,230},
    {"Blue",20,70,220}, {"Navy",8,20,80}, {"Purple",110,30,200}, {"Violet",150,100,255},
    {"Pink",240,50,150}, {"Gold",200,160,60}, {"Brown",90,55,25} };
int g_paint_target = 0;  // 0 both, 1 primary, 2 secondary
int g_mod_index[25];

Natives::Vehicle CurrentVehicle() {
    const Natives::Ped ped = PLAYER::PLAYER_PED_ID();
    if (!PED::IS_PED_IN_ANY_VEHICLE(ped, false)) return 0;
    return PED::GET_VEHICLE_PED_IS_IN(ped, false);
}

void RenderTuningMenu() {
    MenuUI::BeginFrame("mksr", "TUNING");
    const Natives::Vehicle veh = CurrentVehicle();
    MenuUI::SubmenuLink("Paint", MenuUI::SubmenuId::Paint, "Change the car color.");
    if (!veh) {
        MenuUI::Option("Get in a vehicle first");
    } else {
        VEHICLE::SET_VEHICLE_MOD_KIT(veh, 0);
        // Left/Right picks a part; 0 is stock. Some cars include a no-bumper part.
        for (const ModSlot& m : kMods) {
            const int count = VEHICLE::GET_NUM_VEHICLE_MODS(veh, m.type);
            static char labels[25][40];  // one buffer per row
            char* label = labels[m.type];
            std::snprintf(label, 40, "%s  < %d/%d >", m.name, g_mod_index[m.type], count);
            MenuUI::Option(label, count > 0 ? "Left/Right to change." : "Not available for this car.");
            if (count <= 0 || MenuUI::GetState().option_count - 1 != MenuUI::GetState().option_index) continue;
            int step = 0;
            if (MenuUI::GetState().just_pressed_right) step = 1;
            if (MenuUI::GetState().just_pressed_left) step = count;
            if (!step) continue;
            g_mod_index[m.type] = (g_mod_index[m.type] + step) % (count + 1);
            VEHICLE::SET_VEHICLE_MOD(veh, m.type, g_mod_index[m.type] - 1, false);
        }
        if (MenuUI::Option("Turbo", "Add turbo.")) VEHICLE::TOGGLE_VEHICLE_MOD(veh, 18, true);
        if (MenuUI::Option("Xenon Lights")) VEHICLE::TOGGLE_VEHICLE_MOD(veh, 22, true);
        if (MenuUI::Option("Window Tint", "Press X to change.")) {
            static int tint = 0;
            tint = (tint + 1) % 4;
            Call(0xFE620ED8E0A3C209ULL, veh, tint);
        }
        if (MenuUI::Option("Hide Plate (Test)", "Experimental. X tries the next type.")) {
            static constexpr int kTypes[] = { -1, 6, 13, 255 };
            static int next = 0;
            static char msg[32];
            std::snprintf(msg, sizeof(msg), "Plate type %d", kTypes[next]);
            Call(0x05D3F682DDA06C20ULL, veh, kTypes[next]);
            next = (next + 1) % 4;
            MenuUI::Toast(msg);
        }
        if (MenuUI::Option("Remove Plate Parts", "Works only on some cars.")) {
            for (int slot = 25; slot <= 26; ++slot) {  // plate holder, vanity plate
                if (VEHICLE::GET_NUM_VEHICLE_MODS(veh, slot) > 0) VEHICLE::SET_VEHICLE_MOD(veh, slot, 0, false);
            }
            Call(0x3FEAE59CDE6D3946ULL, veh, "        ");
        }
        if (MenuUI::Option("Clear Plate", "Remove the plate text.")) {
            Call(0x3FEAE59CDE6D3946ULL, veh, "        ");
        }
    }
    MenuUI::EndFrame(nullptr);
}

struct Engine { const char* name; const char* audio; };
constexpr Engine kEngines[] = { {"Adder","adder"}, {"Zentorno","zentorno"}, {"T20","t20"},
    {"Turismo R","turismor"}, {"Osiris","osiris"}, {"Entity XF","entityxf"}, {"Infernus","infernus"},
    {"Vacca","vacca"}, {"Banshee","banshee"}, {"Comet","comet2"}, {"9F","ninef"}, {"Jester","jester"},
    {"Massacro","massacro"}, {"Elegy","elegy2"}, {"Sultan","sultan"}, {"Kuruma","kuruma"},
    {"Dominator","dominator"}, {"Gauntlet","gauntlet"}, {"Dukes","dukes"}, {"Sabre Turbo","sabregt"},
    {"Sandking","sandking"}, {"Trophy Truck","trophytruck"}, {"Bati","bati"}, {"Hakuchou","hakuchou"},
    {"Sanchez","sanchez"}, {"Voltic (Electric)","voltic"} };

void RenderEngineMenu() {
    MenuUI::BeginFrame("mksr", "ENGINE SOUND");
    for (const Engine& e : kEngines) {
        if (!MenuUI::Option(e.name, "Press X to use this engine.")) continue;
        const Natives::Vehicle veh = CurrentVehicle();
        if (!veh) { MenuUI::Toast("~y~Get in a vehicle first."); continue; }
        Call(0x4294356B761DCABEULL, veh, e.audio);  // FORCE_USE_AUDIO_GAME_OBJECT
    }
    MenuUI::EndFrame(nullptr);
}

void RenderPaintMenu() {
    MenuUI::BeginFrame("mksr", "PAINT");
    static constexpr const char* kTargets[] = { "Both", "Primary", "Secondary" };
    MenuUI::ListOption("Paint Part", kTargets, 3, g_paint_target);
    for (const Paint& p : kPaints) {
        if (!MenuUI::Option(p.name, "Press X to paint.")) continue;
        const Natives::Vehicle veh = CurrentVehicle();
        if (!veh) { MenuUI::Toast("~y~Get in a vehicle first."); continue; }
        g_settings.rainbow_paint = false;
        if (g_paint_target != 2) VEHICLE::SET_VEHICLE_CUSTOM_PRIMARY_COLOUR(veh, p.r, p.g, p.b);
        if (g_paint_target != 1) VEHICLE::SET_VEHICLE_CUSTOM_SECONDARY_COLOUR(veh, p.r, p.g, p.b);
    }
    MenuUI::EndFrame(nullptr);
}

// ---- Arabic instructions shown when a script is switched on ----
// The text is already shaped and reversed, because the game draws left to right.
struct Help { const bool* on; const char* title; const char* lines[3]; };

void UpdateHelp() {
    static const Help kHelp[] = {
    { &g_lights, "ﺭﻮﻨﻟﺎﺑ ﻢﻜﺤﺘﻟﺍ", { "ﻲﻟﺎﻋ ﻭﺃ ﻂﺳﻭ ﺭﻮﻧ :ﻦﻴﻤﻴﻟﺍ ﻢﻬﺴﻟﺍ", "ﻲﻔﻄﻳ ﻦﻴﻤﻴﻟﺍ ﻢﻬﺴﻟﺍ ﻰﻠﻋ ﻖﻠﻋ", nullptr } },
    { &g_cam_lock, "ﺍﺮﻴﻣﺎﻜﻟﺍ ﺖﻴﺒﺜﺗ", { "R1 ﻰﻠﻋ ﺖﺒﺛ ﻂﺤﻔﺗ ﺖﻧﺃﻭ", "ﺓﺭﺎﻴﺴﻟﺍ ﻖﺤﻠﺗ ﺎﻣ ﺍﺮﻴﻣﺎﻜﻟﺍ", nullptr } },
    { &g_launch, "ﻢﻜﺤﺘﻟﺍ ﻕﻼﻃﺇ", { "R2 ﻭ L2 ﻰﻠﻋ ﺖﺒﺛ ﻒﻗﺍﻭ ﺖﻧﺃﻭ", "L2 ﻚﻓ ﺔﻟﺎﺳﺮﻟﺍ ﻊﻠﻄﺗ ﺎﻤﻟ", "ﻁﻮﻐﻀﻣ R2 ﻞﺧ" } },
    { &g_superman, "ﻥﺎﻣﺮﺑﻮﺳ", { "ﺓﺮﺋﺍﺩ ﻂﻐﺿﺍ ﻚﻠﺟﺭ ﻰﻠﻋ ﻲﺸﻤﺗ ﺖﻧﺃﻭ", "ﻚﻣﺍﺪﻗ ﻲﻠﻟﺍ ﺕﺍﺭﺎﻴﺴﻟﺍﻭ ﺱﺎﻨﻟﺍ ﺮﻴﻄﻳ", nullptr } },
    { &g_settings.vehicle_gun, "ﺕﺍﺭﺎﻴﺴﻟﺍ ﺵﺎﺷﺭ", { "ﻡﺭﺍﻭ ﺡﻼﺳ ﺬﺧ", "ﺓﺭﺎﻴﺳ ﻊﻠﻄﺗ ﺔﻴﻣﺭ ﻞﻛ ﻊﻣ", nullptr } },
    { &g_cruise, "ﺔﻋﺮﺴﻟﺍ ﺖﺒﺜﻣ", { "ﺔﻋﺮﺴﻟﺍ ﺖﻴﺒﺜﺘﻟ X ﻂﻐﺿﺍ ﻢﺛ ﻕﻮﺳ", "ﻪﺋﺎﻐﻟﻹ ﺔﻴﻧﺎﺛ ﺓﺮﻣ X ﻂﻐﺿﺍ", "ﻪﻴﻐﻠﺗ ﺔﻣﺪﺼﻟﺍ ﻭﺃ R1 ﻭﺃ L2" } },
    { &g_settings.horn_boost, "ﺔﻋﺮﺴﻟﺍ ﺖﺳﻮﺑ", { "L3 ﻂﻐﺿﺍ ﻕﻮﺴﺗ ﺖﻧﺃﻭ", "ﺔﻋﺮﺴﺑ ﺓﺭﺎﻴﺴﻟﺍ ﻖﻠﻄﻨﺗ", nullptr } },
    { &g_drift, "ﻂﻴﺤﻔﺘﻟﺍ", { "L1 ﻰﻠﻋ ﺖﺒﺛ ﻕﻮﺴﺗ ﺖﻧﺃﻭ", "ﺮﻤﺘﺴﻳ ﻥﺎﺸﻋ ﻁﻮﻐﻀﻣ R2 ﻞﺧ", nullptr } },
    { &g_flames, "ﺭﺎﻨﻟﺍﻭ ﺔﻔﺘﻔﺘﻟﺍ", { "ﻙﺮﺤﻤﻟﺍ ﻊﻄﻘﻳ ﻦﻴﻟ R2 ﻰﻠﻋ ﺖﺒﺛ", "ﺭﺎﻧﻭ ﺕﺎﻘﻃ ﻊﻠﻄﺗ ﺔﺴﻋﺪﻟﺍ ﻚﻓ", "ﺕﻮﺼﻟﺍ ﺕﺎﻔﻠﻣ ﺝﺎﺘﺤﻳ" } },
    { &g_flame_on_x, "X ﺭﺰﺑ ﺭﺎﻨﻟﺍ", { "ﻻﻭﺃ ﺭﺎﻨﻟﺍﻭ ﺔﻔﺘﻔﺘﻟﺍ ﻞﻐﺷ", "X ﻰﻠﻋ ﺖﺒﺛ ﺔﻔﺘﻔﺘﻟﺍ ﺖﻗﻭ", nullptr } },
    { &g_speedo, "ﺔﻋﺮﺴﻟﺍ ﺩﺍﺪﻋ", { "ﻕﻮﺴﺗ ﺖﻧﺃﻭ ﺩﺍﺪﻌﻟﺍ ﻊﻠﻄﻳ", nullptr, nullptr } },
    { &g_speedo_fest, "ﻕﺎﺒﺴﻟﺍ ﺩﺍﺪﻋ", { "ﻕﻮﺴﺗ ﺖﻧﺃﻭ ﺕﺎﻗﺎﺒﺳ ﻞﻜﺸﺑ ﺩﺍﺪﻋ", nullptr, nullptr } },
    { &g_car_jump, "ﺓﺭﺎﻴﺴﻟﺍ ﺰﻔﻗ", { "R3 ﻂﻐﺿﺍ ﻕﻮﺴﺗ ﺖﻧﺃﻭ", nullptr, nullptr } },
    { &g_theft, "ﺕﺍﺭﺎﻴﺴﻟﺍ ﺔﻗﺮﺳ", { "ﺮﺴﻛ ﺓﺮﺋﺍﺩ ﻭﺃ ﺢﺘﻓ ﻊﺑﺮﻣ :ﺔﻠﻔﻘﻤﻟﺍ ﺓﺭﺎﻴﺴﻟﺍ ﺪﻨﻋ", "R1 ﺭﺰﺑ ﺰﻤﺘﺳﺎﻛ ﺱﻮﺘﻧﺎﺳ ﺱﻮﻟ ﻦﻣ ﺕﺍﻭﺩﻷﺍ", "ﻎﺒﺼﻠﻟ ﺓﺮﺋﺍﺩﻭ ﻊﻴﺒﻠﻟ ﻊﺑﺮﻣ :ﻙﺎﻨﻫ" } },
    { &g_drone, "ﻥﻭﺭﺪﻟﺍ ﺍﺮﻴﻣﺎﻛ", { "ﻲﺼﻌﻟﺎﺑ ﻙﺮﺣ ﻢﺛ ﺔﻤﺋﺎﻘﻟﺍ ﺮﻜﺳ", "ﻉﻮﻠﻃ R1 ﻭ ﻝﻭﺰﻧ L1", "ﺝﻭﺮﺨﻠﻟ ﺓﺮﺋﺍﺩ" } },
    };
    constexpr int kCount = static_cast<int>(sizeof(kHelp) / sizeof(kHelp[0]));
    static bool was[kCount];
    static bool ready = false;
    static const Help* shown = nullptr;
    static int until = 0;
    const int frame = MISC::GET_FRAME_COUNT();
    for (int i = 0; i < kCount; ++i) {
        const bool on = *kHelp[i].on;
        if (ready && on && !was[i]) { shown = &kHelp[i]; until = frame + 180; }
        if (shown == &kHelp[i] && !on) shown = nullptr;
        was[i] = on;
    }
    ready = true;
    if (!g_help || !shown || frame >= until) return;
    // Box in the top-left corner, sized to the number of lines.
    int count = 0;
    while (count < 3 && shown->lines[count]) ++count;
    const float height = 0.046f + 0.030f * count;
    GRAPHICS::DRAW_RECT(0.162f, 0.020f + height * 0.5f, 0.30f, height, 10, 10, 20, 195);
    MenuUI::DrawText(shown->title, 0.162f, 0.024f, 0.38f, {170, 150, 255, 255}, 0, true, false);
    for (int i = 0; i < count; ++i) {
        MenuUI::DrawText(shown->lines[i], 0.162f, 0.060f + 0.030f * i, 0.31f, {240, 240, 240, 255}, 0, true, false);
    }
}

// ---- Update check: compares this build with version.txt on GitHub. Downloads nothing else. ----
constexpr const char* kVersion = "1.00";  // change this (and version.txt) for every release
constexpr const char* kVersionUrl = "https://raw.githubusercontent.com/po98o/GTA5-PS4-ModMenu/main/version.txt";

int g_update_state = 0;  // 0 idle, 1 running, 2 done (message waiting)
char g_update_msg[96];
volatile int g_update_step = 0;  // where the check is now

int LoadSystemModule(const char* file) {
    char path[128];
    std::snprintf(path, sizeof(path), "/%s/common/lib/%s", MksrSandboxWord(), file);
    return MksrLoadModule(path, 0, nullptr, 0, nullptr, nullptr);
}

template <typename T>
bool Sym(int module, const char* name, T& fn) {
    void* address = nullptr;
    if (MksrDlsym(module, name, &address) != 0 || !address) return false;
    fn = reinterpret_cast<T>(address);
    return true;
}

// Returns the number of bytes read, or a negative value with the failing step in `step`.
int FetchText(const char* url, char* out, int size, volatile int& step, int& code) {
    const int net = LoadSystemModule("libSceNet.sprx");
    const int ssl = LoadSystemModule("libSceSsl.sprx");
    const int http = LoadSystemModule("libSceHttp.sprx");
    step = 1; code = net < 0 ? net : ssl < 0 ? ssl : http;
    if (net < 0 || ssl < 0 || http < 0) return -1;

    int (*netPoolCreate)(const char*, int, int);
    int (*netPoolDestroy)(int);
    int (*sslInit)(size_t);
    int (*sslTerm)(int);
    int (*httpInit)(int, int, size_t);
    int (*httpTerm)(int);
    int (*createTemplate)(int, const char*, int, int);
    int (*createConnection)(int, const char*, bool);
    int (*createRequest)(int, int, const char*, uint64_t);
    int (*sendRequest)(int, const void*, size_t);
    int (*getStatus)(int, int*);
    int (*readData)(int, void*, size_t);
    int (*deleteRequest)(int);
    int (*deleteConnection)(int);
    int (*deleteTemplate)(int);
    int (*resolveTimeout)(int, uint32_t);
    int (*connectTimeout)(int, uint32_t);
    int (*receiveTimeout)(int, uint32_t);
    step = 2; code = 0;
    if (!Sym(net, "sceNetPoolCreate", netPoolCreate) || !Sym(net, "sceNetPoolDestroy", netPoolDestroy) ||
        !Sym(ssl, "sceSslInit", sslInit) || !Sym(ssl, "sceSslTerm", sslTerm) ||
        !Sym(http, "sceHttpInit", httpInit) || !Sym(http, "sceHttpTerm", httpTerm) ||
        !Sym(http, "sceHttpCreateTemplate", createTemplate) ||
        !Sym(http, "sceHttpCreateConnectionWithURL", createConnection) ||
        !Sym(http, "sceHttpCreateRequestWithURL", createRequest) ||
        !Sym(http, "sceHttpSendRequest", sendRequest) || !Sym(http, "sceHttpGetStatusCode", getStatus) ||
        !Sym(http, "sceHttpReadData", readData) || !Sym(http, "sceHttpDeleteRequest", deleteRequest) ||
        !Sym(http, "sceHttpDeleteConnection", deleteConnection) ||
        !Sym(http, "sceHttpDeleteTemplate", deleteTemplate) ||
        !Sym(http, "sceHttpSetResolveTimeOut", resolveTimeout) ||
        !Sym(http, "sceHttpSetConnectTimeOut", connectTimeout) ||
        !Sym(http, "sceHttpSetRecvTimeOut", receiveTimeout)) {
        return -1;
    }

    int pool = -1, sslCtx = -1, httpCtx = -1, tmpl = -1, conn = -1, req = -1, total = -1;
    do {
        step = 3; code = pool = netPoolCreate("mksr_update", 32 * 1024, 0);
        if (pool < 0) break;
        step = 4; code = sslCtx = sslInit(256 * 1024);
        if (sslCtx < 0) break;
        step = 5; code = httpCtx = httpInit(pool, sslCtx, 128 * 1024);
        if (httpCtx < 0) break;
        step = 6; code = tmpl = createTemplate(httpCtx, "mksr/1.0", 2 /* HTTP 1.1 */, 1);
        if (tmpl < 0) break;
        resolveTimeout(tmpl, 8000000);
        connectTimeout(tmpl, 8000000);
        receiveTimeout(tmpl, 8000000);
        step = 7; code = conn = createConnection(tmpl, url, false);
        if (conn < 0) break;
        step = 8; code = req = createRequest(conn, 0 /* GET */, url, 0);
        if (req < 0) break;
        step = 9; code = sendRequest(req, nullptr, 0);  // no network or certificate problems show here
        if (code < 0) break;
        int status = 0;
        step = 10; code = getStatus(req, &status);
        if (code < 0) break;
        step = 11; code = status;
        if (status != 200) break;
        step = 12; code = total = readData(req, out, size - 1);
        if (total >= 0) out[total] = '\0';
    } while (false);

    if (req >= 0) deleteRequest(req);
    if (conn >= 0) deleteConnection(conn);
    if (tmpl >= 0) deleteTemplate(tmpl);
    if (httpCtx >= 0) httpTerm(httpCtx);
    if (sslCtx >= 0) sslTerm(sslCtx);
    if (pool >= 0) netPoolDestroy(pool);
    return total;
}

// "1.02" -> 102
int VersionNumber(const char* text) {
    int major = 0, minor = 0;
    if (std::sscanf(text, "%d.%d", &major, &minor) != 2) return -1;
    return major * 100 + minor;
}

// Runs on its own thread so a slow network never freezes the game.
void* UpdateThread(void*) {
    static char body[64];
    int code = 0;
    const int got = FetchText(kVersionUrl, body, sizeof(body), g_update_step, code);
    const int latest = got > 0 ? VersionNumber(body) : -1;
    if (latest < 0) {
        std::snprintf(g_update_msg, sizeof(g_update_msg), "~y~Update check failed: %d / %08X",
                      g_update_step, static_cast<unsigned>(code));
    } else if (latest > VersionNumber(kVersion)) {
        std::snprintf(g_update_msg, sizeof(g_update_msg), "~g~New update %d.%02d is available.",
                      latest / 100, latest % 100);
    } else {
        std::snprintf(g_update_msg, sizeof(g_update_msg), "~b~mksr %s is up to date.", kVersion);
    }
    __atomic_store_n(&g_update_state, 2, __ATOMIC_RELEASE);
    return nullptr;
}

void StartUpdateCheck() {
    static char note[48];
    if (__atomic_load_n(&g_update_state, __ATOMIC_ACQUIRE) == 1) {
        std::snprintf(note, sizeof(note), "~y~Still checking, step %d.", g_update_step);
        MenuUI::Toast(note);
        return;
    }
    g_update_state = 1;
    g_update_step = 0;
    static void* thread = nullptr;
    const int result = MksrThreadCreate(&thread, nullptr, UpdateThread, nullptr, "mksr_update");
    if (result != 0) {
        g_update_state = 0;
        std::snprintf(note, sizeof(note), "~r~Update thread failed %08X", static_cast<unsigned>(result));
        MenuUI::Toast(note);
    } else {
        MenuUI::Toast("~b~Checking for update...");
    }
}

void UpdateUpdater() {
    static bool first = true;
    static int wait = 0;
    if (first) { first = false; wait = 900; }  // about 30 s, so the message is seen in game
    if (wait > 0 && --wait == 0) StartUpdateCheck();
    if (__atomic_load_n(&g_update_state, __ATOMIC_ACQUIRE) != 2) return;
    g_update_state = 0;
    MenuUI::Toast(g_update_msg);
}

// Circle closes the menu, and the game also uses it for the cinematic camera.
void BlockCinematicCamera() {
    static int hold = 0;
    if (MenuUI::GetState().current_menu != MenuUI::SubmenuId::Closed || g_drone) hold = 20;
    else if (hold > 0 && Pressed(202)) hold = 20;  // wait until Circle is released
    if (hold == 0) return;
    --hold;
    Call(0x0A0A06C514052E80ULL, hold == 0);        // SET_CINEMATIC_BUTTON_ACTIVE
    PAD::DISABLE_CONTROL_ACTION(0, 80, true);      // vehicle cinematic camera
}

void RenderSettingsMenu() {
    MenuUI::BeginFrame("mksr", "SETTINGS");
    if (MenuUI::Option("Check for Update", "Needs an internet connection.")) StartUpdateCheck();
    MenuUI::Toggle("Help Messages", g_help, "Small instructions when you turn a script on.");
    auto& st = MenuUI::GetState();

    static constexpr const char* kKeybinds[] = { "L1 + Right", "Right + Square", "R1 + Square" };
    MenuUI::ListOption("Open Keybind", kKeybinds, 3, st.keybind_index);

    static constexpr const char* kLang[] = { "English", "Arabic" };
    MenuUI::ListOption("Language", kLang, 2, st.language);
    if (MenuUI::Option("Save Settings", "Keep your options for next time.")) SaveSettings();
    if (MenuUI::Option("Reset All Mods")) {
        ResetAll();
        MenuUI::Toast("~y~All active mods reset.");
    }
    MenuUI::EndFrame(nullptr);
}

} // namespace

Settings& GetSettings() { return g_settings; }

void Tick() {
    const Natives::Player player = PLAYER::PLAYER_ID();
    const Natives::Ped ped       = PLAYER::PLAYER_PED_ID();
    if (!ENTITY::DOES_ENTITY_EXIST(ped)) return;

    static bool first = true;
    if (first) { first = false; g_settings.god_mode = true; LoadSettings(); }
    UpdateModelAndWalk();
    UpdateTraffic();
    BlockCinematicCamera();
    UpdateHelp();
    UpdateUpdater();
    UpdateSpawnKeyboard();
    UpdateDrone();
    UpdateTheft(ped);
    ProcessPendingVehicleSpawn();
    ApplyPerFramePlayerMods(player, ped);
    ApplyPerFrameWeaponMods(player, ped);
    ApplyPerFrameVehicleMods(ped);
    ApplyScripts(ped);

    if (g_settings.freeze_time) {
        CLOCK::SET_CLOCK_TIME(g_frozen_hour, 0, 0);
    }
}

void RenderMenu() {
    switch (MenuUI::GetState().current_menu) {
        case MenuUI::SubmenuId::Main:
            MenuUI::BeginFrame("mksr", "MAIN MENU");
            MenuUI::SubmenuLink("Self / Player",   MenuUI::SubmenuId::Self,     "God mode, wanted level, speed, cash.");
            MenuUI::SubmenuLink("Weapons",         MenuUI::SubmenuId::Weapons,  "All weapons, infinite ammo, fun guns.");
            MenuUI::SubmenuLink("Vehicles",        MenuUI::SubmenuId::Vehicles, "Spawner, upgrades, boost, rainbow.");
            MenuUI::SubmenuLink("Favorite",        MenuUI::SubmenuId::Favorites, "Your saved vehicles.");
            MenuUI::SubmenuLink("Teleport",        MenuUI::SubmenuId::Teleport, "Waypoint and preset locations.");
            MenuUI::SubmenuLink("World & Time",    MenuUI::SubmenuId::World,    "Weather, time, gravity, blackout.");
            MenuUI::SubmenuLink("Scripts",         MenuUI::SubmenuId::Scripts,  "Drift, flames, speedometers.");
            MenuUI::SubmenuLink("Settings",        MenuUI::SubmenuId::Settings, "Keybinds and reset.");
            MenuUI::EndFrame(nullptr);
            break;
        case MenuUI::SubmenuId::Self:             RenderSelfMenu(); break;
        case MenuUI::SubmenuId::Weapons:          RenderWeaponsMenu(); break;
        case MenuUI::SubmenuId::Vehicles:         RenderVehiclesMenu(); break;
        case MenuUI::SubmenuId::VehicleSpawner:   RenderVehicleSpawner(); break;
        case MenuUI::SubmenuId::VehicleSpawnList: RenderVehicleSpawnList(); break;
        case MenuUI::SubmenuId::Favorites:        RenderFavorites(); break;
        case MenuUI::SubmenuId::Teleport:         RenderTeleportMenu(); break;
        case MenuUI::SubmenuId::Models:           RenderModelsMenu(); break;
        case MenuUI::SubmenuId::Walk:             RenderWalkMenu(); break;
        case MenuUI::SubmenuId::Tuning:           RenderTuningMenu(); break;
        case MenuUI::SubmenuId::Paint:            RenderPaintMenu(); break;
        case MenuUI::SubmenuId::Engine:           RenderEngineMenu(); break;
        case MenuUI::SubmenuId::Scripts:          RenderScriptsMenu(); break;
        case MenuUI::SubmenuId::Weather:          RenderWeatherMenu(); break;
        case MenuUI::SubmenuId::World:            RenderWorldMenu(); break;
        case MenuUI::SubmenuId::Settings:         RenderSettingsMenu(); break;
        default: break;
    }
}

void ResetAll() {
    const Natives::Player player = PLAYER::PLAYER_ID();
    const Natives::Ped ped       = PLAYER::PLAYER_PED_ID();

    g_settings = Settings{};
    g_cruise = false;
    g_launch = false;
    g_cam_lock = false;
    g_lights = false;
    g_help = true;
    g_superman = false;
    g_settings.god_mode = true;
    g_drone = false;
    g_traffic = 0;
    StopDrone();
    g_pending_veh_model = 0;
    if (ENTITY::DOES_ENTITY_EXIST(ped)) {
        PLAYER::SET_PLAYER_INVINCIBLE(player, false);
        ENTITY::SET_ENTITY_INVINCIBLE(ped, false);
        PLAYER::SET_MAX_WANTED_LEVEL(5);
        PLAYER::SET_RUN_SPRINT_MULTIPLIER_FOR_PLAYER(player, 1.0f);
        PLAYER::SET_SWIM_MULTIPLIER_FOR_PLAYER(player, 1.0f);
        ENTITY::SET_ENTITY_VISIBLE(ped, true, false);
        PED::SET_PED_CAN_RAGDOLL(ped, true);
        WEAPON::SET_PED_INFINITE_AMMO(ped, false, WEAPON::GET_SELECTED_PED_WEAPON(ped));
        WEAPON::SET_PED_INFINITE_AMMO_CLIP(ped, false);
        PLAYER::SET_PLAYER_WEAPON_DAMAGE_MODIFIER(player, 1.0f);
        PLAYER::SET_PLAYER_MELEE_WEAPON_DAMAGE_MODIFIER(player, 1.0f);
        if (PED::IS_PED_IN_ANY_VEHICLE(ped, false)) {
            const Natives::Vehicle v = PED::GET_VEHICLE_PED_IS_IN(ped, false);
            ENTITY::SET_ENTITY_INVINCIBLE(v, false);
            VEHICLE::SET_VEHICLE_GRAVITY(v, true);
        }
    }
    for (auto& e : g_hazard_entries) {
        ApplyVehicleHazard(e.veh, false);
        e = HazardEntry{};
    }
    CLOCK::PAUSE_CLOCK(false);
    GRAPHICS::SET_ARTIFICIAL_LIGHTS_STATE(false);
    MISC::SET_GRAVITY_LEVEL(0);
    MISC::SET_TIME_SCALE(1.0f);
}

} // namespace Features
