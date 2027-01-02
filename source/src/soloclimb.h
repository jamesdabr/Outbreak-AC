// Local movement over solid Blackwood terrain. A deck, a player's head
// and an airborne target have no matching terrain floor under their feet.
namespace walker_climb
{
    enum { MAX_PULL = 8, PULL_MS = 900, DROP_MS = 450, APPROACH = 18, FLANK = 12*horde_routes::STEP };

    static bool support(const vec &p, float radius, float height)
    {
        if(height<0) return false;
        for(int y=int(p.y-radius); y<=int(p.y+radius); ++y)
            for(int x=int(p.x-radius); x<=int(p.x+radius); ++x)
            {
                if(OUTBORD(x,y)) continue;
                const sqr *s = S(x,y);
                if(s->type==SPACE && fabsf(s->floor-height)<.05f && s->ceil-s->floor>=6) return true;
            }
        return false;
    }

    // Estimate the highest floor under the same footprint physics will use.
    // Only accept a continuous uphill line. Movement still checks the actual
    // hulls, other actors and the vertical sweep before committing a pull.
    static float grade(const infected &w, const vec &from, float feet, const vec &to, float cap,
                       float rise=MAX_PULL, vec *crest=NULL)
    {
        vec step = vec(to).sub(from);
        step.z = 0;
        const int count = max(1,int(ceilf(step.magnitude()*2)));
        step.div(float(count));
        vec p(from);
        loopi(count)
        {
            // Accumulated float error at an integer lip can move the
            // final footprint one cell and flip the next routing decision.
            if(i+1==count) p=to;
            else p.add(step);
            int top = -128, ceiling = 127;
            for(int y=int(p.y-w.radius); y<=int(p.y+w.radius); ++y)
                for(int x=int(p.x-w.radius); x<=int(p.x+w.radius); ++x)
                {
                    if(OUTBORD(x,y)) return -1;
                    const sqr *s = S(x,y);
                    if(s->type!=SPACE) return -1;
                    top = max(top,int(s->floor));
                    ceiling = min(ceiling,int(s->ceil));
                }
            if(top<feet || top>feet+rise || top>cap || ceiling-top<6) return -1;
            if(crest && top==cap && feet<cap) *crest=vec(p.x,p.y,cap);
            feet = top;
        }
        return feet;
    }

    // A straight climb from the nearest street may meet a sheer face.
    // A corner separates the entry onto the bank from the final ascent.
    enum { UNREACHABLE = -3, NORMAL = -2, DIRECT = -1 };
    struct entry
    {
        int node;
        vec corner;
    };

    struct approaches
    {
        vec target;
        entry first, alternate;
    };
    static approaches cache[SLOTS];
    static int used, cursor;
    struct overhang
    {
        vec foot;
        int until;
    };
    static overhang blocked[SLOTS], checked[SLOTS];
    static int lastBlock;
    static void reset()
    {
        used=cursor=lastBlock=0;
        loopi(SLOTS) blocked[i].until=checked[i].until=0;
    }

    // Only after a failed approach, check whether *any* Walker-sized
    // stance fits below this exact overhang. Ignore other bodies so that
    // temporary crowding cannot disqualify a reachable target.
    static void checkOverhang(const infected &w, int now)
    {
        const playerent *d=getclient(w.focus);
        const vec foot(w.target.x,w.target.y,w.targetFloor);
        overhang &recent=checked[w.focus];
        if(!d || !d->onfloor || (recent.until>now && recent.foot==foot) ||
           support(foot,d->radius,foot.z)) return;
        recent={foot,now+1000};
        physent probe;
        probe.type=ENT_CAMERA;
        probe.radius=w.radius;
        probe.eyeheight=w.eyeheight;
        probe.aboveeye=w.aboveeye;
        // Test the nearest point just inside each half-cell. Sampling
        // by angle can miss the only viable stance at a square corner.
        const float reach=infected::MELEE_REACH+d->radius, width=w.radius+d->radius;
        for(int y=int(2*(foot.y-reach)); y<=2*(foot.y+reach); ++y)
            for(int x=int(2*(foot.x-reach)); x<=2*(foot.x+reach); ++x)
            {
                probe.o=vec(clamp(foot.x,x*.5f+.001f,x*.5f+.499f),
                            clamp(foot.y,y*.5f+.001f,y*.5f+.499f),w.o.z);
                const float gap=vec(probe.o).sub(foot).sqrxy();
                if(gap>reach*reach || gap<width*width) continue;
                if(!collide(&probe,true) && fabsf(probe.o.z-w.o.z)<=1.25f) return;
            }
        // The point stays invalid only for this investigation window.
        // A step along the rail or a different target takes effect at once.
        lastBlock=now+30000;
        blocked[w.focus]={foot,lastBlock};
    }

