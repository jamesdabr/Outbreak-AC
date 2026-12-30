// Browser Squads only. The generator gives each infected rig a single skin,
// one MD3 surface and no tags. Other assets stay on the general model path.
namespace solo_render
{
    struct CrowdStream
    {
        // Equal strides avoid the legacy GL shim's planar attribute repack.
        // Bound both the 16-bit vertex offsets and temporary upload buffers.
        enum { VERTICES = 12288, INDICES = 65532 };
        struct Vertex { vec position; vertmodel::tcvert uv; uchar r,g,b,a; };
        Vertex vertices[VERTICES];
        ushort indices[INDICES];
        int count = 0, used = 0;

        void flush()
        {
            if(!used) return;
            glVertexPointer(3,GL_FLOAT,sizeof(Vertex),&vertices[0].position.x);
            glTexCoordPointer(2,GL_FLOAT,sizeof(Vertex),&vertices[0].uv.u);
            glColorPointer(4,GL_UNSIGNED_BYTE,sizeof(Vertex),&vertices[0].r);
            glDrawRangeElements(GL_TRIANGLES,0,count-1,used,GL_UNSIGNED_SHORT,indices);
            xtraverts += used;
            count = used = 0;
        }

        void append(vertmodel::part &part, vertmodel::mesh &mesh, batchedmodel &b)
        {
            animstate as;
            vertmodel::anpos cur, prev;
            float blend = 0;
            bool interpolate = false;
            if(!part.samplepose(b.anim,b.varseed,b.speed,b.basetime,b.d,as,cur,prev,interpolate,blend)) return;
            vertmodel::dyncacheentry *pose = mesh.gendynverts(as,cur,interpolate ? &prev : NULL,blend);
            if(!pose) return;
            if(count+mesh.numverts>VERTICES || used+3*mesh.numtris>INDICES) flush();

            // Bake each model transform and its own lighting into this draw.
            // The animated pose cache is shared and must remain unmodified.
            glmatrixf matrix;
            md3::transform(matrix,b.o,b.roll,b.yaw,b.pitch);
            const vec *positions = pose->verts();
            Wounds *marks = b.d->wounds;
            if(marks) marks->project(matrix,positions,mesh.numverts);
            const int x = int(b.o.x), y = int(b.o.y);
            const sqr *light = OUTBORD(x,y) ? NULL : S(x,y);
            const int red = light ? light->r : 255, green = light ? light->g : 255, blue = light ? light->b : 255;
            loopi(mesh.numverts)
            {
                const vec &p = positions[i];
                Vertex &v = vertices[count+i];
                v.position = vec(matrix.transformx(p),matrix.transformy(p),matrix.transformz(p));
                v.uv = mesh.tcverts[i];
                const int shade = marks ? 255-marks->tint[i] : 255;
                v.r = red;
                v.g = green*shade/255;
                v.b = blue*shade/255;
                v.a = 255;
            }
            loopi(mesh.numtris) loopj(3) indices[used++] = count+mesh.tris[i].vert[j];
            count += mesh.numverts;
            b.d->lastrendered = lastmillis;
        }
    };

    static bool drawCrowd(modelbatch &group)
    {
        if(!(group.batched[0].anim&ANIM_INFECTED) || stenciling || group.m->type()!=MDL_MD3) return false;
        md3 &model = *static_cast<md3 *>(group.m);
        if(!model.loaded || model.cullface || model.vertexlight || model.alphablend || model.hasshadows() ||
           model.parts.length()!=1) return false;
        vertmodel::part &part = *model.parts[0];
        if(part.numtags || part.meshes.length()!=1) return false;
        vertmodel::mesh &mesh = *part.meshes[0];
        if(mesh.numverts<=0 || mesh.numverts>CrowdStream::VERTICES ||
           mesh.numtris<=0 || mesh.numtris>CrowdStream::INDICES/3) return false;
        loopv(group.batched)
        {
            const batchedmodel &b = group.batched[i];
            if(!(b.anim&ANIM_INFECTED) || !b.d || b.tex || b.attached>=0 || b.scale!=1 ||
               (b.anim&(ANIM_NOSKIN|ANIM_TRANSLUCENT|ANIM_MIRROR))) return false;
        }

        static CrowdStream stream;
        glBindTexture(GL_TEXTURE_2D,mesh.skin->id);
        const bool alpha = mesh.skin->bpp==32 && model.alphatest>0;
        if(alpha) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER,model.alphatest); }
        glDisable(GL_CULL_FACE);
        glEnableClientState(GL_VERTEX_ARRAY);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glEnableClientState(GL_COLOR_ARRAY);
        loopv(group.batched) stream.append(part,mesh,group.batched[i]);
        stream.flush();
        glDisableClientState(GL_COLOR_ARRAY);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glDisableClientState(GL_VERTEX_ARRAY);
        glEnable(GL_CULL_FACE);
        if(alpha) glDisable(GL_ALPHA_TEST);
        glColor4f(1,1,1,1);
        return true;
    }
}
