// main.cpp: initialisation & main loop

#include "browser_map_profile.h"
#include "cube.h"
#ifdef OUTBREAK_BROWSER_SOLO
#include "solorender.h"
#include "outbreaklayout.h"
#include "sololoot.h"
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#include <emscripten/html5.h>
#include <unistd.h>

#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
#include "browsernet.h"
static bool browsernetworkstarted = false, browsernetworkclosing = false;
static unsigned browsernetworknextframe = 0;
static void browsernetworkfinish(void *)
{
    // A yielded callback is outside any active native packet-parser stack.
    browsernet_frame(browsernetworknextframe);
}
#endif

static bool browserrunning = false, browserresetdelta = true;
static bool browserfocused = true, browservisible = true;
static bool browserlocked = false, browserlockpending = false;
static void browserstop();
static const char *browserphase = "loading";
static int browserrenderedframes = 0;
static void browserpublish(const char *error = NULL);
static void browserrendered();
#endif

void cleanup(char *msg)         // single program exit point;
{
#ifdef __EMSCRIPTEN__
    browserstop(); // cancel before any engine/SDL resources are destroyed
#endif
    if(clientlogfile) clientlogfile->fflush();
    if(!msg)
    {
        cleanupclient();
        audiomgr.soundcleanup();
#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
        // This profile owns no embedded server, including failure cleanup.
#else
        cleanupserver();
#endif
    }
    SDL_ShowCursor(SDL_TRUE);
    SDL_SetRelativeMouseMode(SDL_FALSE);
    if(msg)
    {
        #ifdef WIN32
        MessageBox(NULL, msg, "AssaultCube fatal error", MB_OK|MB_SYSTEMMODAL|MB_ICONERROR);
        #else
        printf("%s", msg);
        #endif
        if(clientlogfile)
        {
            clientlogfile->printf("%s\n", msg);
            dumpexecutionstack(clientlogfile);
        }
    }
    SDL_Quit();
}

VAR(resetcfg, 0, 0, 1);

void quit()                     // normal exit
{
#ifdef __EMSCRIPTEN__
    browserstop();
    cleanup(NULL);
    inmainloop = false;
    popscontext();
    DELETEP(clientlogfile);
    return; // no inherited onQuit scripts, profile writes or unload-save promise
#else
    if(clientlogfile) clientlogfile->fflush();
    const char *onquit = getalias("onQuit");
    setcontext("hook", "onQuit");
    if(onquit && onquit[0]) execute(onquit);
    resetcontext();
    alias("onQuit", "");
    alias("mapstartonce", "");
    extern void writeinitcfg();
    writeinitcfg();
    writeservercfg();
    writepcksourcecfg();
    if(resetcfg) deletecfg();
    else writecfg();
    savehistory();
    writemapmodelattributes();
    entropy_save();
    writeallxmaps();
    cleanup(NULL);
    popscontext();
    DELETEP(clientlogfile);
    exit(EXIT_SUCCESS);
#endif
}
COMMAND(quit, "");

void fatal(const char *s, ...)    // failure exit
{
    static int errors = 0;
    errors++;

    if(errors <= 2)
    {
        defvformatstring(msg,s,s);
        if(errors <= 1)
        {
            defvformatstring(msg,s,s);
            defformatstring(msgerr)("%s (%s)\n", msg, SDL_GetError());
#ifdef __EMSCRIPTEN__
            browserphase = "error";
            browserpublish(msgerr);
#endif
            cleanup(msgerr);
        }
        else puts(msg);
    }
    DELETEP(clientlogfile);
    exit(EXIT_FAILURE);
}

static int initing = NOT_INITING;
static bool restoredinits = false;

bool initwarning(const char *desc, int level, int type)
{
    if(initing < level)
    {
        addchange(desc, type);
        return true;
    }
    return false;
}

SDL_Window *screen = NULL;
SDL_GLContext glcontext = 0;

VAR(screenw, 1, 0, 0);   // actual current resolution of screen/window
VAR(screenh, 1, 0, 0);
#define SCR_MINW 320
#define SCR_MINH 200
#define SCR_MAXW 10000
#define SCR_MAXH 10000
VARF(scr_w, SCR_MINW, -1, SCR_MAXW, initwarning("screen resolution")); // screen or window resolution, except for "fullscreen desktop" mode
VARF(scr_h, SCR_MINH, -1, SCR_MAXH, initwarning("screen resolution"));
VARF(depthbits, 0, 0, 32, initwarning("depth-buffer precision"));
VARF(stencilbits, 0, 0, 32, initwarning("stencil-buffer precision"));
VARF(fsaa, -1, -1, 16, initwarning("anti-aliasing"));
VARF(vsync, -1, -1, 1, initwarning("vertical sync"));

VAR(desktopw, 1, 0, 0); // resolution of desktop (assumed to be maximum resolution)
VAR(desktoph, 1, 0, 0);

#ifdef WIN32
// SDL_WarpMouseInWindow behaves erratically on Windows, so force relative mouse instead.
VARN(relativemouse, userelativemouse, 1, 1, 0);
#else
VARNP(relativemouse, userelativemouse, 0, 1, 1);
#endif

static bool shouldgrab = false, grabinput = false, minimized = false, centerwindow = true, canrelativemouse = true, relativemouse = false;

#ifdef SDL_VIDEO_DRIVER_X11
VAR(sdl_xgrab_bug, 0, 0, 1);
#endif

void inputgrab(bool on, bool delay = false)
{
#ifdef __EMSCRIPTEN__
    // Startup, focus, mouse motion and fullscreen changes must never request lock.
    // Only the direct browser gesture handler below may do that.
    shouldgrab = false;
    if(!on)
    {
        if(browserlocked || browserlockpending) emscripten_exit_pointerlock();
        browserlocked = browserlockpending = false;
    }
    grabinput = relativemouse = on && browserrunning && browserfocused && browservisible && browserlocked;
#ifdef OUTBREAK_BROWSER_SOLO
    if(!grabinput && player1 && player1->scoping) setscope(false);
#endif
    SDL_ShowCursor(grabinput ? SDL_FALSE : SDL_TRUE);
#else
#ifdef SDL_VIDEO_DRIVER_X11
    bool wasrelativemouse = relativemouse;
#endif
    if (on)
    {
        SDL_ShowCursor(SDL_FALSE);
        if (canrelativemouse && userelativemouse)
        {
            if (SDL_SetRelativeMouseMode(SDL_TRUE) >= 0)
            {
                SDL_SetWindowGrab(screen, SDL_TRUE);
                relativemouse = true;
            }
            else
            {
                SDL_SetWindowGrab(screen, SDL_FALSE);
                canrelativemouse = false;
                relativemouse = false;
            }
        }
    }
    else
    {
        SDL_ShowCursor(SDL_TRUE);
        if (relativemouse)
        {
            SDL_SetWindowGrab(screen, SDL_FALSE);
            SDL_SetRelativeMouseMode(SDL_FALSE);
            relativemouse = false;
        }
    }
    shouldgrab = delay;

#ifdef SDL_VIDEO_DRIVER_X11
    if ((relativemouse || wasrelativemouse) && sdl_xgrab_bug)
    {
        // Workaround for buggy SDL X11 pointer grabbing
        union { SDL_SysWMinfo info; uchar buf[sizeof(SDL_SysWMinfo) + 128]; };
        SDL_GetVersion(&info.version);
        if (SDL_GetWindowWMInfo(screen, &info) && info.subsystem == SDL_SYSWM_X11)
        {
            if (relativemouse)
            {
                uint mask = ButtonPressMask | ButtonReleaseMask | PointerMotionMask | FocusChangeMask;
                XGrabPointer(info.info.x11.display, info.info.x11.window, True, mask, GrabModeAsync, GrabModeAsync, info.info.x11.window, None, CurrentTime);
            }
            else XUngrabPointer(info.info.x11.display, CurrentTime);
        }
    }
#endif
#endif
}


void setfullscreen(bool enable)
{
    if(!screen) return;
    if(enable == !(SDL_GetWindowFlags(screen) & SDL_WINDOW_FULLSCREEN))
    {
        extern int fullscreendesktop;
        SDL_SetWindowFullscreen(screen, enable ? (fullscreendesktop ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_FULLSCREEN) : 0);
        inputgrab(grabinput = enable || grabinput);
        if(!enable) SDL_SetWindowSize(screen, scr_w, scr_h);
        if(!enable && centerwindow) SDL_SetWindowPosition(screen, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
}

VARF(fullscreen, 0, 1, 1, setfullscreen(fullscreen != 0));

void resetfullscreen()
{
    setfullscreen(false);
    setfullscreen(true);
}

VARF(fullscreendesktop, 0, 1, 1, if(fullscreen) resetfullscreen());

SVARFP(lang, "en", filterlang(lang, lang));

void writeinitcfg()
{
    if(!restoredinits) return;
    filerotate("config/init", "cfg", CONFIGROTATEMAX); // keep five old init config sets
    stream *f = openfile(path("config/init.cfg", true), "w");
    if(!f) return;
    f->printf("// automatically written on exit, DO NOT MODIFY\n// modify settings in game\n");
    f->printf("fullscreen %d\n", fullscreen);
    f->printf("fullscreendesktop %d\n", fullscreendesktop);
    f->printf("scr_w %d\n", scr_w);
    f->printf("scr_h %d\n", scr_h);
    f->printf("depthbits %d\n", depthbits);
    f->printf("stencilbits %d\n", stencilbits);
    f->printf("fsaa %d\n", fsaa);
    f->printf("vsync %d\n", vsync);
    extern int audio, soundchannels, igraphdefaultframetime;
    f->printf("audio %d\n", audio > 0 ? 1 : 0);
    f->printf("soundchannels %d\n", soundchannels);
    f->printf("igraphdefaultframetime %d\n", igraphdefaultframetime);
    if(lang && *lang) f->printf("lang %s\n", lang);
    extern void writezipmodconfig(stream *f);
    writezipmodconfig(f);
    delete f;
}

#if 0
VARP(highprocesspriority, 0, 1, 1);

void setprocesspriority(bool high)
{
#if defined(WIN32) && !defined(_DEBUG)
    SetPriorityClass(GetCurrentProcess(), high && highprocesspriority && fullscreen ? HIGH_PRIORITY_CLASS : NORMAL_PRIORITY_CLASS);
#endif
}
#endif

VARP(pngcompress, 0, 9, 9);

void writepngchunk(stream *f, const char *type, const void *data = NULL, uint len = 0)
{
    f->putbig<uint>(len);
    f->write(type, 4);
    if(data) f->write(data, len);

    uint crc = crc32(0, Z_NULL, 0);
    crc = ~crc32(crc, (const Bytef *)type, 4);
    if(data) loopi(len) enet_crc32_inc(&crc, ((const uchar *)data)[i]);
    f->putbig<uint>(~crc);
}

int save_png(const char *filename, SDL_Surface *image)
{
    uchar *data = (uchar *)image->pixels;
    int iw = image->w, ih = image->h, pitch = image->pitch;

    stream *f = openfile(filename, "wb");
    if(!f) { conoutf("could not write to %s", filename); return -1; }
    const char *scores = asciiscores(true);

    uchar signature[] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    f->write(signature, sizeof(signature));

    struct pngihdr
    {
        uint width, height;
        uchar bitdepth, colortype, compress, filter, interlace;
    } ihdr = { bigswap<uint>(iw), bigswap<uint>(ih), 8, 2, 0, 0, 0 };
    writepngchunk(f, "IHDR", (uchar *)&ihdr, 13);

    int idat = f->tell();
    uint len = 0;
    f->write("\0\0\0\0IDAT", 8);
    uint crc = crc32(0, Z_NULL, 0);
    crc = crc32(crc, (const Bytef *)"IDAT", 4);

    z_stream z;
    z.zalloc = NULL;
    z.zfree = NULL;
    z.opaque = NULL;

    if(deflateInit(&z, pngcompress) != Z_OK)
        goto error;

    uchar buf[1<<12];
    z.next_out = (Bytef *)buf;
    z.avail_out = sizeof(buf);

    loopi(ih)
    {
        uchar filter = 0;
        loopj(2)
        {
            z.next_in = j ? (Bytef *)data + i*pitch : (Bytef *)&filter;
            z.avail_in = j ? iw*3 : 1;
            while(z.avail_in > 0)
            {
                if(deflate(&z, Z_NO_FLUSH) != Z_OK) goto cleanuperror;
                #define FLUSHZ do { \
                    int flush = sizeof(buf) - z.avail_out; \
                    crc = crc32(crc, buf, flush); \
                    len += flush; \
                    f->write(buf, flush); \
                    z.next_out = (Bytef *)buf; \
                    z.avail_out = sizeof(buf); \
                } while(0)
                FLUSHZ;
            }
        }
    }

    for(;;)
    {
        int err = deflate(&z, Z_FINISH);
        if(err != Z_OK && err != Z_STREAM_END) goto cleanuperror;
        FLUSHZ;
        if(err == Z_STREAM_END) break;
    }

    deflateEnd(&z);

    f->seek(idat, SEEK_SET);
    f->putbig<uint>(len);
    f->seek(0, SEEK_END);
    f->putbig<uint>(crc);

    writepngchunk(f, "tEXt", "\123o\165rc\145\0\101ss\141" "\165\154\164\103\165\142\145", 18);
    writepngchunk(f, "tEXt", scores - 8, strlen(scores) + 8);
    writepngchunk(f, "IEND");

    delete f;
    return 0;

cleanuperror:
    deflateEnd(&z);

error:
    delete f;

    return -1;
}

#include "jpegenc.h"

void mapscreenshot(const char *imagepath, bool mapshot, int fileformat, float scale, int height, int quality)
{
#ifdef __EMSCRIPTEN__
    if(mapshot)
    {
        conoutf("Browser mapshot is unavailable: minimap texture readback is unsupported. No image was written.");
        return;
    }
#endif
    extern int minimaplastsize;
    int src_w = mapshot ? minimaplastsize : screenw;
    int src_h = mapshot ? minimaplastsize : screenh;
    int dst_w = mapshot ? src_w : src_w * scale, img_w = dst_w;
    int dst_h = mapshot ? src_h : src_h * scale, img_h = dst_h;
    if(height)
    { // create 4:3 of exact height
        if(dst_w >= (dst_h * 4) / 3)
        { // 4:3 or wider: crop width
            dst_w = (src_w * height) / src_h;
            img_h = dst_h = height;
            img_w = (img_h * 4) / 3;
        }
        else
        { // probably 5:4: crop height
            img_h = height;
            dst_w = img_w = (img_h * 4) / 3;
            dst_h = (src_h * dst_w) / src_w;
        }
    }

    SDL_Surface *image = creatergbsurface(img_w, img_h);
    if(!image) return;

    int tmpdstsize = dst_w * dst_h * 3, tmpdstpitch = dst_w * 3;
    uchar *tmpdst = new uchar[tmpdstsize], *dst = (uchar *)image->pixels;

#ifndef __EMSCRIPTEN__
    if(mapshot)
    {
        extern GLuint minimaptex;
        if(minimaptex)
        {
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glBindTexture(GL_TEXTURE_2D, minimaptex);
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RGB, GL_UNSIGNED_BYTE, tmpdst);
        }
        else
        {
            conoutf("no mapshot prepared!");
            SDL_FreeSurface(image);
            delete[] tmpdst;
            return;
        }
        loopi(img_h)
        { // copy image
            memcpy(dst, &tmpdst[tmpdstpitch * i], image->pitch);
            dst += image->pitch;
        }
    }
    else
#endif
    {
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        if(src_w != dst_w || src_h != dst_h)
        { // scale image
            uchar *tmpsrc = new uchar[src_w * src_h * 3];
            glReadPixels(0, 0, src_w, src_h, GL_RGB, GL_UNSIGNED_BYTE, tmpsrc);
            scaletexture(tmpsrc, src_w, src_h, 3, tmpdst, dst_w, dst_h);
            delete[] tmpsrc;
        }
        else glReadPixels(0, 0, dst_w, dst_h, GL_RGB, GL_UNSIGNED_BYTE, tmpdst);
        int crop_w = height ? ((dst_w - img_w) / 2) * 3 : 0;
        int crop_h = height ? (dst_h - img_h) / 2 : 0;
        loopirev(img_h)
        { // flip image
            memcpy(dst, &tmpdst[tmpdstpitch * (i + crop_h) + crop_w], image->pitch);
            dst += image->pitch;
        }
    }
    entropy_add_block(tmpdst, tmpdstsize);
    delete[] tmpdst;
    if(!mapshot && imagepath) audiomgr.playsound(S_CAMERA);

    switch(fileformat)
    {
        case 0: // bmp
        {
            stream *file = openfile(imagepath, "wb");
            if(!file) conoutf("failed to create: %s", imagepath);
            else
            {
                SDL_SaveBMP_RW(image, file->rwops(), 1);
                delete file;
            }
            break;
        }
        case 1: // jpeg
        {
            jpegenc jpegencoder;
            jpegencoder.encode(imagepath, image, quality, asciiscores(true));
            break;
        }
        case 2: // png
            if(save_png(imagepath, image) < 0) conoutf("\f3Error saving png file");
            break;
    }

    SDL_FreeSurface(image);
}

