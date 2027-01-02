"""Build the native decision fixture from the selected game sources."""
import os
import subprocess
import sys


def build(tmp, case, repo, sanitize=False, extra=None):
    sys.path.insert(0, str(repo))
    from tools.content import checkpoint
    src = repo/'source/src'
    # Pull complete declarations/functions between named boundaries. Fail on source drift.
    def emit(name, file, *pairs):
        source = (src/file).read_text()
        chunks = []
        for first, after in pairs:
            if source.count(first) != 1:
                raise ValueError(f"Missing or ambiguous source boundary in {file}: {first!r}")
            a = source.index(first)
            b = source.index(after, a+len(first))
            line = source.count('\n',0,a)+1
            chunks.append(f'#line {line} "{file}"\n'+source[a:b])
        (tmp/(name+'.inc')).write_text('\n'.join(chunks)+'\n')
    (tmp/'checkpoint_layout.h').write_text(checkpoint.layout())
    emit('vec','geom.h',('struct vec\n','static inline bool htcmp'))
    emit('ids','entity.h',('enum                            // static entity types','extern short entwraparound'),
         ('enum { GUN_KNIFE = 0','#define valid_weapon'))
    emit('life','server.h',('struct roundlife','bool outbreakextracted;'))
    emit('server','server.cpp',('static int betrayals[','static int solo_attacker'),
         ('int sololives(int cn)','#endif'),('static bool rescueteam(','void putoutbreakround('),
         ('bool outbreakfreshposition(const client *c)\n{','#ifdef OUTBREAK_BROWSER_SOLO'),
         ('static bool canassist(','\n\n'),
         ('static void stopassisting(client &h)\n{','\n\n'))
    emit('weapons','weapon.cpp',('static inline bool intersectcylinder(', '#ifdef OUTBREAK_BROWSER_SOLO'), ('bool infectedintersection(', 'void predator_actor::shot('))
    emit('contacts','physics.cpp',('static int survivorSlot(physent *body)', '#endif'),
         ('physent *hitplayer = NULL;', 'int cornertest('))
    emit('handling','solohandling.h',('kit kits[MAXCLIENTS];','// Handle both button edges'),
         ('void choose(int slot)', 'static void leave('),
         ('static bool reachable(', 'static void scavenge('), ('static void acquire(', 'void take(bool held)'),
         ('static void tick(client &c)', '// Small pickups'))
    emit('missions','solomissions.h',('static vec position(task t)','static void picked('),
         ('static bool open(task t,','static bool usable('))
    emit('director','outbreakdirector.h',('static bool enabled()','static void presence('))
    emit('brain','outbreaksolo.h',('enum { MAX_NODES','static void hearfire('),
         ('static void hearfire(', 'static void load('), ('static int nearest(const vec &foot)','static bool advance('))
    emit('actors','soloinfected.h',('enum { WALKER, STALKER','static bool apexused'),
         ('static bool available(client *c)\n{','static bool safesite('),
         ('struct pursuit\n','// Sight rays can clear'),
         ('static void wander(', 'static void moveinfected('))
    emit('pursuit','soloinfected.h',('static bool apexused, interceptExit;','static bool available(client *);'),
         ('static bool inreach(const infected &,','static void investigate(infected &,'),
         ('static void investigate(infected &w,','// A shot is a sound'),
         ('static void alertwalkers(', 'static void hurtinfected('),
         ('static int walkerNode(','// Wound speed persists'),
         ('static bool inreach(const infected &w,','static void bruteSound('))
    emit('movement','outbreaksolo.h',('static bool advance(farmhand_actor &actor,', 'static void driveescorts('))
    emit('control','solocontrol.h',('struct restraint\n','static void releasehold('))
    emit('grid','solopressure.h',('static int node(', 'static void sample('))
    emit('tree','outbreaksolo.h',('static bool hasrounds(client &c)','static void movefarmhand('))
    if extra:
        extra(tmp, emit)
    compiler = os.environ.get('CXX','g++')
    flags = ['-std=c++17','-O1','-g','-DOUTBREAK_BROWSER_SOLO','-I',str(src),'-I',str(tmp)]
    if sanitize:
        flags += ['-fsanitize=address,undefined','-fno-sanitize-recover=all','-fno-omit-frame-pointer','-no-pie']
    exe = tmp/'lab'
    subprocess.run([compiler,*flags,str(case),'-o',str(exe)],check=True)
    return exe
