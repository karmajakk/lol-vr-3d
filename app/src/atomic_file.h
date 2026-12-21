// lol-vr-3d — atomic_file.h
// (1.8.1) Écrire un fichier d'un coup : dans un fichier à côté, jusqu'au disque, puis renommé à la place de
// l'ancien. Une coupure (batterie, plantage) laisse l'ancien ou le nouveau, jamais un fichier vide ou coupé.
// Rien ici ne dépend d'Android : app/test/file_test.cpp l'essaie sur PC.
#pragma once
#include <string>

namespace lolvr {

// Tout de suite, dans ce fil (attend le disque). Faux si ça échoue : l'ancien fichier est intact.
bool atomicWrite(const std::string &path, const std::string &text);

// Dans un fil à part (le disque peut prendre des dizaines de millisecondes : une image saccadée) ; plusieurs
// demandes de suite : seule la dernière compte. Un seul fichier à la fois.
void atomicWriteLater(const std::string &path, const std::string &text);

// Attend que la dernière demande soit sur le disque (à la fermeture de l'application).
void atomicWriteFlush();

} // namespace lolvr