FVARP(screenshotscale, 0.1f, 1.0f, 1.0f);
VARP(jpegquality, 10, 85, 100);  // best: 100 - good: 85 [default] - bad: 70 - terrible: 50
VARP(screenshottype, 0, 1, 2);

const char *getscrext()
{
    const char *screxts[] = { ".bmp", ".jpg", ".png" };
    return screxts[screenshottype % 3];
}
COMMANDF(getscrext, "", () { result(getscrext()); });

void screenshot(const char *filename)
{
    static string buf;
    if(filename && filename[0]) formatstring(buf)("screenshots/%s%s", filename, getscrext());
    else if(getclientmap()[0]) formatstring(buf)("screenshots/%s_%s_%s%s", timestring(), behindpath(getclientmap()), modestr(gamemode, true), getscrext());
    else formatstring(buf)("screenshots/%s%s", timestring(), getscrext());
    path(buf);
    mapscreenshot(buf, false, screenshottype, screenshotscale, 0, jpegquality);
}
COMMAND(screenshot, "s");

void mapshot()
{
    defformatstring(buf)("screenshots" PATHDIVS "mapshot_%s_%s%s", behindpath(getclientmap()), timestring(), getscrext());
    mapscreenshot(buf, true, screenshottype, screenshotscale, 0, jpegquality);
}
COMMAND(mapshot, "");

void screenshotpreview(int *res)
{
    static int lastres = 240;
    defformatstring(buf)("packages" PATHDIVS "maps" PATHDIVS "%spreview" PATHDIVS "%s.jpg", securemapcheck(getclientmap(), false) ? "official" PATHDIVS : "", behindpath(getclientmap()));
    mapscreenshot(buf, false, 1, 1.0f, (lastres = clamp(((*res ? *res : lastres) / 48) * 48, 144, 480)), 80);
    reloadtexture(*textureload(buf, 3));
}
COMMAND(screenshotpreview, "i");

bool needsautoscreenshot = false;

void updatescreensize()
{
    SDL_GetWindowSize(screen, &screenw, &screenh);
    if(screenh < 1) screenh = 1;
    VIRTW = screenw * VIRTH / screenh;
    glViewport(0, 0, screenw, screenh);
}

void screenres(int w, int h)
{
    if(!screen) return;
    scr_w = clamp(w, SCR_MINW, SCR_MAXW);
    scr_h = clamp(h, SCR_MINH, SCR_MAXH);
    if(fullscreendesktop)
    {
        scr_w = min(scr_w, desktopw);
        scr_h = min(scr_h, desktoph);
    }
    if(!(SDL_GetWindowFlags(screen) & SDL_WINDOW_FULLSCREEN)) SDL_SetWindowSize(screen, scr_w, scr_h);
    else if(!fullscreendesktop) initwarning("screen resolution");
}
#if defined(WIN32) || defined(__APPLE__) || !defined(WIN32)
void setresdata(char *s, enet_uint32 c)
{
    extern hashtable<char *, enet_uint32> &resdata;
    resdata[newstring(s)] = c;
}
#endif

COMMANDF(screenres, "ii", (int *w, int *h) { screenres(*w, *h); });

int setgamma(int newgamma) // replacement for SDL_SetGamma
{
    return screen ? SDL_SetWindowBrightness(screen, newgamma/100.0f) : -1;
}

static int curgamma = 100;

VARNFP(gamma, vgamma, 30, 100, 300,
{
    if(vgamma != curgamma)
    {
        if(setgamma(vgamma) == -1) conoutf("Could not set gamma: %s", SDL_GetError());
        curgamma = vgamma;
    }
});

void restoregamma()
{
    if(curgamma != 100)
    {
        setgamma(100);
        setgamma(curgamma);
    }
}

void getdisplayresolutions()
{
    string res = "";
    int lh = 0, lw = 0, n = SDL_GetNumDisplayModes(0);
    SDL_DisplayMode mode;
    loopi(n)
    {
        if(SDL_GetDisplayMode(0, i, &mode) == 0 && lw != mode.w && lh != mode.h) concatformatstring(res, "%s%d %d", *res ? " " : "", (lw = mode.w), (lh = mode.h));
    }
    result(res);
}
COMMAND(getdisplayresolutions, "");

void setupscreen(int &useddepthbits, int &usedfsaa)
{
    if(glcontext)
    {
        SDL_GL_DeleteContext(glcontext);
        glcontext = NULL;
    }
    if(screen)
    {
        SDL_DestroyWindow(screen);
        screen = NULL;
    }

    SDL_Rect desktop;
    if(SDL_GetDisplayBounds(0, &desktop) < 0) fatal("failed querying desktop bounds: %s", SDL_GetError());
    desktopw = desktop.w;
    desktoph = desktop.h;
    if(scr_w < 0 || scr_h < 0) { scr_w = desktopw; scr_h = desktoph; } // first run: set to fullscreen res

    int modes = SDL_GetNumDisplayModes(0);
#ifdef OUTBREAK_BROWSER_SOLO
    // Blackwood uses a CSS-sized 16:9 stage with a fixed render target.
    // SDL otherwise overrides the chosen pixel budget with the window size.
    if(ob_browser_map::checkpoint) modes = 0;
#endif
    if(modes >= 1)
    {
        bool hasmode = false;
        SDL_DisplayMode mode;
        loopi(modes)
        {
            if(SDL_GetDisplayMode(0, i, &mode) == 0 && scr_w <= mode.w && scr_h <= mode.h) { hasmode = true; break; }
        }
        if(!hasmode && SDL_GetDisplayMode(0, 0, &mode) == 0) { scr_w = mode.w; scr_h = mode.h; }

    }
    int winw = fullscreen && fullscreendesktop ? desktopw : scr_w;
    int winh = fullscreen && fullscreendesktop ? desktoph : scr_h;

    int flags = SDL_WINDOW_RESIZABLE;
#ifdef OUTBREAK_BROWSER_SOLO
    if(ob_browser_map::checkpoint) flags &= ~SDL_WINDOW_RESIZABLE;
#endif
    if(fullscreen) flags |= fullscreendesktop ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_FULLSCREEN;

    static int configs[] =
    {
        0x7, /* try everything */
        0x6, 0x5, 0x3, /* try disabling one at a time */
        0x4, 0x2, 0x1, /* try disabling two at a time */
        0 /* try disabling everything */
    };
    int config = 0;
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
    if(!depthbits) SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 16);
    if(!fsaa)
    {
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
    }
    loopi(sizeof(configs)/sizeof(configs[0]))
    {
        config = configs[i];
        if(!depthbits && config&1) continue;
        if(!stencilbits && config&2) continue;
        if(fsaa<=0 && config&4) continue;
        if(depthbits) SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, config&1 ? depthbits : 16);
        if(stencilbits)
        {
            SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, config&2 ? stencilbits : 0);
            hasstencil = (config&2)!=0;
        }
        else hasstencil = false;
        if(fsaa>0)
        {
            SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, config&4 ? 1 : 0);
            SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, config&4 ? fsaa : 0);
        }
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        screen = SDL_CreateWindow("AssaultCube",
            SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
            winw, winh,
            SDL_WINDOW_OPENGL | flags);
        if(screen)
        {
            glcontext = SDL_GL_CreateContext(screen);
            if(glcontext) break;
            SDL_DestroyWindow(screen);
        }
    }
    if(!screen) fatal("Unable to create OpenGL screen");
    else
    {
        if(depthbits && (config&1)==0) conoutf("%d bit z-buffer not supported - disabling", depthbits);
        if(stencilbits && (config&2)==0) conoutf("%d bit stencil buffer not supported - disabling", stencilbits);
        if(fsaa>0 && (config&4)==0) conoutf("%dx anti-aliasing not supported - disabling", fsaa);
    }

    if(vsync>=0) SDL_GL_SetSwapInterval(vsync);

    updatescreensize();

    inputgrab(grabinput = fullscreen ? true : false);

    useddepthbits = config&1 ? depthbits : 0;
    usedfsaa = config&2 ? fsaa : 0;
}

extern int hirestextures;

