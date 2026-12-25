// The classes below are copied, data members only, from AssaultCube v1.3.0.2:
// source/src/entity.h, weapon.h, protos.h, model.h, geom.h, tools.h and bot/bot.h. If the offsets in layout.hpp are
// wrong, this doesn't compile.
#include "layout.hpp"

#include <cstddef>

#pragma GCC diagnostic ignored "-Winvalid-offsetof"

struct vec {
    float x, y, z;
};
using string = char[260];
constexpr int NUMGUNS = 9;

struct physent {
    virtual ~physent() = default;
    vec o, vel, deltapos, newpos;
    float yaw, pitch, roll, pitchvel, maxspeed;
    int timeinair;
    float radius, eyeheight, maxeyeheight, aboveeye;
    bool inwater, onfloor, onladder, jumpnext, jumpd, crouching, crouchedinair, trycrouch, cancollide, stuck, scoping;
    int lastjump;
    float lastjumpheight;
    int lastsplash;
    char move, strafe;
    unsigned char state, type;
    float eyeheightvel;
    int last_pos;
};

struct animstate {
    int anim, frame, range, basetime;
    float speed;
};

struct dynent : physent {
    bool k_left, k_right, k_up, k_down;
    animstate prev[2], current[2];
    int lastanimswitchtime[2];
    void* lastmodel[2];
    int lastrendered;
};

struct playerstate {
    virtual ~playerstate() = default;
    int health, armour, primary, nextprimary, gunselect;
    bool akimbo;
    int ammo[NUMGUNS], mag[NUMGUNS], gunwait[NUMGUNS], pstatshots[NUMGUNS], pstatdamage[NUMGUNS];
};

struct playerent : dynent, playerstate {
    int curskin, nextskin[2];
    int clientnum, lastupdate, plag, ping;
    unsigned address;
    int lifesequence, frags, flagscore, deaths, tks;
    int lastaction, lastmove, lastpain, lastvoicecom, lastdeath, clientrole;
    bool attacking;
    string name;
    int team, weaponchanging, nextweapon, spectatemode, followplayercn, eardamagemillis;
    float maxroll, maxrolleffect, movroll, effroll;
    int ffov, scopefov;
    struct weapon *weapons[NUMGUNS], *prevweaponsel, *weaponsel;
};

struct guninfo {
    char modelname[23], title[42];
    short sound, reload, reloadtime, attackdelay, damage, piercing, projspeed, part, spread, recoil, magsize,
        mdl_kick_rot, mdl_kick_back, recoilincrease, recoilbase, maxrecoil, recoilbackfade, pushfactor;
    bool isauto;
};

struct weapon {
    virtual ~weapon() = default;
    int type;
    playerent* owner;
    const guninfo* info;  // these four are references in the game
    int *ammo, *mag, *gunwait;
    int shots;
};

struct bounceent : physent {
    int millis, timetolive, bouncetype;
};

struct CBotManager {
    char m_szBotNames[150][16];
    short m_sBotNameCount;
    char m_szBotTeams[20][5];
    short m_sBotTeamCount;
    bool m_bInit, m_bBotsShoot, m_bIdleBots;
};

#define CHECK(type, member, value) static_assert(offsetof(type, member) == ac::layout::value)
CHECK(playerent, o, position);
CHECK(playerent, vel, velocity);
CHECK(playerent, deltapos, delta_position);
CHECK(playerent, newpos, new_position);
CHECK(playerent, yaw, yaw);
CHECK(playerent, pitch, pitch);
CHECK(playerent, timeinair, time_in_air);
CHECK(playerent, radius, radius);
CHECK(playerent, eyeheight, eye_height);
CHECK(playerent, maxeyeheight, max_eye_height);
CHECK(playerent, aboveeye, above_eye);
CHECK(playerent, onfloor, on_floor);
CHECK(playerent, onladder, on_ladder);
CHECK(playerent, jumpnext, jump_next);
CHECK(playerent, lastjump, last_jump);
CHECK(playerent, move, move);
CHECK(playerent, strafe, strafe);
CHECK(playerent, state, state);
CHECK(playerent, health, health);
CHECK(playerent, armour, armour);
CHECK(playerent, mag, magazine);
CHECK(playerent, gunwait, gun_wait);
CHECK(playerent, pstatshots, shots);
CHECK(playerent, frags, frags);
CHECK(playerent, deaths, deaths);
CHECK(playerent, name, name);
CHECK(playerent, team, team);
CHECK(playerent, weaponsel, weapon);
CHECK(weapon, shots, weapon_burst);
CHECK(bounceent, millis, bounce_start);
CHECK(bounceent, timetolive, bounce_lifetime);
CHECK(bounceent, bouncetype, bounce_type);
CHECK(guninfo, damage, gun_damage);
CHECK(guninfo, spread, gun_spread);
CHECK(guninfo, recoil, gun_recoil);
CHECK(guninfo, recoilbase, gun_recoil_base);
CHECK(guninfo, maxrecoil, gun_max_recoil);
CHECK(guninfo, pushfactor, gun_push);
CHECK(guninfo, isauto, gun_auto);
CHECK(CBotManager, m_bBotsShoot, bots_shoot);
CHECK(CBotManager, m_bIdleBots, bots_idle);
static_assert(sizeof(guninfo) == ac::layout::gun_size);
static_assert(NUMGUNS == ac::layout::gun_count);

int main() {}
