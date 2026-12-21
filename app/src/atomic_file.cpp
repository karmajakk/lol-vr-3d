// lol-vr-3d — atomic_file.cpp (voir atomic_file.h)
#include "atomic_file.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

#include <condition_variable>
#include <mutex>
#include <thread>

namespace lolvr {

bool atomicWrite(const std::string &path, const std::string &text) {
	const std::string tmp = path + ".nouveau";
	const int fd = open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
	if (fd < 0)
		return false;
	size_t done = 0;
	bool ok = true;
	while (ok && done < text.size()) {
		const ssize_t w = write(fd, text.data() + done, text.size() - done);
		if (w < 0 && errno == EINTR)
			continue;
		if (w <= 0)
			ok = false;
		else
			done += (size_t)w;
	}
	ok = ok && fsync(fd) == 0;
	ok = close(fd) == 0 && ok;
	ok = ok && rename(tmp.c_str(), path.c_str()) == 0;
	if (!ok)
		unlink(tmp.c_str());
	return ok;
}

namespace {

struct Writer {
	std::mutex mutex;
	std::condition_variable changed;
	std::string path, text;
	bool waiting = false, writing = false, started = false;
	void run() {
		std::unique_lock<std::mutex> lock(mutex);
		for (;;) {
			changed.wait(lock, [this] { return waiting; });
			const std::string p = path, t = text;
			waiting = false;
			writing = true;
			lock.unlock();
			atomicWrite(p, t);
			lock.lock();
			writing = false;
			changed.notify_all();
		}
	}
};

// (jamais détruit : son fil vit jusqu'à la fin de l'application)
Writer &writer() {
	static Writer *w = new Writer;
	return *w;
}

} // namespace

void atomicWriteLater(const std::string &path, const std::string &text) {
	Writer &w = writer();
	std::lock_guard<std::mutex> lock(w.mutex);
	w.path = path;
	w.text = text;
	w.waiting = true;
	if (!w.started) {
		w.started = true;
		std::thread([&w] { w.run(); }).detach();
	}
	w.changed.notify_all();
}

void atomicWriteFlush() {
	Writer &w = writer();
	std::unique_lock<std::mutex> lock(w.mutex);
	w.changed.wait(lock, [&w] { return !w.waiting && !w.writing; });
}

} // namespace lolvr
