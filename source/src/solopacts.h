#ifndef OUTBREAK_SOLO_PACTS_H
#define OUTBREAK_SOLO_PACTS_H

// Local Blackwood only. Engine team numbers are cosmetic in Rogues.
// Keep the pact symmetric, separate from betrayal penalties in Squads.
namespace solo_pacts
{
    // Slot zero belongs to the local player. The remaining 31 are CPUs.
    enum { PLAYERS = 32, RANGE = 32, HOSTILE_MS = 60000 };
    struct roster
    {
        int partner[PLAYERS], hostileUntil[PLAYERS][PLAYERS];
        roster() { reset(); }
        void reset()
        {
            for(int i=0;i<PLAYERS;i++)
            {
                partner[i]=-1;
                for(int j=0;j<PLAYERS;j++) hostileUntil[i][j]=0;
            }
        }
        static bool valid(int id) { return id>=0 && id<PLAYERS; }
        int mate(int id) const { return valid(id) ? partner[id] : -1; }
        int group(int id) const
        {
            int other=mate(id);
            return other>=0 && other<id ? other : id;
        }
        bool willing(int a, int b, int now) const
        {
            return valid(a) && valid(b) && a!=b && partner[a]<0 && partner[b]<0 &&
                   now>=hostileUntil[a][b];
        }
        bool join(int a, int b, int now)
        {
            if(!willing(a,b,now)) return false;
            partner[a]=b;
            partner[b]=a;
            return true;
        }
        int leave(int a)
        {
            int b=mate(a);
            if(b>=0) partner[a]=partner[b]=-1;
            return b;
        }
        // Return true only for the hit which actually dissolved a pact.
        bool hit(int a,int b,int now,int roundEnd)
        {
            if(!valid(a) || !valid(b) || a==b) return false;
            bool split=partner[a]==b;
            if(split) leave(a);
            int until=split ? roundEnd : now+HOSTILE_MS;
            if(until>hostileUntil[a][b]) hostileUntil[a][b]=hostileUntil[b][a]=until;
            return split;
        }
    };
}
#endif
