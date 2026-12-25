/* M27: moduli Mupen64Plus che girano le chiamate a m27_host64. Si compila tre volte: -DGFX, -DAUDIO, -DINPUT */
typedef unsigned U; typedef void *P; typedef int I;
#define API __attribute__((visibility("default")))
int raise(int s) { return 0; }	/* solo per libgcc */
API I PluginGetVersion(I *type, I *ver, I *api, const char **name, I *cap)
{
#ifdef GFX
	if (type) *type = 2; if (api) *api = 0x20200; if (name) *name = "M27 video";
#elif defined AUDIO
	if (type) *type = 3; if (api) *api = 0x20000; if (name) *name = "M27 audio";
#else
	if (type) *type = 4; if (api) *api = 0x20000; if (name) *name = "M27 comandi";
#endif
	if (ver) *ver = 0x10000;
	if (cap) *cap = 0;
	return 0;
}
#ifdef GFX
extern P m27_real(const char *); extern void m27_frame(void);
/* passaggio diretto: argomenti in registri e pila restano dove sono */
#define FWD(n) __attribute__((used)) static P q_##n; __asm__(".text\n.arm\n.globl " #n "\n.type " #n ",%function\n" #n ":\n ldr ip,1f\n2: add ip,pc,ip\n ldr pc,[ip]\n1: .word q_" #n "-(2b+8)\n");
FWD(ChangeWindow) FWD(InitiateGFX) FWD(MoveScreen) FWD(ProcessDList) FWD(ProcessRDPList) FWD(RomClosed) FWD(ShowCFB) FWD(ViStatusChanged) FWD(ViWidthChanged)
FWD(ReadScreen2) FWD(SetRenderingCallback) FWD(ResizeVideoOutput) FWD(FBRead) FWD(FBWrite) FWD(FBGetFrameBufferInfo)
static void (*q_UpdateScreen)(void);
static void nothing(void) {}
#define GET(n) if (!(q_##n = m27_real(#n))) q_##n = nothing;
API I PluginStartup(P core, P ctx, P dbg)
{
	I (*f)(P, P, P) = m27_real("PluginStartup");
	GET(ChangeWindow) GET(InitiateGFX) GET(MoveScreen) GET(ProcessDList) GET(ProcessRDPList) GET(RomClosed) GET(ShowCFB) GET(ViStatusChanged) GET(ViWidthChanged)
	GET(ReadScreen2) GET(SetRenderingCallback) GET(ResizeVideoOutput) GET(FBRead) GET(FBWrite) GET(FBGetFrameBufferInfo) GET(UpdateScreen)
	return f ? f(core, ctx, dbg) : 0;
}
API I PluginShutdown(void) { I (*f)(void) = m27_real("PluginShutdown"); return f ? f() : 0; }
/* gln64 dell'app apre la grafica solo quando glielo dice Android: qui lo si fa all'avvio della ROM */
extern int m27_window(void);
API I RomOpen(void)
{
	I (*f)(void) = m27_real("RomOpen"), k = f ? f() : 0;
	void (*g)(void) = m27_real("StartGL");
	if (g && !m27_window()) g();
	return k && m27_window();
}
API void UpdateScreen(void) { q_UpdateScreen(); m27_frame(); }
#else
API I PluginStartup(P core, P ctx, P dbg) { return 0; }
API I PluginShutdown(void) { return 0; }
API I RomOpen(void) { return 1; }
API void RomClosed(void) {}
#ifdef AUDIO
extern void m27_audio(const U *, int), m27_rate(int);
typedef struct { unsigned char *rdram, *dmem, *imem; U *mi, *addr, *len, *ctl, *status, *dac, *bit; P check; } Info;
static Info ai;
API void AiDacrateChanged(I sys) { U clk = sys == 1 ? 49656530 : sys == 2 ? 48628316 : 48681812; m27_rate(clk / (*ai.dac + 1)); }
API void AiLenChanged(void) { m27_audio((U *)(ai.rdram + (*ai.addr & 0xfffff8)), (*ai.len & 0x3fff8) / 4); }
API I InitiateAudio(Info i) { ai = i; return 1; }
API void ProcessAList(void) {} API void SetSpeedFactor(I p) {} API void VolumeUp(void) {} API void VolumeDown(void) {} API I VolumeGetLevel(void) { return 100; } API void VolumeSetLevel(I l) {} API void VolumeMute(void) {}
API const char *VolumeGetString(void) { return "100%"; }
#else
extern U m27_keys(void);
typedef struct { I present, raw, plugin; } Control; typedef struct { Control *c; } CInfo;
API void InitiateControllers(CInfo i) { i.c[0].present = 1; i.c[0].raw = 0; i.c[0].plugin = 2; }	/* con Controller Pak */
API void GetKeys(I n, U *k) { *k = n ? 0 : m27_keys(); }
API void ControllerCommand(I n, unsigned char *c) {} API void ReadController(I n, unsigned char *c) {} API void SDL_KeyDown(I m, I s) {} API void SDL_KeyUp(I m, I s) {}
#endif
#endif
