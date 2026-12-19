// Private to the embedded browser server. The client only receives its
// own faction's information and the locations of public opportunities.
#include "solorun.h"
namespace solo_run
{
    struct roundstate
    {
        int hub = -1, recon = -1, cache = -1, window = 0, stock = 0;
        int sounding = 0, ready = 0, pulse = 0, redirected = 0;
        bool secured[OUTBREAK_TEAM_COUNT+MAXCLIENTS] = {};
        interaction use[MAXCLIENTS];
    };
    static roundstate state;

    static int firstItem(int total)
    {
        return total - outbreak_layout::cache_sites*outbreak_layout::cache_size;
    }
    static bool reserved(int id)
    {
        return ob_browser_map::checkpoint && id >= firstItem(sg->sents.length()) && sg->sents.inrange(id);
    }
    static void log(const char *event, int who, int site, int value)
    {
        EM_ASM({ if(Module.onRunEvent) Module.onRunEvent($0,UTF8ToString($1),$2,$3,$4); },
               sg->gamemillis,event,who,site,value);
    }
    static void picked(int id, int cn);
    static bool take(bool held);
    static const char *prompt();
    static void publish(int now);
}
