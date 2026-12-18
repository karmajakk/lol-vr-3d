// lol-vr-3d — le journal des plantages (1.1). Un plantage du jeu ou de l'application écrit, avant que
// le système ferme l'application, ce qui se passait (le contexte du moment) et la pile des appels
// (bibliothèque et position dans chacune) dans plantage.txt, au dossier des rapports. Le rapport de bug
// suivant l'emporte ; les positions se retrouvent ensuite dans les bibliothèques non réduites gardées
// par la compilation (les « symboles » de chaque version).
#include "crashlog.h"

#include <cstdint>
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>
#include <unwind.h>

namespace lolvr {

namespace {

char gPath[512];
char gContext[512];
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
	unsigned long u = neg ? (unsigned long)(-v) : (unsigned long)v;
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

void handler(int sig, siginfo_t *info, void *) {
	const int fd = open(gPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (fd >= 0) {
		put(fd, "Plantage : signal ");
		putInt(fd, sig);
		put(fd, sig == SIGSEGV ? " (SIGSEGV)" : sig == SIGBUS ? " (SIGBUS)" : sig == SIGFPE ? " (SIGFPE)" : sig == SIGILL ? " (SIGILL)" : sig == SIGABRT ? " (SIGABRT)" : "");
		put(fd, ", adresse ");
		putHex(fd, info ? (uintptr_t)info->si_addr : 0);
		put(fd, ", fil ");
		putInt(fd, (long)gettid());
		put(fd, "\nContexte : ");
		put(fd, gContext);
		put(fd, "\nPile :\n");
		Walk w;
		w.n = 0;
		_Unwind_Backtrace(step, &w);
		for (int i = 0; i < w.n; i++) {
			Dl_info d;
			memset(&d, 0, sizeof d);
			put(fd, "  #");
			putInt(fd, i);
			put(fd, " ");
			if (dladdr((void *)w.pc[i], &d) && d.dli_fname) {
				const char *base = strrchr(d.dli_fname, '/');
				put(fd, base ? base + 1 : d.dli_fname);
				put(fd, " +");
				putHex(fd, w.pc[i] - (uintptr_t)d.dli_fbase);
				if (d.dli_sname) {
					put(fd, " (");
					put(fd, d.dli_sname);
					put(fd, ")");
				}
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

void crashLogInstall(const std::string &path) {
	strncpy(gPath, path.c_str(), sizeof gPath - 1);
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
	strncpy(gContext, text, sizeof gContext - 1);
	gContext[sizeof gContext - 1] = 0;
}

} // namespace lolvr
