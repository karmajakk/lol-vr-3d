// lol-vr-3d — le journal des plantages (1.1). Un plantage du jeu ou de l'application écrit, avant que
// le système ferme l'application, ce qui se passait (le contexte du moment) et la pile des appels
// (bibliothèque et position dans chacune) dans plantage.txt, au dossier des rapports. Le rapport de bug
// suivant l'emporte ; les positions se retrouvent ensuite dans les bibliothèques non réduites gardées
// par la compilation (les « symboles » de chaque version).
// (1.5.5, audit Gemini) Le gestionnaire ne fait plus que des appels sûrs dans un signal : plus de dladdr
// (il prend des verrous du chargeur, et peut bloquer si le plantage arrive pendant un dlopen) ; la liste
// des bibliothèques (début et fin de chacune) est préparée à l'avance, et refaite après un dlopen. Le
// contexte est écrit dans l'un de deux tampons, puis désigné d'un coup : le gestionnaire ne lit jamais
// une ligne à moitié écrite. Le fichier n'est lisible que par l'application (0600).
#include "crashlog.h"

#include <atomic>
#include <cstdint>
#include <link.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>
#include <unwind.h>

namespace lolvr {

namespace {

char gPath[512];
// Le contexte : deux tampons, gContextCur désigne le complet (un seul fil écrit, celui de l'image).
char gContext[2][512];
std::atomic<int> gContextCur{0};

// Les bibliothèques chargées : nom court, adresse de chargement et étendue de leurs segments. Deux
// tables aussi, gModCur désigne la complète.
struct Module {
	char name[64];
	uintptr_t base, lo, hi;
};
const int kMaxModules = 64;
struct Modules {
	Module m[kMaxModules];
	int n;
};
Modules gMods[2];
std::atomic<int> gModCur{0};
struct sigaction gOld[32];
const int kSignals[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT};

void put(int fd, const char *s) {
	if (s)
		(void)!write(fd, s, strlen(s));
}

void putHex(int fd, uintptr_t v) {
	char b[2 + 16 + 1];
	b[0] = '0';
	b[1] = 'x';
	for (int i = 0; i < 16; i++)
		b[2 + i] = "0123456789abcdef"[(v >> ((15 - i) * 4)) & 15];
	b[18] = 0;
	put(fd, b);
}

void putInt(int fd, long v) {
	char b[24];
	int n = 0;
	bool neg = v < 0;
	// (1.5.5) en non signé avant la négation : -v déborde pour LONG_MIN
	unsigned long u = neg ? 0UL - (unsigned long)v : (unsigned long)v;
	do {
		b[n++] = (char)('0' + u % 10);
		u /= 10;
	} while (u && n < 22);
	if (neg)
		b[n++] = '-';
	char r[24];
	for (int i = 0; i < n; i++)
		r[i] = b[n - 1 - i];
	r[n] = 0;
	put(fd, r);
}

struct Walk {
	uintptr_t pc[48];
	int n;
};

_Unwind_Reason_Code step(struct _Unwind_Context *ctx, void *arg) {
	Walk *w = (Walk *)arg;
	const uintptr_t pc = _Unwind_GetIP(ctx);
	if (pc && w->n < 48)
		w->pc[w->n++] = pc;
	return w->n < 48 ? _URC_NO_REASON : _URC_END_OF_STACK;
}

int addModule(struct dl_phdr_info *info, size_t, void *arg) {
	Modules *t = (Modules *)arg;
	if (t->n >= kMaxModules)
		return 0;
	// (le programme lui-même n'a pas de nom : sur le casque c'est app_process, le code est dans les .so)
	const char *name = info->dlpi_name && info->dlpi_name[0] ? info->dlpi_name : "programme";
	uintptr_t lo = UINTPTR_MAX, hi = 0;
	for (int i = 0; i < info->dlpi_phnum; i++) {
		const ElfW(Phdr) &ph = info->dlpi_phdr[i];
		if (ph.p_type != PT_LOAD)
			continue;
		const uintptr_t a = info->dlpi_addr + ph.p_vaddr;
		if (a < lo)
			lo = a;
		if (a + ph.p_memsz > hi)
			hi = a + ph.p_memsz;
	}
	if (hi <= lo)
		return 0;
	Module &m = t->m[t->n++];
	const char *base = strrchr(name, '/');
	strncpy(m.name, base ? base + 1 : name, sizeof m.name - 1);
	m.name[sizeof m.name - 1] = 0;
	m.base = info->dlpi_addr;
	m.lo = lo;
	m.hi = hi;
	return 0;
}

const Module *findModule(const Modules &t, uintptr_t pc) {
	for (int i = 0; i < t.n; i++)
		if (pc >= t.m[i].lo && pc < t.m[i].hi)
			return &t.m[i];
	return nullptr;
}

void handler(int sig, siginfo_t *info, void *) {
	const int fd = open(gPath, O_WRONLY | O_CREAT | O_TRUNC, 0600);
	if (fd >= 0) {
		put(fd, "Plantage : signal ");
		putInt(fd, sig);
		put(fd, sig == SIGSEGV ? " (SIGSEGV)" : sig == SIGBUS ? " (SIGBUS)" : sig == SIGFPE ? " (SIGFPE)" : sig == SIGILL ? " (SIGILL)" : sig == SIGABRT ? " (SIGABRT)" : "");
		put(fd, ", adresse ");
		putHex(fd, info ? (uintptr_t)info->si_addr : 0);
		put(fd, ", fil ");
		putInt(fd, (long)gettid());
		put(fd, "\nContexte : ");
		put(fd, gContext[gContextCur.load(std::memory_order_acquire) & 1]);
		put(fd, "\nPile :\n");
		Walk w;
		w.n = 0;
		_Unwind_Backtrace(step, &w);
		const Modules &mods = gMods[gModCur.load(std::memory_order_acquire) & 1];
		for (int i = 0; i < w.n; i++) {
			put(fd, "  #");
			putInt(fd, i);
			put(fd, " ");
			if (const Module *m = findModule(mods, w.pc[i])) {
				put(fd, m->name);
				put(fd, " +");
				putHex(fd, w.pc[i] - m->base);
			} else {
				putHex(fd, w.pc[i]);
			}
			put(fd, "\n");
		}
		close(fd);
	}
	// Puis le plantage suit son cours (le système en garde aussi sa trace).
	if (sig > 0 && sig < 32)
		sigaction(sig, &gOld[sig], nullptr);
	raise(sig);
}

} // namespace

void crashLogRefreshModules() {
	const int next = (gModCur.load(std::memory_order_relaxed) + 1) & 1;
	gMods[next].n = 0;
	dl_iterate_phdr(addModule, &gMods[next]);
	gModCur.store(next, std::memory_order_release);
}

void crashLogInstall(const std::string &path) {
	strncpy(gPath, path.c_str(), sizeof gPath - 1);
	crashLogRefreshModules();
	struct sigaction sa;
	memset(&sa, 0, sizeof sa);
	sa.sa_sigaction = handler;
	sa.sa_flags = SA_SIGINFO | SA_RESETHAND;
	sigemptyset(&sa.sa_mask);
	for (int s : kSignals)
		sigaction(s, &sa, &gOld[s]);
}

void crashLogContext(const char *text) {
	if (!text)
		return;
	const int next = (gContextCur.load(std::memory_order_relaxed) + 1) & 1;
	strncpy(gContext[next], text, sizeof gContext[next] - 1);
	gContext[next][sizeof gContext[next] - 1] = 0;
	gContextCur.store(next, std::memory_order_release);
}

} // namespace lolvr
