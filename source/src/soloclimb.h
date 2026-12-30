// Local movement over low, solid Blackwood cover. A deck, a player's head
// and an airborne target have no matching terrain floor under their feet.
namespace walker_climb
{
    enum { MAX_TOP = 8, PULL_MS = 900, DROP_MS = 450 };

    static bool support(const vec &p, float radius, float height)
    {
        if(height<0 || height>MAX_TOP) return false;
        for(int y=int(p.y-radius); y<=int(p.y+radius); ++y)
            for(int x=int(p.x-radius); x<=int(p.x+radius); ++x)
            {
                if(OUTBORD(x,y)) continue;
                const sqr *s = S(x,y);
                if(s->type==SPACE && fabsf(s->floor-height)<.05f && s->ceil-s->floor>=6) return true;
            }
        return false;
    }

    static bool approaching(const infected &w)
    {
        return ob_browser_map::checkpoint && w.kind==WALKER &&
            w.targetFloor>w.o.z-w.eyeheight+1.25f && vec(w.target).sub(w.o).sqrxy()<=12*12 &&
            support(w.target,1.1f,w.targetFloor);
    }

    // Probe only the failed movement increment. The body must fit at the
    // landing and along the exposed face, including below an overhang.
    static bool begin(infected &w, const vec &direction, float step, int now)
    {
        if(!ob_browser_map::checkpoint || w.kind!=WALKER) return false;
        const float feet = w.o.z-w.eyeheight;
        const bool up = approaching(w);
        if(!up && (feet<2 || !support(w.o,w.radius,feet))) return false;

        const vec start(w.o);
        w.o.add(vec(direction).mul(step));
        const bool blocked = collide(&w,true);
        vec end(w.o);
        w.o = start;
        const float top = end.z-w.eyeheight;
        if(blocked || !support(end,w.radius,top) || walker_grid::blocker(w,end,0,true)) return false;
        if(up ? top<=feet+1.25f || top>w.targetFloor+.05f : top>=feet-1.25f) return false;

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