    static bool ascent(const infected &w, const vec &from, float feet, const vec &target)
    {
        return grade(w,from,feet,target,target.z)>=target.z-1.25f;
    }

    // Immutable terrain and a common Walker footprint let the pack share
    // both positive and negative results. Never cache a live collision.
    static const approaches &entries(const infected &w, const vec &target)
    {
        loopi(used) if(cache[i].target==target) return cache[i];
        approaches &paths=cache[cursor];
        cursor=(cursor+1)%SLOTS;
        if(used<SLOTS) ++used;
        paths={target,{NORMAL,target},{NORMAL,target}};
        float best=APPROACH*APPROACH, second=best;
        auto offer=[&](int n, float d, const vec &corner)
        {
            if(d<best)
            {
                second=best;
                paths.alternate=paths.first;
                best=d;
                paths.first={n,corner};
            }
            else { second=d; paths.alternate={n,corner}; }
        };
        horde_routes::nearby(target,APPROACH/horde_routes::STEP,[&](int n)
        {
            if(nodes[n].z!=2) return;
            const float d=vec(nodes[n]).sub(target).sqrxy();
            if(d<second && ascent(w,nodes[n],0,target)) offer(n,d,target);
        });
        if(paths.first.node>=0 || target.z<=MAX_PULL) return paths;

        // A long cut may only expose the lower courses at its ends.
        // Try an entry across the lane then along the top. Restrict the
        // first leg to the width of a local approach.
        best=second=FLANK*FLANK;
        horde_routes::nearby(target,FLANK/horde_routes::STEP,[&](int n)
        {
            const vec &p=nodes[n];
            if(p.z!=2) return;
            const float d=vec(p).sub(target).sqrxy();
            if(d>=second) return;
            auto via=[&](vec corner)
            {
                if(vec(corner).sub(p).sqrxy()>APPROACH*APPROACH) return false;
                corner.z=grade(w,p,0,corner,target.z);
                if(corner.z<=0 || !ascent(w,corner,corner.z,target)) return false;
                offer(n,d,corner);
                return true;
            };
            if(!via(vec(p.x,target.y,0))) via(vec(target.x,p.y,0));
        });
        if(paths.first.node<0)
            horde_routes::nearby(target,FLANK/horde_routes::STEP,[&](int n)
            {
                if(nodes[n].z!=2) return;
                const float d=vec(nodes[n]).sub(target).sqrxy();
                // A diagonal ascent can pass a second street. Remember
                // the first point on top so a Walker on that side can
                // join the same climb without circling the entire block.
                vec crest(target);
                if(d<second && grade(w,nodes[n],0,target,target.z,MAX_PULL,&crest)>=target.z-1.25f)
                    offer(n,d,crest);
            });
        return paths;
    }

    static int approach(const infected &w, const vec &target, bool seen, vec &aim)
    {
        if(!ob_browser_map::checkpoint || w.kind!=WALKER) return NORMAL;
        const float feet=w.o.z-w.eyeheight, gap=vec(w.o).sub(target).sqrxy();
        if(sg->gamemillis<lastBlock && target.z>feet+1.25f)
            loopi(SLOTS) if(blocked[i].until>sg->gamemillis && blocked[i].foot==target) return UNREACHABLE;
        // A visible descent over shallow treads needn't route around the
        // entire hill. Reverse the sweep and permit ordinary steps only.
        if(seen && target.z<feet-1.25f && gap<=APPROACH*APPROACH &&
           support(w.o,w.radius,feet) && support(target,1.1f,target.z) &&
           grade(w,target,target.z,w.o,feet,1.25f)==feet) return DIRECT;
        if(target.z<=1.25f || !support(target,1.1f,target.z)) return NORMAL;
        if(gap<=APPROACH*APPROACH && ascent(w,w.o,feet,target)) return DIRECT;

        const approaches &paths=entries(w,target);
        const entry &path=paths.alternate.node>=0 && ((&w-&zombie(0))&1) ? paths.alternate : paths.first;
        if(path.node<0) return target.z>feet+MAX_PULL ? UNREACHABLE : NORMAL;
        if(target.z>MAX_PULL && gap>APPROACH*APPROACH && gap<=FLANK*FLANK &&
           (feet>0 || path.corner.z==target.z) && ascent(w,w.o,feet,target)) return DIRECT;
        const float join=path.corner.z==target.z ? APPROACH+horde_routes::STEP : APPROACH;
        if(path.corner!=target && vec(w.o).sub(path.corner).sqrxy()<=join*join &&
           grade(w,w.o,feet,path.corner,target.z)>=path.corner.z)
        {
            aim=path.corner;
            return DIRECT;
        }
        return path.node;
    }