void resetgl()
{
    clearchanges(CHANGE_GFX);

    loadingscreen();

    extern void cleanupparticles();
    extern void cleanupmodels();
    extern void cleanuptextures();
    extern void cleanuptmus();
    extern void cleanupgl();
    cleanupparticles();
    cleanupmodels();
    cleanuptextures();
    cleanuptmus();
    cleanupgl();
    uniformtexres = !hirestextures;
    c2skeepalive();

    int useddepthbits = 0, usedfsaa = 0;
    setupscreen(useddepthbits, usedfsaa);
    gl_init(screenw, screenh, useddepthbits, usedfsaa);

    extern void reloadfonts();
    extern Texture *startscreen;
    c2skeepalive();
    if(!reloadtexture(*notexture) ||
       !reloadtexture(*startscreen))
        fatal("failed to reload core texture");
    loadingscreen();
    c2skeepalive();
    restoregamma();
    c2skeepalive();
    reloadfonts();
    reloadtextures();
    c2skeepalive();
    drawscope(true);
    preload_playermodels();
    c2skeepalive();
    preload_hudguns();
    c2skeepalive();
    preload_entmodels();
    c2skeepalive();
    preload_mapmodels();
    c2skeepalive();
}

COMMAND(resetgl, "");

VARFP(maxfps, 0, 200, 1000, if(maxfps && maxfps < 25) maxfps = 25);

void limitfps(int &millis, int curmillis)
{
    if(!maxfps) return;
    static int fpserror = 0;
    int delay = 1000/maxfps - (millis-curmillis);
    if(delay < 0) fpserror = 0;
    else
    {
        fpserror += 1000%maxfps;
        if(fpserror >= maxfps)
        {
            ++delay;
            fpserror -= maxfps;
        }
        if(delay > 0)
        {
            SDL_Delay(delay);
            millis += delay;
        }
    }
}

int lowfps = 30, highfps = 40;

void fpsrange(int *low, int *high)
{
    if(*low>*high || *low<1) return;
    lowfps = *low;
    highfps = *high;
}

COMMAND(fpsrange, "ii");

int keyrepeatmask = 0, textinputmask = 0; // bunches of flags for the same functions
Uint32 textinputtime = 0;

void keyrepeat(bool on, int mask)
{
    if(on) keyrepeatmask |= mask;
    else keyrepeatmask &= ~mask;
}

void textinput(bool on, int mask)
{
    if(on)
    {
        if(!textinputmask)
        {
            SDL_StartTextInput();
            textinputtime = SDL_GetTicks();
        }
        textinputmask |= mask;
    }
    else
    {
        textinputmask &= ~mask;
        if(!textinputmask) SDL_StopTextInput();
    }
}

vector<SDL_Event> events;

void pushevent(const SDL_Event &e)
{
    events.add(e);
}

#ifdef __EMSCRIPTEN__
static bool browserinputevent(Uint32 type)
{
    return type == SDL_KEYDOWN || type == SDL_KEYUP || type == SDL_TEXTINPUT ||
           type == SDL_TEXTEDITING || type == SDL_MOUSEMOTION ||
           type == SDL_MOUSEBUTTONDOWN || type == SDL_MOUSEBUTTONUP || type == SDL_MOUSEWHEEL;
}

static void browserdiscardinput()
{
    // Keep quit/window events, but do not replay pre-blur actions after reacquisition.
    loopv(events) if(browserinputevent(events[i].type)) events.remove(i--);
    SDL_FlushEvents(SDL_KEYDOWN, SDL_TEXTINPUT);
    SDL_FlushEvents(SDL_MOUSEMOTION, SDL_MOUSEWHEEL);
}

#if defined(OUTBREAK_BROWSER_SOLO) && !defined(OUTBREAK_AUTHORITY)
static bool browsertouch = false;
static int touchpressed = 0, touchreleased = 0;
#endif

static void browserreleaseinput()
{
#if defined(OUTBREAK_BROWSER_SOLO) && !defined(OUTBREAK_AUTHORITY)
    touchpressed = touchreleased = 0;
#endif
    vector<int> held;
    enumerate(keyms, keym, km, if(km.pressed) held.add(km.code));
    // Snapshot first: onrelease scripts are allowed to change bindings.
    loopv(held) keypress(held[i], 0, false);
    if(player1)
    {
        player1->stopmoving();
        player1->attacking = player1->trycrouch = false;
    }
    browserdiscardinput();
}

#if defined(OUTBREAK_BROWSER_SOLO) && !defined(OUTBREAK_AUTHORITY)
// Touch uses the same bindings and scoped sensitivity as desktop. SDL mouse
// and keyboard events remain gated on real pointer lock.
static bool touchactive()
{
    return browsertouch && browserrunning && browserfocused && browservisible &&
           player1 && player1->weaponsel && camera1 && !ob_browser_map::online;
}

extern "C" EMSCRIPTEN_KEEPALIVE void touch_key(int key, int down)
{
    if(!touchactive()) return;
    // A tap can start and end between physics frames. Give jump and attack
    // one update in that case. Ordinary holds release immediately.
    const int edge = key == SDLK_SPACE ? 1 : key == -1 ? 2 : 0;
    if(!down && (touchpressed & edge)) { touchreleased |= edge; return; }
    if(down) { touchpressed |= edge; touchreleased &= ~edge; }
    keypress(key, 0, down != 0);
}

extern "C" EMSCRIPTEN_KEEPALIVE void touch_look(int dx, int dy)
{
    if(touchactive()) mousemove(dx, dy);
}

extern "C" EMSCRIPTEN_KEEPALIVE void touch_reset()
{
    if(browsertouch && browserrunning && !ob_browser_map::online) browserreleaseinput();
}
#endif

// Own only this canvas request's result; SDK requestPointerLock discards its Promise.
EM_JS_DEPS(outbreak_pointer_request, "$stringToUTF8");
EM_JS(int, browserpointerrequest, (int action, char *reason, int capacity), {
    const state = browserpointerrequest.state ||
        (browserpointerrequest.state = {epoch: 0, request: null});
    if (action === 0) { // loss/stop/acquisition invalidates every old request
        ++state.epoch;
        state.request = null;
        return 0;
    }
    if (action === 2) { // copy an observation now; never retain a Wasm pointer
        const current = state.request;
        if (!current || (!current.denial && !current.eventError)) return 0;
        stringToUTF8(current.denial || 'Browser pointerlockerror event', reason, capacity);
        return 1;
    }
    if (action === 3) { // genuine browser event; prefer its Promise's precise reason
        if (!state.request || !state.request.modern) return 0;
        state.request.eventError = true;
        return 1;
    }
    const own = {epoch: ++state.epoch, denial: null, modern: false, eventError: false};
    state.request = own;
    const denied = (error) => {
        const expected = typeof DOMException !== 'undefined' && error instanceof DOMException &&
            ['WrongDocumentError', 'NotAllowedError', 'NotSupportedError', 'InvalidStateError',
             'SecurityError', 'AbortError'].includes(error.name);
        if (!expected) throw error; // preserve the real sync error/unhandled rejection path
        if (state.request !== own || state.epoch !== own.epoch) return;
        own.denial = (error.name + ': ' + error.message).slice(0, 512);
    };
    try {
        const canvas = document.getElementById('canvas');
        if (!canvas || typeof canvas.requestPointerLock !== 'function') {
            own.denial = 'Canvas pointer lock API unavailable';
            return 1;
        }
        const result = canvas.requestPointerLock(); // synchronous normal gesture, never deferred
        if (result && typeof result.then === 'function') {
            own.modern = true;
            result.then(undefined, denied); // resolution alone never grants game input
        }
        return 0; // also support the genuine legacy void-return API
    } catch (error) {
        denied(error);
        return 1;
    }
});

static void browserloseinput()
{
    browserpointerrequest(0, NULL, 0);
    audiomgr.browserproofstop();
    inputgrab(false);
    browserresetdelta = true;
    browserreleaseinput();
    browserpublish();
}

static void browserpollpointer()
{
    if(!browserrunning) return;
    string reason;
    if(browserpointerrequest(2, reason, sizeof(reason)))
    {
        browserloseinput();
        conoutf("Browser pointer lock denied (%s); click the canvas to try again.", reason);
    }
}

static bool browserfocus(int type, const EmscriptenFocusEvent *, void *)
{
    if(!browserrunning) return false;
    browserfocused = type == EMSCRIPTEN_EVENT_FOCUS;
    browserresetdelta = true;
    if(!browserfocused) browserloseinput();
    return false;
}

static bool browservisibility(int, const EmscriptenVisibilityChangeEvent *event, void *)
{
    if(!browserrunning) return false;
    browservisible = !event->hidden;
    browserresetdelta = true;
    if(!browservisible) browserloseinput();
    return false;
}

static bool browserpointerlock(int, const EmscriptenPointerlockChangeEvent *event, void *)
{
    if(!browserrunning) return false;
    // The integration shell uses SDL's default #canvas target.
    bool acquired = event->isActive && !strcmp(event->id, "canvas");
    bool requested = browserlockpending;
    browserlockpending = false;
    if(!acquired || !requested || !browserfocused || !browservisible)
    {
        browserloseinput();
        if(acquired) emscripten_exit_pointerlock();
        return false;
    }
    browserpointerrequest(0, NULL, 0); // only the real change event establishes capture
    browserreleaseinput(); // acquisition click must not also fire a weapon
    browserlocked = true;
    browserresetdelta = true;
    inputgrab(true);
    if(getclientnum() >= 0) tryrespawn(); // ordinary server-validated entry, never a shot
    browserpublish();
    return false;
}

static bool browserpointererror(int, const void *, void *)
{
    if(!browserrunning || !browserlockpending) return false;
    // The next frame consumes the owned Promise reason, or this actual event if
    // a browser emits it without settling the Promise. No new request is made.
    if(browserpointerrequest(3, NULL, 0)) return false;
    browserloseinput();
    conoutf("Browser pointer lock denied; click the canvas to try again.");
    return false;
}

static bool browserplaygesture(int, const EmscriptenMouseEvent *event, void *)
{
    if(!browserrunning || browserlocked) return false;
    if(event->button != 0 || !browserfocused || !browservisible) return true;
    if(!browserlockpending)
    {
        browserreleaseinput();
#ifndef OUTBREAK_BROWSER_SOLO
        audiomgr.browserproofgesture(); // real backend/cue inside this valid user gesture
#endif
        browserlockpending = true;
        // Never defer: a future unrelated input must not silently capture the pointer.
        browserpointerrequest(1, NULL, 0);
        browserpollpointer(); // synchronous expected denial also uses the full loss path
    }
    return true; // consume the entry click, even when the browser rejects capture
}

static void browserstop()
{
#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
    if(browsernetworkstarted && !browsernetworkclosing)
    {
        browsernetworkclosing = true;
        browsernet_close(BNE_CLOSED); // latch only; never destroy a nested parser's packet
        emscripten_async_call(browsernetworkfinish, NULL, 0); // one final yielded safe pump
    }
#endif
    browserpointerrequest(0, NULL, 0);
    audiomgr.browserproofstop(true);
    browserrunning = false;
    browserlocked = browserlockpending = false;
    grabinput = relativemouse = shouldgrab = false;
    emscripten_cancel_main_loop();
    emscripten_set_blur_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, true, NULL);
    emscripten_set_focus_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, true, NULL);
    emscripten_set_visibilitychange_callback(NULL, true, NULL);
#if defined(OUTBREAK_BROWSER_SOLO) && !defined(OUTBREAK_AUTHORITY)
    if(!browsertouch)
#endif
    {
        emscripten_set_pointerlockchange_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, NULL, true, NULL);
        emscripten_set_pointerlockerror_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, NULL, true, NULL);
        emscripten_set_mousedown_callback("#canvas", NULL, true, NULL);
        emscripten_exit_pointerlock();
    }
    if(strcmp(browserphase, "error")) browserphase = "stopped";
    browserpublish();
}

static void browsercheckcallback(EMSCRIPTEN_RESULT result)
{
    if(result != EMSCRIPTEN_RESULT_SUCCESS) fatal("Browser input callback registration failed (%d)", int(result));
}

static void browserstart()
{
    browserrunning = true;
    browserresetdelta = true;
    browserloseinput();
    EmscriptenVisibilityChangeEvent visibility;
    if(emscripten_get_visibility_status(&visibility) == EMSCRIPTEN_RESULT_SUCCESS) browservisible = !visibility.hidden;
    browsercheckcallback(emscripten_set_blur_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, true, browserfocus));
    browsercheckcallback(emscripten_set_focus_callback(EMSCRIPTEN_EVENT_TARGET_WINDOW, NULL, true, browserfocus));
    browsercheckcallback(emscripten_set_visibilitychange_callback(NULL, true, browservisibility));
#if defined(OUTBREAK_BROWSER_SOLO) && !defined(OUTBREAK_AUTHORITY)
    // iPhone browsers can lack the pointer-lock API altogether.
    browsertouch = EM_ASM_INT({ return Module.touchMode ? 1 : 0; }) != 0;
    if(browsertouch) return;
#endif
    browsercheckcallback(emscripten_set_pointerlockchange_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, NULL, true, browserpointerlock));
    browsercheckcallback(emscripten_set_pointerlockerror_callback(EMSCRIPTEN_EVENT_TARGET_DOCUMENT, NULL, true, browserpointererror));
    browsercheckcallback(emscripten_set_mousedown_callback("#canvas", NULL, true, browserplaygesture));
}

