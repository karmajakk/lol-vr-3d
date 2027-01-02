#include <algorithm>
// Essai de bout en bout, hors casque : fait tourner le vrai jeu (cœur ScummVM pour Linux), suit un
// petit scénario d'actions, puis rend le donjon 3D à la position du groupe à côté de l'image du jeu.
// Usage : e2e_test <système> <sauvegardes> <jeu> <sortie> "<actions>"
// Actions, séparées par « ; » : wait S | key NOM | click U V | rclick U V | shot NOM | dungeon NOM
//   NOM de touche : esc, enter, up, down, left, right, space, ou une lettre.
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include "spatial.h"
#include "core_host.h"
#include "dungeon.h"
#include "dungeon_data.h"
#include "scene.h"
#include "libretro.h"
#include "ui.h"

using namespace lolvr;

static const int W = 960, H = 720;

static void logLine(int level, const char *msg) {
	if (level >= 2)
		fprintf(stderr, "[%d] %s%s", level, msg, (msg[0] && msg[strlen(msg) - 1] == '\n') ? "" : "\n");
}

static void saveFrame(const Frame &f, const std::string &path) {
	FILE *fp = fopen(path.c_str(), "wb");
	if (!fp)
		return;
	fprintf(fp, "P6\n%d %d\n255\n", f.width, f.height);
	for (size_t i = 0; i < (size_t)f.width * f.height; i++)
		fwrite(&f.rgba[i * 4], 1, 3, fp);
	fclose(fp);
	printf("écrit %s\n", path.c_str());
}

static void saveGl(const std::string &path) {
	std::vector<uint8_t> px((size_t)W * H * 4);
	glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
	FILE *f = fopen(path.c_str(), "wb");
	if (!f)
		return;
	fprintf(f, "P6\n%d %d\n255\n", W, H);
	for (int y = H - 1; y >= 0; y--)
		for (int x = 0; x < W; x++)
			fwrite(&px[((size_t)y * W + x) * 4], 1, 3, f);
	fclose(f);
	printf("écrit %s\n", path.c_str());
}

extern "C" void retro_lolvr_teleport(int level, int block, int dir);
extern "C" void retro_lolvr_test_spell(int spell);
extern "C" void retro_lolvr_test_shield(int on);

static unsigned keyCode(const std::string &k) {
	if (k == "esc") return RETROK_ESCAPE;
	if (k == "enter") return RETROK_RETURN;
	if (k == "up") return RETROK_UP;
	if (k == "down") return RETROK_DOWN;
	if (k == "left") return RETROK_LEFT;
	if (k == "right") return RETROK_RIGHT;
	if (k == "space") return RETROK_SPACE;
	if (k == "turnl") return RETROK_HOME;
	if (k == "turnr") return RETROK_PAGEUP;
	if (k.size() == 1) return (unsigned)k[0];
	return 0;
}

