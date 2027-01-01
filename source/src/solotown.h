// Static, textured faces generated alongside the Solo town collision hulls.
// Use the same position, UV, light and texture slots as terrain strips.
#include <GLES2/gl2.h>
#include <memory>

namespace sololoot { void clipShot(const vec &, vec &); }
namespace solo_town
{
    struct batch
    {
        int texture, first, count;
        float x, y, radius;
    };
    static vector<batch> batches;
    static std::unique_ptr<vertex[]> vertices;
    struct bounds { vec center; float halfxy, halfz; };
    static vector<bounds> boxes;
    static GLuint buffer = 0;

    // The skybox normally shows mountains through the far fog cutoff.
    // Blend the horizon into the same mist as the distant building faces.
    static void horizon(const float *fogc)
    {
        glDepthMask(GL_FALSE);
        glDisable(GL_TEXTURE_2D);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        loopj(2)
        {
            glBegin(GL_TRIANGLE_STRIP);
            loopi(33)
            {
                float x = cosf(i*PI/16), y = sinf(i*PI/16);
                glColor4f(fogc[0],fogc[1],fogc[2],j ? 0 : 1);
                glVertex3f(x,y,j ? -.48f : 1.f);
                glColor4f(fogc[0],fogc[1],fogc[2],1);
                glVertex3f(x,y,-.16f);
            }
            glEnd();
        }
        glColor4f(1,1,1,1);
        glDisable(GL_BLEND);
        glEnable(GL_CULL_FACE);
        glEnable(GL_TEXTURE_2D);
        glDepthMask(GL_TRUE);
    }

    void load()
    {
        if(!batches.empty()) return;
        static_assert(sizeof(vertex)==24 && sizeof(batch)==24, "Town mesh layout");
        stream *file = openfile("town.mesh","rb");
        int n = 0, count = 0;
        if(!file || file->read(&n,4)!=4 || file->read(&count,4)!=4 ||
           n<1 || n>4096 || count<4 || count>500000 ||
           file->read(batches.pad(n),n*24)!=n*24) fatal("Invalid town mesh");
        vertices.reset(new vertex[count]);
        const int bytes = count*sizeof(vertex);
        if(file->read(vertices.get(),bytes)!=bytes) fatal("Invalid town mesh");
        delete file;
        loopv(batches)
        {
            const batch &b = batches[i];
            if(b.texture<=0 || b.texture>=256 || b.first<0 || b.count<=0 || b.count%4 ||
               b.count>8192 || b.first>count-b.count) fatal("Invalid town material");
            if(!solo_render::view.squads) continue;
            // A single material can span several floors and extend past its
            // district. Bound the actual geometry once, including bridges.
            const vertex &first = vertices[b.first];
            vec lo(first.x,first.y,first.z), hi = lo;
            for(int j = b.first+1; j < b.first+b.count; ++j)
            {
                const vertex &v = vertices[j];
                lo.x = min(lo.x,v.x); lo.y = min(lo.y,v.y); lo.z = min(lo.z,v.z);
                hi.x = max(hi.x,v.x); hi.y = max(hi.y,v.y); hi.z = max(hi.z,v.z);
            }
            boxes.add(bounds{vec(lo).add(hi).mul(.5f), max(hi.x-lo.x,hi.y-lo.y)*.5f, (hi.z-lo.z)*.5f});
        }
        if(!solo_render::view.squads) return;

        // The mesh is immutable for the life of this browser map. Keep the
        // client arrays as a fallback only if WebGL cannot allocate its copy.
        glGenBuffers(1,&buffer);
        if(!buffer) return;
        glBindBuffer(GL_ARRAY_BUFFER,buffer);
        glBufferData(GL_ARRAY_BUFFER,bytes,vertices.get(),GL_STATIC_DRAW);
        GLint size = 0;
        glGetBufferParameteriv(GL_ARRAY_BUFFER,GL_BUFFER_SIZE,&size);
        glBindBuffer(GL_ARRAY_BUFFER,0);
        if(size==bytes) vertices.reset();
        else
        {
            glDeleteBuffers(1,&buffer);
            buffer = 0;
        }
    }

    // The engine can replace the GL context. Drop the old handle and let
    // the next draw repopulate the mesh from the current virtual map files.
    static void cleanup()
    {
        if(!solo_render::view.squads) return;
        if(buffer) glDeleteBuffers(1,&buffer);
        buffer = 0;
        vertices.reset();
        boxes.shrink(0);
        batches.shrink(0);
    }

    static void draw()
    {
        if(batches.empty()) load();
        solo_render::View &view = solo_render::view;
        const bool cull = view.active && view.squads;
        if(buffer) glBindBuffer(GL_ARRAY_BUFFER,buffer);
        glDisable(GL_CULL_FACE);
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        loopv(batches)
        {
            const batch &b = batches[i];
            float dx = b.x-camera1->o.x, dy = b.y-camera1->o.y;
            if(dx*dx+dy*dy > (fog+b.radius)*(fog+b.radius)) continue;
            if(cull)
            {
                const bounds &box = boxes[i];
                const vec &p = box.center;
                if(view.outside(p.x,p.y,p.z,box.halfxy,box.halfz)) continue;
            }
            // Legacy quad indices start at zero for each batch. Rebase the
            // three attributes, using byte offsets when the VBO is bound.
            const uintptr_t base = uintptr_t(vertices.get()) + b.first*sizeof(vertex);
            glBindTexture(GL_TEXTURE_2D,lookupworldtexture(b.texture)->id);
            glVertexPointer(3,GL_FLOAT,sizeof(vertex),(const void *)(base+offsetof(vertex,x)));
            glTexCoordPointer(2,GL_FLOAT,sizeof(vertex),(const void *)(base+offsetof(vertex,u)));
            glColorPointer(4,GL_UNSIGNED_BYTE,sizeof(vertex),(const void *)(base+offsetof(vertex,r)));
            glDrawArrays(GL_QUADS,0,b.count);
            ++view.draws;
            view.townVertices += b.count;
        }
        if(buffer) glBindBuffer(GL_ARRAY_BUFFER,0);
        glDisableClientState(GL_VERTEX_ARRAY);
        glDisableClientState(GL_COLOR_ARRAY);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glEnable(GL_CULL_FACE);
    }
}