static int browserlocalelapsed(int elapsed)
{
    if(browserresetdelta)
    {
        browserresetdelta = false;
        return 0;
    }
    return clamp(elapsed, 0, 250);
}
#endif

bool interceptkey(int sym)
{
    static int lastintercept = SDLK_UNKNOWN;
    int len = lastintercept == sym ? events.length() : 0;
    SDL_Event event;
    while(SDL_PollEvent(&event)) switch(event.type)
    {
        case SDL_MOUSEMOTION: break;
        default: pushevent(event); break;
    }
    lastintercept = sym;
    if(sym != SDLK_UNKNOWN) for(int i = len; i < events.length(); i++)
    {
        if(events[i].type == SDL_KEYDOWN && events[i].key.keysym.sym == sym) { events.remove(i); return true; }
    }
    return false;
}

static void resetmousemotion()
{
#ifndef __EMSCRIPTEN__
    if (grabinput && !relativemouse && !(SDL_GetWindowFlags(screen) & SDL_WINDOW_FULLSCREEN))
    {
        SDL_WarpMouseInWindow(screen, screenw / 2, screenh / 2);
    }
#endif
}

static inline bool skipmousemotion(SDL_Event &event)
{
    if(event.type != SDL_MOUSEMOTION) return true;
    #ifndef __EMSCRIPTEN__
    if(!(SDL_GetWindowFlags(screen) & SDL_WINDOW_FULLSCREEN))
    {
        if(event.motion.x == screenw / 2 && event.motion.y == screenh / 2) return true;  // ignore any motion events generated SDL_WarpMouse
    }
    #endif
    return false;
}

static void checkmousemotion(int &dx, int &dy)
{
    loopv(events)
    {
        SDL_Event &event = events[i];
        if(skipmousemotion(event))
        {
            if(i > 0) events.remove(0, i);
            return;
        }
        dx += event.motion.xrel;
        dy += event.motion.yrel;
    }
    events.setsize(0);
    SDL_Event event;
    while(SDL_PollEvent(&event))
    {
        if(skipmousemotion(event))
        {
            events.add(event);
            return;
        }
        dx += event.motion.xrel;
        dy += event.motion.yrel;
    }
}

int ignoremouse = 5, bootstrapentropy = 2;
#define EVENTDEBUG(x) x
//#define EVENTDEBUG(x)
EVENTDEBUG(VAR(debugevents, 0, 0, 2));

void checkinput()
{
    SDL_Event event;
    Uint32 lasttype = 0, lastbut = 0;
    int tdx=0,tdy=0;
    int focused = 0;
    while(events.length() || SDL_PollEvent(&event))
    {
        if(events.length()) event = events.remove(0);

#ifdef __EMSCRIPTEN__
        if(browserinputevent(event.type) && !grabinput) continue;
        // A physically held key may repeat after focus returns. Require a fresh down.
        if(event.type == SDL_KEYDOWN && event.key.repeat)
        {
            keym *key = keyms.access(event.key.keysym.sym);
            if(!key) key = keyms.access(event.key.keysym.scancode | SDLK_SCANCODE_MASK);
            if(!key || !key->pressed) continue;
        }
        if(event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)
        {
            browserloseinput();
            continue;
        }
#endif
        EVENTDEBUG(int thres = 1; defformatstring(eb)("EVENT %d", event.type));

        if (focused && event.type != SDL_WINDOWEVENT) { if (grabinput != (focused > 0)) inputgrab(grabinput = focused > 0, shouldgrab); focused = 0; }

        switch(event.type)
        {
            case SDL_QUIT:
                quit();
                break;

            case SDL_KEYDOWN:
                if(bootstrapentropy > 0 && (--bootstrapentropy & 2)) mapscreenshot(NULL, false, -1, 1000.0f / (1000 + rnd(400)), 0, 0);
            case SDL_KEYUP:
                EVENTDEBUG(thres = 2; concatstring(eb, event.type == SDL_KEYUP ? "(SDL_KEYUP)" : "(SDL_KEYDOWN)"));
                entropy_add_byte(event.key.keysym.sym ^ totalmillis);
                EVENTDEBUG(concatformatstring(eb, " sym %d (%Xh), scancode %d (%Xh), state %d, repeat %d", event.key.keysym.sym, event.key.keysym.sym, event.key.keysym.scancode, event.key.keysym.scancode, event.key.state, event.key.repeat));
                if(event.key.keysym.sym == SDLK_SCANCODE_MASK) event.key.keysym.sym |= event.key.keysym.scancode; // workaround SDL 2.0.5 bug which returns sym == 40000000h for all dead keys
                if(!event.key.repeat || keyrepeatmask) keypress(event.key.keysym.sym, event.key.keysym.scancode, event.key.state==SDL_PRESSED, (SDL_Keymod)event.key.keysym.mod);
                break;

            case SDL_TEXTINPUT:
                EVENTDEBUG(thres = 2; concatformatstring(eb, "(SDL_TEXTINPUT) %s %d %d", escapestring(event.text.text), textinputmask, int(event.text.timestamp - textinputtime)));
                if(textinputmask && int(event.text.timestamp - textinputtime) >= 5) // mute textinput for a few milliseconds, to avoid receiving the "t" that switched on the console
                {
                    processtextinput(event.text.text);
                }
                break;

            case SDL_WINDOWEVENT:
            {
                EVENTDEBUG(concatstring(eb, "(SDL_WINDOWEVENT) "));
#ifdef __EMSCRIPTEN__
                switch(event.window.event)
                {
                    case SDL_WINDOWEVENT_FOCUS_LOST:
                    case SDL_WINDOWEVENT_MINIMIZED:
                    case SDL_WINDOWEVENT_HIDDEN:
                        browserloseinput();
                        tdx = tdy = 0;
                        break;
                    case SDL_WINDOWEVENT_FOCUS_GAINED:
                    case SDL_WINDOWEVENT_RESTORED:
                    case SDL_WINDOWEVENT_SHOWN:
                        browserresetdelta = true;
                        break;
                }
#endif
                switch(event.window.event)
                {
                    case SDL_WINDOWEVENT_SHOWN: // window has been shown
                        EVENTDEBUG(concatstring(eb, " SDL_WINDOWEVENT_SHOWN"));
                        break;

                    case SDL_WINDOWEVENT_HIDDEN: // window has been hidden
                        EVENTDEBUG(concatstring(eb, " SDL_WINDOWEVENT_HIDDEN"));
                        break;

                    case SDL_WINDOWEVENT_EXPOSED: // window has been exposed and should be redrawn
                        EVENTDEBUG(concatstring(eb, " SDL_WINDOWEVENT_EXPOSED"));
                        break;

                    case SDL_WINDOWEVENT_MOVED: // window has been moved to data1, data2
                        EVENTDEBUG(concatformatstring(eb, " SDL_WINDOWEVENT_MOVED x %d, y %d", event.window.data1, event.window.data2));
                        if(!(SDL_GetWindowFlags(screen) & SDL_WINDOW_FULLSCREEN)) centerwindow = false;
                        break;

                    case SDL_WINDOWEVENT_RESIZED: // window has been resized to data1 x data2; this is event is always preceded by SDL_WINDOWEVENT_SIZE_CHANGED
                        EVENTDEBUG(concatformatstring(eb, " SDL_WINDOWEVENT_RESIZED %d x %d", event.window.data1, event.window.data2));
                        if(!fullscreendesktop || !(SDL_GetWindowFlags(screen) & SDL_WINDOW_FULLSCREEN))
                        {
                            scr_w = clamp(event.window.data1, SCR_MINW, SCR_MAXW);
                            scr_h = clamp(event.window.data2, SCR_MINH, SCR_MAXH);
                        }
                        break;

                    case SDL_WINDOWEVENT_SIZE_CHANGED: // window size has changed, either as a result of an API call or through the system or user changing the window size; this event is followed by SDL_WINDOWEVENT_RESIZED if the size was changed by an external event, i.e. the user or the window manager
                        updatescreensize();
                        EVENTDEBUG(concatformatstring(eb, " SDL_WINDOWEVENT_SIZE_CHANGED %dx%d", screenw, screenh));
                        break;

                    case SDL_WINDOWEVENT_MINIMIZED: // window has been minimized
                        EVENTDEBUG(concatstring(eb, " SDL_WINDOWEVENT_MINIMIZED"));
                        inputgrab(false);
                        minimized = 1;
                        break;

                    case SDL_WINDOWEVENT_MAXIMIZED: // window has been maximized
                    case SDL_WINDOWEVENT_RESTORED: // window has been restored to normal size and position
                        EVENTDEBUG(concatstring(eb, event.window.event == SDL_WINDOWEVENT_RESTORED ? "SDL_WINDOWEVENT_RESTORED" : "SDL_WINDOWEVENT_MAXIMIZED"));
                        minimized = 0;
                        break;

                    case SDL_WINDOWEVENT_ENTER: // window has gained mouse focus
                        EVENTDEBUG(concatstring(eb, " SDL_WINDOWEVENT_ENTER"));
                        shouldgrab = false;
                        focused = 1;
                        break;

                    case SDL_WINDOWEVENT_LEAVE: // window has lost mouse focus
                        EVENTDEBUG(concatstring(eb, " SDL_WINDOWEVENT_LEAVE"));
                        shouldgrab = false;
                        focused = -1;
                        break;

                    case SDL_WINDOWEVENT_FOCUS_GAINED: // window has gained keyboard focus
                        EVENTDEBUG(concatstring(eb, " SDL_WINDOWEVENT_FOCUS_GAINED"));
#ifndef __EMSCRIPTEN__
                        shouldgrab = true;
#endif
                        break;

                    case SDL_WINDOWEVENT_FOCUS_LOST: // window has lost keyboard focus
                        EVENTDEBUG(concatstring(eb, " SDL_WINDOWEVENT_FOCUS_LOST"));
                        shouldgrab = false;
                        focused = -1;
                        break;
                }
                break;
            }

            case SDL_MOUSEMOTION:
                EVENTDEBUG(thres = 2; concatformatstring(eb, "(SDL_MOUSEMOTION) x %d, y %d, dx %d, dy %d", event.motion.x, event.motion.y, event.motion.xrel, event.motion.yrel));
                if(ignoremouse) { ignoremouse--; break; }
                if(grabinput && !skipmousemotion(event))
                {
                    int dx = event.motion.xrel, dy = event.motion.yrel;
                    entropy_add_byte(dx ^ (256 - dy));
                    checkmousemotion(dx, dy);
                    resetmousemotion();
                    tdx+=dx;tdy+=dy;
                }
                else if (shouldgrab) inputgrab(grabinput = true);
                break;

            case SDL_MOUSEBUTTONDOWN:
                if(!grabinput) // click-to-grab
                {
                    EVENTDEBUG(concatformatstring(eb, "(SDL_MOUSEBUTTONDOWN) button %d, state %d, clicks %d, x %d, y %d", event.button.button, event.button.state, event.button.clicks, event.button.x, event.button.y));
                    inputgrab(grabinput = true);
                    #ifdef WIN32
                    if(!fullscreen)
                    {
                        // If AC runs in windowed mode on Windows 10 and if you press WIN+D, then move mouse on desktop, press WIN+D again, click in the AC window,
                        // the mouse cursor remains visible and the mouse is not contrained to the AC window anymore. It is as if SDL2 does not properly give focus
                        // to the AC window and so our workaround is to explicitly trigger the focus by hiding and showing the window. This issue exists in
                        // SDL 2.0.12 and is fixed in 2.0.14 however we currently can not use 2.0.14 because it has problems with handling of ALT+TAB hotkey behavior.
                        // Please re-test and remove this workaround once a fixed version of SDL is available.
                        SDL_HideWindow(screen);
                        SDL_ShowWindow(screen);
                    }
                    #endif
                    break;
                }

            case SDL_MOUSEBUTTONUP:
                EVENTDEBUG(concatformatstring(eb, "(SDL_MOUSEBUTTON%s) button %d, state %d, clicks %d, x %d, y %d", event.type == SDL_MOUSEBUTTONUP ? "UP" : "DOWN", event.button.button, event.button.state, event.button.clicks, event.button.x, event.button.y));
                if(lasttype==event.type && lastbut==event.button.button) break;
                keypress(-(event.button.button > 3 ? (event.button.button + 4) : event.button.button), 0, event.button.state != SDL_RELEASED);
                lasttype = event.type;
                lastbut = event.button.button;
                break;

            case SDL_MOUSEWHEEL:
                EVENTDEBUG(concatformatstring(eb, "(SDL_MOUSEWHEEL) x %d, y %d", event.wheel.x, event.wheel.y));
                if(event.wheel.y)
                {
                    int key = event.wheel.y > 0 ? SDL_AC_BUTTON_WHEELUP : SDL_AC_BUTTON_WHEELDOWN;
                    keypress(key, 0, true); // Emulate SDL1-style mouse wheel events by immediately "releasing" the wheel "button"
                    keypress(key, 0, false);
                }
                if(event.wheel.x)
                {
                    int key = event.wheel.x > 0 ? SDL_AC_BUTTON_WHEELRIGHT : SDL_AC_BUTTON_WHEELLEFT;
                    keypress(key, 0, true);
                    keypress(key, 0, false);
                }
                break;
        }
        EVENTDEBUG(if(debugevents >= thres) conoutf("%s", eb));
    }
    if(tdx || tdy)
    {
        entropy_add_byte(tdy + 5 * tdx);
        mousemove(tdx, tdy);
    }
    if (focused) { if (grabinput != (focused > 0)) inputgrab(grabinput = focused > 0, shouldgrab); focused = 0; }
}

