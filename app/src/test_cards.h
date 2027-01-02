// lol-vr-3d — test_cards.h
// La fiche « Mon test » de l'application d'essai : les billets à essayer pendant la séance, un seul à la fois. La séance
// est un fichier texte préparé d'avance (rapports/seance.txt) ; les réponses s'ajoutent à rapports/reponses.txt, une par ligne.
// Rien ici ne dépend d'Android : app/test/file_test.cpp l'essaie sur PC.
#pragma once

#include <string>
#include <vector>

namespace lolvr {

enum TestAnswer { kTestNone = 0, kTestWorks, kTestAlmost, kTestFails };

inline const char *testAnswerText(int a) { return a == kTestWorks ? "Marche" : a == kTestAlmost ? "Presque" : a == kTestFails ? "Ne marche pas" : ""; }

struct TestCard {
	std::string id, place, save, todo, see; // le billet, où, la partie à charger, quoi faire, ce qu'on devrait voir
	int answer = kTestNone;
};

struct TestSession {
	std::string name;
	std::vector<TestCard> cards;
	int at = 0; // la fiche montrée

	// « clé: valeur » par ligne ; « billet » commence une fiche ; une ligne vide ou « # » ne compte pas.
	void load(const std::string &text) {
		*this = TestSession();
		eachLine(text, [&](const std::string &line) {
			const size_t colon = line.find(':');
			if (line.empty() || line[0] == '#' || colon == std::string::npos)
				return;
			const std::string key = trim(line.substr(0, colon)), value = trim(line.substr(colon + 1));
			if (key == "seance")
				name = clean(value);
			else if (key == "billet" && !value.empty() && cards.size() < 200)
				cards.push_back({clean(value), "", "", "", "", kTestNone});
			else if (!cards.empty()) {
				TestCard &c = cards.back();
				(key == "lieu" ? c.place : key == "partie" ? c.save : key == "quoi" ? c.todo : key == "voir" ? c.see : ignored_) = value.substr(0, 600);
			}
		});
	}
	// Les réponses déjà données à cette séance-ci (la dernière de chaque billet compte), puis la première fiche sans réponse.
	void replay(const std::string &log) {
		eachLine(log, [&](const std::string &line) {
			const size_t a = line.find('\t'), b = a == std::string::npos ? a : line.find('\t', a + 1), c = b == std::string::npos ? b : line.find('\t', b + 1);
			if (c == std::string::npos || line.substr(0, a) != name)
				return;
			const std::string id = line.substr(a + 1, b - a - 1), word = line.substr(b + 1, c - b - 1);
			for (TestCard &card : cards)
				if (card.id == id)
					for (int k = kTestWorks; k <= kTestFails; k++)
						if (word == testAnswerText(k))
							card.answer = k;
		});
		at = 0;
		if (!cards.empty() && cards[0].answer != kTestNone)
			next();
	}
	// La ligne à ajouter au fichier des réponses ; rest : la date, la version, l'endroit.
	std::string line(int answer, const std::string &rest) const { return name + "\t" + cards[at].id + "\t" + testAnswerText(answer) + "\t" + rest + "\n"; }
	void answer(int a) {
		cards[at].answer = a;
		next();
	}
	// La prochaine fiche sans réponse, après celle-ci puis depuis le début ; toutes répondues : on reste.
	void next() {
		const int n = (int)cards.size();
		for (int k = 1; k < n; k++)
			if (cards[(at + k) % n].answer == kTestNone) {
				at = (at + k) % n;
				return;
			}
	}
	void browse(int by) {
		const int n = (int)cards.size();
		if (n > 0)
			at = ((at + by) % n + n) % n;
	}
	int left() const {
		int n = 0;
		for (const TestCard &c : cards)
			n += c.answer == kTestNone;
		return n;
	}

private:
	std::string ignored_;
	static std::string clean(std::string s) {
		for (char &c : s)
			if (c == '\t')
				c = ' ';
		return s.substr(0, 60);
	}
	static std::string trim(const std::string &s) {
		const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
		return a == std::string::npos ? "" : s.substr(a, b - a + 1);
	}
	template <class F> static void eachLine(const std::string &text, F f) {
		for (size_t i = 0; i < text.size();) {
			size_t e = text.find('\n', i);
			if (e == std::string::npos)
				e = text.size();
			f(text.substr(i, e - i));
			i = e + 1;
		}
	}
};

} // namespace lolvr