    static bool uphill(const infected &w)
    {
        const float range=w.targetFloor>MAX_PULL ? FLANK : APPROACH;
        return w.waypoint<0 && w.targetFloor>w.o.z-w.eyeheight+1.25f &&
            vec(w.target).sub(w.o).sqrxy()<=range*range && support(w.target,1.1f,w.targetFloor);
    }

    // Probe only the failed movement increment. The body must fit at the
    // landing and along the exposed face, including below an overhang.
    static bool begin(infected &w, const vec &direction, float step, int now)
    {
        if(!ob_browser_map::checkpoint || w.kind!=WALKER) return false;
        const float feet = w.o.z-w.eyeheight;
        const bool up=uphill(w);
        if(!up && (feet<2 || !support(w.o,w.radius,feet))) return false;

        const vec start(w.o);
        w.o.add(vec(direction).mul(step));
        const bool blocked = collide(&w,true);
        vec end(w.o);
        w.o = start;
        const float top = end.z-w.eyeheight;
        if(blocked || !support(end,w.radius,top) || walker_grid::blocker(w,end,0,true)) return false;
        if(up ? top<=feet+1.25f || top>feet+MAX_PULL || top>w.targetFloor+.05f : top>=feet-1.25f) return false;

        // Check the entire vertical path before starting, including thin
        // obstacles between the start and the top of a tall vehicle.
        w.o = up ? start : end;
        const float ceiling = max(start.z,end.z);
        bool clear = true;
        const int samples = int(ceilf((ceiling-w.o.z)*2));
        loopi(samples)
        {
            const float z = ceiling-(samples-1-i)*.5f;
            w.o.z = z;
            if(collide(&w,false) || fabsf(w.o.z-z)>.01f) { clear = false; break; }
        }
        w.o = start;
        if(!clear) return false;

        // Find room to plant a boot beyond the lip. Stop short of the
        // survivor, the next crate, or a Walker already on top.
        if(up)
        {
            w.o = end;
            loopi(5)
            {
                if(!advance(w,direction,.2f) || w.o.z!=end.z || walker_grid::blocker(w,w.o,0,true)) break;
                end = w.o;
            }
            w.o = start;
        }

        w.climbFrom = start;
        w.climbTo = end;
        w.climbEnd = now+(up ? PULL_MS : DROP_MS);
        w.movingSince = w.turns = 0;
        w.waypoint = -1;
        w.animate(up ? ANIM_LAND : ANIM_CROUCH_WALK);
        return true;
    }

    // A shoulder beside a bank can block the diagonal step at street
    // height even when a pull straight up the face has a free landing.
    // Probe the two forward axes at most once per perception interval.
    static bool queued(infected &w, float step, int now)
    {
        if(!ob_browser_map::checkpoint || w.kind!=WALKER || w.targetFloor<=MAX_PULL || !uphill(w)) return false;
        const vec toward=vec(w.aim).sub(w.o);
        return (fabsf(toward.x)>.1f && begin(w,vec(toward.x>0 ? 1 : -1,0,0),step,now)) ||
               (fabsf(toward.y)>.1f && begin(w,vec(0,toward.y>0 ? 1 : -1,0),step,now));
    }

    static void update(infected &w, int now)
    {
        const bool up = w.climbTo.z>w.climbFrom.z;
        const float t = 1-clamp((w.climbEnd-now)/float(up ? PULL_MS : DROP_MS),0.f,1.f);
        // Lift before crossing the lip. On descent clear it before falling.
        const float pull = clamp((t-.10f)/.65f,0.f,1.f);
        const float lift = up ? pull*pull*(3-2*pull) : t*t;
        const float across = up ? max(0.f,(t-.75f)*4) : 1;
        const vec old(w.o);
        w.o = vec(w.climbTo).sub(w.climbFrom).mul(across).add(w.climbFrom);
        w.o.z = w.climbFrom.z + lift*(w.climbTo.z-w.climbFrom.z);
        // Another actor can move into the landing after the initial probe.
        const bool blocked = collide(&w,false) || walker_grid::blocker(w,w.o,0,true);
        if(blocked)
        {
            w.o = old;
            if(up && old.z>w.climbFrom.z && (old.z!=w.climbTo.z || collide(&w,true) || w.o.z!=old.z))
            {
                // The landing filled before we got a foothold. Drop back
                // down the same face, keeping the body in the crowd grid.
                w.o = old;
                w.climbTo = w.climbFrom;
                w.climbFrom = old;
                w.climbEnd = now+DROP_MS;
                w.animate(ANIM_CROUCH_WALK);
                return;
            }
            if(!up)
            {
                // When a fall is interrupted from below, keep the last
                // clear position and resume the descent as space opens.
                w.climbFrom = old;
                w.climbEnd = now+DROP_MS;
                return;
            }
        }
        walker_grid::relocate(w,old);
        if(blocked || t>=1)
        {
            w.climbEnd = w.think = 0;
            w.animate(ANIM_IDLE);
        }
    }
}