VARF(gamespeed, 10, 100, 1000, if(multiplayer() || m_fourteam) gamespeed = 100);
VARF(paused, 0, 0, 1, if(multiplayer() || m_fourteam) paused = 0);

bool inmainloop = false;
static int clockrealbase = 0, clockvirtbase = 0;
static void clockreset() { clockrealbase = SDL_GetTicks(); clockvirtbase = totalmillis; }
VARFP(clockerror, 990000, 1000000, 1010000, clockreset());
VARFP(clockfix, 0, 0, 1, clockreset());

const char *rndmapname()
{
    vector<char *> maps;
    listfiles("packages/maps/official", "cgz", maps);
    if (maps.length() > 0)
    {
        char *map = newstring(maps[rnd(maps.length())]);
        maps.deletearrays();
        return map;
    }
    else return "";
}

#define AUTOSTARTPATH "config" PATHDIVS "autostart" PATHDIVS

void autostartscripts(const char *prefix)
{
    static vector<char *> *files = NULL;
    if(!files)
    {  // first run: fetch file names and sort them
        files = new vector<char *>;
        listfiles(AUTOSTARTPATH, "cfg", *files, stringsort);
    }
    loopv(*files)
    {
        if(*prefix && strncmp((*files)[i], prefix, strlen(prefix))) continue;
        defformatstring(p)(AUTOSTARTPATH "%s.cfg", (*files)[i]);
        execfile(p);
        delstring(files->remove(i--));
    }
}

void createconfigtemplates(const char *templatezip)  // create customisable config files in homedir - only if missing
{
    vector<const char *> files;
    void *mz = zipmanualopen(openfile(templatezip, "rb"), files);
    if(mz)
    {
        loopv(files)
        {
            const char *filename = behindpath(files[i]); // only look for config files in the zip file, ignore all paths in the zip
            if(strlen(filename) > 4 && !strcmp(filename + strlen(filename) - 4, ".cfg"))
            {
                defformatstring(fname)("config" PATHDIVS "%s", files[i]);
                if(getfilesize(fname) <= 0) // config does not exist or is empty
                {
                    stream *zf = openfile(fname, "wb");
                    if(zf)
                    {
                        zipmanualread(mz, i, zf, MAXCFGFILESIZE); // fetch file content from zip, write to new config file
                        delete zf;
                        conoutf("created %s from template %s", fname, templatezip);
                    }
                }
            }
        }
        zipmanualclose(mz);
    }
    findfile(AUTOSTARTPATH "dummy", "w"); // create empty autostart directory, if it doesn't exist yet
}

void connectprotocol(char *protocolstring) // assaultcube://example.org[:28763][/][?[port=28763][&password=secret]]
{
    urlparse u;
    u.set(protocolstring);
    if(strcmp(u.scheme, "assaultcube") || !*u.domain) { conoutf("\f3bad commandline syntax (\"%s\")", protocolstring); return; }
    if(*u.userpassword) clientlogf(" ignoring user:password part of url (%s)", u.userpassword);
    if(*u.fragment) clientlogf(" ignoring fragment part of url (%s)", u.fragment);
    if(*u.path) clientlogf(" ignoring path part of url (%s)", u.path);
    int port = ATOI(u.port);
    const char *q = u.query, *passwd = NULL;
    while(q && *q)
    {
        if(*q == '&') q++;
        if(!strncmp(q, "port=", 5))
        {
            q += 5;
            port = ATOI(q);
            q = strchr(q, '&');
        }
        else if(!strncmp(q, "password=", 9))
        {
            q += 9;
            const char *e = strchr(q, '&');
            passwd = e ? newstring(q, e - q) : newstring(q);
            q = e;
        }
        else break;
    }
    defformatstring(cmd)("connect %s %d %s", u.domain, port, passwd ? passwd : "");
    DEBUGCODE(clientlogf("connectprotocol: %s", cmd));
    addsleep(5, cmd, true);
    DELSTRING(passwd);
}

int bakshowmenuonstartup = -1;
char *aaconnect = NULL;
void afterauth()
{
    // currently only for delayed connectprotocol
    if(aaconnect)
    {
        conoutf("\fUAfter Auth");
        if(bakshowmenuonstartup > -1)
        {
            alias("showmenuonstartup",bakshowmenuonstartup==1?"1":"0",false,false);
        }
    }
    if(aaconnect)
    {
        connectprotocol(aaconnect);
        DELSTRING(aaconnect);
    }
}

#ifdef THISISNOTDEFINED //WIN32
static char *parsecommandline(const char *src, vector<char *> &args)
{
    char *buf = new char[strlen(src) + 1], *dst = buf;
    for(;;)
    {
        while(isspace(*src)) src++;
        if(!*src) break;
        args.add(dst);
        for(bool quoted = false; *src && (quoted || !isspace(*src)); src++)
        {
            if(*src != '"') *dst++ = *src;
            else if(dst > buf && src[-1] == '\\') dst[-1] = '"';
            else quoted = !quoted;
        }
        *dst++ = '\0';
    }
    args.add(NULL);
    return buf;
}


int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR szCmdLine, int sw)
{
    vector<char *> args;
    char *buf = parsecommandline(GetCommandLine(), args);
    SDL_SetModuleHandle(hInst);
    int status = SDL_main(args.length()-1, args.getbuf());
    delete[] buf;
    exit(status);
    return 0;
}
#endif

void initclientlog()  // rotate old logfiles and create new one
{
    filerotate("clientlog", "txt", 5); // keep five old logfiles
    clientlogfile = openfile("clientlog.txt", "w");
    if(clientlogfile)
    {
        if(bootclientlog && bootclientlog->length()) clientlogfile->write(bootclientlog->getbuf(), bootclientlog->length());
    }
    else conoutf("could not create logfile \"%s\"", findfile("clientlog.txt", "w"));
    DELETEP(bootclientlog);
}

#ifdef _DEBUG
void sanitychecks()
{
    ASSERT((GMMASK__BOT ^ GMMASK__MP ^ GMMASK__TEAM ^ GMMASK__FFA ^ GMMASK__TEAMSPAWN ^ GMMASK__FFASPAWN) == GMMASK__ALL);
    float fa = 1 << LARGEST_FACTOR, fb = fa;
    while(fa != fa + fb) fb /= 2;
    ASSERT(2 * fb < NEARZERO);
}
#endif

// Lifetime spans browser callbacks; nothing here refers to main's startup stack.
struct mainframestate
{
    int frames, timeerr;
    float fps;
    bool onceauthed;
#ifdef _DEBUG
    int lastflush;
#endif
    mainframestate() : frames(0), timeerr(0), fps(10.0f), onceauthed(true)
#ifdef _DEBUG
        , lastflush(0)
#endif
    {}
};
static mainframestate frame;

#ifdef __EMSCRIPTEN__
// Snapshots are observations only: no exported commands or game-state setters.
#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
EM_JS(void, browserpublishjs, (const char *phase, int frames, int rendered, const char *map,
                             double x, double y, double z, int locked, const char *error), {
    const publish = (value) => Object.defineProperty(window, 'OUTBREAK_DIAGNOSTICS', {
        value: Object.freeze(value), writable: false, enumerable: true, configurable: true
    });
    if (!window.OUTBREAK_DIAGNOSTICS) {
        const failure = (message) => {
            const state = window.OUTBREAK_DIAGNOSTICS;
            if (!state) return;
            publish(Object.assign({}, state, {phase: 'error',
                runtime_errors: Object.freeze(state.runtime_errors.concat(String(message)))}));
        };
        window.addEventListener('error', (event) => failure(event.message || 'Browser runtime error'));
        window.addEventListener('unhandledrejection', (event) => failure(event.reason || 'Unhandled browser rejection'));
    }
    const previous = window.OUTBREAK_DIAGNOSTICS;
    const errors = previous ? Array.from(previous.runtime_errors) : [];
    if (error) errors.push(UTF8ToString(error));
    publish({schema_version: 1, profile: 'network-client',
        phase: previous && previous.phase === 'error' ? 'error' : UTF8ToString(phase),
        frame_count: frames, rendered_frame_count: rendered, map_name: UTF8ToString(map),
        player_position: Object.freeze([x, y, z]), input_locked: !!locked,
        runtime_errors: Object.freeze(errors)});
});

#else
EM_JS(void, browserpublishjs, (const char *phase, int frames, int rendered, const char *map,
                             double x, double y, double z, int locked, const char *error), {
    const publish = (value) => Object.defineProperty(window, 'OUTBREAK_DIAGNOSTICS', {
        value: Object.freeze(value), writable: false, enumerable: true, configurable: true
    });
    if (!window.OUTBREAK_DIAGNOSTICS) {
        const failure = (message) => {
            const state = window.OUTBREAK_DIAGNOSTICS;
            if (!state) return;
            publish(Object.assign({}, state, {phase: 'error',
                runtime_errors: Object.freeze(state.runtime_errors.concat(String(message)))}));
        };
        window.addEventListener('error', (event) => failure(event.message || 'Browser runtime error'));
        window.addEventListener('unhandledrejection', (event) => failure(event.reason || 'Unhandled browser rejection'));
    }
    const previous = window.OUTBREAK_DIAGNOSTICS;
    const errors = previous ? Array.from(previous.runtime_errors) : [];
    if (error) errors.push(UTF8ToString(error));
    publish({schema_version: 1, profile: 'offline-map',
        phase: previous && previous.phase === 'error' ? 'error' : UTF8ToString(phase),
        frame_count: frames, rendered_frame_count: rendered, map_name: UTF8ToString(map),
        player_position: Object.freeze([x, y, z]), input_locked: !!locked,
        runtime_errors: Object.freeze(errors)});
});

#endif

#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
EM_JS(void, browserfoundationmetrics, (int frames, int rendered, int actor, double yaw, double pitch,
                                     int move, int strafe, int attack, int jumpnext, int jumpheld,
                                     int crouch, int width, int height), {
    const require = (ok, field) => {
        if (!ok) throw new Error('OUTBREAK_FOUNDATION_METRICS invalid ' + field);
    };
    require(Number.isSafeInteger(frames) && frames >= 0, 'frame_count');
    require(Number.isSafeInteger(rendered) && rendered >= 0, 'rendered_frame_count');
    require(actor === 0 || actor === 1, 'actor_present');
    require(Number.isFinite(yaw) && Number.isFinite(pitch), 'actor_angles');
    require(Number.isInteger(move) && Number.isInteger(strafe), 'held_axes');
    require([attack, jumpnext, jumpheld, crouch].every(v => v === 0 || v === 1), 'held_flags');
    require(Number.isInteger(width) && Number.isInteger(height), 'logical_viewport');
    const heapBytes = HEAPU8.buffer.byteLength;
    require(Number.isSafeInteger(heapBytes) && heapBytes >= 0, 'wasm_heap_bytes');
    const focused = document.hasFocus(), visibility = document.visibilityState;
    const pointerIsCanvas = document.pointerLockElement === document.querySelector('#canvas');
    require(typeof focused === 'boolean' && typeof visibility === 'string', 'document');
    Object.defineProperty(window, 'OUTBREAK_FOUNDATION_METRICS', {
        value: Object.freeze({schema_version: 1, profile: 'network-client',
            frame_count: frames, rendered_frame_count: rendered, actor_present: !!actor,
            yaw_degrees: actor ? yaw : null, pitch_degrees: actor ? pitch : null,
            held: Object.freeze({move: actor ? move : 0, strafe: actor ? strafe : 0,
                attack: !!actor && !!attack, jump_next: !!actor && !!jumpnext,
                jump_held: !!actor && !!jumpheld, crouch_try: !!actor && !!crouch}),
            wasm_heap_bytes: heapBytes,
            logical_viewport: Object.freeze({width: width, height: height}),
            document: Object.freeze({focused: focused, visibility: visibility,
                pointer_is_canvas: pointerIsCanvas})}),
        writable: false, enumerable: true, configurable: true
    });
});
#endif

