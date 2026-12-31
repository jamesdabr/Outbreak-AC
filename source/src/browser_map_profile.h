#ifndef OUTBREAK_BROWSER_MAP_PROFILE_H
#define OUTBREAK_BROWSER_MAP_PROFILE_H

#if defined(OUTBREAK_SWAMP_CLIENT) && defined(OUTBREAK_BLACKWOOD_CLIENT)
#error OUTBREAK_SWAMP_CLIENT and OUTBREAK_BLACKWOOD_CLIENT are mutually exclusive
#endif
#if defined(OUTBREAK_SWAMP_CLIENT) && (!defined(__EMSCRIPTEN__) || !defined(OUTBREAK_NETWORK_CLIENT) || defined(STANDALONE))
#error OUTBREAK_SWAMP_CLIENT requires __EMSCRIPTEN__ and OUTBREAK_NETWORK_CLIENT without STANDALONE
#endif
#if defined(OUTBREAK_BLACKWOOD_CLIENT) && (!defined(__EMSCRIPTEN__) || !defined(OUTBREAK_NETWORK_CLIENT) || defined(STANDALONE))
#error OUTBREAK_BLACKWOOD_CLIENT requires __EMSCRIPTEN__ and OUTBREAK_NETWORK_CLIENT without STANDALONE
#endif

// Private fixed identity shared by real browser load/parser/receipt/spawn gates.
// Only local solo can select between the two bundled profiles.
#ifdef OUTBREAK_BROWSER_SOLO
#include "solopacts.h"
#endif
namespace ob_browser_map {
#ifdef OUTBREAK_BROWSER_SOLO
extern bool checkpoint, walkthrough, rogues, online;
inline int rosterSize() { return rogues ? int(solo_pacts::PLAYERS) : 16; }
extern int walksite, startdistrict;
const int walker_motion = 12, walker_angles = 13, walker_lineup = 14, stalker_hunt = 15, stalker_angles = 16;
const int screamer_hunt = 17, brute_hunt = 19, apex_hunt = 21, predator_lineup = 23;
inline bool predator_preview() { return checkpoint && walkthrough && walksite >= screamer_hunt && walksite <= predator_lineup; }
inline bool predator_fight() { return predator_preview() && walksite != predator_lineup && walksite % 2 == 1; }
inline bool hunting() { return checkpoint && walkthrough && walksite == stalker_hunt; }
inline bool inspecting_stalker() { return checkpoint && walkthrough && walksite == stalker_angles; }
inline bool walker_preview() { return checkpoint && walkthrough && walksite >= walker_motion && walksite <= walker_lineup; }
inline bool walker_moving() { return walker_preview() && walksite == walker_motion; }
#endif
inline const char *name() {
#if defined(OUTBREAK_BROWSER_SOLO)
    return checkpoint ? "blackwood_checkpoint" : "ac_desert";
#elif defined(OUTBREAK_SWAMP_CLIENT)
    return "ac_swamp";
#elif defined(OUTBREAK_BLACKWOOD_CLIENT)
    return "blackwood_greybox_v1";
#else
    return "dev_outbreak_browser";
#endif
}
inline int revision() {
#if defined(OUTBREAK_BROWSER_SOLO)
    return checkpoint ? 4 : 19;
#elif defined(OUTBREAK_SWAMP_CLIENT)
    return 179;
#elif defined(OUTBREAK_BLACKWOOD_CLIENT)
    return 1;
#else
    return 2;
#endif
}
inline const char *cgz_path() {
#if defined(OUTBREAK_BROWSER_SOLO)
    return checkpoint ? "packages/maps/blackwood_checkpoint.cgz" : "packages/maps/official/ac_desert.cgz";
#elif defined(OUTBREAK_SWAMP_CLIENT)
    return "packages/maps/official/ac_swamp.cgz";
#elif defined(OUTBREAK_BLACKWOOD_CLIENT)
    return "packages/maps/blackwood_greybox_v1.cgz";
#else
    return "packages/maps/dev_outbreak_browser.cgz";
#endif
}
inline const char *cfg_path() {
#if defined(OUTBREAK_BROWSER_SOLO)
    return checkpoint ? "packages/maps/blackwood_checkpoint.cfg" : 0;
#elif defined(OUTBREAK_SWAMP_CLIENT)
    return 0; // Swamp executes its automatic embedded config, not an external CFG.
#elif defined(OUTBREAK_BLACKWOOD_CLIENT)
    return "packages/maps/blackwood_greybox_v1.cfg";
#else
    return "packages/maps/dev_outbreak_browser.cfg";
#endif
}
inline bool name_matches(const char *value) {
    if(!value)return false;
    const char *selected=name();
    for(unsigned i=0;;++i) {
        if(value[i]!=selected[i])return false;
        if(!selected[i])return true;
    }
}
inline bool loaded_matches(const char *loaded_name,int loaded_revision,int loaded_bytes) {
    return name_matches(loaded_name) && loaded_revision==revision() && loaded_bytes>0;
}
inline bool startup_loaded(int load_result,const char *loaded_name,int loaded_revision,int loaded_bytes) {
    return load_result==0 && loaded_matches(loaded_name,loaded_revision,loaded_bytes);
}
inline bool observed_matches(const char *received_name,int received_revision,
                             const char *loaded_name,int loaded_revision,int loaded_bytes,
                             int mode,int deathmatch_mode) {
    return name_matches(received_name) && received_revision==revision() &&
        mode==deathmatch_mode && loaded_matches(loaded_name,loaded_revision,loaded_bytes);
}
inline bool pre_change(const char *received_name,int mode,int deathmatch_mode,
                       int advertised_bytes,int received_revision,
                       const char *loaded_name,int loaded_revision,int loaded_bytes) {
    return advertised_bytes>0 && loaded_bytes==advertised_bytes &&
        observed_matches(received_name,received_revision,loaded_name,loaded_revision,loaded_bytes,mode,deathmatch_mode);
}
inline bool post_change(int load_result,bool incompatible,const char *received_name,
                        int mode,int deathmatch_mode,int advertised_bytes,int received_revision,
                        const char *loaded_name,int loaded_revision,int loaded_bytes) {
    return load_result>=0 && !incompatible && pre_change(received_name,mode,deathmatch_mode,
        advertised_bytes,received_revision,loaded_name,loaded_revision,loaded_bytes);
}
inline bool spawn_matches(bool accepted_receipt,const char *loaded_name,int loaded_revision,
                          int loaded_bytes,int mode,int deathmatch_mode) {
    return accepted_receipt && mode==deathmatch_mode && loaded_matches(loaded_name,loaded_revision,loaded_bytes);
}
inline const char *receipt_name(bool accepted_receipt) { return accepted_receipt?name():""; }
inline int receipt_revision(bool accepted_receipt) { return accepted_receipt?revision():0; }
}
#endif