int main(int argc, char **argv) {
	if (argc < 6) {
		fprintf(stderr, "usage: %s system saves game out actions\n", argv[0]);
		return 2;
	}
	std::string out = argv[4];
	HostConfig cfg;
	cfg.systemDir = argv[1];
	cfg.saveDir = argv[2];
	cfg.gameDir = argv[3];
	if (const char *l = getenv("LOLVR_LANG"))
		cfg.language = atoi(l); // la langue choisie dans le casque
	if (const char *v = getenv("LOLVR_VERSION"))
		cfg.modVersion = atoi(v); // (10904 : 1.9.4, écrite sur l'écran titre)
	cfg.log = logLine;
	CoreHost &host = CoreHost::get();
	if (!host.start(cfg))
		return 1;
	// Le groupe ne prend pas de coups (LOLVR_BOUCLIER=0 pour les prendre) : les longues vérifications
	// traversent des lieux dangereux.
	{
		const char *b = getenv("LOLVR_BOUCLIER");
		retro_lolvr_test_shield(!b || atoi(b) != 0);
	}

	// OpenGL hors écran pour le donjon
	EGLDisplay dpy = eglGetPlatformDisplay(0x31DD, EGL_DEFAULT_DISPLAY, nullptr);
	eglInitialize(dpy, nullptr, nullptr);
	EGLint ca[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_NONE};
	EGLConfig ecfg;
	EGLint n;
	eglChooseConfig(dpy, ca, &ecfg, 1, &n);
	eglBindAPI(EGL_OPENGL_ES_API);
	EGLint xa[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
	EGLContext ctx = eglCreateContext(dpy, ecfg, EGL_NO_CONTEXT, xa);
	eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx);
	GLuint fbo, color, depth;
	glGenFramebuffers(1, &fbo);
	glGenTextures(1, &color);
	glBindTexture(GL_TEXTURE_2D, color);
	glTexStorage2D(GL_TEXTURE_2D, 1, GL_SRGB8_ALPHA8, W, H);
	glGenRenderbuffers(1, &depth);
	glBindRenderbuffer(GL_RENDERBUFFER, depth);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, W, H);
	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
	Dungeon dun;
	dun.init(true);
	// LOLVR_RELIEF=1 : le relief des monstres et des personnages (le réglage)
	dun.setRelief(getenv("LOLVR_RELIEF") != nullptr);

	Frame f;
	LevelSnapshot lvl;
	DungeonTextures tex;
	int builtDir = -1;
	std::vector<DungeonVertex> builtVerts; // (pour « rayon »)
	uint32_t builtGfx = 0, builtWalls = 0, builtCapture = 0, builtPlaces = 0;
	int16_t audio[960];
	uint32_t lastHurt = 0;
	// Le son 3D (op « son3d FICHIER ») : à partir de là, tout le son lu passe par le rendu 3D et est
	// écrit dans un .wav ; chaque nouveau bruitage placé est noté (sa place, sa case, sa direction).
	FILE *wav = nullptr;
	size_t wavFrames = 0;
	uint32_t slotSeq = 0;
	int16_t slots[480 * 6];
	auto readAud = [&]() {
		if (!wav) {
			host.readAudio(audio, 480);
			return;
		}
		host.readAudio(audio, 480, slots);
		int blocks[6];
		const uint32_t seq = host.spatialSlots(blocks);
		LevelSnapshot w;
		const bool hasL = host.levelSnapshot(w);
		// (l'auditeur au centre de la case du groupe, tourné comme lui ; le nord = -z)
		float px = 0, pz = 0;
		if (hasL)
			blockCenter(w.block, px, pz);
		const float yaw = hasL ? (float)(w.direction & 3) * 1.5707963f : 0.0f;
		for (int k = 0; k < 6; k++) {
			const bool on = hasL && blocks[k] >= 0 && (blocks[k] >> 10) == w.level;
			float bx = 0, bz = 0;
			if (on)
				blockCenter(blocks[k] & 1023, bx, bz);
			// (dans le repère du groupe : devant = -z)
			const float dx = bx - px, dz = bz - pz, c = cosf(yaw), sn = sinf(yaw);
			lolvr::Spatial::get().setSource(k, on, {dx * c + dz * sn, 0.0f, -dx * sn + dz * c}, 0.0f);
		}
		if (seq != slotSeq) {
			slotSeq = seq;
			int newest = -1;
			for (int k = 0; k < 6; k++)
				if (blocks[k] >= 0)
					newest = k;
			printf("  son 3D : bruitage n°%u, places :", seq);
			for (int k = 0; k < 6; k++)
				printf(" %d", blocks[k] < 0 ? -1 : blocks[k] & 1023);
			printf(" (groupe en %d dir %d)\n", hasL ? (int)w.block : -1, hasL ? (int)w.direction : -1);
			(void)newest;
		}
		long energy = 0;
		for (int i = 0; i < 480 * 6; i++)
			energy += slots[i] < 0 ? -slots[i] : slots[i];
		static long lastE = -1;
		static int peak = 0;
		for (int i = 0; i < 480 * 6; i++)
			peak = std::max(peak, (int)abs(slots[i]));
		if ((energy > 0) != (lastE > 0)) {
			printf("  son 3D : places %s (crête %d)\n", energy > 0 ? "actives" : "muettes", peak);
			peak = 0;
		}
		lastE = energy;
		int16_t before[960];
		memcpy(before, audio, sizeof before);
		lolvr::Spatial::get().process(audio, slots, 480);
		fwrite(audio, sizeof(int16_t), 960, wav);
		// (le rendu 3D seul, à côté : gauche, droite)
		static FILE *only = nullptr;
		if (!only)
			only = fopen((out + "/son3d_seul.raw").c_str(), "wb");
		int16_t diff[960];
		for (int i = 0; i < 960; i++)
			diff[i] = (int16_t)(audio[i] - before[i]);
		if (only)
			fwrite(diff, sizeof(int16_t), 960, only), fflush(only);
		wavFrames += 480;
	};
	// LOLVR_VUE=1 : ce que le moteur dit de sa vue (0.88), à côté de ce que l'application en devinait sur
	// l'image (le panneau de pierre du donjon ; l'image d'un lieu dans la vue) — chaque changement noté.
	const bool vue = getenv("LOLVR_VUE") != nullptr;
	float panelRef[24] = {0};
	bool panelSet = false;
	std::string vueLast;
	auto vueLog = [&]() {
		if (!vue || f.width < 320 || f.height < 200 || f.rgba.size() < (size_t)f.width * f.height * 4)
			return;
		LevelSnapshot w;
		if (!host.levelSnapshot(w))
			return;
		GameState g;
		host.gameState(g);
		const int W = f.width, H = f.height;
		auto mean = [&](int x0, int y0, int x1, int y1) {
			double acc = 0.0;
			int n = 0;
			for (int y = y0; y < y1; y += 4)
				for (int x = x0; x < x1; x += 4, n++) {
					const uint8_t *q = f.rgba.data() + ((size_t)(y * H / 200) * W + (size_t)(x * W / 320)) * 4;
					acc += q[0] * 0.3 + q[1] * 0.59 + q[2] * 0.11;
				}
			return n > 0 ? (float)(acc / n / 255.0) : 0.0f;
		};
		// (le panneau de pierre : comme frameLuma)
		float sig[24], m = 0.0f, v = 0.0f;
		for (int j = 0; j < 6; j++)
			for (int i = 0; i < 4; i++) {
				sig[j * 4 + i] = mean(8 + i * 24, 8 + j * 18, 32 + i * 24, 26 + j * 18);
				m += sig[j * 4 + i];
			}
		m /= 24.0f;
		for (int k = 0; k < 24; k++)
			v += (sig[k] - m) * (sig[k] - m);
		const float sd = sqrtf(v / 24.0f) + 1e-4f;
		for (int k = 0; k < 24; k++)
			sig[k] = (sig[k] - m) / sd;
		if (w.level > 0 && !w.sceneBusy && !w.scenePicture && m > 0.04f) {
			memcpy(panelRef, sig, sizeof sig);
			panelSet = true;
		}
		float corr = 0.0f;
		for (int k = 0; k < 24; k++)
			corr += sig[k] * panelRef[k];
		const bool oldDungeon = panelSet && m > 0.04f && corr / 24.0f > 0.9f;
		// (l'image d'un lieu dans la vue : comme holdPlaceShown, pour chaque lieu connu)
		int oldPlace = -1;
		for (size_t pic = 0; pic < w.placeTypes.size() && (pic + 1) * 176 * 120 * 3 <= w.placeRgb.size(); pic++) {
			const uint8_t *im = &w.placeRgb[pic * 176 * 120 * 3];
			double sa = 0, sb = 0, saa = 0, sbb = 0, sab = 0;
			int n = 0;
			for (int y = 4; y < 120; y += 7)
				for (int x = 4; x < 176; x += 9, n++) {
					const uint8_t *a = im + ((size_t)y * 176 + x) * 3;
					const uint8_t *b = f.rgba.data() + ((size_t)(y * H / 200) * W + (size_t)((112 + x) * W / 320)) * 4;
					const double la = a[0] * 0.3 + a[1] * 0.59 + a[2] * 0.11, lb = b[0] * 0.3 + b[1] * 0.59 + b[2] * 0.11;
					sa += la; sb += lb; saa += la * la; sbb += lb * lb; sab += la * lb;
				}
			const double ca = saa - sa * sa / n, cb = sbb - sb * sb / n, cab = sab - sa * sb / n;
			if (ca > 1e-6 && cb > 1e-6 && cab / sqrt(ca * cb) > 0.6)
				oldPlace = w.placeTypes[pic];
		}
		const float view = mean(112, 0, 288, 120);
		char line[200];
		snprintf(line, sizeof line, "moteur : vue %s, lieu %d | image : donjon %s, lieu %d, %s | scène %d image %d",
		         w.viewKind == 0 ? "donjon" : w.viewKind == 1 ? "image" : "noire", w.viewPlace, oldDungeon ? "oui" : "non", oldPlace,
		         view < 0.03f ? "noire" : "claire", (int)w.sceneBusy, (int)w.scenePicture + (int)w.sceneCinema);
		if (vueLast != line) {
			vueLast = line;
			printf("  vue n°%u (%08x) : %s\n", w.viewSerial, w.viewHash, line);
		}
	};
	auto pump = [&](double seconds) {
		int steps = (int)(seconds * 100);
		for (int i = 0; i < steps && !host.finished(); i++) {
			usleep(10000);
			readAud();
			host.fetchFrame(f); vueLog();
		}
	};

	std::stringstream ss(argv[5]);
	std::string cmd;
	int failures = 0;
	while (std::getline(ss, cmd, ';')) {
		std::stringstream cs(cmd);
		std::string op;
		cs >> op;
		if (op == "wait") {
			double s = 1;
			cs >> s;
			pump(s);
		} else if (op == "film") {
			// film S NOM : pendant S secondes, chaque image nouvelle du jeu (NOM_<ms>.ppm, 300 au plus) et la
			// luminance de sa vue
			double s = 1;
			std::string name;
			cs >> s >> name;
			uint64_t lastHash = 0;
			int saved = 0;
			for (int i = 0; i < (int)(s * 100) && !host.finished(); i++) {
				usleep(10000);
				readAud();
				host.fetchFrame(f); vueLog();
				if (f.width < 320 || f.rgba.size() < (size_t)f.width * f.height * 4)
					continue;
				uint64_t h = 1469598103934665603ull;
				for (size_t k = 0; k < f.rgba.size(); k += 7)
					h = (h ^ f.rgba[k]) * 1099511628211ull;
				if (h == lastHash || saved >= 300)
					continue;
				lastHash = h;
				saved++;
				double acc = 0;
				int n = 0;
				for (int y = 0; y < 120; y += 3)
					for (int x = 112; x < 288; x += 3, n++) {
						const uint8_t *q = f.rgba.data() + ((size_t)(y * f.height / 200) * f.width + (size_t)(x * f.width / 320)) * 4;
						acc += q[0] * 0.3 + q[1] * 0.59 + q[2] * 0.11;
					}
				LevelSnapshot w;
				const bool hl = host.levelSnapshot(w);
				printf("  film %5d ms : vue %.1f %%, moteur vue %d n°%u scène %d image %d eu %d\n", i * 10, n ? acc / n / 2.55 : 0.0, hl ? w.viewKind : -1, hl ? w.viewSerial : 0, hl ? (int)w.sceneBusy : -1, hl ? (int)w.scenePicture : -1, hl ? w.partyHas : -1);
				{ GameState gz; host.gameState(gz); static uint32_t zs = 0; if (gz.sfxSerial != zs) { zs = gz.sfxSerial; printf("  son %s\n", gz.sfxName); } }
				char fn[64];
				snprintf(fn, sizeof fn, "_%05d.ppm", i * 10);
				saveFrame(f, out + "/" + name + fn);
			}
		} else if (op == "watch") {
			// watch S : pendant S secondes, les objets en vol (position, hauteur) à chaque capture
			double s = 1;
			cs >> s;
			uint32_t seen = 0;
			for (int i = 0; i < (int)(s * 100) && !host.finished(); i++) {
				usleep(10000);
				readAud();
				host.fetchFrame(f); vueLog();
				LevelSnapshot w;
				if (host.levelSnapshot(w) && w.flightSerial != seen) {
					seen = w.flightSerial;
					for (const auto &fo : w.flights)
						if (fo.item) {
							int img = -1;
							for (const LevelSprite &sp : w.sprites)
								if (sp.kind == 1 && sp.id == fo.item)
									img = sp.flying ? 1 : 0;
							printf("  %4d ms : objet %d en vol à (%.3f, %.3f), hauteur %d, direction %d, image %s\n", i * 10, fo.item, fo.x / 256.0, fo.y / 256.0, fo.height, fo.dir,
							       img < 0 ? "absente" : img ? "en vol" : "au sol");
						}
				}
			}
		} else if (op == "sort") {
			// sort N : le groupe apprend le sort N, avec l'animation du jeu (le livre de sorts)
			int sp = 0;
			cs >> sp;
			retro_lolvr_test_spell(sp);
		} else if (op == "etat") {
			// etat S [NOM] : pendant S secondes, chaque changement de l'état du jeu (vue, scène, texte,
			// case, direction) ; avec NOM, une image NOM_<ms>.ppm à chaque changement
			double s = 1;
			std::string name;
			cs >> s >> name;
			std::string last;
			// (1.0 : le temps réel, et la clarté moyenne de la vue du jeu en dixièmes — les fondus)
			timespec t0;
			clock_gettime(CLOCK_MONOTONIC, &t0);
			for (int i = 0; i < (int)(s * 100) && !host.finished(); i++) {
				usleep(10000);
				readAud();
				host.fetchFrame(f); vueLog();
				GameState gs;
				LevelSnapshot w;
				host.gameState(gs);
				host.levelSnapshot(w);
				timespec t1;
				clock_gettime(CLOCK_MONOTONIC, &t1);
				const int ms = (int)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000);
				int lum = -1;
				if (f.width >= 320 && f.height >= 200 && f.rgba.size() >= (size_t)f.width * f.height * 4) {
					long sum = 0, n = 0;
					for (int y = 4; y < 116; y += 4)
						for (int x = 116; x < 284; x += 4) {
							const uint8_t *q = &f.rgba[((size_t)(y * f.height / 200) * f.width + (size_t)(x * f.width / 320)) * 4];
							sum += q[0] + q[1] + q[2];
							n++;
						}
					lum = n ? (int)(sum / n * 10 / 765) : -1;
				}
				char line[420];
				snprintf(line, sizeof line, "niveau %d mode %d scène %d image %d texte %08x rect %08x case %d dir %d sort %d clarté %d menu %08x teinte %d porte %d anim %d atlas %d%d note %d quitte %d don %08x", gs.level, gs.controlMode, w.sceneBusy, (int)w.scenePicture + (int)w.sceneCinema, w.textRect, w.sceneRect, w.block, w.direction, (int)w.spellBusy * 100000 + (int)std::count_if(w.spellAlpha.begin(), w.spellAlpha.end(), [](uint8_t v) { return v != 0; }), w.light / 32, w.menuRect, w.spellTint, (int)gs.doorAnim, (int)w.animBusy, (int)gs.automapOpen, (int)gs.atlasOther, (int)gs.noteShown, (int)w.stepLeaves, w.giftRect);
				snprintf(line + strlen(line), sizeof line - strlen(line), " vue %d persos %d lieu %d eu %d", lum, gs.characters, w.viewPlace, w.partyHas);
				if (w.answersBottom) // (1.28.1)
					snprintf(line + strlen(line), sizeof line - strlen(line), " réponses %d", w.answersBottom);
				{
					static uint32_t turns = 0;
					static int still = 0;
					still = w.mainTurns != turns ? 0 : still + 1;
					snprintf(line + strlen(line), sizeof line - strlen(line), " boucle %s", still < 25 ? "tourne" : "arrêtée");
					turns = w.mainTurns;
				}
				if (w.doorButton) // (1.28)
					snprintf(line + strlen(line), sizeof line - strlen(line), " bouton %d,%d %dx%d", w.doorButton & 511, (w.doorButton >> 9) & 127, (w.doorButton >> 16) & 511, ((w.doorButton >> 25) & 127) * 2);
				// (un compagnon blessé : par quel monstre, d'où — sa case)
				if (gs.hurtSerial != lastHurt) {
					lastHurt = gs.hurtSerial;
					printf("  %5d ms : blessé n°%u (%d), monstre en %d\n", i * 10, gs.hurtSerial, gs.hurtDamage,
					       gs.hurtFrom < 0 ? -1 : ((gs.hurtFrom >> 13) / 256) * 32 + (gs.hurtFrom & 0x1FFF) / 256);
				}
				if (last != line) {
					last = line;
					printf("  %5d ms : %s\n", ms, line);
					if (!name.empty())
						saveFrame(f, out + "/" + name + "_" + std::to_string(ms) + ".ppm");
					// (un sort : ses pixels d'effet, en blanc sur noir)
					if (!name.empty() && w.spellBusy && w.spellAlpha.size() == 320 * 200) {
						FILE *fm = fopen((out + "/" + name + "_" + std::to_string(i * 10) + "_fx.pgm").c_str(), "wb");
						if (fm) {
							fprintf(fm, "P5\n320 200\n255\n");
							fwrite(w.spellAlpha.data(), 1, 320 * 200, fm);
							fclose(fm);
						}
					}
				}
			}
		} else if (op == "sortsuivant") {
			// sortsuivant : le sort suivant du parchemin
			host.nextSpell();
			pump(0.3);
		} else if (op == "demitour") {
			// demitour : le groupe fait demi-tour (comme à la sortie d'une pièce par sa porte)
			host.turnAround();
			pump(0.5);
		} else if (op == "suivi") {
			// suivi S : pendant S secondes, l'état du jeu toutes les 10 ms (rien n'est appuyé) ; chaque
			// changement est écrit, avec une empreinte de l'image du jeu (les images qui ne durent qu'un instant)
			double secs = 1.0;
			cs >> secs;
			std::string last;
			for (int ms = 0; ms < (int)(secs * 1000) && !host.finished(); ms += 10) {
				usleep(10000);
				readAud();
				host.fetchFrame(f); vueLog();
				LevelSnapshot w;
				GameState gs;
				host.gameState(gs);
				host.levelSnapshot(w);
				uint32_t hash = 0;
				if (f.width > 0 && f.rgba.size() >= (size_t)f.width * f.height * 4)
					for (int y = 0; y < f.height; y += 4)
						for (int x = 0; x < f.width; x += 4) {
							const uint8_t *q = f.rgba.data() + ((size_t)y * f.width + x) * 4;
							hash = hash * 31u + (uint32_t)(q[0] >> 5) * 64u + (uint32_t)(q[1] >> 5) * 8u + (uint32_t)(q[2] >> 5);
						}
				char line[460];
				snprintf(line, sizeof line, "niv %d case %d dir %d clarté %d scène %d image %d%d texte %u rect %u anim %d ctrl %d porte %d menu %d note %d fiche %d décor %u quitte %d don %08x | img %08x",
				         gs.level, w.block, w.direction, w.light, w.sceneBusy, (int)w.scenePicture, (int)w.sceneCinema, (unsigned)w.textRect, (unsigned)w.sceneRect,
				         (int)w.animBusy, gs.controlMode, (int)gs.doorAnim, (int)gs.menuOpen, (int)gs.noteShown, (int)gs.charSheet, w.gfxSerial, (int)w.stepLeaves, w.giftRect, hash);
				if (last != line) {
					last = line;
					printf("  %5d ms : %s\n", ms, line);
					if (getenv("LOLVR_SUIVI_IMG")) // (chaque image nouvelle est écrite : suivi_<ms>.ppm)
						saveFrame(f, out + "/suivi_" + std::to_string(ms) + ".ppm");
				}
			}
		} else if (op == "pas") {
			// pas N [TOUCHE] : N appuis rapides (marcher vite), l'état du jeu suivi toutes les 10 ms
			// (clarté brute, décor, murs, images de lieu) ; chaque changement est écrit
			int n = 1;
			std::string k = "up";
			cs >> n >> k;
			const unsigned c = keyCode(k);
			std::string last;
			int ms = 0;
			auto sample = [&]() {
				usleep(10000);
				ms += 10;
				readAud();
				host.fetchFrame(f); vueLog();
				LevelSnapshot w;
				GameState gs;
				host.gameState(gs);
				host.levelSnapshot(w);
				char line[256];
				snprintf(line, sizeof line, "case %d dir %d clarté %d décor %u/%u murs %u lieux %u scène %d image %d anim %d son %s#%u heurt %d", w.block, w.direction, w.light, w.gfxSerial, w.wallCaptureSerial, w.wallsSerial, w.placeSerial, w.sceneBusy, (int)w.scenePicture + (int)w.sceneCinema, (int)w.animBusy, gs.sfxName, gs.sfxSerial, gs.bumpSerial);
				if (last != line) {
					last = line;
					printf("  %5d ms : %s\n", ms, line);
				}
			};
			for (int i = 0; i < n && !host.finished(); i++) {
				host.key(c, true);
				for (int j = 0; j < 8; j++)
					sample();
				host.key(c, false);
				for (int j = 0; j < 12; j++)
					sample();
			}
			for (int j = 0; j < 100; j++)
				sample();
		} else if (op == "entre") {
			// entre MS : (1.7.2) un pas vers un lieu, puis comme l'application : dès que la vue du jeu montre
			// l'image du lieu, et MS plus tard, le pas (70 ms) qui y entre ; dit ce qui s'est passé.
			int wait = 0;
			cs >> wait;
			LevelSnapshot w;
			host.levelSnapshot(w);
			const int from = w.block;
			host.key(keyCode("up"), true);
			pump(0.07);
			host.key(keyCode("up"), false);
			int t = 0;
			for (; t < 400; t++) {
				host.levelSnapshot(w);
				if (w.viewPlace >= 0)
					break;
				pump(0.01);
			}
			const int at = w.block, busy = w.sceneBusy;
			pump(wait / 1000.0);
			host.key(keyCode("up"), true);
			pump(0.07);
			host.key(keyCode("up"), false);
			int e = 0;
			for (; e < 250; e++) {
				host.levelSnapshot(w);
				if ((int)w.block != at || w.viewPlace < 0)
					break;
				pump(0.01);
			}
			printf("  entre (+%d ms) : case %d, lieu montré après %d ms en %d (scène %d), %s, case %d\n", wait, from, t * 10 + 70, at, busy,
			       e < 250 ? "ENTRÉ" : "PAS ENTRÉ", (int)w.block);
		} else if (op == "presse" || op == "lache") {
			// presse K / lache K : la touche enfoncée ou relâchée, sans attendre (pour suivre avec etat
			// ce que le jeu fait pendant le pas lui-même)
			std::string k;
			cs >> k;
			host.key(keyCode(k), op == "presse");
		} else if (op == "key") {
			std::string k;
			cs >> k;
			unsigned c = keyCode(k);
			host.key(c, true);
			pump(0.12);
			host.key(c, false);
			pump(0.25);
		} else if (op == "click" || op == "rclick") {
			float u = 0.5f, v = 0.5f, after = 0.3f; // click U V [attente après, 0.3 s]
			cs >> u >> v;
			if (!(cs >> after))
				after = 0.3f;
			host.setPointer(u, v);
			pump(0.15);
			host.setMouseButtons(op == "click", op == "rclick");
			pump(0.03);
			host.setMouseButtons(false, false);
			pump(after);
		} else if (op == "monstres") { // (1.32) où sont les monstres proches, toutes les demi-secondes, pendant S secondes
			double secs = 3.0;
			cs >> secs;
			for (double t = 0.0; t < secs; t += 0.5) {
				pump(0.5);
				LevelSnapshot ls;
				GameState gs;
				if (!host.levelSnapshot(ls) || !host.gameState(gs))
					continue;
				printf("  monstres %4.1f s, fiche %d :", t + 0.5, (int)gs.charSheet);
				for (const LevelSprite &sp : ls.sprites)
					if (sp.kind == 0 && (sp.id & 0xC000) != 0x4000)
						printf(" %x@%d,%d", sp.id, sp.x, sp.y);
				printf(" ; vies %d %d %d %d\n", ls.charHp[0], ls.charHp[1], ls.charHp[2], ls.charHp[3]);
			}
		} else if (op == "fiche") {
			// (1.33) fiche NOM [X Y] : la fiche à part, écrite dans NOM.ppm ; X Y : d'abord un clic dessus, en pixels du jeu
			std::string name;
			int x = -1, y = -1;
			cs >> name >> x >> y;
			if (x >= 0)
				host.sheetClick(x, y);
			pump(0.6);
			LevelSnapshot ls;
			GameState gs;
			host.levelSnapshot(ls);
			host.gameState(gs);
			printf("  fiche %s : de %d, dessin %u, objet en main %d, fiche du jeu %d, case %d dir %d, vies %d\n", name.c_str(), ls.sheetChar, ls.sheetSerial, ls.itemInHand, (int)gs.charSheet, ls.block, ls.direction, ls.charHp[0]);
			if (ls.sheetRgb.size() == 208 * 120 * 3)
				if (FILE *f = fopen((out + "/" + name + ".ppm").c_str(), "wb")) {
					fprintf(f, "P6\n208 120\n255\n");
					fwrite(ls.sheetRgb.data(), 1, ls.sheetRgb.size(), f);
					fclose(f);
				}
		} else if (op == "soustitres") { // (1.33) soustitres N : avec (1) ou sans (0)
			int n = 1;
			cs >> n;
			host.setSubtitles(n != 0);
			pump(0.5);
			LevelSnapshot ls;
			host.levelSnapshot(ls);
			printf("  sous-titres : %d ; partie neuve %d\n", (int)ls.textOn, (int)ls.newGame);
		} else if (op == "vuejeu") { // (1.34.3) vuejeu N : 0 le donjon en 3D, 1 les fenêtres, 2 l'écran entier du jeu
			int n = 0;
			cs >> n;
			host.setView(n);
		} else if (op == "ficheviva" || op == "fichefermee") { // (1.32) la fiche n'arrête pas les monstres N ; la refermer
			int n = 1;
			cs >> n;
			op == "ficheviva" ? host.sheetLive(n) : host.closeSheet();
		} else if (op == "utilise" || op == "range" || op == "ramasse") { // (1.30) l'objet en main : utilise PERSO, range CASES ; ramasse : sous le pointeur, en U V
			float n = 0.0f, v = 0.0f;
			cs >> n >> v;
			if (op == "utilise")
				host.useHandItem((int)n);
			else if (op == "range")
				host.storeHandItem((int)n);
			else {
				host.setPointer(n, v);
				pump(0.2);
				host.pickAtPointer();
			}
			pump(1.5);
		} else if (op == "boite") {
			// boite S [NOM] : pendant S secondes, la zone de texte du jeu et combien de points clairs elle a : quand elle est vide
			double secs = 5;
			std::string name;
			cs >> secs >> name;
			timespec b0, b1;
			clock_gettime(CLOCK_MONOTONIC, &b0);
			std::string last;
			for (;;) {
				usleep(4000);
				readAud();
				host.fetchFrame(f);
				LevelSnapshot w;
				host.levelSnapshot(w);
				clock_gettime(CLOCK_MONOTONIC, &b1);
				const int ms = (int)((b1.tv_sec - b0.tv_sec) * 1000 + (b1.tv_nsec - b0.tv_nsec) / 1000000);
				if (ms > secs * 1000 || host.finished())
					break;
				int lit = 0;
				const uint32_t t = w.textRect;
				const int tx = t & 511, ty = ((t >> 9) & 127) + 100, tw = (t >> 16) & 511, th = (t >> 25) & 127;
				auto brown = [&](int x, int y) {
					const uint8_t *q = &f.rgba[((size_t)(y * f.height / 200) * f.width + (size_t)(x * f.width / 320)) * 4];
					return q[0] >= 24 && q[0] <= 78 && abs(q[1] * 3 - q[0] * 2) <= 18 && abs(q[2] * 2 - q[0]) <= 14;
				};
				int rows = 0, face = 0;
				for (int y = std::max(ty + 4, 134); t && y < ty + th - 2 && y < 200 && brown(tx + 4, y) && brown(tx + tw - 7, y); y++, rows++)
					for (int x = tx + 6; x < tx + tw - 8 && x < 320; x++) {
						const uint8_t *q = &f.rgba[((size_t)(y * f.height / 200) * f.width + (size_t)(x * f.width / 320)) * 4];
						(x >= 137 ? lit : face) += std::max(q[0], std::max(q[1], q[2])) > 120 ? 1 : 0;
					}
				char line[160];
				snprintf(line, sizeof line, "boîte %d,%d %dx%d texte %s portrait %s lignes %d", tx, t ? ty : 0, tw, th, lit == 0 ? "0" : lit < 24 ? "<24" : "oui", face > 10 ? "oui" : "non", rows / 20);
				if (last != line) {
					last = line;
					printf("  %5d ms : %s (%d)\n", ms, line, lit);
					if (!name.empty())
						saveFrame(f, out + "/" + name + "_" + std::to_string(ms) + ".ppm");
				}
			}
		} else if (op == "mursde") { // les quatre murs d'une case (nord, est, sud, ouest), et les lieux connus du niveau
			int b = 0;
			cs >> b;
			LevelSnapshot w;
			host.fetchFrame(f);
			host.levelSnapshot(w);
			printf("  murs %d : %d %d %d %d ; lieux :", b, w.walls[b * 4], w.walls[b * 4 + 1], w.walls[b * 4 + 2], w.walls[b * 4 + 3]);
			for (size_t i = 0; i < w.placeTypes.size(); i++)
				printf(" %d", (int)w.placeTypes[i]);
			printf("\n");
			for (int k = 0; k < 1024; k++)
				for (int d = 0; d < 4; d++)
					if (std::find(w.placeTypes.begin(), w.placeTypes.end(), w.walls[k * 4 + d]) != w.placeTypes.end() && w.walls[k * 4 + d])
						printf("  lieu : case %d côté %d type %d\n", k, d, w.walls[k * 4 + d]);
		} else if (op == "goto") {
			// goto NIVEAU CASE DIR : le groupe va directement là (banc d'essai)
			int lv = 1, b = 0, d = 0;
			cs >> lv >> b >> d;
			retro_lolvr_teleport(lv, b, d);
			pump(3.0);
		} else if (op == "boutons") {
			// (1.28) boutons NIVEAU N : devant N portes à bouton du niveau, la zone que dit le moteur ; un clic en son milieu
			// ouvre la porte, un clic juste à côté non
			int lv = 1, want = 3, seen = 0;
			cs >> lv >> want;
			retro_lolvr_teleport(lv, 528, 0);
			pump(3.0);
			LevelSnapshot m;
			host.levelSnapshot(m);
			static const int off[4] = {-32, 1, 32, -1};
			for (int b = 33; b < 990 && seen < want; b++)
				for (int d = 0; d < 4 && seen < want; d++) {
					const uint8_t t = m.walls[b * 4 + ((d + 2) & 3)];
					const int from = b - off[d];
					if (!t || m.wallSpecial[t] != 5 || from < 0 || from > 1023 || m.walls[from * 4 + d])
						continue;
					retro_lolvr_teleport(lv, from, d);
					pump(1.5);
					LevelSnapshot n;
					host.levelSnapshot(n);
					const uint32_t r = n.doorButton;
					const float x = (float)(r & 511), y = (float)((r >> 9) & 127), w = (float)((r >> 16) & 511), h = (float)((r >> 25) & 127) * 2.0f;
					bool moved = false;
					if (r) {
						host.setPointer((x + w * 0.5f) / 320.0f, (y + h * 0.5f) / 200.0f);
						pump(0.15);
						host.setMouseButtons(true, false);
						pump(0.05);
						host.setMouseButtons(false, false);
						for (int k = 0; k < 40 && !moved; k++) {
							pump(0.05);
							LevelSnapshot q;
							host.levelSnapshot(q);
							GameState gs;
							host.gameState(gs);
							moved = gs.doorAnim || q.walls[b * 4 + ((d + 2) & 3)] != t;
						}
					}
					printf("  porte case %d dir %d : zone %g,%g %gx%g, clic : %s\n", from, d, x, y, w, h, moved ? "elle bouge" : "rien");
					seen++;
					b += 1;
					break;
				}
		} else if (op == "escaliers") {
			// (1.3) escaliers : les cases du niveau dont un mur est un escalier qui descend (d'après les
			// textures du dernier « dungeon »)
			LevelSnapshot m;
			if (host.levelSnapshot(m))
				for (const LolvrStairs &d : m.stairs)
					printf("  niveau %d : l'escalier de la case %d mène au niveau %d, case %d, direction %d (%s)\n", m.level, d.block, m.lower[(size_t)d.below].level, d.toBlock, d.toDir, m.lower[(size_t)d.below].sameSet ? "mêmes dessins" : "autres dessins");
			if (host.levelSnapshot(m))
				for (int b = 0; b < 1024; b++)
					for (int k = 0; k < 4; k++) {
						const uint8_t t = m.walls[b * 4 + k];
						if (t && tex.stairsHole[t][2] > 0.0f && !(tex.stairsUp[t][1] > tex.stairsUp[t][0]))
							printf("  escalier qui descend : case %d (face %d, type %d) trou %.2f %.2f %.2f %.2f\n", b, k, t, tex.stairsHole[t][0], tex.stairsHole[t][1], tex.stairsHole[t][2], tex.stairsHole[t][3]);
					}
		} else if (op == "carte") {
			// carte : le plan du niveau (# plein, . passage, @ le groupe, chiffre : type de mur spécial)
			LevelSnapshot m;
			if (host.levelSnapshot(m) && !m.vmp.empty()) {
				DungeonGfx g;
				g.vmpMap = m.vmpMap;
				g.wallFlags = m.wallFlags;
				if (m.wallCaptureSerial == m.gfxSerial && m.wallSlots > 0) { // comme l'appli : les dessins du moteur
					g.wallSlot = m.wallSlot;
					g.wallAlpha = m.wallAlpha.data();
					g.wallSlots = m.wallSlots;
				}
				printf("  niveau %d, groupe en %d\n", m.level, m.block);
				for (int z = 0; z < 32; z++) {
					char row[33];
					for (int x = 0; x < 32; x++) {
						const int b = z * 32 + x;
						row[x] = b == m.block ? '@' : isSolidBlock(m.walls, b, g) ? '#' : '.';
					}
					row[32] = 0;
					printf("  %2d %s\n", z, row);
				}
				if (getenv("LOLVR_MURS")) // les types de mur de chaque case (N E S O)
					for (int b = 0; b < 1024; b++)
						printf("    murs %d (%d,%d) : %d %d %d %d\n", b, b & 31, b >> 5, m.walls[b * 4], m.walls[b * 4 + 1], m.walls[b * 4 + 2], m.walls[b * 4 + 3]);
			}
		} else if (op == "atlas") {
			// atlas NOM [replie] : la fenêtre de l'atlas, comme dans le casque (image NOM.ppm)
			std::string name, fold;
			cs >> name >> fold;
			LevelSnapshot m;
			if (host.levelSnapshot(m)) {
				static Ui ui;
				static bool fontLoaded = false;
				if (!fontLoaded) {
					fontLoaded = true;
					ui.initGl(false);
					ui.loadGameFont(argv[3]);
				}
				ui.setAtlasCollapsed(fold == "replie");
				UiMap map;
				map.serial = m.map.serial * 4096u + (uint32_t)m.block * 4 + (uint32_t)m.direction;
				map.available = m.map.available;
				map.block = m.block;
				map.direction = m.direction;
				map.flags = m.map.flags;
				map.cls = m.map.cls;
				map.walls = m.walls;
				map.title = m.map.title;
				map.rgb = m.map.rgb.size() >= 320 * 200 * 3 ? m.map.rgb.data() : nullptr;
				for (const MapSnapshot::Legend &e : m.map.legend) {
					printf("    lieu : %s (trigger %d, case %d)\n", e.text.c_str(), e.trigger, e.mark);
					UiMap::Mark k;
					k.trigger = e.trigger;
					k.mark = e.mark;
					k.text = e.text;
					map.legend.push_back(k);
				}
				UiFrameInput in;
				in.split = true;
				in.atlasOn = true;
				in.map = &map;
				in.screenPos = in.basePos;
				ui.resetLayout(in);
				const std::string dir = out;
				setenv("LOLVR_UI_DUMP", dir.c_str(), 1);
				UiFrameOutput o;
				SceneState ss;
				ui.update(in, o, ss);
				unsetenv("LOLVR_UI_DUMP");
				char nm[512];
				snprintf(nm, sizeof(nm), "%s/atlas.ppm", dir.c_str());
				const std::string dst = out + "/" + name + ".ppm";
				rename(nm, dst.c_str());
				int seen = 0;
				for (int b = 0; b < 1024; b++)
					seen += (m.map.flags[b] & 7) == 7;
				printf("  atlas : carte %s, %d cases vues, %d lieux, titre \"%s\"\n", m.map.available ? "oui" : "non", seen, (int)m.map.legend.size(), m.map.title.c_str());
			}
		} else if (op == "son3d") {
			// son3d FICHIER.wav : le son 3D en marche, tout le son qui suit écrit dans ce fichier
			// (son3d FICHIER 0 : le même enregistrement, son 3D coupé, pour comparer)
			std::string name;
			int on = 1;
			cs >> name >> on;
			host.setSpatial(on != 0);
			const bool ok = on == 0 || lolvr::Spatial::get().setEnabled(true, (int)host.sampleRate());
			lolvr::Spatial::get().setListener({0, 0, 0}, {0, 0, 0, 1});
			printf("  son 3D : %s\n", ok ? "OpenAL prêt" : "ÉCHEC OpenAL");
			if (!ok)
				failures++;
			wav = fopen((out + "/" + name).c_str(), "wb");
			if (wav) {
				uint8_t hdr[44] = {0};
				fwrite(hdr, 1, 44, wav);
			}
		} else if (op == "sang") {
			// sang : (0.99) du sang sur la case devant, de la bave bleue sur celle du groupe
			host.testBlood();
			pump(0.5);
			printf("  sang et bave posés\n");
		} else if (op == "vipere") {
			// (banc d'essai : la vipère des fantômes, comme lancée par l'un d'eux ; l'effet capté à mi-course)
			host.testViper();
			pump(0.9);
			LevelSnapshot lv;
			host.levelSnapshot(lv);
			int n = 0;
			for (uint8_t a : lv.spellAlpha)
				n += a ? 1 : 0;
			printf("  vipère : sort en cours %d, genre %d, %d pixels d'effet\n", (int)lv.spellBusy, lv.spellKind, n);
			if (!lv.spellAlpha.empty()) {
				FILE *f = fopen((out + "/vipere.ppm").c_str(), "wb");
				if (f) {
					fprintf(f, "P6 %d %d 255\n", kEffectW, kEffectH);
					for (int i = 0; i < kEffectW * kEffectH; i++) {
						const int c = lv.spellPixels[i];
						uint8_t rgb[3] = {0, 0, 0};
						if (lv.spellAlpha[i])
							for (int k = 0; k < 3; k++) rgb[k] = (uint8_t)(lv.screenPalette[c * 3 + k] * 255 / 63);
						fwrite(rgb, 1, 3, f);
					}
					fclose(f);
				}
			}
		} else if (op == "vrfin" || op == "vretat") {
			// vretat : le menu du jeu attend-il la fermeture des réglages VR ? vrfin : les fermer
			if (op == "vrfin")
				host.vrSettingsClosed();
			pump(0.3);
			GameState g;
			host.gameState(g);
			printf("  VR : attente %d, menu %d, n° réglages %d\n", (int)g.vrWait, (int)g.menuOpen, g.vrMenuSerial);
		} else if (op == "rapide") {
			// rapide : la disquette du poignet, une sauvegarde rapide (0.97 : cinq places tour à tour) ; sa confirmation
			GameState g0;
			host.gameState(g0);
			host.quickSaveNew();
			bool ok = false;
			for (int i = 0; i < 40 && !ok; i++) {
				pump(0.05);
				GameState g1;
				ok = host.gameState(g1) && g1.quickSaveSerial != g0.quickSaveSerial;
			}
			printf("  sauvegarde rapide nouvelle : %s\n", ok ? "faite" : "ÉCHEC");
			if (!ok)
				failures++;
		} else if (op == "chargerapide") {
			// chargerapide : (0.97) la disquette tenue 2 s, la sauvegarde rapide la plus récente ; on laisse le
			// jeu charger (la case et le niveau d'après : « etat »)
			host.quickLoad();
			pump(1.5);
			printf("  chargement rapide demandé\n");
		} else if (op == "neuf") {
			// neuf : (1.10.2) le jeu repart comme au premier lancement (l'introduction, puis le menu principal)
			host.restartFresh();
			pump(1.0);
		} else if (op == "prets" || op == "geste") {
			// prets : (gestes) qui est prêt, qui tire, un monstre hostile devant ou plus loin, les niveaux de sort possibles ;
			// geste C N : le sort choisi, lancé par C au niveau N (0..3), comme le fait le geste
			LevelSnapshot w;
			for (int k = 0; k < (op == "geste" ? 2 : 1); k++) {
				if (k) {
					int c = 0, n = 0;
					cs >> c >> n;
					host.castSpell(c, n);
					pump(0.4);
				}
				host.levelSnapshot(w);
				for (size_t z = 0; z < w.placeTypes.size(); z++)
					printf("  lieu de type %d : à plat %d, table %d/%d\n", w.placeTypes[z], (int)w.placeFlat[z], w.vmpMap[w.placeTypes[z]], w.wallFlags[w.placeTypes[z]]);
				printf("  prets : %x tirent %x devant %d loin %d niveaux %d %d %d %d magie %d %d %d %d\n", w.charReady & 15, w.charReady >> 5 & 15, w.charReady >> 4 & 1, w.charReady >> 9 & 1,
				       w.charLevels[0], w.charLevels[1], w.charLevels[2], w.charLevels[3], w.charMp[0], w.charMp[1], w.charMp[2], w.charMp[3]);
			}
		} else if (op == "titre") { // titre [0..2] : le menu du titre est-il là ; et la langue choisie dans le casque
			int l = -1;
			cs >> l;
			GameState gt;
			host.gameState(gt);
			printf("  menu du titre %d, niveau %d, langue du jeu %d\n", gt.titleMenu, gt.level, gt.gameLang);
			if (l >= 0)
				host.setGameLanguage(l);
		} else if (op == "annule") {
			// annule : (1.6.2) annuler le dernier chargement ; puis l'état de l'annulation (possible, n°)
			host.undoLoad();
			pump(1.5);
			GameState g;
			host.gameState(g);
			printf("  annulation demandée : encore possible %d, n° %d\n", (int)g.undoAvailable, g.undoSerial);
		} else if (op == "rafale") {
			// rafale : (1.8.1) une sauvegarde rapide, et tout de suite d'autres demandes : elle se fait quand même
			GameState g0, g1;
			host.gameState(g0);
			host.quickSaveNew();
			host.nextSpell();
			host.inventorySort();
			pump(1.5);
			host.gameState(g1);
			const bool ok = g1.quickSaveSerial != g0.quickSaveSerial;
			printf("  rafale : sauvegarde %s\n", ok ? "FAITE" : "PERDUE");
			failures += ok ? 0 : 1;
		} else if (op == "annulable") {
			GameState g;
			host.gameState(g);
			printf("  annulable : %d, n° %d, persos %d\n", (int)g.undoAvailable, g.undoSerial, g.characters);
		} else if (op == "sauverapide") {
			// sauverapide N : la sauvegarde du casque (boutiques) à l'emplacement N ; on attend sa confirmation
			int slot = 990;
			cs >> slot;
			GameState g0;
			host.gameState(g0);
			host.quickSave(slot);
			bool ok = false;
			for (int i = 0; i < 40 && !ok; i++) {
				pump(0.05);
				GameState g1;
				ok = host.gameState(g1) && g1.quickSaveSerial != g0.quickSaveSerial;
			}
			printf("  sauvegarde rapide %d : %s\n", slot, ok ? "faite" : "ÉCHEC");
			if (!ok)
				failures++;
		} else if (op == "boussole") {
			// boussole [N C D ...] : (1.25.3) à chaque endroit (niveau, case, direction ; aucun : ici), quatre quarts de tour,
			// le curseur du jeu posé sur la boussole : le moteur la redessine-t-il à chaque fois ?
			std::vector<int> v;
			for (int q; cs >> q;)
				v.push_back(q);
			LevelSnapshot w;
			if (v.empty()) {
				host.levelSnapshot(w);
				v = {(int)w.level, (int)w.block, (int)w.direction};
			}
			host.setPointer(305.0f / 320.0f, 12.0f / 200.0f);
			for (size_t i = 0; i + 2 < v.size(); i += 3) {
				host.levelSnapshot(w);
				if ((int)w.level != v[i] || (int)w.block != v[i + 1]) {
					retro_lolvr_teleport(v[i], v[i + 1], v[i + 2]);
					pump(2.0);
				}
				int turned = 0, drawn = 0;
				for (int k = 0; k < 4; k++) {
					host.levelSnapshot(w);
					const uint32_t s0 = w.compassSerial;
					const int d0 = w.direction;
					host.key(keyCode("turnl"), true);
					pump(0.07);
					host.key(keyCode("turnl"), false);
					pump(0.9);
					host.levelSnapshot(w);
					turned += (int)w.direction != d0 ? 1 : 0;
					drawn += w.compassSerial != s0 && w.compassRgb.size() == 32 * 28 * 3 ? 1 : 0;
				}
				printf("  boussole : niveau %d case %d : %d quarts de tour, redessinée %d fois, donjon à l'image %d, le groupe a %d%s\n", v[i], v[i + 1], turned, drawn, w.viewKind == 0 ? 1 : 0, w.partyHas, drawn == turned || !(w.partyHas & 1) ? "" : "  <<<");
			}
		} else if (op == "fermeture") {
			// fermeture U V : (1.25.1) le clic qui quitte : le casque est prévenu avant que le jeu ne se ferme, et l'image ne change plus
			double told = -1, ended = -1;
			int changes = 0;
			std::vector<uint8_t> at;
			float u = 0.5f, v = 0.5f;
			cs >> u >> v;
			host.setPointer(u, v);
			pump(0.3);
			host.setMouseButtons(true, false);
			for (int i = 0; i < 12; i++) {
				usleep(10000);
				host.fetchFrame(f);
			}
			host.setMouseButtons(false, false);
			for (int i = 0; i < 400 && ended < 0; i++) {
				usleep(10000);
				readAud();
				host.fetchFrame(f);
				GameState g;
				if (told < 0 && host.gameState(g) && g.quitting) {
					told = i * 0.01;
					at = f.rgba;
				}
				if (host.finished())
					ended = i * 0.01;
				else if (told >= 0 && f.rgba != at) {
					changes++;
					at = f.rgba;
				}
			}
			const bool ok = told >= 0 && ended - told > 0.55 && changes <= 1;
			printf("  fermeture : prévenu à %.2f s, fermé à %.2f s, image changée %d fois : %s\n", told, ended, changes, ok ? "ok" : "ÉCHEC");
			failures += ok ? 0 : 1;
		} else if (op == "invclic") {
			// invclic N : un clic sur la case N de l'inventaire (prendre, poser)
			int slot = 0;
			cs >> slot;
			host.inventoryEnable();
			pump(0.5);
			host.inventoryClick(slot);
			pump(0.5);
		} else if (op == "mort") {
			// mort : tout le groupe tombe (la boîte de la défaite) ; le rectangle du menu
			host.testKillParty();
			pump(4.0);
			LevelSnapshot m;
			host.levelSnapshot(m);
			printf("  menu %08x : x %u y %u l %u h %u\n", m.menuRect, m.menuRect & 511, (m.menuRect >> 9) & 127, (m.menuRect >> 16) & 511, ((m.menuRect >> 25) & 127) * 2);
		} else if (op == "ramasse") {
			// ramasse : chaque objet posé visible tour à tour, ramassé directement (sa case ou celle
			// devant) ; on dit ce qui est arrivé dans la main, puis on le repose (clic sur la vue)
			LevelSnapshot m;
			host.levelSnapshot(m);
			for (const LevelSprite &sp : m.sprites) {
				if (sp.kind != 1 || sp.ceiling || (sp.flying && !getenv("LOLVR_NICHE")))
					continue;
				printf("  (objet %d, hauteur %d)\n", sp.id, sp.flying);
				host.pickupItem(sp.id);
				pump(0.6);
				GameState gs;
				LevelSnapshot a;
				host.gameState(gs);
				host.levelSnapshot(a);
				printf("  ramasse objet %d (x %d y %d ; groupe %d) : dans la main %d\n", sp.id, sp.x, sp.y, m.block, a.itemInHand);
				if (a.itemInHand)
					break;
			}
		} else if (op == "inv") {
			// inv NOM [deplie] [tri|tricolonnes] : la fenêtre d'inventaire (image NOM.ppm)
			std::string name, a1, a2;
			cs >> name >> a1 >> a2;
			host.inventoryEnable();
			pump(1.5);
			if (a1 == "deplace" || a2 == "deplace") { // la case 2 vers la case 20 (prendre, poser)
				host.inventoryClick(2);
				pump(0.5);
				host.inventoryClick(20);
				pump(1.0);
			}
			if (a1 == "tri" || a2 == "tri") {
				host.inventorySort();
				pump(0.3);
			}
			if (a1 == "tricolonnes" || a2 == "tricolonnes") { // (le tri que demande la « Colonne »)
				host.inventorySort(1);
				pump(0.3);
			}
			LevelSnapshot m;
			const bool okL = host.levelSnapshot(m);
			printf("  inv : niveau %d, serial %u, %d octets\n", (int)okL, m.invSerial, (int)m.invRgb.size());
			if (okL && m.invRgb.size() == 176 * 132 * 3) {
				if (FILE *bf = fopen((out + "/" + name + "_brut.ppm").c_str(), "wb")) { // (les 48 cases, sans cadre)
					fprintf(bf, "P6\n176 132\n255\n");
					fwrite(m.invRgb.data(), 1, m.invRgb.size(), bf);
					fclose(bf);
				}
				static Ui ui;
				static bool fontLoaded = false;
				if (!fontLoaded) {
					fontLoaded = true;
					ui.initGl(false);
					ui.loadGameFont(argv[3]);
				}
				ui.setInventoryExpanded(a1 == "deplie" || a2 == "deplie");
				UiFrameInput in;
				in.split = true;
				in.invRgb = m.invRgb.data();
				in.invSerial = m.invSerial;
				in.screenPos = in.basePos;
				ui.resetLayout(in);
				const std::string dir = out;
				setenv("LOLVR_UI_DUMP", dir.c_str(), 1);
				UiFrameOutput o;
				SceneState ss;
				ui.update(in, o, ss);
				unsetenv("LOLVR_UI_DUMP");
				const std::string src = dir + "/inventaire.ppm", dst = dir + "/" + name + ".ppm";
				rename(src.c_str(), dst.c_str());
			}
		} else if (op == "sacgroupes") {
			// sacgroupes [N EMPREINTE...] : après « inv », le sac tel que la « Colonne » le montre (colonnes de six cases, sans la barre
			// rapide). Les objets de même image se suivent, et dans une seule colonne s'ils sont six au plus. Avec N : les cases de ces
			// empreintes (des images différentes du même objet) sont N, à la suite, dans une seule colonne.
			LevelSnapshot m;
			if (!host.levelSnapshot(m) || m.invRgb.size() != 176 * 132 * 3) {
				printf("ÉCHEC sacgroupes : pas d'image du sac (« inv » d'abord)\n");
				failures++;
				continue;
			}
			// (la pierre derrière les objets change d'une case à l'autre : ses couleurs, prises dans une case vide, ne comptent pas)
			uint32_t print[48];
			bool empty[48];
			std::vector<uint32_t> stone;
			for (int pass = 0; pass < 2; pass++)
			for (int k = 0; k < 48; k++) {
				uint32_t h = 2166136261u;
				std::vector<uint32_t> colors;
				for (int y = 1; y < 21; y++)
					for (int x = 1; x < 21; x++) {
						const uint8_t *q = &m.invRgb[(size_t)(((k / 8 * 22 + y) * 176 + k % 8 * 22 + x) * 3)];
						const uint32_t c = (uint32_t)q[0] << 16 | (uint32_t)q[1] << 8 | q[2];
						h = (h ^ (std::find(stone.begin(), stone.end(), c) != stone.end() ? 0 : c)) * 16777619u;
						if (std::find(colors.begin(), colors.end(), c) == colors.end())
							colors.push_back(c);
					}
				print[k] = h;
				empty[k] = colors.size() <= 4; // (la pierre nue)
				if (empty[k] && !pass)
					stone.insert(stone.end(), colors.begin(), colors.end());
			}
			if (stone.empty()) {
				printf("  sacgroupes : ÉCHEC, aucune case vide pour connaître la pierre\n");
				failures++;
				continue;
			}
			for (int row = 0; row < 6; row++) {
				printf("  ");
				for (int col = 1; col < 8; col++)
					empty[col * 6 + row] ? printf(" ........") : printf(" %08x", print[col * 6 + row]);
				printf("\n");
			}
			auto together = [&](const std::vector<uint32_t> &set, int want, const char *what) {
				std::vector<int> at;
				for (int k = 6; k < 48; k++)
					if (!empty[k] && std::find(set.begin(), set.end(), print[k]) != set.end())
						at.push_back(k);
				bool ok = !at.empty() && (want < 0 || (int)at.size() == want) && at.back() - at.front() == (int)at.size() - 1;
				ok = ok && (at.size() > 6 || at.front() / 6 == at.back() / 6);
				if (!ok || want >= 0)
					printf("  %s %08x : %d cases, de %d à %d : %s\n", what, set[0], (int)at.size(), at.empty() ? -1 : at.front(), at.empty() ? -1 : at.back(), ok ? "ensemble" : "ÉCHEC");
				failures += ok ? 0 : 1;
			};
			int want = -1;
			if (cs >> want) {
				std::vector<uint32_t> set;
				std::string h;
				while (cs >> h)
					set.push_back((uint32_t)strtoul(h.c_str(), nullptr, 16));
				if (set.empty())
					set.push_back(0);
				together(set, want, "objets");
			}
			std::vector<uint32_t> done;
			for (int k = 6; k < 48; k++)
				if (!empty[k] && std::find(done.begin(), done.end(), print[k]) == done.end()) {
					done.push_back(print[k]);
					together({print[k]}, -1, "même image");
				}
			printf("  sacgroupes : %d images différentes\n", (int)done.size());
		} else if (op == "rayon") {
			// rayon NOM X Y Z TANGAGE MIN MAX : après « dungeon », la surface la plus lointaine droit devant, depuis un point (mètres,
			// comme LOLVR_CAM : droite, haut, arrière ; tangage en degrés), entre MIN et MAX mètres. (La plus lointaine : le dessin
			// d'une porte ouverte a son trou, que ce test ne voit pas.)
			std::string name;
			float x = 0, y = 0, z = 0, pitch = 0, lo = 0, hi = 1e9f;
			cs >> name >> x >> y >> z >> pitch >> lo >> hi;
			LevelSnapshot m;
			host.levelSnapshot(m);
			static const float fx[4] = {0, 1, 0, -1}, fz[4] = {-1, 0, 1, 0};
			const int d = m.direction & 3;
			const float a = pitch * 3.14159265f / 180.0f;
			const float o[3] = {((float)(m.block & 31) + 0.5f) * kBlockSize - fz[d] * x - fx[d] * z, y, ((float)(m.block >> 5) + 0.5f) * kBlockSize + fx[d] * x - fz[d] * z};
			const float dir[3] = {fx[d] * cosf(a), sinf(a), fz[d] * cosf(a)};
			std::vector<float> all;
			for (size_t i = 0; i + 2 < builtVerts.size(); i += 3) {
				const float *A = builtVerts[i].pos, *B = builtVerts[i + 1].pos, *C = builtVerts[i + 2].pos;
				float e1[3], e2[3], p[3], t[3], q[3];
				for (int k = 0; k < 3; k++) {
					e1[k] = B[k] - A[k];
					e2[k] = C[k] - A[k];
					t[k] = o[k] - A[k];
				}
				auto cross = [](const float *u, const float *v, float *r) {
					r[0] = u[1] * v[2] - u[2] * v[1];
					r[1] = u[2] * v[0] - u[0] * v[2];
					r[2] = u[0] * v[1] - u[1] * v[0];
				};
				auto dot = [](const float *u, const float *v) { return u[0] * v[0] + u[1] * v[1] + u[2] * v[2]; };
				cross(dir, e2, p);
				const float det = dot(e1, p);
				if (fabsf(det) < 1e-7f)
					continue;
				cross(t, e1, q);
				const float u = dot(t, p) / det, v = dot(dir, q) / det, s = dot(e2, q) / det;
				if (u < 0.0f || v < 0.0f || u + v > 1.0f || s < 0.02f)
					continue;
				all.push_back(s);
			}
			std::sort(all.begin(), all.end());
			const float best = all.empty() ? -1.0f : all.back();
			const bool ok = best >= lo && best <= hi;
			printf("  rayon %s : %.2f m (attendu de %g à %g) : %s\n", name.c_str(), best, lo, hi, ok ? "ok" : "ÉCHEC");
			failures += ok ? 0 : 1;
		} else if (op == "portesauve") {
			// portesauve NIVEAU : une porte à bouton s'ouvre, une sauvegarde rapide pendant qu'elle bouge : la porte continue d'où elle
			// était, au lieu de sauter à la fin
			int lv = 1;
			cs >> lv;
			retro_lolvr_teleport(lv, 528, 0);
			pump(3.0);
			LevelSnapshot m;
			host.levelSnapshot(m);
			static const int off[4] = {-32, 1, 32, -1};
			bool tried = false;
			for (int b = 33; b < 990 && !tried; b++)
				for (int d = 0; d < 4 && !tried; d++) {
					const int side = b * 4 + ((d + 2) & 3), from = b - off[d];
					const uint8_t shut = m.walls[side];
					if (!shut || m.wallSpecial[shut] != 5 || from < 0 || from > 1023 || m.walls[from * 4 + d])
						continue;
					retro_lolvr_teleport(lv, from, d);
					pump(1.5);
					LevelSnapshot n;
					host.levelSnapshot(n);
					const uint32_t r = n.doorButton;
					if (!r)
						continue;
					host.setPointer(((float)(r & 511) + (float)((r >> 16) & 511) * 0.5f) / 320.0f, ((float)((r >> 9) & 127) + (float)((r >> 25) & 127)) / 200.0f);
					pump(0.15);
					host.setMouseButtons(true, false);
					pump(0.05);
					host.setMouseButtons(false, false);
					int first = shut;
					for (int k = 0; k < 100 && first == shut; k++) {
						pump(0.02);
						LevelSnapshot q;
						host.levelSnapshot(q);
						first = q.walls[side];
					}
					if (first == shut)
						continue; // (fermée à clef)
					tried = true;
					GameState g0, g1;
					host.gameState(g0);
					host.quickSave(990);
					bool saved = false;
					for (int k = 0; k < 100 && !saved; k++) {
						pump(0.02);
						saved = host.gameState(g1) && g1.quickSaveSerial != g0.quickSaveSerial;
					}
					host.levelSnapshot(n);
					const int after = n.walls[side];
					int last = after, steps = 0, jump = abs(after - first); // (le plus grand saut : une étape à la fois, sinon la sauvegarde l'a finie)
					for (int k = 0; k < 150; k++) {
						pump(0.02);
						LevelSnapshot q;
						host.levelSnapshot(q);
						steps += q.walls[side] != last ? 1 : 0;
						jump = std::max(jump, abs((int)q.walls[side] - last));
						last = q.walls[side];
					}
					const bool ok = saved && steps > 0 && jump <= 1;
					printf("  porte case %d dir %d : fermée %d, en mouvement %d, sauvegarde %s, juste après %d, puis %d étapes jusqu'à %d : %s\n", from, d, shut, first, saved ? "faite" : "PERDUE", after, steps, last, ok ? "ok" : "ÉCHEC");
					failures += ok ? 0 : 1;
				}
			if (!tried) {
				printf("  portesauve : ÉCHEC, aucune porte ne s'est ouverte\n");
				failures++;
			}
		} else if (op == "nomsaccents") {
			// nomsaccents : les noms des fichiers de sauvegarde sont en UTF-8, et au moins un porte un accent
			int accents = 0, bad = 0;
			for (const auto &e : std::filesystem::directory_iterator(argv[2])) {
				const std::string n = e.path().filename().string();
				bool valid = true, high = false;
				for (size_t i = 0; i < n.size(); i++) {
					const uint8_t c = (uint8_t)n[i];
					if (c < 0x80)
						continue;
					high = true;
					int more = c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : 0;
					valid = valid && more > 0;
					for (; more > 0 && valid; more--)
						valid = ++i < n.size() && ((uint8_t)n[i] & 0xC0) == 0x80;
				}
				accents += high;
				bad += !valid;
				if (high || n.find(' ') != std::string::npos)
					printf("  fichier « %s » : %s\n", n.c_str(), valid ? "lisible" : "ÉCHEC, nom illisible");
			}
			if (!accents)
				printf("  nomsaccents : ÉCHEC, aucun nom avec un accent (rien n'est prouvé)\n");
			failures += bad + (accents ? 0 : 1);
		} else if (op == "autosauve") {
			// autosauve S : un fichier lol.999 que le jeu n'a pas le droit de récrire (copié par câble) ; avant S secondes, la
			// sauvegarde automatique l'a remplacé. (L'intervalle : autosave_period dans scummvm.ini.)
			double s = 30;
			cs >> s;
			const std::string dir = argv[2], file = dir + "/lol.999";
			std::error_code ec;
			std::filesystem::remove(file, ec);
			struct stat was = {}, now = {};
			for (double t = 0; t < s && (stat(file.c_str(), &was) != 0 || was.st_size < 1000); t += 0.5) // (une première, du jeu : il ne remplace que les siennes)
				pump(0.5);
			printf("  autosauve : première sauvegarde de %d octets\n", (int)was.st_size);
			pump(1.0);
			chmod(file.c_str(), 0444);
			stat(file.c_str(), &was);
			if (geteuid() == 0) { // (root écrirait quand même : on devient quelqu'un d'autre, maître du dossier)
				if (chown(dir.c_str(), 65534, 65534) != 0 || seteuid(65534) != 0)
					printf("  autosauve : droits inchangés\n");
			}
			FILE *probe = fopen(file.c_str(), "r+b");
			const bool refused = !probe;
			if (probe)
				fclose(probe);
			bool ok = false;
			for (double t = 0; t < s && !ok; t += 0.5) {
				pump(0.5);
				ok = stat(file.c_str(), &now) == 0 && (now.st_ino != was.st_ino || now.st_mtim.tv_sec != was.st_mtim.tv_sec || now.st_size != was.st_size) && now.st_size > 1000;
			}
			printf("  autosauve : fichier protégé %d, remplacé %d : %s\n", (int)refused, (int)ok, ok && refused ? "ok" : "ÉCHEC");
			failures += ok && refused ? 0 : 1;
		} else if (op == "aide") {
			// aide NOM LANGUE(0-2) GAUCHER(0-1) FENETRES(0-1) : (1.8) la page des contrôles, avec l'écriture du jeu
			// et le vrai bouton ZZZ de son image
			std::string name;
			int l = 0, left = 0, win = 1;
			cs >> name >> l >> left >> win;
			static Ui ui;
			static bool ready = false;
			if (!ready) {
				ready = true;
				ui.initGl(false);
				ui.loadGameFont(argv[3]);
			}
			ui.setLanguage(l);
			ui.setLeftHanded(left != 0);
			int immersive = 0; // (1.8.1 : un cinquième nombre, le mode immersif)
			if (!(cs >> immersive))
				immersive = 0;
			ui.setDungeonOption(immersive);
			host.fetchFrame(f);
			UiFrameInput in;
			in.split = win != 0;
			in.helpOpen = true;
			in.gameRgba = f.rgba.data();
			in.gameW = f.width;
			in.gameH = f.height;
			in.screenPos = in.basePos;
			ui.resetLayout(in);
			UiFrameOutput o;
			SceneState ss;
			setenv("LOLVR_UI_DUMP", out.c_str(), 1);
			for (int k = 0; k < 3; k++)
				ui.update(in, o, ss);
			unsetenv("LOLVR_UI_DUMP");
			for (int b = 0; b < 20; b++) { // (1.8.3 : la ligne qu'allume chaque bouton, en pixels de la page)
				in.heldButtons = 1u << b;
				in.time += 1.0;
				ui.update(in, o, ss);
				for (const SceneState::Panel &p : ss.panels)
					if (p.visible && p.texH == 520 && p.hot[3] > 0.0f)
						printf("  bouton %d : lignes %.0f a %.0f\n", b, p.hot[1] * 520.0f, p.hot[3] * 520.0f);
				in.heldButtons = 0;
				in.time += 1.0;
				ui.update(in, o, ss);
			}
			rename((out + "/aide.ppm").c_str(), (out + "/" + name + ".ppm").c_str());
		} else if (op == "astuce") {
			// (1.9) astuce NOM LANGUE GAUCHER IMMERSIF NUMERO : la note d'une astuce, avec l'écriture du jeu
			std::string name;
			int l = 0, left = 0, imm = 1, t = 0;
			cs >> name >> l >> left >> imm >> t;
			static Ui ui;
			static bool ready = false;
			if (!ready) {
				ready = true;
				ui.initGl(false);
				ui.loadGameFont(argv[3]);
			}
			ui.setLanguage(l);
			ui.setLeftHanded(left != 0);
			ui.setDungeonOption(imm);
			if (getenv("LOLVR_PROFIL")) { // (1.9.2) un profil du joueur : A magie, B sort suivant, X attaque, Y personnage, poignées clic droit
				const uint8_t fns[kSlotCount] = {kFnMagic, kFnNextSpell, kFnAttack, kFnNextChar, kFnRightClick, kFnView, kFnRecenter};
				ui.addProfile("essai", fns);
				ui.selectProfile("essai");
			}
			host.fetchFrame(f);
			UiFrameInput in;
			in.split = true;
			in.tipId = t;
			in.spellsMany = true;
			in.gameRgba = f.rgba.data();
			in.gameW = f.width;
			in.gameH = f.height;
			ui.resetLayout(in);
			UiFrameOutput o;
			SceneState ss;
			ui.update(in, o, ss); // (relève les icônes dans l'image du jeu)
			in.tipId = t == 0 ? 1 : 0;
			ui.update(in, o, ss);
			in.tipId = t;
			setenv("LOLVR_UI_DUMP", out.c_str(), 1);
			ui.update(in, o, ss);
			unsetenv("LOLVR_UI_DUMP");
			rename((out + "/astuce.ppm").c_str(), (out + "/" + name + ".ppm").c_str());
		} else if (op == "etatgroupe") {
			// (1.9) ce que le moteur dit du groupe, pour les astuces
			LevelSnapshot ls;
			pump(0.1);
			host.levelSnapshot(ls);
			printf("  groupe :");
			for (int i = 0; i < 4; i++)
				printf(" vie %d/%d magie %d/%d ;", ls.charHp[i], ls.charHpMax[i], ls.charMp[i], ls.charMpMax[i]);
			int used = 0;
			for (uint8_t u : ls.invUsed)
				used += u;
			printf(" en main %d (s'utilise : %d), %d cases occupées\n", ls.itemInHand, (int)ls.handUsable, used);
		} else if (op == "choisi") { // (1.6) le personnage des boutons A et B : choisi N (-1 : aucun)
			int c = -1;
			cs >> c;
			host.setSelectedCharacter(c);
		} else if (op == "lang") {
			int l = 0;
			cs >> l;
			host.setGameLanguage(l); // comme le bouton de langue du casque
		} else if (op == "shot") {
			std::string name;
			cs >> name;
			pump(0.05);
			saveFrame(f, out + "/" + name + ".ppm");
			GameState gs;
			LevelSnapshot ls;
			bool hasL = host.levelSnapshot(ls);
			if (host.gameState(gs))
				printf("  état : langue=%d vr=%d nom=%d niveau=%d boucle=%u mode=%d menu=%d scène=%d boîte=%u lumière=%d case=%d dir=%d sort=%d/%u\n", gs.gameLang, gs.vrMenuSerial, (int)gs.nameEntry, gs.level, gs.loopSerial, gs.controlMode, (int)gs.menuOpen, hasL ? (int)ls.sceneBusy : -1, hasL ? (int)ls.textBox : -1, hasL ? ls.light : -1, hasL ? ls.block : -1, hasL ? ls.direction : -1, hasL ? (int)ls.spellBusy : -1, hasL ? ls.spellSerial : 0);
			if (hasL && ls.textRect)
					printf("  zone de texte : x %u y %u, %u x %u\n", ls.textRect & 511, ((ls.textRect >> 9) & 127) + 100, (ls.textRect >> 16) & 511, (ls.textRect >> 25) & 127);
			if (hasL)
				printf("  magie : menu %d, %d niveaux\n", ls.magicMenu, ls.magicLevels);
			if (hasL)
				printf("  tenu=%d curseur=%dx%d chaud=%d,%d n°%u\n", ls.itemInHand, ls.cursorW, ls.cursorH, ls.cursorHotX, ls.cursorHotY, ls.cursorSerial);
			if (hasL && ls.cursorW > 0 && ls.cursorRgba.size() >= (size_t)ls.cursorW * ls.cursorH * 4) {
				// Le curseur du jeu, agrandi 8 fois, le fond transparent en magenta
				if (FILE *cf = fopen((out + "/" + name + "_curseur.ppm").c_str(), "wb")) {
					const int z = 8;
					fprintf(cf, "P6\n%d %d\n255\n", ls.cursorW * z, ls.cursorH * z);
					for (int y = 0; y < ls.cursorH * z; y++)
						for (int x = 0; x < ls.cursorW * z; x++) {
							const uint8_t *p = &ls.cursorRgba[((size_t)(y / z) * ls.cursorW + x / z) * 4];
							const uint8_t c[3] = {p[3] ? p[0] : (uint8_t)255, p[3] ? p[1] : (uint8_t)0, p[3] ? p[2] : (uint8_t)255};
							fwrite(c, 1, 3, cf);
						}
					fclose(cf);
				}
			}
		} else if (op == "visite") {
			// (1.8.2) visite NIVEAU N : N cases de passage du niveau, bien réparties ; dans chacune, le groupe
			// marche, tourne et marche encore, et l'application fait ses textures et ses murs. Pour e2e_asan.
			int lv = 1, n = 6;
			cs >> lv >> n;
			retro_lolvr_teleport(lv, 528, 0);
			pump(3.0);
			LevelSnapshot m;
			if (!host.levelSnapshot(m) || m.level != lv) {
				printf("  visite %d : ÉCHEC, le niveau n'est pas chargé (%d)\n", lv, m.level);
				failures++;
				continue;
			}
			auto gfxOf = [](const LevelSnapshot &l) {
				DungeonGfx g;
				g.vmpMap = l.vmpMap;
				g.wallFlags = l.wallFlags;
				g.vmp = l.vmp.data();
				g.vmpLen = (int)l.vmp.size();
				g.vcn = l.vcn.data();
				g.vcnShift = l.vcnShift.data();
				g.vcnCount = (int)(l.vcn.size() / 32);
				g.colTable = l.colTable;
				g.palette = l.palette;
				if (l.wallCaptureSerial == l.gfxSerial && l.wallSlots > 0) {
					g.wallSlot = l.wallSlot;
					g.wallPixels = l.wallPixels.data();
					g.wallAlpha = l.wallAlpha.data();
					g.wallSlots = l.wallSlots;
					g.screenPalette = l.screenPalette;
					if (!l.doorPixels.empty()) {
						g.doorPixels = l.doorPixels.data();
						g.doorAlpha = l.doorAlpha.data();
						g.doorRaise = l.doorRaise;
					}
				}
				return g;
			};
			static const int off[4] = {-32, 1, 32, -1};
			std::vector<std::pair<int, int>> open; // (case, direction d'une voisine libre)
			const DungeonGfx g0 = gfxOf(m);
			for (int b = 32; b < 992; b++) {
				if (isSolidBlock(m.walls, b, g0) || isHoldBlock(m.walls, b, g0) || (b & 31) == 0 || (b & 31) == 31)
					continue;
				for (int k = 0; k < 4; k++)
					if (!isSolidBlock(m.walls, b + off[k], g0)) {
						open.push_back({b, k});
						break;
					}
			}
			int moved = 0, scenes = 0, monsters = 0, done = 0, verts = 0;
			GameState g1;
			host.gameState(g1);
			auto tap = [&](const char *k, double after) {
				const unsigned c = keyCode(k);
				host.key(c, true, 0);
				pump(0.06);
				host.key(c, false, 0);
				pump(after);
			};
			for (int i = 0; i < n && !open.empty() && !host.finished(); i++) {
				const auto &o = open[(size_t)i * open.size() / (size_t)n];
				retro_lolvr_teleport(lv, o.first, o.second);
				pump(1.5);
				LevelSnapshot w;
				host.levelSnapshot(w);
				if (w.level != lv)
					continue; // (la case mène ailleurs)
				for (const char *k : {"up", "up", "turnr", "up", "turnr", "up"})
					tap(k, 0.35);
				host.levelSnapshot(w);
				moved += w.block != o.first ? 1 : 0;
				scenes += w.sceneBusy ? 1 : 0;
				for (const LevelSprite &sp : w.sprites)
					monsters += sp.kind == 0 && (sp.id & 0xC000) != 0x4000 ? 1 : 0;
				done++;
				if (!w.vmp.empty()) {
					const DungeonGfx g = gfxOf(w);
					DungeonTextures tx;
					decodeDungeonTextures(g, tx);
					for (size_t p = 0; p < w.placeTypes.size() && (p + 1) * 176 * 120 * 3 <= w.placeRgb.size(); p++)
						applyPlacePicture(tx, w.placeTypes[p], &w.placeRgb[p * 176 * 120 * 3], w.placeFlat[p]);
					std::vector<DungeonVertex> v;
					for (int d = 0; d < 4; d++)
						buildDungeonMesh(w.walls, g, tx, v, d, stairsSideBlock(w.walls, tx, w.block));
					verts = (int)v.size();
				}
				// (une conversation : ses choix, pour en sortir)
				for (int c = 0; c < 6 && w.sceneBusy; c++) {
					host.setPointer(0.45f, 0.93f);
					pump(0.1);
					host.setMouseButtons(true, false);
					pump(0.05);
					host.setMouseButtons(false, false);
					pump(1.0);
					host.levelSnapshot(w);
				}
			}
			GameState g2;
			host.gameState(g2);
			printf("  visite %d (%s) : %d cases libres, %d visitées, %d où le groupe a marché, %d scènes, %d monstres vus, %d coups reçus, %d sommets\n", lv, g2.tileset, (int)open.size(), done, moved, scenes, monsters,
			       (int)(g2.hurtSerial - g1.hurtSerial), verts);
			fflush(stdout);
		} else if (op == "combat") {
			// (1.8.2) combat S : S secondes à attaquer (F1 à F4 tour à tour), tourné vers le monstre le plus
			// proche ; les coups donnés et reçus, comptés par le jeu
			double secs = 10;
			cs >> secs;
			GameState g1, g2;
			host.gameState(g1);
			int seen = 0;
			double lastJump = -10.0;
			for (double t = 0; t < secs && !host.finished(); t += 0.5) {
				LevelSnapshot w;
				host.levelSnapshot(w);
				host.gameState(g2);
				int best = 1 << 30, bx = 0, by = 0, mb = -1;
				const int px = (w.block & 31) * 256 + 128, py = (w.block >> 5) * 256 + 128;
				for (const LevelSprite &sp : w.sprites)
					if (sp.kind == 0 && (sp.id & 0xC000) != 0x4000) {
						const int d = abs(sp.x - px) + abs(sp.y - py);
						if (d < best) { best = d; bx = sp.x - px; by = sp.y - py; mb = ((sp.y >> 8) & 31) * 32 + ((sp.x >> 8) & 31); }
					}
				// (loin, ou derrière un mur : posé à côté de lui, tourné vers lui, au plus toutes les 4 s)
				if (mb >= 0 && best > 400 && t - lastJump >= 4.0) {
					lastJump = t;
					DungeonGfx g;
					g.vmpMap = w.vmpMap;
					g.wallFlags = w.wallFlags;
					static const int off[4] = {-32, 1, 32, -1};
					for (int k2 = 0; k2 < 4; k2++)
						if (!isSolidBlock(w.walls, (mb + off[k2]) & 1023, g)) {
							retro_lolvr_teleport(w.level, (mb + off[k2]) & 1023, (k2 + 2) & 3);
							pump(1.2);
							break;
						}
					continue;
				}
				const char *k = nullptr;
				if (best < (1 << 30)) {
					seen++;
					const int want = abs(bx) > abs(by) ? (bx > 0 ? 1 : 3) : (by > 0 ? 2 : 0), turn = (want - w.direction) & 3;
					k = turn == 0 ? (best > 400 ? "up" : nullptr) : turn == 3 ? "turnl" : "turnr";
				}
				const unsigned c = k ? keyCode(k) : (unsigned)RETROK_F1 + (unsigned)((int)(t * 2) % (g2.characters > 0 ? g2.characters : 1));
				host.key(c, true, 0);
				pump(0.08);
				host.key(c, false, 0);
				pump(0.42);
			}
			host.gameState(g2);
			printf("  combat : monstre en vue %d fois, %d coups donnés, %d coups reçus\n", seen, (int)(g2.hitSerial - g1.hitSerial), (int)(g2.hurtSerial - g1.hurtSerial));
		} else if (op == "lance") {
			// (1.8.2) lance C : le personnage C lance le sort choisi, niveau 1, comme le bouton B du casque (ouvrir
			// le menu, puis cliquer le niveau) ; dit si ses effets ont vraiment paru
			int c = 0;
			cs >> c;
			GameState gs;
			host.gameState(gs);
			const int n = gs.characters > 0 ? gs.characters : 1, x = 83 + c * 66 + (235 - n * 66) / (n + 1) * (c + 1) + 44 + 11;
			auto clickAt = [&](float gx, float gy) {
				host.setPointer(gx / 320.0f, gy / 200.0f);
				pump(0.12);
				host.setMouseButtons(true, false);
				pump(0.05);
				host.setMouseButtons(false, false);
			};
			clickAt((float)x, 168.5f);
			pump(0.5);
			LevelSnapshot w;
			host.levelSnapshot(w);
			const int menu = w.magicMenu;
			const uint32_t s0 = w.spellSerial;
			clickAt((float)x, 148.0f);
			int busy = 0, flinch = -1, last = -1;
			uint32_t look0 = 0;
			for (int i = 0; i < 300; i++) {
				pump(0.01);
				host.levelSnapshot(w);
				busy += w.spellBusy ? 1 : 0;
				// (1.19) le monstre touché : quand son image change, par rapport à la fin du sort
				uint32_t look = 0;
				for (const auto &sp : w.sprites)
					if (sp.id & 0x8000)
						look = look * 31 + sp.version;
				if (i == 0)
					look0 = look;
				if (look != look0 && flinch < 0)
					flinch = i;
				if (w.spellBusy)
					last = i;
				// (1.16.3) LOLVR_EFFETS : l'image de chaque effet (ce que le casque pose dans le donjon)
				if (getenv("LOLVR_EFFETS") && w.spellBusy && i % 8 == 0) {
					std::vector<uint8_t> fx((size_t)kEffectW * kEffectH * 4), rgb;
					effectToRgba(w.spellPixels.data(), w.spellAlpha.data(), w.screenPalette, fx.data());
					for (size_t k = 0; k < fx.size(); k += 4)
						for (int q = 0; q < 3; q++)
							rgb.push_back(fx[k + 3] ? fx[k + q] : (q == 1 ? 0 : 160));
					char fn[256];
					snprintf(fn, sizeof(fn), "%s/effet_%03d.ppm", getenv("LOLVR_EFFETS"), i);
					if (FILE *ef = fopen(fn, "wb")) {
						fprintf(ef, "P6 %d %d 255\n", kEffectW, kEffectH);
						fwrite(rgb.data(), 1, rgb.size(), ef);
						fclose(ef);
					}
				}
			}
			printf("  monstre : son image change à l'image %d, le sort finit à %d\n", flinch, last);
			printf("  sort de %d : menu %d, effets vus %d fois sur 300, %u images d'effet\n", c, menu, busy, w.spellSerial - s0);
		} else if (op == "dungeon" || op == "dungeonat") {
			std::string name;
			cs >> name;
			int atBlock = -1, atDir = 0;
			// dungeonat NOM CASE DIR [CASE2 FACE TYPE] : vue depuis une case ; le mur FACE de CASE2 montré au type TYPE
			int ovBlock = -1, ovFace = 0, ovType = 0;
			if (op == "dungeonat") {
				cs >> atBlock >> atDir;
				if (!(cs >> ovBlock >> ovFace >> ovType))
					ovBlock = -1;
			}
			static int builtOverride = -2;
			if (!host.levelSnapshot(lvl)) {
				printf("ÉCHEC pas de niveau publié par le moteur\n");
				failures++;
				continue;
			}
			printf("  menu %08x, lanterne %d, clarté %d ; niveau publié : %d, case %d (x=%d y=%d), direction %d, vmp=%zu vcn=%zu, murs n°%u, graphismes n°%u\n", lvl.menuRect, lvl.lamp, lvl.light, lvl.level, lvl.block,
			       lvl.block & 31, lvl.block >> 5, lvl.direction, lvl.vmp.size(), lvl.vcn.size() / 32, lvl.wallsSerial, lvl.gfxSerial);
			{
				GameState ts;
				if (host.gameState(ts))
					printf("  décor : %s (plafond %d)\n", ts.tileset, ceilingStyleOf(ts.tileset));
			}
			DungeonGfx g;
			g.vmpMap = lvl.vmpMap;
			g.wallFlags = lvl.wallFlags;
			g.vmp = lvl.vmp.data();
			g.vmpLen = (int)lvl.vmp.size();
			g.vcn = lvl.vcn.data();
			g.vcnShift = lvl.vcnShift.data();
			g.vcnCount = (int)(lvl.vcn.size() / 32);
			g.colTable = lvl.colTable;
			g.palette = lvl.palette;
			if (lvl.wallCaptureSerial == lvl.gfxSerial && lvl.wallSlots > 0) {
				g.wallSlot = lvl.wallSlot;
				g.wallPixels = lvl.wallPixels.data();
				g.wallAlpha = lvl.wallAlpha.data();
				g.wallSlots = lvl.wallSlots;
				g.screenPalette = lvl.screenPalette;
				if (!lvl.doorPixels.empty()) {
					g.doorPixels = lvl.doorPixels.data();
					g.doorAlpha = lvl.doorAlpha.data();
					g.doorRaise = lvl.doorRaise;
				}
			}
			{
				GameState gs;
				if (host.gameState(gs))
					g.outdoor = !strcmp(gs.tileset, "FOREST1") || !strcmp(gs.tileset, "SWAMP") || !strcmp(gs.tileset, "YVEL1");
				if (host.gameState(gs)) {
					g.ceilingStyle = ceilingStyleOf(gs.tileset);
					g.stairs = lvl.stairs.data();
					g.stairsCount = (int)lvl.stairs.size();
					g.lower = lvl.lower.data();
					g.lowerCount = (int)lvl.lower.size();
					g.stairsMain = stairsMainBlock(g.stairs, g.stairsCount, (int)lvl.block);
					g.stoneCeiling = !strncmp(gs.tileset, "MINE", 4);
					g.floorAsCeiling = !strncmp(gs.tileset, "CAVE", 4);
					g.floorWholeBlock = !strncmp(gs.tileset, "TOWER", 5);
					g.stairsGrand = !strncmp(gs.tileset, "TOWER", 5);
					g.floorNearPale = !strncmp(gs.tileset, "MANOR", 5);
				}
			}
			printf("  murs dessinés par le moteur : %d (n°%u)\n", lvl.wallSlots, lvl.wallCaptureSerial);
			if (getenv("LOLVR_SONDE")) { // (sonde : la case, ses murs, lieu ou non)
				DungeonTextures tt; decodeDungeonTextures(g, tt);
				for (size_t i = 0; i < lvl.placeTypes.size() && (i + 1) * 176 * 120 * 3 <= lvl.placeRgb.size(); i++)
					applyPlacePicture(tt, lvl.placeTypes[i], &lvl.placeRgb[i * 176 * 120 * 3]);
				const int c0 = atoi(getenv("LOLVR_SONDE")) > 1 ? atoi(getenv("LOLVR_SONDE")) : (int)lvl.block;
				for (int b : {c0, (c0 + 1) & 1023, (c0 - 1) & 1023, (c0 - 32) & 1023, (c0 + 32) & 1023}) {
					printf("  SONDE case %d hold %d solide %d murs", b, (int)isHoldBlock(lvl.walls, b, g), (int)isSolidBlock(lvl.walls, b, g));
					for (int k = 0; k < 4; k++) { int t = lvl.walls[b * 4 + k]; printf(" %d(lieu %d)", t, (int)tt.place[t]); }
					printf("\n");
				}
				printf("  SONDE lieux :"); for (int t : lvl.placeTypes) printf(" %d", t); printf("\n");
			}
			if (lvl.gfxSerial != builtGfx || lvl.wallCaptureSerial != builtCapture || lvl.placeSerial != builtPlaces) {
				builtCapture = lvl.wallCaptureSerial;
				builtPlaces = lvl.placeSerial;
				builtWalls = 0xFFFFFFFFu; // le maillage aussi (les couches des images de lieux)
				decodeDungeonTextures(g, tex);
				// (1.6.1) les escaliers qui descendent : leurs cases et le côté de l'ouverture (pour dungeonat)
				for (int bb = 0; bb < 1024; bb++)
					for (int ff = 0; ff < 4; ff++) {
						const uint8_t t = lvl.walls[bb * 4 + ff];
						if (t && tex.stairsHole[t][2] >= 1.0f)
							printf("  escalier qui descend : case %d, face %d (type %d)\n", bb, ff, t);
					}
				for (size_t i = 0; i < lvl.placeTypes.size() && (i + 1) * 176 * 120 * 3 <= lvl.placeRgb.size(); i++) {
					applyPlacePicture(tex, lvl.placeTypes[i], &lvl.placeRgb[i * 176 * 120 * 3], i < lvl.placeFlat.size() && lvl.placeFlat[i]);
					printf("  image de lieu pour le type %d\n", lvl.placeTypes[i]);
				}
				// (1.3, comme l'appli) un paysage au loin devant le groupe : la vue du jeu sur sa face
				{
					host.fetchFrame(f);
					const int d = lvl.direction & 3, ahead = ((int)lvl.block + (d == 0 ? -32 : d == 1 ? 1 : d == 2 ? 32 : -1)) & 1023;
					for (int k = 0; k < 4 && f.width >= 320 && f.height >= 200; k++) {
						const uint8_t t = lvl.walls[ahead * 4 + k];
						if (!t || !tex.sceneryNear[t])
							continue;
						std::vector<uint8_t> v((size_t)176 * 120 * 3);
						for (int y = 0; y < 120; y++)
							for (int x = 0; x < 176; x++)
								memcpy(&v[((size_t)y * 176 + x) * 3], &f.rgba[((size_t)(y * f.height / 200) * f.width + (size_t)((112 + x) * f.width / 320)) * 4], 3);
						applyLandscapeView(tex, t, v.data());
						printf("  paysage au loin relevé pour le type %d\n", t);
					}
				}
				// LOLVR_DUMP_TYPE=t : les dessins d'un type de mur (mur, porte), en images
				if (const char *dt = getenv("LOLVR_DUMP_TYPE"))
				for (int t = 1; t < 256; t++) {
					bool used = false;
					for (int i = 0; i < 4096 && !used; i++)
						used = lvl.walls[i] == t;
					if (!strcmp(dt, "tous") ? !used : strcmp(dt, "portes") ? t != (atoi(dt) & 255) : tex.doorLayer[t] < 0)
						continue;
					printf("    type %d : drapeaux %02x vmp %d genre %d couche %d porte %d profondeur face %.2f porte %.2f plan %.2f levée %.2f%s\n", t, lvl.wallFlags[t], lvl.vmpMap[t], tex.kind[t], tex.typeLayer[t], tex.doorLayer[t], tex.faceDepth[t], tex.doorDepth[t], tex.planeDepth[t], tex.doorLift[t], tex.footFit[t] ? " ouverture au sol" : tex.picBox[t][2] > 0 ? " image agrandie" : tex.holeHalf[t] > 0.0f ? " fosse" : tex.plateR[t] > 0.0f ? " dalle" : tex.stairsHole[t][2] > 0.0f ? " escalier" : tex.stairsUp[t][1] > tex.stairsUp[t][0] ? " escalier qui monte" : "");
					if (tex.scenery[t])
						printf("      décor au fond de la case\n");
					{
						int shown = 0;
						for (int bb = 0; bb < 1024 && shown < 3; bb++)
							for (int k = 0; k < 4; k++)
								if (lvl.walls[bb * 4 + k] == t) {
									printf("      en case %d face %d\n", bb, k);
									shown++;
									break;
								}
					}
					// le dessin brut du moteur (le seul dessin de ce type, sans le mur dessous)
					if (g.wallSlot && g.wallSlot[t] >= 0 && g.wallSlot[t] < g.wallSlots) {
						FILE *fo = fopen((out + "/type" + std::to_string(t) + "_brut.ppm").c_str(), "wb");
						fprintf(fo, "P6\n128 96\n255\n");
						const size_t base = (size_t)g.wallSlot[t] * 128 * 96;
						for (int i = 0; i < 128 * 96; i++) {
							const uint8_t c = g.wallPixels[base + i];
							uint8_t px3[3] = {(uint8_t)(lvl.screenPalette[c * 3] * 255 / 63), (uint8_t)(lvl.screenPalette[c * 3 + 1] * 255 / 63), (uint8_t)(lvl.screenPalette[c * 3 + 2] * 255 / 63)};
							if (!g.wallAlpha[base + i]) { px3[0] = 255; px3[1] = 0; px3[2] = 255; }
							fwrite(px3, 1, 3, fo);
						}
						fclose(fo);
					}
					const int ls[3] = {tex.typeLayer[t], tex.doorLayer[t], tex.decalLayer[t]};
					for (int k = 0; k < 3; k++) {
						if (ls[k] < 0)
							continue;
						FILE *fo = fopen((out + "/type" + std::to_string(t) + (k == 2 ? "_sol" : k ? "_porte" : "_mur") + ".ppm").c_str(), "wb");
						fprintf(fo, "P6\n128 128\n255\n");
						const uint8_t *src = &tex.rgba[(size_t)ls[k] * 128 * 128 * 4];
						for (int i = 0; i < 128 * 128; i++) {
							uint8_t px3[3] = {src[i * 4], src[i * 4 + 1], src[i * 4 + 2]};
							if (!src[i * 4 + 3]) { px3[0] = 255; px3[1] = 0; px3[2] = 255; }
							fwrite(px3, 1, 3, fo);
						}
						fclose(fo);
					}
				}
				dun.setTextures(tex);
				// Les types particuliers (sans mur de pierre) : sorte et étendue de leur dessin
				for (int t = 1; t < 256; t++) {
					if (g.vmpMap[t] || !g.wallSlot || g.wallSlot[t] < 0)
						continue;
					const uint8_t *al = g.wallAlpha + (size_t)g.wallSlot[t] * 128 * 96;
					int top = 99, bottom = -1, cnt = 0;
					for (int i = 0; i < 128 * 96; i++)
						if (al[i]) { cnt++; if (top == 99) top = i / 128; bottom = i / 128; }
					if (cnt)
						printf("  type %3d drapeaux %02x : sorte %d, lignes %d-%d, %d pixels\n", t, g.wallFlags[t], tex.kind[t], top, bottom, cnt);
				}
				builtGfx = lvl.gfxSerial;
				builtWalls = 0;
			}
			const int meshDir = atBlock >= 0 ? atDir : lvl.direction;
			// comme l'app à l'arrivée sur une entrée (sortie du manoir, de la hutte) : le groupe s'y tient,
			// le bloc montré ouvert
			const int viewBlock = atBlock >= 0 ? atBlock : lvl.block;
			const int openBlock = isHoldBlock(lvl.walls, viewBlock & 1023, g) || isSolidBlock(lvl.walls, viewBlock & 1023, g) ? (viewBlock & 1023) : -1;
			const int overrideKey = (ovBlock < 0 ? -1 : (ovBlock * 4 + ovFace) * 256 + ovType) * 2048 + openBlock;
			const int stairsSide = stairsSideBlock(lvl.walls, tex, viewBlock & 1023); // (comme l'app, 0.99)
			static int builtStairsSide = -2, builtStairsMain = -2;
			g.stairsMain = stairsMainBlock(g.stairs, g.stairsCount, viewBlock & 1023);
			if (lvl.wallsSerial != builtWalls || meshDir != builtDir || overrideKey != builtOverride || stairsSide != builtStairsSide || g.stairsMain != builtStairsMain) {
				builtStairsMain = g.stairsMain;
				builtDir = meshDir;
				builtStairsSide = stairsSide;
				builtOverride = overrideKey;
				std::vector<DungeonVertex> verts;
				// LOLVR_FORCE_DOOR=t : les portes fermées (type 3) montrées au type t (une porte qui
				// s'ouvre), pour voir chaque étape.
				uint8_t wallsCopy[1024 * 4];
				memcpy(wallsCopy, lvl.walls, sizeof(wallsCopy));
				if (const char *fd = getenv("LOLVR_FORCE_DOOR"))
					for (uint8_t &w : wallsCopy)
						if (w == 3)
							w = (uint8_t)atoi(fd);
				if (ovBlock >= 0) {
					// la face vue depuis l'autre côté porte le même type (le jeu les tient ensemble)
					static const int odx[4] = {0, 1, 0, -1}, odz[4] = {-1, 0, 1, 0};
					wallsCopy[(ovBlock & 1023) * 4 + (ovFace & 3)] = (uint8_t)ovType;
					const int nb = (ovBlock + odx[ovFace & 3] + odz[ovFace & 3] * 32) & 1023;
					if (lvl.walls[nb * 4 + ((ovFace + 2) & 3)] == lvl.walls[(ovBlock & 1023) * 4 + (ovFace & 3)])
						wallsCopy[nb * 4 + ((ovFace + 2) & 3)] = (uint8_t)ovType;
				}
				if (openBlock >= 0)
					memset(wallsCopy + openBlock * 4, 0, 4);
				buildDungeonMesh(wallsCopy, g, tex, verts, meshDir, stairsSide);
				dun.setMesh(verts);
				builtVerts = verts;
				builtWalls = lvl.wallsSerial;
			}
			if (getenv("LOLVR_PORTES"))
				for (int b = 0; b < 1024; b++)
					for (int k = 0; k < 4; k++)
						if (lvl.walls[b * 4 + k] && tex.doorLayer[lvl.walls[b * 4 + k]] >= 0)
							printf("    porte : bloc %d (%d,%d) côté %d type %d\n", b, b & 31, b >> 5, k, lvl.walls[b * 4 + k]);
			if (!getenv("LOLVR_NOIR"))
			for (int b : {lvl.block - 33, lvl.block - 32, lvl.block - 31, lvl.block - 1, lvl.block, lvl.block + 1, lvl.block + 31, lvl.block + 32, lvl.block + 33, lvl.block + 64})
				if (b >= 0 && b < 1024)
					printf("    bloc %d (%d,%d) : %d %d %d %d\n", b, b & 31, b >> 5, lvl.walls[b * 4], lvl.walls[b * 4 + 1], lvl.walls[b * 4 + 2], lvl.walls[b * 4 + 3]);
			{
				// Monstres et objets
				static std::vector<uint8_t> rgba((size_t)kSpriteTexW * kSpriteTexH * 4);
				std::vector<DungeonSprite> list;
				const size_t one = (size_t)kSpriteW * kSpriteH;
				for (size_t i = 0; i < lvl.sprites.size() && i < (size_t)kMaxSprites; i++) {
					const LevelSprite &s = lvl.sprites[i];
					spriteToRgba(&lvl.spritePixels[i * one], &lvl.spriteAlpha[i * one], lvl.screenPalette, rgba.data());
					if ((lvl.sprites[i].id & 0xFC00) == (0x4000 | (3 << 10)))
						tintBloodSprite(rgba.data());
					dun.setSpriteImage((int)i, rgba.data());
					DungeonSprite d;
					d.x = (float)s.x / 256.0f * kBlockSize;
					d.z = (float)s.y / 256.0f * kBlockSize;
					d.ceiling = s.ceiling;
					d.layer = (int)i;
					d.u0 = (float)s.x0 / kSpriteTexW; d.u1 = (float)s.x1 / kSpriteTexW;
					d.v0 = (float)s.y0 / kSpriteTexH; d.v1 = (float)s.y1 / kSpriteTexH;
					d.width = (float)(s.x1 - s.x0) * kSpritePixel;
					d.height = (float)(s.y1 - s.y0) * kSpritePixel * 1.2f;
					if (getenv("LOLVR_SPRITES"))
						printf("    sprite %zu : genre %d id %04x, %d x %d pixels, %.2f m de haut\n", i, s.kind, s.id, s.x1 - s.x0, s.y1 - s.y0, d.height);
					d.offset = ((float)(s.x0 + s.x1) * 0.5f - 88.0f) * kSpritePixel;
					if (s.kind == 0 && (s.id & 0xC000) == 0x4000) // (comme l'app : un téléporteur flotte à hauteur des yeux)
						d.base = fmaxf(0.0f, kWallHeight * 0.5f - d.height * 0.5f);
					d.relief = s.kind == 0 && (s.id & 0xC000) != 0x4000; // (comme l'app)
					if (s.kind == 0 && (s.id & 0xC000) == 0x4000 && ((s.id >> 10) & 3) >= 2) { // (comme l'app, 0.99 : à plat sur le sol)
						d.floor = true;
						d.base = 0.0f;
						d.depth = fminf(d.width * 0.8f, kBlockSize * 0.9f);
						d.width = fminf(d.width, kBlockSize * 0.9f);
						d.offset = 0.0f;
					}
					bool inFlight = false;
					for (const auto &fo : lvl.flights)
						inFlight = inFlight || (fo.item && fo.item == s.id);
					const int ob = ((s.y >> 8) & 31) * 32 + ((s.x >> 8) & 31);
					if (s.kind == 1 && !inFlight && isSolidBlock(lvl.walls, ob, g)) {
						// Rangé dans un mur : comme dans l'app (main_xr.cpp), contre la face vue depuis la case de la vue
						static const int sdx[4] = {0, 1, 0, -1}, sdz[4] = {-1, 0, 1, 0};
						float px0, pz0;
						blockCenter(atBlock >= 0 ? atBlock : lvl.block, px0, pz0);
						int best = -1;
						float bestD = 1e9f;
						for (int k = 0; k < 4; k++) {
							int nx = (ob & 31) + sdx[k], nz = (ob >> 5) + sdz[k];
							if (nx < 0 || nx > 31 || nz < 0 || nz > 31 || isSolidBlock(lvl.walls, nz * 32 + nx, g))
								continue;
							if (!(lvl.wallFlags[lvl.walls[ob * 4 + k]] & 0x80))
								continue;
							float cx, cz;
							blockCenter(nz * 32 + nx, cx, cz);
							float dd = (cx - px0) * (cx - px0) + (cz - pz0) * (cz - pz0);
							if (dd < bestD) { bestD = dd; best = k; }
						}
						if (best < 0)
							continue;
						const float S = kBlockSize, eyeY = kWallHeight * 0.5f;
						float vx, vz;
						blockCenter(ob + sdz[best] * 32 + sdx[best], vx, vz);
						float nx = (float)sdx[best], nz = (float)sdz[best];
						float faceD = S * 0.5f, itemD = (vx - d.x) * nx + (vz - d.z) * nz;
						if (itemD < faceD + 0.01f) itemD = faceD + 0.01f;
						float r = faceD / itemD;
						d.x = vx + (d.x - vx) * r + nx * 0.04f;
						d.z = vz + (d.z - vz) * r + nz * 0.04f;
						d.base = eyeY * (1.0f - r);
						if (s.flying > 1) {
							const float rows = (float)(s.flying - 1) * 6.0f - 13.0f;
							d.base += (rows > 0.0f ? rows : 0.0f) * kWallHeight / 96.0f * r;
						}
						d.width *= r; d.height *= r; d.offset *= r;
						d.ceiling = false;
						d.fixed = true; d.fx = nz; d.fz = -nx; // (0.92, comme l'app : à plat contre le mur)
					}
					if (s.kind == 1 && s.flying && inFlight) { // en vol, comme dans l'app : à sa position du moment
						const float base = (float)(s.flying - 1) * 4.5f * kSpritePixel;
						d.base = base < kWallHeight * 0.6f ? base : kWallHeight * 0.6f;
						d.ceiling = false;
						for (const auto &fo : lvl.flights)
							if (fo.item == s.id) {
								d.x = (float)fo.x / 256.0f * kBlockSize;
								d.z = (float)fo.y / 256.0f * kBlockSize;
							}
					}
					list.push_back(d);
					if (!getenv("LOLVR_NOIR")) printf("    sprite %zu : %s id %d à (%.2f, %.2f) bloc %d, %d x %d px%s\n", i, s.kind ? "objet" : "monstre", s.id, s.x / 256.0, s.y / 256.0,
					       (s.y >> 8) * 32 + (s.x >> 8), s.x1 - s.x0, s.y1 - s.y0, s.flying ? (" en vol, hauteur " + std::to_string(s.flying) + " direction " + std::to_string(s.flightDir)).c_str() : "");
				}
				dun.setSprites(list);
			}
			if (getenv("DUMP_DOOR") && lvl.wallSlots > 0) {
				// La porte du type 3, et sa face, pour voir ce que le moteur dessine
				for (int part = 0; part < 2; part++) {
					int slot = lvl.wallSlot[3];
					if (slot < 0) break;
					const uint8_t *px = (part ? lvl.doorPixels : lvl.wallPixels).data() + slot * 128 * 96;
					const uint8_t *al = (part ? lvl.doorAlpha : lvl.wallAlpha).data() + slot * 128 * 96;
					std::string fn = out + (part ? "/porte3.ppm" : "/face3.ppm");
					FILE *fp = fopen(fn.c_str(), "wb");
					fprintf(fp, "P6\n128 96\n255\n");
					for (int i = 0; i < 128 * 96; i++) {
						uint8_t c[3] = {255, 0, 255};
						if (al[i]) for (int k = 0; k < 3; k++) c[k] = (uint8_t)((lvl.screenPalette[px[i] * 3 + k] & 63) * 4);
						fwrite(c, 1, 3, fp);
					}
					fclose(fp);
				}
			}
			if (openBlock >= 0)
				printf("  le groupe est dans une entrée : le bloc est montré ouvert\n");
			if (atBlock < 0 && openBlock < 0 && isSolidBlock(lvl.walls, lvl.block, g)) {
				printf("ÉCHEC le groupe est dans un bloc plein\n");
				failures++;
			}
			float px, pz;
			int vb = atBlock >= 0 ? atBlock : lvl.block, vd = atBlock >= 0 ? atDir : lvl.direction;
			blockCenter(vb, px, pz);
			Mat4 model = dungeonModel({0, 0, 0}, 0.0f, px, pz, (float)vd * 1.5707963f);
			Vec3 eye{0, 1.35f, 0};
			float camYaw = 0.0f, camPitch = 0.0f;
			// LOLVR_CAM=x,y,z,lacet,tangage : la tête ailleurs dans la case (mètres, degrés), pour
			// voir un détail de près ou de biais (pied d'une porte, bas d'une image)
			if (const char *cam = getenv("LOLVR_CAM"))
				sscanf(cam, "%f,%f,%f,%f,%f", &eye.x, &eye.y, &eye.z, &camYaw, &camPitch);
			// Champ de vision proche de celui du jeu, pour comparer les deux images.
			Quat camRot = multiply(quatYaw(camYaw * 3.14159265f / 180.0f), quatAxisAngle({1, 0, 0}, camPitch * 3.14159265f / 180.0f));
			Mat4 view = viewFromPose(eye, camRot);
			float th = tanf(45.0f * 3.14159265f / 180.0f), tv = th * (float)H / (float)W;
			// LOLVR_FOV=degrés : un champ plus large (pour recouvrir toute la vue du jeu)
			if (const char *fv = getenv("LOLVR_FOV")) {
				th = tanf((float)atof(fv) * 0.5f * 3.14159265f / 180.0f);
				tv = th * (float)H / (float)W;
			}
			Mat4 proj = projectionFromTangents(-th, th, -tv, tv, 0.05f, 200.0f);
			glViewport(0, 0, W, H);
			glClearColor(0.02f, 0.0f, 0.04f, 1.0f);
			glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
			if (lvl.spellBusy && lvl.spellPixels.size() == (size_t)kEffectW * kEffectH) {
				static std::vector<uint8_t> fx((size_t)kEffectW * kEffectH * 4);
				effectToRgba(lvl.spellPixels.data(), lvl.spellAlpha.data(), lvl.screenPalette, fx.data());
				int on = 0;
				for (uint8_t a : lvl.spellAlpha) on += a ? 1 : 0;
				printf("  sort en cours : %d pixels d'effet\n", on);
				float bx, bz;
				blockCenter(lvl.block, bx, bz);
				dun.setEffect(fx.data(), bx, bz, lvl.direction, lvl.spellKind < 0 ? Dungeon::kEffectPerson : lvl.spellKind == 6 ? Dungeon::kEffectRaised : Dungeon::kEffectSpell);
			} else {
				dun.setEffect(nullptr, 0, 0, 0);
			}
			{
				float tint[10] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0};
				if (lvl.spellTint) {
					memcpy(tint, lvl.spellMatrix, sizeof(float) * 9);
					tint[9] = 1.0f;
				}
				// LOLVR_GAMMA=g : la luminosité du confort (une puissance, < 1 éclaircit)
				dun.render(multiply(proj, view), model, eye, 1.0f, 11.0f, tint, getenv("LOLVR_GAMMA") ? (float)atof(getenv("LOLVR_GAMMA")) : 1.0f);
			}
			// (1.16) LOLVR_CINEMA=part : le mode cinéma par-dessus, l'image du jeu sur l'écran courbe, le donjon autour
			if (const char *cv = getenv("LOLVR_CINEMA")) {
				static Scene *scene = nullptr;
				static GLuint tex = 0;
				if (!scene) {
					scene = new Scene;
					scene->init(true);
					scene->setDungeon(&dun);
					glGenTextures(1, &tex);
				}
				glBindTexture(GL_TEXTURE_2D, tex);
				glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, f.width, f.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, f.rgba.data());
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
				SceneState st;
				st.gameTexture = tex;
				st.dungeonVisible = true;
				st.dungeonModel = model;
				st.screenVisible = false;
				st.cinema = 1.0f;
				st.cinemaPos = {0, 1.30f, -2.5f};
				st.cinemaRadius = 2.5f;
				st.cinemaHalfAngle = 26.5f * 3.14159265f / 180.0f;
				st.cinemaHalfH = 0.85f;
				st.cinemaRect[0] = 112.0f / 320.0f; st.cinemaRect[1] = 0.0f; st.cinemaRect[2] = 288.0f / 320.0f; st.cinemaRect[3] = 120.0f / 200.0f;
				st.cinemaAround = (float)atof(cv);
				for (Vec3 &e : st.cinemaEdge)
					e = {0.10f, 0.08f, 0.05f};
				glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
				scene->prepare(st);
				scene->render(view, proj, st);
			}
			if (getenv("LOLVR_NOIR")) {
				// Pas d'image : la part de vide (rien de dessiné, la couleur de fond) au milieu de la vue
				std::vector<uint8_t> px((size_t)W * H * 4);
				glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
				int empty = 0, n = 0;
				for (int y = H / 4; y < H * 3 / 4; y++)
					for (int x = W / 4; x < W * 3 / 4; x++, n++) {
						const uint8_t *c = &px[((size_t)y * W + x) * 4];
						if (c[0] >= 34 && c[0] <= 44 && c[1] < 4 && c[2] >= 50 && c[2] <= 62)
							empty++;
					}
				if (empty * 100 > n * 3)
					printf("  VIDE case %d dir %d : %d %%\n", vb, vd, empty * 100 / n);
			} else {
				saveGl(out + "/" + name + "_3d.ppm");
				saveFrame(f, out + "/" + name + "_jeu.ppm");
				// LOLVR_RELIEF : la même image, sans le relief, à côté (même instant : la comparaison est juste)
				if (getenv("LOLVR_RELIEF")) {
					dun.setRelief(false);
					glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
					dun.render(multiply(proj, view), model, eye, 1.0f, 11.0f, nullptr, 1.0f);
					saveGl(out + "/" + name + "_3d_plat.ppm");
					dun.setRelief(true);
				}
			}
			bool placeAhead = false; // une image de lieu en grand : la 3D ne montre pas le même dessin que le jeu
			{
				static const int adx[4] = {0, 1, 0, -1}, adz[4] = {-32, 0, 32, 0};
				const int ab = (vb + adx[vd & 3] + adz[vd & 3]) & 1023;
				for (int pt : lvl.placeTypes)
					placeAhead = placeAhead || lvl.walls[ab * 4 + ((vd + 2) & 3)] == pt;
			}
			if (getenv("LOLVR_CLIC") && placeAhead)
				printf("  CLIC case %d dir %d : image de lieu en grand, non comparée\n", vb, vd);
			GameState gsClic;
			host.gameState(gsClic);
			if (getenv("LOLVR_CLIC") && !placeAhead && (lvl.sceneBusy || lvl.scenePicture || gsClic.menuOpen))
				printf("  CLIC case %d dir %d : scène en cours, non comparée\n", vb, vd);
			else if (getenv("LOLVR_CLIC") && !placeAhead && vb == lvl.block && vd == lvl.direction && f.width == 320 && f.height == 200) {
				// Les clics tombent-ils sur ce qu'on voit ? Des rayons à travers l'image 3D, comme le doigt :
				// le mur devant visé, le point du jeu où l'appli enverrait le clic ; sa couleur dans l'image
				// du jeu comparée à celle de l'image 3D (à un facteur d'éclairage près). Témoin : le même
				// calcul avec le point du jeu décalé de 8 pixels.
				std::vector<uint8_t> img((size_t)W * H * 4);
				glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, img.data());
				Vec3 c0{model.m[0], model.m[1], model.m[2]}, c1{model.m[4], model.m[5], model.m[6]}, c2{model.m[8], model.m[9], model.m[10]};
				Vec3 tr{model.m[12], model.m[13], model.m[14]};
				auto toLevel = [&](Vec3 p) { Vec3 r = p - tr; return Vec3{dot(c0, r), dot(c1, r), dot(c2, r)}; };
				auto dirLevel = [&](Vec3 v) { return Vec3{dot(c0, v), dot(c1, v), dot(c2, v)}; };
				double err[2] = {0, 0}, sab[2] = {0, 0}, sbb[2] = {0, 0}, saa = 0;
				std::vector<float> A, B[2];
				int n = 0;
				for (int sy = 0; sy < 40; sy++)
					for (int sx = 0; sx < 40; sx++) {
						const int x = W / 8 + sx * (W * 3 / 4) / 40, y = H / 8 + sy * (H * 3 / 4) / 40;
						Vec3 dcam{(2.0f * (x + 0.5f) / W - 1.0f) * th, (2.0f * (y + 0.5f) / H - 1.0f) * tv, -1.0f};
						Vec3 dir = rotate(camRot, normalize(dcam));
						DungeonPick pk;
						if (!pickDungeon(lvl.walls, vb, vd, tex, toLevel(eye), dirLevel(dir), pk) || pk.face != (vd & 3))
							continue;
						const uint8_t *a = &img[((size_t)y * W + x) * 4];
						for (int k = 0; k < 2; k++) {
							const int gx = (int)pk.px + (k ? 8 : 0), gy = (int)pk.py;
							if (gx < 112 || gx > 287 || gy < 0 || gy > 119)
								goto next;
						}
						for (int k = 0; k < 2; k++) {
							const uint8_t *b = &f.rgba[((size_t)(int)pk.py * 320 + (int)pk.px + (k ? 8 : 0)) * 4];
							for (int c = 0; c < 3; c++)
								B[k].push_back(b[c]);
						}
						for (int c = 0; c < 3; c++)
							A.push_back(a[c]);
						n++;
					next:;
					}
				if (n >= 30) {
					for (size_t i = 0; i < A.size(); i++) {
						saa += A[i] * A[i];
						for (int k = 0; k < 2; k++) { sab[k] += A[i] * B[k][i]; sbb[k] += B[k][i] * B[k][i]; }
					}
					for (int k = 0; k < 2; k++) {
						const double sc = sbb[k] > 0 ? sab[k] / sbb[k] : 1.0; // le jeu ramené à l'éclairage de la 3D
						double e = 0, m = 0;
						for (size_t i = 0; i < A.size(); i++) { e += fabs(A[i] - sc * B[k][i]); m += A[i]; }
						err[k] = m > 0 ? e / m : 0;
					}
					printf("  CLIC case %d dir %d : %d rayons sur le mur devant, écart %.0f %% (décalé de 8 px : %.0f %%)%s\n", vb, vd, n,
					       err[0] * 100, err[1] * 100, err[0] > err[1] * 0.8 ? " MAUVAIS" : "");
				}
			}
		}
	}
	host.stop();
	if (wav) {
		// L'en-tête du .wav (stéréo 16 bits), maintenant que la longueur est connue.
		const uint32_t rate = (uint32_t)host.sampleRate(), data = (uint32_t)(wavFrames * 4), riff = data + 36;
		const uint32_t fmtLen = 16, byteRate = rate * 4;
		const uint16_t pcm = 1, ch = 2, align = 4, bits = 16;
		fseek(wav, 0, SEEK_SET);
		fwrite("RIFF", 1, 4, wav); fwrite(&riff, 4, 1, wav); fwrite("WAVEfmt ", 1, 8, wav);
		fwrite(&fmtLen, 4, 1, wav); fwrite(&pcm, 2, 1, wav); fwrite(&ch, 2, 1, wav); fwrite(&rate, 4, 1, wav);
		fwrite(&byteRate, 4, 1, wav); fwrite(&align, 2, 1, wav); fwrite(&bits, 2, 1, wav);
		fwrite("data", 1, 4, wav); fwrite(&data, 4, 1, wav);
		fclose(wav);
		printf("  son 3D : %zu trames écrites\n", wavFrames);
	}
	printf("%s\n", failures ? "ÉCHEC" : "fin du scénario");
	return failures ? 1 : 0;
}