#ifdef OUTBREAK_BROWSER_SOLO
namespace ob_browser_map { bool checkpoint, walkthrough, rogues, online; int walksite, startdistrict; }
#include "onlineview.h"
EM_JS(void, publishgraphics, (double start, double sim, double visibility, double terrain, double props,
    double actors, double items, double end, double x, double y, double z, double yaw, double pitch,
    int draws, int vertices, int models, int rejected, const char *nearModel, double ray, int full, int medium, int low, int distant), {
    if(Module.onGraphics) Module.onGraphics(start, sim, visibility, terrain, props, actors, items, end,
        x, y, z, yaw, pitch, draws, vertices, models, rejected, UTF8ToString(nearModel), ray, full, medium, low, distant);
});

EM_JS(void, publishsolo, (const char *round, const char *action, int count, int ours, int total, float x, float y, float yaw, int time,
                          int health, int armour, const char *weapon, int magazine, int reserve, int alive, int slots, int equipped, int first, int second, int grenades, int lives, float spread), {
    if (Module.onSolo) Module.onSolo(UTF8ToString(round), action ? UTF8ToString(action) : "", count,
        ours, total, x, y, yaw, time, health, armour, UTF8ToString(weapon), magazine, reserve, alive, slots, equipped, first, second, grenades, lives, spread);
});
#endif

static void browserpublish(const char *error)
{
    const vec position = player1 ? player1->o : vec(0, 0, 0);
    browserpublishjs(browserphase, frame.frames, browserrenderedframes, getclientmap(),
                     position.x, position.y, position.z, grabinput, error);
#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
    browserfoundationmetrics(frame.frames, browserrenderedframes, player1 != NULL,
        player1 ? player1->yaw : 0.0, player1 ? player1->pitch : 0.0,
        player1 ? int(player1->move) : 0, player1 ? int(player1->strafe) : 0,
        player1 ? player1->attacking : false, player1 ? player1->jumpnext : false,
        player1 ? player1->jumpd : false, player1 ? player1->trycrouch : false,
        screenw, screenh);
#endif
}

static void browserrendered()
{
    ++browserrenderedframes; // called only after the actual game draw returns
#ifdef OUTBREAK_BROWSER_SOLO
    if(ob_browser_map::online) onlineview::waypoint();
    else if(player1 && m_fourteam)
    {
        extern void solowaypoint();
        solowaypoint();
        if(sololoot::enabled() || (browserrenderedframes % 5) == 0)
        {
            extern int soloroster(int &, int &);
            int ours, total;
            int count = soloroster(ours, total);
            int gun = player1->weaponsel ? player1->weaponsel->type : GUN_KNIFE;
            int mag = player1->mag[gun], reserve = player1->ammo[gun];
            int slots = 0, equipped = 0;
            const char *action = outbreaklifehud();
            if(sololoot::enabled())
            {
                const sololoot::kit &k = sololoot::kits[0];
                if(k.grenades || k.fuseEnd || k.active == sololoot::GRENADE_SLOT) slots |= 1 << sololoot::GRENADE_SLOT;
                loopi(3) if(k.type(i) >= 0) slots |= 1 << i;
                equipped = 1 << k.active;
                gun = k.type(k.active);
                if(!action) action = sololoot::prompt();
            }
            publishsolo(outbreakroundhud(), action, count, ours, total, player1->o.x, player1->o.y, player1->yaw, sololoot::now(),
                        player1->health, player1->armour, gun == GUN_SNIPER ? "AD-81 Sniper" : guns[gun].title,
                        gun == GUN_KNIFE || gun == GUN_GRENADE ? -1 : mag, reserve, player1->state == CS_ALIVE, slots, equipped,
                        sololoot::kits[0].type(0), sololoot::kits[0].type(1), sololoot::kits[0].grenades, sololoot::enabled() ? sololives(0) : -1,
                        sololoot::enabled() ? sololoot::aimRadius()*50.f/tanf(dynfov()*.5f*RAD) : 0.f);
        }
    }
#endif
    if(!strcmp(browserphase, "loading") &&
       ob_browser_map::loaded_matches(getclientmap(),hdr.maprevision,maploaded)) browserphase = "running";
    browserpublish();
}
#endif

#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
EM_JS(void, browsernetworktiming, (int raw, int prediction, unsigned frameid, int lifecycle), {
    Object.defineProperty(window, 'OUTBREAK_NETWORK_TIMING', {
        value: Object.freeze({schema_version: 1, raw_elapsed_ms: raw,
            prediction_elapsed_ms: prediction, frame_id: frameid,
            lifecycle_state: lifecycle, embedded_server_path_compiled: false}),
        writable: false, configurable: true, enumerable: true
    });
});
#endif

static void mainloopframe()
{
#ifdef __EMSCRIPTEN__
    if(!browserrunning) return;
#ifdef OUTBREAK_BROWSER_SOLO
    solo_render::View &profile = solo_render::view;
    profile.start = emscripten_get_now();
#endif
    browserpollpointer(); // recover before this frame can process held input
#endif
    int millis = SDL_GetTicks() - clockrealbase;
    if(clockfix) millis = int(millis*(double(clockerror)/1000000));
    millis += clockvirtbase;
    if(millis<totalmillis) millis = totalmillis;
#ifndef __EMSCRIPTEN__
    limitfps(millis, totalmillis);
#endif
    int elapsed = millis-totalmillis;
#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
    totalmillis = millis; // raw monotonic clock also advances throughout native join
    browsernetworknextframe = unsigned(frame.frames) + 1;
    browsernet_frame(unsigned(frame.frames)); // poll once before any game/action handling
    if(!browserrunning) return;
    const BrowserNetState lifecycle = browsernet_state();
    curtime = lifecycle == BN_ACTIVE && !ispaused ? min(elapsed, 50) : 0;
    lastmillis += curtime; // bounded prediction only, never native authority time
    entropy_add_byte(elapsed);
    browsernetworktiming(elapsed, curtime, unsigned(frame.frames), int(lifecycle));
#else
    int gameplayelapsed = elapsed;
#ifdef __EMSCRIPTEN__
    // D004 OFFLINE_MAP: bound the retained local simulation, including its server.
    // Raw elapsed/totalmillis still track wall time for diagnostics and services.
    // A future networked browser client needs a separately approved timing policy.
    gameplayelapsed = browserlocalelapsed(elapsed);
#endif
    entropy_add_byte(elapsed);
    if(multiplayer(NULL) || m_fourteam)
    {
        if(ispaused && !m_fourteam) curtime = 0;
        else curtime = gameplayelapsed;
    }
    else
    {
        int scaledtime = gameplayelapsed*gamespeed + frame.timeerr;
        curtime = scaledtime/100;
        frame.timeerr = scaledtime%100;
        if(!watchingdemo) skipmillis = 0;
        if(skipmillis && watchingdemo)
        {
            int skipmillisnow = skipmillis > 5000 ? skipmillis - 5000 : min(1000, skipmillis);
            curtime += skipmillisnow;
            skipmillis -= skipmillisnow;
        }
        if(paused) curtime = 0;
    }
    lastmillis += curtime;
    totalmillis = millis;
#endif

    checkinput();
#ifdef __EMSCRIPTEN__
    if(!browserrunning) return;
#endif

#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
    updateworld(curtime, lastmillis); // pre-ACTIVE control/parsers must run at lastmillis zero
    if(!browserrunning) return;
#else
#ifdef OUTBREAK_BROWSER_SOLO
    if(ob_browser_map::online) onlineview::frame();
    else
#endif
    if(lastmillis) updateworld(curtime, lastmillis);
#endif

    if(needsautoscreenshot) showscores(true);

#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
    // Remote client has no embedded-server simulation or fallback slice.
#else
#ifdef OUTBREAK_BROWSER_SOLO
    if(!ob_browser_map::online)
#endif
    serverslice(0);
#endif

#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_BROWSER_SOLO) && !defined(OUTBREAK_AUTHORITY)
    if(touchpressed && curtime)
    {
        if(touchreleased & 1) keypress(SDLK_SPACE, 0, false);
        if(touchreleased & 2) keypress(-1, 0, false);
        touchpressed = touchreleased = 0;
    }
#endif

    if(elapsed) frame.fps = (1000.0f/elapsed+frame.fps*10)/11; // avoid DIV-by-0
    frame.frames++;

    audiomgr.updateaudio();
#if defined(__EMSCRIPTEN__) && !defined(STANDALONE)
    audiomgr.browserproofpoll(); // query real completion/errors; never starts playback
#endif

#ifdef OUTBREAK_BROWSER_SOLO
    profile.simulation = emscripten_get_now();
#endif
    computeraytable(camera1->o.x, camera1->o.y, dynfov());
#ifdef OUTBREAK_BROWSER_SOLO
    profile.visibility = emscripten_get_now();
#endif
    if(frame.frames>3 && !minimized)
    {
        gl_drawframe(screenw, screenh, frame.fps<lowfps ? frame.fps/lowfps : (frame.fps>highfps ? frame.fps/highfps : 1.0f), frame.fps, elapsed);
#ifdef __EMSCRIPTEN__
        browserrendered();
#ifdef OUTBREAK_BROWSER_SOLO
        if(ob_browser_map::checkpoint && !editmode && profile.objects >= profile.start)
        {
            extern vector<vertex> verts;
            publishgraphics(profile.start, profile.simulation, profile.visibility, profile.terrain, profile.props,
               profile.actors, profile.objects, emscripten_get_now(), camera1->o.x, camera1->o.y, camera1->o.z,
               camera1->yaw, camera1->pitch, profile.draws, verts.length()+profile.townVertices, profile.models, profile.rejected, profile.model,
               profile.ray, profile.infected[0], profile.infected[1], profile.infected[2], profile.infected[3]);
        }
#endif
#endif
        if(frame.frames>4) SDL_GL_SwapWindow(screen);
    }

    if(needsautoscreenshot)
    {
        showscores(true);
        // draw again after swapping buffers, to make sure menu is captured
        // in the screenshot regardless of which frame buffer is current
        if(!minimized)
        {
            gl_drawframe(screenw, screenh, frame.fps<lowfps ? frame.fps/lowfps : (frame.fps>highfps ? frame.fps/highfps : 1.0f), frame.fps, elapsed);
#ifdef __EMSCRIPTEN__
            browserrendered();
#endif
        }
        addsleep(0, "screenshot");
        needsautoscreenshot = false;
    }
#ifdef _DEBUG
    if(millis>frame.lastflush+60000) { fflush(stdout); frame.lastflush = millis; }
#endif
#ifndef __EMSCRIPTEN__
    pollautodownloadresponse();
    if(frame.onceauthed && sk)
    {
        frame.onceauthed = false;
        afterauth();
    }
#else
    browserpublish();
#endif
}

#ifdef __EMSCRIPTEN__
static void browserrequirefile(const char *name)
{
    if(getfilesize(name) <= 0) fatal("Missing required original browser asset: %s", name);
}

#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
EM_JS(void, browsermodelpublish, (int player, int base, int cla, int rvsf, int pistol, int assault, int pistolskin, int assaultskin), {
    Object.defineProperty(window, 'OUTBREAK_MODEL_DIAGNOSTICS', {
        value: Object.freeze({schema_version: 1, profile: 'network-client',
            preloads: Object.freeze([
                Object.freeze({name: 'playermodels', loaded: !!player}),
                Object.freeze({name: 'weapons/pistol/world', loaded: !!pistol}),
                Object.freeze({name: 'weapons/assault/world', loaded: !!assault})]),
            skins: Object.freeze([
                Object.freeze({name: 'packages/models/playermodels/skin.png', loaded: !!base}),
                Object.freeze({name: 'packages/models/playermodels/CLA/01.png', loaded: !!cla}),
                Object.freeze({name: 'packages/models/playermodels/RVSF/01.png', loaded: !!rvsf}),
                Object.freeze({name: 'packages/models/weapons/pistol/world/skin.png', loaded: !!pistolskin}),
                Object.freeze({name: 'packages/models/weapons/assault/world/skin.png', loaded: !!assaultskin})])}),
        writable: false, configurable: true, enumerable: true
    });
});

