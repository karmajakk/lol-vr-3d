// lol-vr-3d — le journal des plantages (voir crashlog.cpp).
#pragma once

#include <string>

namespace lolvr {

// Écrit, à un plantage, le contexte et la pile des appels dans le fichier path.
void crashLogInstall(const std::string &path);
// (1.5.5) Refait la liste des bibliothèques chargées (le gestionnaire n'appelle plus dladdr) : après
// chaque dlopen.
void crashLogRefreshModules();
// Ce qui se passe en ce moment (niveau, case, scène…), noté à chaque image pour le journal.
void crashLogContext(const char *text);

} // namespace lolvr
