# Blackwood Solo weapon controls and renderer cache

- Lead Codex, owner-approved solo follow-up to MAIN-blackwood-weapon-hud-and-renderer at 6a9f1e46. No phase or ticket changes.
- Preserved the previous local solo work, .gitignore edits and question notes.
- Changed source/src/main.cpp and web/solo/{controls.cfg,index.html,README.md,build.py}. No network changes or new dependencies.

## Acceptance evidence

Linux, Emscripten 7.0.0, headless Chromium. Built with python3 -B web/solo/build.py /tmp/obweb/build-out and verified with --current and git diff --check. Launched the extracted local ZIP with bash Play.command. In Play solo hold W to reach a pistol. The HUD went from knife only to pistol and knife. Key 3, wheel up, wheel down and key 1 switched to knife, pistol, knife and pistol respectively. Key 2 without a rifle left the pistol equipped.

## Implementation status

The solo client exports two slot masks every five rendered frames. The strip is confined to Blackwood matches. It keeps an empty equipped gun visible until switched away. Both wheel directions use shiftweapon. The solo build matches the native Makefile flag for rendermodel.cpp only.

A separate test map placed a rifle on the first pistol pickup to exercise all three slots. Its game.wasm matched the packaged build byte for byte. The test map is excluded from the ZIP.

## Integration and questions

The owner mapped the original fault to vertmodel.h line 201. The Mac evidence file was unavailable here. A synthetic Wasm workload on the actual modelcache.h reproduced a stale list link with default optimization. The backlink contained 0x55555555, the test payload. With the native flag the same workload completed 500,000 allocations. This supports the mitigation but does not establish the exact cause of the 7:15 crash. No complete updated Mac round was run.

Save the following C++ block as /tmp/cache.cpp. Run from the repo root with Emscripten active.

```sh
em++ -std=gnu++11 -fsigned-char -O2 -Isource/src /tmp/cache.cpp -o /tmp/default.js && node /tmp/default.js
em++ -std=gnu++11 -fsigned-char -O2 -fno-strict-aliasing -Isource/src /tmp/cache.cpp -o /tmp/native.js && node /tmp/native.js
```

```cpp
#include <cstdio>
#include <cstring>
#include <cstdlib>
typedef unsigned char uchar;
#define DELETEA(x) delete[] x
#include "modelcache.h"
struct A : modelcacheentry<A> { int cur[3], prior[3]; float t; };
struct B : modelcacheentry<B> { int data[15]; };
static unsigned r=12;
unsigned rnd() { return r=r*1664525u+1013904223u; }
modelcache pool(2<<20);
modelcachelist<A> mesh[48];
modelcachelist<B> lights[48];
template<class T> T *put(modelcachelist<T>& l, int len) {
 int n=0;
 for(T* d=l.start();d!=l.end();d=d->next) {
  if(++n>20 || (uchar*)d<pool.buf || (uchar*)d>=pool.buf+pool.size || d->next->modelcacheentry<T>::prev!=d) {printf("seed %u length %d current %p pool %p next %p backlink %p\n",r,n,d,pool.buf,d->next,d->next->modelcacheentry<T>::prev); exit(2);}
 }
 T *d=pool.allocate<T>(len);
 if(!d) abort();
 if(n>=8)l.removelast();
 l.addfirst(d); memset(d->getdata(), 0x55, len);
 return d;
}
int main(){
 for(int i=0;i<250000;i++){
  unsigned k=rnd()%48; int verts=100+rnd()%1900;
  A *d=put(mesh[k],(verts+1)*12);
  d->locked=true;
  put(lights[k],verts*4);
  d->locked=false;
 }
 printf("passed 500000 allocations, seed %u\n",r);
}
```