static void browserpreloadmodels()
{
    const char *files[] = {"tris.md2", "md2.cfg", "skin.png", "CLA/01.png", "RVSF/01.png", "license.txt"};
    loopi(6)
    {
        defformatstring(path)("packages/models/playermodels/%s", files[i]);
        browserrequirefile(path);
    }
    bool playerloaded = loadmodel("playermodels") != NULL; // original MD2 config/scale/animations
    bool skinsloaded[3];
    loopi(3)
    {
        defformatstring(path)("packages/models/playermodels/%s", files[i+2]);
        Texture *skin = textureload(path);
        skinsloaded[i] = skin && skin != notexture && skin->id != 0;
    }
    const char *weapons[] = {"weapons/pistol/world", "weapons/assault/world"};
    const char *weaponfiles[] = {"tris.md2", "md2.cfg", "skin.png"};
    browserrequirefile("packages/models/weapons/license.txt");
    loopi(2) loopj(3)
    {
        defformatstring(path)("packages/models/%s/%s", weapons[i], weaponfiles[j]);
        browserrequirefile(path);
    }
    bool weaponsloaded[2], weaponskinsloaded[2];
    loopi(2)
    {
        weaponsloaded[i] = loadmodel(weapons[i]) != NULL;
        defformatstring(path)("packages/models/%s/skin.png", weapons[i]);
        Texture *skin = textureload(path);
        weaponskinsloaded[i] = skin && skin != notexture && skin->id != 0;
    }
    browsermodelpublish(playerloaded, skinsloaded[0], skinsloaded[1], skinsloaded[2],
                        weaponsloaded[0], weaponsloaded[1], weaponskinsloaded[0], weaponskinsloaded[1]);
    if(!playerloaded) fatal("Cannot preload required original playermodels MD2");
    loopi(3) if(!skinsloaded[i]) fatal("Cannot preload required original player skin %s", files[i+2]);
    loopi(2)
    {
        if(!weaponsloaded[i]) fatal("Cannot preload required original weapon %s", weapons[i]);
        if(!weaponskinsloaded[i]) fatal("Cannot preload required original weapon skin %s", weapons[i]);
    }
}
#endif

#ifdef OUTBREAK_AUTHORITY
void match_start();
int humanPlayers=2;
extern "C" EMSCRIPTEN_KEEPALIVE int match_init(int rogues, int humans)
{
    if(!humans) humans=2;
    if(humans<2 || humans>MAX_HUMANS) return -1;
    humanPlayers=humans;
    if(chdir("/outbreak") != 0) return -1;
    ob_browser_map::checkpoint=true;
    ob_browser_map::rogues=rogues!=0;
    pushscontext(IEXC_CFG);
    persistidents=false;
    initing=NOT_INITING;
    entropy_init(uint(time(NULL)));
    enet_initialize();
    initclient();
    extern int nextmode;
    gamemode=nextmode=GMODE_OUTBREAKTEAMS;
    setvar("autodownload",0);
    initserver(false);
    extern void *downloaddemomenu;
    downloaddemomenu=addmenu("__outbreak_map_lifecycle",NULL,false);
    empty_world(7,true);
    extern string clientmap;
    copystring(clientmap,ob_browser_map::name());
    int res=load_world(clientmap);
    if(res || !ob_browser_map::startup_loaded(res,getclientmap(),hdr.maprevision,maploaded)) return -2;
    resetcamera();
    match_start();
    return 1;
}
#endif

static int browsermain()
{
    browserphase = "loading";
    browserpublish();
    if(chdir("/outbreak") != 0) fatal("Cannot enter required browser virtual directory /outbreak");
#ifdef OUTBREAK_BROWSER_SOLO
    ob_browser_map::checkpoint = EM_ASM_INT({ return Module.checkpoint ? 1 : 0; });
    ob_browser_map::online = ob_browser_map::checkpoint && EM_ASM_INT({ return Module.coop ? 1 : 0; });
    // Blackwood includes the standard town. Only CPU games can replace
    // the bundled district. Online clients always use the room's baked map.
    if(ob_browser_map::checkpoint && !ob_browser_map::online) EM_ASM({
        if(Module.town) {
            FS.writeFile('packages/maps/blackwood_checkpoint.cgz', Module.town.map);
            FS.writeFile('checkpoint.routes', Module.town.routes);
            FS.writeFile('town.mesh', Module.town.mesh);
        }
    });
    ob_browser_map::walkthrough = ob_browser_map::online || EM_ASM_INT({ return Module.walkthrough ? 1 : 0; });
    ob_browser_map::rogues = ob_browser_map::checkpoint && !ob_browser_map::walkthrough &&
        EM_ASM_INT({ return Module.rogues ? 1 : 0; });
    // Both online modes use the walkthrough flag to bypass local simulation.
    solo_render::view.squads = ob_browser_map::checkpoint &&
        (ob_browser_map::online || (!ob_browser_map::walkthrough && !EM_ASM_INT({ return +!!Module.rogues; })));
    ob_browser_map::startdistrict = clamp(EM_ASM_INT({ return Module.startDistrict | 0; }), 0, 3);
    outbreak_layout::townplan() = ob_browser_map::online ? 0 :
        clamp(EM_ASM_INT({ return Module.town ? Module.town.plan | 0 : 0; }), 0, outbreak_layout::town_count-1);
    ob_browser_map::walksite = clamp(EM_ASM_INT({ return Module.walksite | 0; }), 0, ob_browser_map::predator_lineup);
#endif
    const char *required[] = {
        "config/browser.cfg", "config/font.cfg", "config/default_map_settings.cfg",
        "packages/outbreak/fallback.png", "packages/outbreak/font.png",
        ob_browser_map::cgz_path(),
        // loadskymap(true) loads six faces even with the default empty loadsky.
        "packages/textures/skymaps/_lf.jpg", "packages/textures/skymaps/_rt.jpg",
        "packages/textures/skymaps/_ft.jpg", "packages/textures/skymaps/_bk.jpg",
        "packages/textures/skymaps/_dn.jpg", "packages/textures/skymaps/_up.jpg"
    };
    loopi(sizeof(required)/sizeof(required[0])) browserrequirefile(required[i]);
    const char *mapcfg = ob_browser_map::cfg_path();
    if(mapcfg) browserrequirefile(mapcfg); // only the fixed Swamp profile has no external CFG
    setlocale(LC_ALL, "POSIX");
    pushscontext(IEXC_CFG);
    persistidents = false;
    initing = INIT_RESET;
    // Memory entropy pool is needed for the real local handshake. Its optional
    // relative entropy-file read is confined to the virtual /outbreak tree.
    entropy_init(uint(time(NULL)));
    bootstrapentropy = 0; // no inherited screenshot-based entropy bootstrap
    initing = NOT_INITING;
    if(SDL_Init(SDL_INIT_TIMER|SDL_INIT_VIDEO) < 0) fatal("Unable to initialize browser SDL");
    if(enet_initialize() < 0) fatal("Unable to initialize local protocol module");
    initclient();
    extern int nextmode;
#ifdef OUTBREAK_BROWSER_SOLO
    gamemode = nextmode = GMODE_OUTBREAKTEAMS;
#else
    gamemode = nextmode = GMODE_DEATHMATCH;
#endif
#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
    player1->clientnum = -1;
    player1->state = CS_SPECTATE;
    player1->clientrole = CR_DEFAULT; // before any map load; parser owns genuine spawn
#endif
    loopi(NUMGUNS) crosshairnames[i] = gunnames[i] = guns[i].modelname;
    crosshairnames[GUN_AKIMBO] = gunnames[GUN_AKIMBO] = "akimbo";
    crosshairnames[CROSSHAIR_DEFAULT] = "default";
    crosshairnames[CROSSHAIR_TEAMMATE] = "teammate";
    crosshairnames[CROSSHAIR_SCOPE] = "scope";
    crosshairnames[CROSSHAIR_EDIT] = "edit";
    crosshairnames[CROSSHAIR_NUM] = gunnames[NUMGUNS] = "";
    // No host home, argument scripts, private auth, native configs or URI flow.
    if(!execfile("config/browser.cfg")) fatal("Cannot load original browser configuration");
#ifdef OUTBREAK_BROWSER_SOLO
    setfvar("sensitivity", clamp(EM_ASM_DOUBLE({ return Number(Module.sensitivity) || 3; }), 0.5, 10.0));
    copystring(player1->name, "Player", MAXNAMELEN+1);
#else
    setvar("audio", 1);
    setvar("soundvol", 96);
    setvar("musicvol", 0);
    audiomgr.browserproofpoll(); // uninitialized snapshot; no backend before gesture
#endif
#ifdef OUTBREAK_BROWSER_SOLO
    if(ob_browser_map::checkpoint) setvar("skyclip", 0);
#endif
    setvar("hudgun", 0);
    setvar("autodownload", 0);
    setvar("autogetmap", 0);
    fullscreen = 0;
#ifdef OUTBREAK_BROWSER_SOLO
    scr_w = EM_ASM_INT({ return Module.highResolution ? 1280 : 960; });
    scr_h = scr_w * 9 / 16;
#else
    if(scr_w < 0) scr_w = 960;
    if(scr_h < 0) scr_h = 540;
#endif
#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
    conoutf("NETWORK_BROWSER original MD2 player/default CLA/RVSF skins and pistol/assault world-model profile; other weapon visuals and HUD gun omitted. Stock weapon audio is not bundled; proof audio waits for canvas gesture. Native join/spawn requires remote protocol; not MVP acceptance.");
    conoutf("NETWORK_BROWSER selected map %s revision %d; actual load and remote receipt/spawn required.", ob_browser_map::name(), ob_browser_map::revision());
#else
#ifdef OUTBREAK_BROWSER_SOLO
    conoutf("Outbreak | Solo | %s", ob_browser_map::name());
#else
    conoutf("OFFLINE_MAP omissions: no bots, HUD weapon/local character model preload, or gameplay sound mapping. Original audio proof waits for canvas gesture; not P1/MVP acceptance.");
#endif
    initserver(false);
#endif
    // startmap unconditionally resets this container. It is an inert lifecycle
    // slot, not the inherited native menu tree or a browser download UI.
    extern void *downloaddemomenu;
    downloaddemomenu = addmenu("__outbreak_map_lifecycle", NULL, false);
    empty_world(7, true);
    if(SDL_InitSubSystem(SDL_INIT_VIDEO) < 0) fatal("Unable to initialize browser video");
    int useddepthbits = 0, usedfsaa = 0;
    setupscreen(useddepthbits, usedfsaa);
    gl_checkextensions();
    gl_init(screenw, screenh, useddepthbits, usedfsaa);
    notexture = noworldtexture = textureload("packages/outbreak/fallback.png");
    if(!notexture || !notexture->id) fatal("Cannot decode original browser fallback texture");
    // Existing loading-screen calls reuse the original texture instead of stock art.
    extern Texture *startscreen;
    startscreen = notexture;
    updateigraphs();
    if(!execfile("config/font.cfg") || !setfont("mono") || !setfont("default"))
        fatal("Cannot initialize original browser fonts");
    loadingscreen();
    particleinit(); // literal original aliases are inventoried by T027
    initing = NOT_INITING;
    uniformtexres = !hirestextures;
#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
    browserpreloadmodels(); // GL/fonts/config ready; before map/remote join/frame scheduling
#endif
    extern string clientmap;
    copystring(clientmap, ob_browser_map::name());
    int mapresult = load_world(clientmap);
#ifdef OUTBREAK_BROWSER_SOLO
    // Map ambience is optional in the keyboard-and-mouse solo profile.
    if(mapresult == 8 * LWW_MISSINGMEDIA) mapresult = 0;
#endif
    if(!ob_browser_map::startup_loaded(mapresult,getclientmap(),hdr.maprevision,maploaded))
        fatal("Original browser map failed validation/load (%d)", mapresult);
#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
    // No local handshake. Only T061's real remote parser can assign cn/life/join.
#else
#ifdef OUTBREAK_BROWSER_SOLO
    if(ob_browser_map::checkpoint && (!ob_browser_map::walkthrough || ob_browser_map::online))
    {
        extern void loadoutfits();
        loadoutfits();
        if(solo_render::view.squads) solo_town::load();
        // Decode infected meshes and skins before the round clock starts.
        // Otherwise the first visible wave stalls the character pass.
        auto preload = [](const char *name, int levels)
        {
            loopi(levels)
            {
                string path;
                solo_render::infectedModel(path, name, i);
                loadmodel(path);
            }
        };
        for(const char *name : outbreak_layout::walker_models) preload(name, 4);
        const char *predators[] = { "outbreak/stalker", "outbreak/screamer", "outbreak/brute", "outbreak/apex" };
        loopi(4) preload(predators[i], i == 3 ? 1 : 3);
        if(ob_browser_map::online) preload("outbreak/crawler", 3);
    }
#endif
#ifdef OUTBREAK_BROWSER_SOLO
    if(ob_browser_map::online) onlineview::start();
    else
#endif
    localconnect(); // Solo only
#endif
    resetcamera();
    inputgrab(false);
    inmainloop = true;
    browserstart();
#if defined(__EMSCRIPTEN__) && defined(OUTBREAK_NETWORK_CLIENT) && !defined(STANDALONE)
    browsernetworkstarted = true;
    browsernet_begin(); // exactly one boot after scene/input setup, before normal frames
#endif
    emscripten_set_main_loop(mainloopframe, 0, true);
    return EXIT_SUCCESS;
}
#endif

#define DEFAULTPROFILEPATH "profile"

