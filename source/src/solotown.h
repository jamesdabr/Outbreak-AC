// Static, textured faces generated alongside the Solo town collision hulls.
// Use the same position, UV, light and texture slots as terrain strips.
namespace sololoot { void clipShot(const vec &, vec &); }
namespace solo_town
{
    struct batch
    {
        int texture, first, count;
        float x, y, radius;
    };
    static vector<batch> batches;
    static vector<vertex> vertices;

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

    static void load()
    {
        static_assert(sizeof(vertex)==24 && sizeof(batch)==24, "Town mesh layout");
        stream *file = openfile("town.mesh","rb");
        int n = 0, count = 0;
        if(!file || file->read(&n,4)!=4 || file->read(&count,4)!=4 ||
           n<1 || n>4096 || count<4 || count>500000 ||
           file->read(batches.pad(n),n*24)!=n*24 ||
           file->read(vertices.pad(count),count*24)!=count*24) fatal("Invalid town mesh");
        delete file;
        loopv(batches)
        {
            const batch &b = batches[i];
            if(b.texture<=0 || b.texture>=256 || b.first<0 || b.count<=0 || b.count%4 ||
               b.count>8192 || b.first>count-b.count) fatal("Invalid town material");
        }
    }

    static void draw()
    {
        if(batches.empty()) load();
        glDisable(GL_CULL_FACE);
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        loopv(batches)
        {
            const batch &b = batches[i];
            float dx = b.x-camera1->o.x, dy = b.y-camera1->o.y;
            if(dx*dx+dy*dy > (fog+b.radius)*(fog+b.radius)) continue;
            const vertex &v = vertices[b.first];
            glBindTexture(GL_TEXTURE_2D,lookupworldtexture(b.texture)->id);
            glVertexPointer(3,GL_FLOAT,sizeof(vertex),&v.x);
            glTexCoordPointer(2,GL_FLOAT,sizeof(vertex),&v.u);
            glColorPointer(4,GL_UNSIGNED_BYTE,sizeof(vertex),&v.r);
            glDrawArrays(GL_QUADS,0,b.count);
            solo_render::view.draws++;
        }
        glDisableClientState(GL_VERTEX_ARRAY);
        glDisableClientState(GL_COLOR_ARRAY);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glEnable(GL_CULL_FACE);
    }
}
