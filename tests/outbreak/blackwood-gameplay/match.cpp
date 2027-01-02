// Only in the headless fixture. Let normal CPU decisions drive both local
// slots too. Keep the original four squads, starting gear and spawn rules.
extern "C" EMSCRIPTEN_KEEPALIVE int game_town(int index)
{
    if(index < 0 || index >= outbreak_layout::town_count) return 0;
    outbreak_layout::townplan() = index;
    return 1;
}

extern "C" EMSCRIPTEN_KEEPALIVE void game_bots()
{
    humanPlayers = 0;
}

// Sample after the timed step. Count new think deadlines and route goals,
// independent of action labels (which the Director coalesces).
extern "C" EMSCRIPTEN_KEEPALIVE void game_observe(int sample)
{
    static int nextThink[solo::SLOTS], target[solo::SLOTS], decisions, changes;
    loopv(clients)
    {
        const client &p = *clients[i];
        if(p.life.bleedend && p.life.helper >= 0 && p.life.started == sg->gamemillis)
            EM_ASM({ ++Module.channels; });
        const solo::brain &b = solo::minds[i];
        const int goal = solo::patrol[i].target;
        if(nextThink[i] != b.think && b.think > sg->gamemillis) ++decisions;
        if(target[i] != goal && goal >= 0) ++changes;
        nextThink[i] = b.think;
        target[i] = goal;
        if(!sample || !solo::available(clients[i])) continue;
        client *leader = solo::squadleader(*clients[i]);
        if(leader && leader != clients[i])
            EM_ASM({ Module.gap($0,$1,$2,$3 ? UTF8ToString($3) : "idle",!!$4); },
                   i, leader->clientnum, clients[i]->state.o.dist(leader->state.o), b.action, int(b.fallback >= 0));
    }
    if(sample) EM_ASM({ Module.work = ([$0,$1]); }, decisions, changes);
}
