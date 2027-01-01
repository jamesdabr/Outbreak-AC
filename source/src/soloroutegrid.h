// Share Blackwood's six-unit grid between pursuit and the Director.
// At a crossing, keep every floor. Zero terminates each node-id + 1 chain.
namespace horde_routes
{
    enum { STEP = 6, SIDE = 172, LIMIT = 16 };
    static short grid[SIDE][SIDE], below[MAX_NODES];
    static void index()
    {
        memset(grid,0,sizeof(grid));
        loopi(nodecount)
        {
            int x=int(nodes[i].x)/STEP, y=int(nodes[i].y)/STEP;
            if(x<0 || x>=SIDE || y<0 || y>=SIDE) continue;
            below[i] = layered ? grid[x][y] : 0;
            grid[x][y] = i+1;
        }
    }
    template<class Visit> static void nearby(const vec &p, int span, Visit visit)
    {
        const int x=int(p.x)/STEP, y=int(p.y)/STEP;
        for(int i=max(0,x-span); i<=min(int(SIDE)-1,x+span); ++i)
            for(int j=max(0,y-span); j<=min(int(SIDE)-1,y+span); ++j)
                for(int n=grid[i][j]-1; n>=0; n=below[n]-1) visit(n);
    }
}