int main(int argc, char **argv)
{
#ifdef __EMSCRIPTEN__
    return browsermain();
#else
    DEBUGCODE(sanitychecks());
    extern struct servercommandline scl;
    #ifdef WIN32
    //atexit((void (__cdecl *)(void))_CrtDumpMemoryLeaks);
    #ifndef _DEBUG
    #ifndef __GNUC__
    __try {
    #endif
    #endif
    // VS2017+ does not support %n in format strings by default due to security concerns.
    // However, currently we are making use of this functionality and therefore it is being enabled below.
    // In the future we should get rid of this. See also https://docs.microsoft.com/en-us/previous-versions/hf4y5e3w(v=vs.140)?redirectedfrom=MSDN
    _set_printf_count_output(1);
    #endif

    bool dedicated = false;
    bool quitdirectly = false;
    char *initscript = NULL;
    char *initdemo = NULL;

    setlocale(LC_ALL, "POSIX");
    if(bootclientlog) cvecprintf(*bootclientlog, "######## start logging: %s\n", timestring(true));

    const char *initmap = rndmapname();
    loopi(NUMGUNS) crosshairnames[i] = gunnames[i] = guns[i].modelname;
    crosshairnames[GUN_AKIMBO] = gunnames[GUN_AKIMBO] = "akimbo";
    crosshairnames[CROSSHAIR_DEFAULT] = "default";
    crosshairnames[CROSSHAIR_TEAMMATE] = "teammate";
    crosshairnames[CROSSHAIR_SCOPE] = "scope";
    crosshairnames[CROSSHAIR_EDIT] = "edit";
    crosshairnames[CROSSHAIR_NUM] = gunnames[NUMGUNS] = "";

    pushscontext(IEXC_CFG);
    persistidents = false;

    #define initlog(s) clientlogf("init: " s)

    if(*stream_capabilities()) clientlogf("info: %s", stream_capabilities());

    bool waitforauth = false;
    initing = INIT_RESET;
    for(int i = 1; i<argc; i++)
    {
        clientlogf("parsing commandline argument %d: \"%s\"", i, argv[i]);
        // server: ufimNFTLAckyxpDWrXBKIoOnPMVC
        if(!scl.checkarg(argv[i]))
        {
            char *a = &argv[i][2];
            if(argv[i][0]=='-') switch(argv[i][1])
            {
                case '-':
                    if(!strcmp(argv[i], "--home"))
                    {
                        sethomedir(DEFAULTPROFILEPATH);
                    }
                    else if(!strncmp(argv[i], "--home=", 7))
                    {
                        sethomedir(&argv[i][7]);
                    }
                    else if(!strncmp(argv[i], "--mod=", 6))
                    {
                        addpackagedir(&argv[i][6]);
                    }
                    else if(!strcmp(argv[i], "--init"))
                    {
                        if(!havehomedir()) sethomedir(DEFAULTPROFILEPATH);
                        execfile((char *)"config/init.cfg");
                        restoredinits = true;
                    }
                    else if(!strncmp(argv[i], "--init=", 7))
                    {
                        if(!havehomedir()) sethomedir(DEFAULTPROFILEPATH);
                        execfile(&argv[i][7]);
                        restoredinits = true;
                    }
                    else if(!strcmp(argv[i], "--version"))
                    {
                        printf("%.3f\n", AC_VERSION/1000.0f);
                        quitdirectly = true;
                    }
                    else if(!strcmp(argv[i], "--protocol"))
                    {
                        printf("%d\n", PROTOCOL_VERSION);
                        quitdirectly = true;
                    }
                    else if(!strncmp(argv[i], "--loadmap=", 10))
                    {
                        initmap = &argv[i][10];
                    }
                    else if(!strncmp(argv[i], "--loaddemo=", 11))
                    {
                        initdemo = &argv[i][11];
                    }
                    else conoutf("\f3unknown commandline switch: %s", argv[i]);
                    break;
                case 'd': dedicated = true; break;
                case 't': fullscreen = atoi(a); break;
                case 'w': scr_w  = atoi(a); break;
                case 'h': scr_h  = atoi(a); break;
                case 'z': depthbits = atoi(a); break;
                case 's': stencilbits = atoi(&argv[i][2]); break;
                case 'a': fsaa = atoi(a); break;
                case 'v': vsync = atoi(a); break;
                case 'e': initscript = &argv[i][2]; break;
                default:  conoutf("\f3unknown commandline option: -%c", argv[i][1]);
            }
            else if(!strncmp(argv[i], "assaultcube://", 14)) // browser direct connection
            {
                waitforauth = true;
                conoutf("\fUwill \f2connect\fU when authenticated."); // individual notification - usually first in console, so off screen when menu pops up
                aaconnect = newstring(argv[i]);//triggers connectprotocol(argv[i]); during afterauth()
            }
            else conoutf("\f3unknown commandline argument: %c", argv[i][0]);
        }
    }
    if(!havehomedir()) sethomedir(DEFAULTPROFILEPATH);
    entropy_init(time(NULL) + (uint)(size_t)&initscript + (uint)(size_t)entropy_init);
    initclientlog();
    if(quitdirectly) return EXIT_SUCCESS;
    if(waitforauth)
    {
        hudoutf("\f5.. \f2waiting \f4for \fUauth\f5entication .."); // general notification - more prominent to show things are about to happen
    }

    createconfigtemplates("config" PATHDIVS "configtemplates.zip");

    initing = NOT_INITING;

    #define SDLVERSIONSTRING  STRINGIFY(SDL_MAJOR_VERSION) "." STRINGIFY(SDL_MINOR_VERSION) "." STRINGIFY(SDL_PATCHLEVEL)
    initlog("sdl (" SDLVERSIONSTRING ")");
    int par = 0;
#ifdef _DEBUG
    par = SDL_INIT_NOPARACHUTE;
#endif
    if(SDL_Init(SDL_INIT_TIMER|SDL_INIT_VIDEO|par)<0) fatal("Unable to initialize SDL");
    SDL_version sdlver;
    SDL_GetVersion(&sdlver);
    if(SDL_COMPILEDVERSION != SDL_VERSIONNUM(sdlver.major, sdlver.minor, sdlver.patch))
        clientlogf("SDL: compiled version " SDLVERSIONSTRING ", linked version %u.%u.%u", sdlver.major, sdlver.minor, sdlver.patch);

#if 0
    if(highprocesspriority) setprocesspriority(true);
#endif

    if (!dedicated) initlog("net (" STRINGIFY(ENET_VERSION_MAJOR) "." STRINGIFY(ENET_VERSION_MINOR) "." STRINGIFY(ENET_VERSION_PATCH) ")");
    if(enet_initialize()<0) fatal("Unable to initialise network module");

    if (!dedicated) initclient();

    initserver(dedicated);  // never returns if dedicated

    initlog("world (" STRINGIFY(AC_VERSION) ")");
    empty_world(7, true);

    initlog("video: sdl");
    if(SDL_InitSubSystem(SDL_INIT_VIDEO)<0) fatal("Unable to initialize SDL Video");

    initlog("video: mode");
    int useddepthbits = 0, usedfsaa = 0;
    setupscreen(useddepthbits, usedfsaa);

    initlog("video: misc");

#ifndef __APPLE__
    SDL_Surface *icon = IMG_Load("packages/misc/icon.png");
    SDL_SetWindowIcon(screen, icon);
#endif

#ifdef __APPLE__
    // Fix https://github.com/assaultcube/AC/issues/300
    SDL_SetHintWithPriority(SDL_HINT_MOUSE_RELATIVE_MODE_WARP, "1", SDL_HINT_OVERRIDE);
#endif

    SDL_ShowCursor(0);

    initlog("gl");
    gl_checkextensions();
    gl_init(screenw, screenh, useddepthbits, usedfsaa);

    notexture = noworldtexture = textureload("packages/misc/notexture.jpg");
    if(!notexture) fatal("could not find core textures (hint: run AssaultCube from the parent of the bin directory)");

    initlog("console");
    updateigraphs();
    autostartscripts("_veryfirst_");
    // Main font file, all other font files execute from here.
    if(!execfile("config/font.cfg")) fatal("cannot find default font definitions");
    // Check these 2 standard fonts have been executed.
    if(!setfont("mono")) fatal("no mono font specified");
    if(!setfont("default")) fatal("no default font specified");

    loadingscreen();

    particleinit();

    initlog("sound");
    audiomgr.initsound();

    initlog("cfg");
    extern void *scoremenu, *servmenu, *searchmenu, *serverinfomenu, *kickmenu, *banmenu, *forceteammenu, *giveadminmenu, *docmenu, *applymenu, *downloaddemomenu;
    scoremenu = addmenu("score", "columns", false, renderscores, NULL, false, true);
    servmenu = addmenu("server", NULL, true, refreshservers, serverskey);
    searchmenu = addmenu("search", NULL, true, refreshservers, serverskey);
    serverinfomenu = addmenu("serverinfo", "extended server information (F5: refresh)", true, refreshservers, serverinfokey);
    kickmenu = addmenu("kick player", NULL, true, refreshsopmenu);
    banmenu = addmenu("ban player", NULL, true, refreshsopmenu);
    forceteammenu = addmenu("force team", NULL, true, refreshsopmenu);
    giveadminmenu = addmenu("give admin", NULL, true, refreshsopmenu);
    docmenu = addmenu("reference", NULL, true, renderdocmenu);
    applymenu = addmenu("apply", "apply changes now?", true, refreshapplymenu);
    downloaddemomenu = addmenu("Download demo", NULL, true);

    exec("config/scontext.cfg");
    exec("config/keymap.cfg");
    execfile("config/mapmodelattributes.cfg");
    exec("config/menus.cfg");
    exec("config/scripts.cfg");
    exec("config/prefabs.cfg");
    registerdefaultsounds();
    exec("config/sounds.cfg");
    exec("config/securemaps.cfg");
    exec("config/admin.cfg");
    execfile("config/servers.cfg");
    execfile("config/pcksources.cfg");
    execfile("config/authkeys.cfg");
    execfile("config/authprivate.cfg");
    loadcertdir();
    loadhistory();
    setupautodownload();
    int xmn = loadallxmaps();
    if(xmn) conoutf("loaded %d xmaps", xmn);
    persistidents = true;

    static char resdata[] = { 112, 97, 99, 107, 97, 103, 101, 115, 47, 116, 101, 120, 116, 117, 114, 101, 115, 47, 107, 117, 114, 116, 47, 107, 108, 105, 116, 101, 50, 46, 106, 112, 103, 0 };
    stream *f = opengzfile(resdata, "rb");
    if(f)
    {
        int n = f->getlil<int>();
        loopi(n)
        {
            string s;
            f->read(s, sizeof(string));
            enet_uint32 c = f->getlil<enet_uint32>();
            setresdata(s, c);
        }
        delete f;
    }

    autostartscripts("_beforesaved_");
    initing = INIT_LOAD;
    if(!execfile("config/saved.cfg"))
    {
        exec("config/defaults.cfg");
        bootstrapentropy += 5 + rnd(7);
    }
    autostartscripts("_aftersaved_");
    exechook(HOOK_SP_MP, "afterinit", "");
    if(waitforauth)
    {
        bakshowmenuonstartup = !strcmp(getalias("showmenuonstartup"),"1")?1:0;
        alias("showmenuonstartup","0");
    }
    autostartscripts("");    // all remaining scripts
    execfile("config/autoexec.cfg");
    exechook(HOOK_SP_MP, "autoexec", "");




    initing = NOT_INITING;
    uniformtexres = !hirestextures;

    initlog("models");
    preload_playermodels();
    preload_hudguns();
    preload_entmodels();

    initlog("docs");
    persistidents = false;
    execfile("config/docs.cfg");
    persistidents = true;

    initlog("localconnect");
    extern string clientmap;

    if(initdemo)
    {
        extern int gamemode;
        gamemode = -1;
        copystring(clientmap, initdemo);
    }
    else
    copystring(clientmap, initmap); // ac_complex for 1.0, ac_shine for 1.1, ..

    localconnect();

    if(initscript) execute(initscript);

    initlog("mainloop");

    inputgrab(grabinput = true);

    inmainloop = true;
    if(scl.logident[0])
    { // "-Nxxx" sets the number of client log lines to xxx (after init)
        extern int clientloglinesremaining;
        clientloglinesremaining = atoi(scl.logident);  // dual-use for scl.logident
    }
#ifdef __EMSCRIPTEN__
    browserstart();
    emscripten_set_main_loop(mainloopframe, 0, true);
#else
    for(;;) mainloopframe();
#endif

    quit();
    return EXIT_SUCCESS;

#if defined(WIN32) && !defined(_DEBUG) && !defined(__GNUC__)
    } __except(stackdumper(0, GetExceptionInformation()), EXCEPTION_CONTINUE_SEARCH) { return 0; }
#endif
#endif
}

VAR(version, 1, AC_VERSION, 0);
VAR(protocol, 1, PROTOCOL_VERSION, 0);
