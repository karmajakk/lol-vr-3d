// lol-vr-3d — son 3D (voir spatial.h).
#include "spatial.h"
#include "crashlog.h"

#include <dlfcn.h>
#include <string.h>

#include <atomic>
#include <mutex>
#include <vector>

#include "third_party/AL/al.h"
#include "third_party/AL/alc.h"
#include "third_party/AL/alext.h"
#include "third_party/AL/efx.h"

#ifdef __ANDROID__
#include <android/log.h>
#define SPATIAL_LOG(...) __android_log_print(ANDROID_LOG_INFO, "lolvr-son3d", __VA_ARGS__)
#else
#include <stdio.h>
#define SPATIAL_LOG(...) (fprintf(stderr, __VA_ARGS__), fprintf(stderr, "\n"))
#endif

namespace lolvr {

namespace {

// Le rendu se fait par blocs fixes : chaque source garde toujours un bloc d'avance dans sa file, elle
// ne s'arrête jamais (un redémarrage ferait un clic). Le retard : un bloc (5 ms à 48 kHz).
const int kBlock = 256;
const int kBuffersPerSource = 4;

// Les fonctions d'OpenAL Soft, prises dans libopenal.so à la demande (l'application ne dépend pas de
// la bibliothèque : sans elle, le réglage n'a simplement pas d'effet).
struct Al {
	void *lib = nullptr;
	LPALCLOOPBACKOPENDEVICESOFT loopbackOpen = nullptr;
	LPALCISRENDERFORMATSUPPORTEDSOFT formatSupported = nullptr;
	LPALCRENDERSAMPLESSOFT render = nullptr;
	LPALCCREATECONTEXT createContext = nullptr;
	LPALCMAKECONTEXTCURRENT makeCurrent = nullptr;
	LPALCGETINTEGERV getIntegerv = nullptr;
	LPALCGETSTRING getString = nullptr;
	LPALCGETPROCADDRESS alcProc = nullptr;
	LPALGETPROCADDRESS alProc = nullptr;
	LPALDISTANCEMODEL distanceModel = nullptr;
	LPALLISTENERF listenerf = nullptr;
	LPALLISTENER3F listener3f = nullptr;
	LPALLISTENERFV listenerfv = nullptr;
	LPALGENSOURCES genSources = nullptr;
	LPALSOURCEI sourcei = nullptr;
	LPALSOURCEF sourcef = nullptr;
	LPALSOURCE3F source3f = nullptr;
	LPALGETSOURCEI getSourcei = nullptr;
	LPALSOURCEPLAY play = nullptr;
	LPALSOURCEQUEUEBUFFERS queue = nullptr;
	LPALSOURCEUNQUEUEBUFFERS unqueue = nullptr;
	LPALGENBUFFERS genBuffers = nullptr;
	LPALBUFFERDATA bufferData = nullptr;
	LPALGENFILTERS genFilters = nullptr;
	LPALFILTERI filteri = nullptr;
	LPALFILTERF filterf = nullptr;
};

template <class T>
bool sym(void *lib, const char *name, T &out) {
	out = (T)dlsym(lib, name);
	return out != nullptr;
}

struct State {
	std::mutex lock; // (fil d'affichage : le chargement ; fil audio : le rendu)
	Al al;
	bool loaded = false, failed = false;
	int rate = 0;
	ALCdevice *device = nullptr;
	ALCcontext *context = nullptr;
	ALuint source[kSpatialSlots] = {0};
	ALuint buffer[kSpatialSlots][kBuffersPerSource] = {{0}};
	int freeCount[kSpatialSlots] = {0};
	ALuint freeBuf[kSpatialSlots][kBuffersPerSource] = {{0}};
	ALuint filter[kSpatialSlots] = {0};
	bool efx = false;
	// Les échantillons en attente d'un bloc complet, et la sortie rendue pas encore jouée.
	int16_t stage[kSpatialSlots][kBlock];
	int staged = 0;
	std::vector<int16_t> outFifo; // stéréo
	size_t outRead = 0;
	bool primed = false;
	std::vector<int16_t> rendered;
};

struct Shared {
	std::atomic<int> enabled{0};
	std::atomic<float> listener[3], fwd[3], up[3];
	std::atomic<int> active[kSpatialSlots];
	std::atomic<float> pos[kSpatialSlots][3], occlusion[kSpatialSlots];
	Shared() {
		for (int i = 0; i < 3; i++) {
			listener[i] = 0.0f;
			fwd[i] = i == 2 ? -1.0f : 0.0f;
			up[i] = i == 1 ? 1.0f : 0.0f;
		}
		for (int s = 0; s < kSpatialSlots; s++) {
			active[s] = 0;
			occlusion[s] = 0.0f;
			for (int i = 0; i < 3; i++)
				pos[s][i] = 0.0f;
		}
	}
};

State st;
Shared g;

bool loadAl(int rate) {
	Al &a = st.al;
	const char *names[] = {"libopenal.so", "libopenal.so.1"};
	for (const char *n : names)
		if (!a.lib)
			a.lib = dlopen(n, RTLD_NOW | RTLD_LOCAL);
	if (!a.lib) {
		SPATIAL_LOG("son 3D : libopenal.so introuvable (%s)", dlerror());
		return false;
	}
	lolvr::crashLogRefreshModules(); // (1.5.5) pour que le journal des plantages connaisse OpenAL
	bool ok = sym(a.lib, "alcGetProcAddress", a.alcProc) && sym(a.lib, "alGetProcAddress", a.alProc) &&
	          sym(a.lib, "alcCreateContext", a.createContext) && sym(a.lib, "alcMakeContextCurrent", a.makeCurrent) &&
	          sym(a.lib, "alcGetIntegerv", a.getIntegerv) && sym(a.lib, "alcGetString", a.getString) &&
	          sym(a.lib, "alDistanceModel", a.distanceModel) && sym(a.lib, "alListenerf", a.listenerf) &&
	          sym(a.lib, "alListener3f", a.listener3f) && sym(a.lib, "alListenerfv", a.listenerfv) &&
	          sym(a.lib, "alGenSources", a.genSources) && sym(a.lib, "alSourcei", a.sourcei) && sym(a.lib, "alSourcef", a.sourcef) &&
	          sym(a.lib, "alSource3f", a.source3f) && sym(a.lib, "alGetSourcei", a.getSourcei) && sym(a.lib, "alSourcePlay", a.play) &&
	          sym(a.lib, "alSourceQueueBuffers", a.queue) && sym(a.lib, "alSourceUnqueueBuffers", a.unqueue) &&
	          sym(a.lib, "alGenBuffers", a.genBuffers) && sym(a.lib, "alBufferData", a.bufferData);
	if (!ok) {
		SPATIAL_LOG("son 3D : fonctions d'OpenAL manquantes");
		return false;
	}
	a.loopbackOpen = (LPALCLOOPBACKOPENDEVICESOFT)a.alcProc(nullptr, "alcLoopbackOpenDeviceSOFT");
	a.formatSupported = (LPALCISRENDERFORMATSUPPORTEDSOFT)a.alcProc(nullptr, "alcIsRenderFormatSupportedSOFT");
	a.render = (LPALCRENDERSAMPLESSOFT)a.alcProc(nullptr, "alcRenderSamplesSOFT");
	if (!a.loopbackOpen || !a.render) {
		SPATIAL_LOG("son 3D : pas de rendu en boucle (ALC_SOFT_loopback)");
		return false;
	}
	st.device = a.loopbackOpen(nullptr);
	if (!st.device)
		return false;
	const ALCint attrs[] = {ALC_FORMAT_CHANNELS_SOFT, ALC_STEREO_SOFT, ALC_FORMAT_TYPE_SOFT, ALC_SHORT_SOFT, ALC_FREQUENCY, rate,
	                        ALC_HRTF_SOFT, ALC_TRUE, 0};
	st.context = a.createContext(st.device, attrs);
	if (!st.context || !a.makeCurrent(st.context)) {
		SPATIAL_LOG("son 3D : contexte impossible");
		return false;
	}
	ALCint hrtf = 0;
	a.getIntegerv(st.device, ALC_HRTF_SOFT, 1, &hrtf);
	SPATIAL_LOG("son 3D : OpenAL Soft prêt, %d Hz, HRTF %s (%s)", rate, hrtf ? "oui" : "non",
	            hrtf ? a.getString(st.device, ALC_HRTF_SPECIFIER_SOFT) : "-");
	// Le volume reste celui du jeu (la distance, les murs) : pas d'atténuation ici.
	a.distanceModel(AL_NONE);
	// (le rendu binaural est plus faible que le son d'origine : -6 dB devant, -2 dB de côté ; mesuré sur le banc)
	a.listenerf(AL_GAIN, 1.7f);
	// L'étouffement derrière un mur : un passe-bas par source (EFX).
	a.genFilters = (LPALGENFILTERS)a.alProc("alGenFilters");
	a.filteri = (LPALFILTERI)a.alProc("alFilteri");
	a.filterf = (LPALFILTERF)a.alProc("alFilterf");
	st.efx = a.genFilters && a.filteri && a.filterf;
	a.genSources(kSpatialSlots, st.source);
	for (int s = 0; s < kSpatialSlots; s++) {
		a.genBuffers(kBuffersPerSource, st.buffer[s]);
		st.freeCount[s] = kBuffersPerSource;
		for (int b = 0; b < kBuffersPerSource; b++)
			st.freeBuf[s][b] = st.buffer[s][b];
		if (st.efx) {
			a.genFilters(1, &st.filter[s]);
			a.filteri(st.filter[s], AL_FILTER_TYPE, AL_FILTER_LOWPASS);
			a.filterf(st.filter[s], AL_LOWPASS_GAIN, 1.0f);
			a.filterf(st.filter[s], AL_LOWPASS_GAINHF, 1.0f);
			a.sourcei(st.source[s], AL_DIRECT_FILTER, (ALint)st.filter[s]);
		}
	}
	st.rate = rate;
	st.rendered.assign((size_t)kBlock * 2, 0);
	return true;
}

// Une source reçoit un bloc (les tampons déjà joués reviennent dans la réserve) ; arrêtée, elle repart.
void feed(int s, const int16_t *mono) {
	Al &a = st.al;
	ALint done = 0;
	a.getSourcei(st.source[s], AL_BUFFERS_PROCESSED, &done);
	while (done-- > 0 && st.freeCount[s] < kBuffersPerSource) {
		ALuint b = 0;
		a.unqueue(st.source[s], 1, &b);
		st.freeBuf[s][st.freeCount[s]++] = b;
	}
	if (st.freeCount[s] == 0)
		return; // (ne devrait pas arriver : on rend autant qu'on donne)
	const ALuint b = st.freeBuf[s][--st.freeCount[s]];
	a.bufferData(b, AL_FORMAT_MONO16, mono, kBlock * (ALsizei)sizeof(int16_t), st.rate);
	a.queue(st.source[s], 1, &b);
	ALint state = 0;
	a.getSourcei(st.source[s], AL_SOURCE_STATE, &state);
	if (state != AL_PLAYING)
		a.play(st.source[s]);
}

void prime() {
	// Un bloc de silence d'avance dans chaque source, et un en sortie.
	static int16_t zeros[kBlock] = {0};
	for (int s = 0; s < kSpatialSlots; s++)
		feed(s, zeros);
	st.outFifo.assign((size_t)kBlock * 2, 0);
	st.outRead = 0;
	st.staged = 0;
	st.primed = true;
}

void renderBlock() {
	Al &a = st.al;
	const float lp[3] = {g.listener[0].load(), g.listener[1].load(), g.listener[2].load()};
	const float ori[6] = {g.fwd[0].load(), g.fwd[1].load(), g.fwd[2].load(), g.up[0].load(), g.up[1].load(), g.up[2].load()};
	a.listener3f(AL_POSITION, lp[0], lp[1], lp[2]);
	a.listenerfv(AL_ORIENTATION, ori);
	for (int s = 0; s < kSpatialSlots; s++) {
		a.source3f(st.source[s], AL_POSITION, g.pos[s][0].load(), g.pos[s][1].load(), g.pos[s][2].load());
		if (st.efx) {
			const float occ = clampf(g.occlusion[s].load(), 0.0f, 1.0f);
			a.filterf(st.filter[s], AL_LOWPASS_GAINHF, 1.0f - 0.8f * occ);
			a.sourcei(st.source[s], AL_DIRECT_FILTER, (ALint)st.filter[s]);
		}
		feed(s, st.stage[s]);
	}
	a.render(st.device, st.rendered.data(), kBlock);
	// (la file de sortie : ce qui a été joué est retiré de temps en temps)
	if (st.outRead > 0 && st.outRead * 2 >= st.outFifo.size()) {
		st.outFifo.erase(st.outFifo.begin(), st.outFifo.begin() + (long)st.outRead * 2);
		st.outRead = 0;
	}
	st.outFifo.insert(st.outFifo.end(), st.rendered.begin(), st.rendered.end());
}

} // namespace

Spatial &Spatial::get() {
	static Spatial s;
	return s;
}

bool Spatial::setEnabled(bool on, int sampleRate) {
	if (on && !st.loaded && !st.failed) {
		std::lock_guard<std::mutex> lk(st.lock);
		if (loadAl(sampleRate > 0 ? sampleRate : 48000))
			st.loaded = true;
		else
			st.failed = true;
	}
	g.enabled.store(on && st.loaded ? 1 : 0);
	return on ? st.loaded : true;
}

bool Spatial::enabled() const {
	return g.enabled.load() != 0;
}

void Spatial::setListener(Vec3 pos, Quat rot) {
	const Vec3 f = rotate(rot, {0, 0, -1}), u = rotate(rot, {0, 1, 0});
	const float p[3] = {pos.x, pos.y, pos.z}, ff[3] = {f.x, f.y, f.z}, uu[3] = {u.x, u.y, u.z};
	for (int i = 0; i < 3; i++) {
		g.listener[i].store(p[i], std::memory_order_relaxed);
		g.fwd[i].store(ff[i], std::memory_order_relaxed);
		g.up[i].store(uu[i], std::memory_order_relaxed);
	}
}

void Spatial::setSource(int slot, bool active, Vec3 pos, float occlusion) {
	if (slot < 0 || slot >= kSpatialSlots)
		return;
	g.active[slot].store(active ? 1 : 0, std::memory_order_relaxed);
	g.pos[slot][0].store(pos.x, std::memory_order_relaxed);
	g.pos[slot][1].store(pos.y, std::memory_order_relaxed);
	g.pos[slot][2].store(pos.z, std::memory_order_relaxed);
	g.occlusion[slot].store(occlusion, std::memory_order_relaxed);
}

void Spatial::process(int16_t *out, const int16_t *slots, size_t frames) {
	if (!g.enabled.load(std::memory_order_relaxed)) {
		st.primed = false; // (au retour, on repart d'un état propre)
		return;
	}
	std::unique_lock<std::mutex> lk(st.lock, std::try_to_lock);
	if (!lk.owns_lock() || !st.loaded)
		return;
	if (!st.primed)
		prime();
	for (size_t i = 0; i < frames; i++) {
		for (int s = 0; s < kSpatialSlots; s++)
			st.stage[s][st.staged] = slots ? slots[i * kSpatialSlots + s] : 0;
		if (++st.staged == kBlock) {
			renderBlock();
			st.staged = 0;
		}
	}
	// Ajouté au son du jeu, écrêté.
	const size_t avail = st.outFifo.size() / 2 - st.outRead;
	const size_t n = frames < avail ? frames : avail;
	const int16_t *src = st.outFifo.data() + st.outRead * 2;
	for (size_t i = 0; i < n * 2; i++) {
		int v = (int)out[i] + (int)src[i];
		out[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
	}
	st.outRead += n;
}

} // namespace lolvr
