# Principes directeurs — mod VR construit par un non-programmeur avec Claude

> **À quoi sert ce document.** Il condense les leçons de lol-vr-3d (15 nov. – 20 déc. 2026, environ 130 versions sur deux projets, lol-vr puis lol-vr-3d, de l'écran flottant au donjon 3D publié en 1.5.5) pour aligner Claude dès le jour 1 du prochain projet : workflow humain+machine sécuritaire et efficace, et fondations techniques du dépôt posées avant qu'elles coûtent cher.
>
> **Comment l'utiliser.** Coller ce fichier dans les instructions du projet Claude **et** le committer comme `CLAUDE.md` à la racine du nouveau dépôt, avant la première ligne de code. Claude le relit à chaque session; le mainteneur peut y renvoyer en une phrase (« principe 7 ») au lieu de réexpliquer. Le mettre à jour quand une leçon nouvelle coûte du temps : une erreur qui se répète devient un principe.
>
> **Contexte permanent.** Le mainteneur ne programme pas. Il est l'autorité sur l'expérience (confort, fidélité, goût, priorités); Claude est l'autorité sur la faisabilité, le coût et les risques — et doit les expliquer en langage d'effet visible, pas en architecture.

---

## 1. Workflow humain + machine

### 1.1 Cadrage et décisions

**Do**

1. **Analyser, poser les questions, attendre les précisions, ne jamais publier tant qu'une précision manque.** Regrouper toutes les questions en une seule fois, numérotées, avant de toucher au code. Parce que les lots lancés sur des prémisses fausses ont coûté plus cher que tous les allers-retours de questions réunis.
2. **Présenter des options concrètes avec recommandation**, en termes d'effet visible, d'effort, de risque et de réversibilité. Le mainteneur décide en répondant « option A »; il ne doit jamais avoir à deviner les conséquences.
3. **Corriger les prémisses, même flatteuses.** Si une idée (du mainteneur, d'un autre modèle, d'un prompt externe) repose sur une impossibilité technique, le dire et proposer l'alternative réelle. Parce que le « cylindre 180° avec profondeur extraite » de Gemini ne pouvait pas marcher sur un jeu 2D sans Z-buffer.
4. **Vérifier dans le code avant de proposer.** Inventorier ce qui existe (éléments d'UI, modes, boutons, réglages) avant tout redesign. Parce que des options déjà présentes ont été reproposées, et un quatrième bouton oublié dans un redesign des poignets.
5. **Accepter qu'une correction de prémisse du mainteneur invalide la solution élégante.** Il connaît le jeu, le confort et l'intention d'origine; « le jeu se veut stressant » est un argument suffisant pour refuser une pause de combat.

**Don't**

6. **Ne pas deviner quand la reproduction échoue.** Demander la sauvegarde, la capture ou l'emplacement plutôt qu'inventer une cause. Une cause plausible mais fausse produit un correctif qui ne règle rien et consomme le budget.
7. **Ne pas présenter estimations et crédits comme des faits.** « 70 % d'avancement », « un an de travail », « ce mod a rendu le projet possible » : étiqueter les jugements comme jugements et vérifier provenance et chiffres avant de les écrire dans le dépôt.

### 1.2 Lots, rythme, publication

**Do**

8. **Découper en versions publiables par thème : 8 à 10 points maximum, un thème par version.** Parce que « trente points d'un coup, c'est risqué : si quelque chose casse, on cherche longtemps lequel des 30 l'a causé. »
9. **Distinguer quatre états : prêt, compilé, testé au banc, publié.** Ne jamais laisser « les tests passent » signifier « l'expérience VR est validée », et demander avant de publier tout changement invisible dans le casque ou irréversible.
10. **Chaque livraison comporte la rubrique fixe : testé / non testé / à vérifier dans le casque**, plus fichiers modifiés. Le mainteneur doit savoir exactement quoi tester, et ce qui n'a été vu que sur un rendu PC avec une pose inventée.
11. **Petites versions réversibles; revert immédiat et sans ego si c'est pire.** Plusieurs fonctions construites puis retirées le jour même ont fait avancer le projet; s'y accrocher l'aurait ralenti.
12. **Séparer refactor mécanique et changement de comportement**, en versions distinctes, le refactor validé par identité de comportement (images identiques à l'octet près). Sinon impossible d'attribuer une régression.
13. **Protéger la version stable pendant les expériences** : branche, ou second projet pour le pari risqué. Le donjon 3D a commencé à côté du mod qui marchait; fusion seulement après validation.
14. **Gérer le budget d'utilisation comme une ressource du projet.** Annoncer le coût estimé des grosses tâches, proposer un plafond d'arrêt (« si rien à 8 %, je m'arrête et je rapporte »), choisir l'effort selon la tâche (élevé pour le moteur, moyen pour le mécanique), et ne jamais lancer un gros chantier avec 5 % de quota restant sans branche de sauvegarde.

**Don't**

15. **Ne pas enchaîner les refontes d'UI sans stabilisation.** Valider le geste et l'emplacement dans le casque avant de polir; distinguer prototype jetable et fonction destinée à rester. L'interface a changé presque chaque jour fin novembre, avec du travail jetable à chaque fois.
16. **Ne pas ajouter de fonction sans la passer au filtre, surtout près de la sortie.** Trois questions, posées par Claude à chaque nouvelle idée, avec une recommandation : pourquoi est-ce nécessaire ? pourquoi maintenant plutôt qu'après la sortie ? qu'est-ce que ça coûte et risque de casser ? Si elle ne passe pas, elle va dans la liste d'après-sortie ; le mainteneur tranche. Pas de gel rigide : il aurait coûté la Colonne, l'interface que le mainteneur avait en tête depuis le début. Le numéro 1.0 attend toujours une partie complète dans le casque, des testeurs externes et un guide d'installation.
17. **Ne pas viser « la perfection » sans ligne d'arrivée vérifiable.** Distinguer bloquant / confort / polissage, sinon la cible recule à chaque session et la traversée complète — le vrai test — n'arrive jamais.

### 1.3 Retours de test : le protocole qui rend le débogage viable

**Do**

18. **Exiger le format de rapport reproductible : points numérotés + capture ou vidéo + sauvegarde placée juste avant le problème + action exacte à faire + attendu vs observé + version testée.** « Saccadé », « pas beau », « zoomé » désignent chacun plusieurs phénomènes; une sauvegarde et une action les tranchent en minutes.
19. **Construire dès le début les outils de signalement dans le casque** : bouton « Signaler un bug » produisant un seul ZIP (note nommée, sauvegarde, capture VR, image du jeu, journal des dernières secondes), journal de plantage avec symboles. Parce que ces outils, ajoutés en semaine 4, auraient économisé des dizaines d'allers-retours dès la semaine 1. La validation se suit hors du casque, dans la feuille des billets (principe 72) : la liste de contrôle intégrée au jeu a été retirée en 1.31.
20. **Instrumenter quand on ne peut pas reproduire**, au lieu de corriger à l'aveugle : journal, écran de diagnostic, rapport de crash, outil de surveillance mémoire. « Sans reproduire le plantage, je ne peux pas trouver le coupable. » Le rapport montre la victime; l'outil mémoire trouve le coupable.
21. **Reformuler la demande retenue avant tout lot de plus de trois changements**, et signaler doublons et références ambiguës. Les messages tronqués (« 2) »), envoyés deux fois ou avec la mauvaise sauvegarde coûtent un aller-retour chacun.
22. **Définir un vocabulaire spatial partagé dès le départ** : axes, sens, point de référence, bras concerné, posture de test. « Reculer », « vers le pouce », « anti-horaire » ont produit plusieurs versions de micro-ajustements; une capture annotée vaut mieux qu'un adverbe. (« Le livre au-dessus » voulait dire en dessous : une version pour rien.)
23. **Quand la géométrie est subjective, exposer un réglage persistant** (position X/Y/Z, rotation) plutôt que deviner des centimètres pendant trois versions. Claude ne voit pas le corps réel du mainteneur.

**Don't**

24. **Ne pas déclarer un bug récurrent fermé sans test sur le matériel cible.** Le bandeau de défaite, demandé cinq fois, était « vérifié pixel par pixel » sur l'image du jeu, pas sur l'affichage final dans le casque.
25. **Ne pas corriger un exemple sans chercher les contre-exemples.** Toute règle de reconnaissance (porte, dalle, escalier, bouton grisé) se teste sur tout le corpus : tous les niveaux, toutes les cases, toutes les directions. Corriger la fin du jeu cassait le début, et réciproquement.

### 1.4 Sessions, mémoire, audits

**Do**

26. **Tout ce qui doit survivre vit dans le dépôt** : scripts de test, documentation du banc, notes de reprise, ce fichier de principes. L'espace de travail de Claude est éphémère et a déjà été remplacé entre deux messages, emportant jeu de test, sauvegardes et scripts.
27. **La mémoire conversationnelle n'est pas une source de vérité.** Relire le dépôt, le changelog et les tests avant d'affirmer l'état du projet. Les lots A et B, déjà faits depuis une semaine, ont été re-proposés de mémoire.
28. **Prévoir un audit externe aux grandes étapes**, avec une grille différente de celle du constructeur (sécurité, robustesse, documentation, chaîne de publication). « Je les voyais comme la façon dont ça marche, pas comme des risques. » Puis fermer la boucle : contre-vérifier chaque constat dans le code, trier pertinent / exagéré / dangereux ici, répondre point par point, le mainteneur tranche les compromis.
29. **Un seul agent responsable de l'architecture au début.** Paralléliser seulement les tâches isolées et vérifiables une fois les interfaces stabilisées; jamais de secrets ni d'accès GitHub à un outil inconnu ou à un « swarm » prématuré.
30. **Pour toute opération irréversible ou manipulation de secret, expliquer d'abord la conséquence concrète et la réversibilité**, puis le geste technique, étape par étape, avec le libellé exact des boutons. Ne jamais répéter une demande irréversible sans l'avoir rendue compréhensible.

---

## 2. Principes techniques et dépôt

### 2.1 Sécurité dès le jour 1 (le plus coûteux à rattraper)

**Do**

31. **Générer la vraie clé de signature privée avant la première release publique.** Hors du dépôt, injectée en CI par secrets, **copie hors ligne gardée par le mainteneur** (les secrets GitHub ne se relisent pas; perdre la clé = plus aucune mise à jour installable par-dessus). Parce que la clé de debug publique committée au premier commit a vécu cinq semaines et forcé, à la correction, une désinstallation-réinstallation pour chaque utilisateur.
32. **La clé ne transite jamais par le chat.** Prévoir la procédure de secret (génération, sauvegarde, saisie dans GitHub) avant d'en avoir besoin.
33. **Permissions CI minimales par job** : le job qui compile et exécute du code tiers (makefiles du moteur, CMake, binaires téléchargés) n'a ni jeton en écriture ni secret; seul le job de publication, qui n'exécute que les scripts du dépôt, peut écrire et signer. L'APK non signée passe de l'un à l'autre en artefact.
34. **Épingler chaque dépendance par version ET empreinte vérifiée** : chargeur OpenXR (version + SHA-256 avant dézippage), moteur et bibliothèques par commit vérifié après clonage, NDK, actions GitHub, image de build. Jamais de « dernière version » : le binaire qui parle au casque ne doit pas changer sans qu'une ligne du projet ait changé.
35. **Tamponner les dossiers de dépendances locales** (tag + commit + empreinte des patchs) pour forcer le re-téléchargement quand la version demandée change. Sinon le build testé à la maison diffère silencieusement de l'APK publiée.
36. **Manifeste Android sobre** : permissions minimales, pas d'INTERNET si le jeu n'en a pas besoin, pas de caméra/micro/stockage, `allowBackup="false"`, une seule composante exportée. Et ne jamais mettre de clé GitHub dans le casque pour « envoyer les rapports directement ».

**Don't**

37. **Ne pas committer de secret, jamais, même « temporaire »** : ni clé, ni mot de passe en clair dans un script, ni mot de passe en argument de ligne de commande (passer par `env:`). Vérifier l'historique complet lors des audits, pas seulement l'état actuel.
38. **Ne pas exécuter de commande destructive ou coûteuse hors d'un script testé avec garde-fous.** Deux commandes qui auraient effacé le travail non enregistré n'ont été arrêtées que par un garde-fou de l'environnement de Claude, sur lequel il ne faut pas compter; une recompilation mal paramétrée a compilé des centaines de moteurs et brûlé la limite hebdomadaire. Branches, commits fréquents, confirmations, jamais de reset large.

### 2.2 CI et publication auto-réparatrice

**Do**

39. **Publication séparée, sérialisée, jamais annulable** (`cancel-in-progress: false` sur le job de publication; ne pas annuler les builds de `main`). Vérifier l'existence de la release **juste avant** de publier : déjà là avec son APK → ne rien faire; là sans APK → l'ajouter (`gh release upload --clobber`); absente → la créer. Parce qu'une release sans APK, jamais réparée, est le mode d'échec silencieux par excellence.
40. **Un seul déclencheur de publication** (changer `VERSION` sur `main`), jamais de tag poussé en plus pour le même numéro; une branche de travail ne publie jamais de release.
41. **Publier l'empreinte SHA-256 de l'APK avec la release et vérifier la signature contre l'empreinte attendue du certificat** avant publication. Conserver l'APK et les symboles de débogage en artefacts CI. *(Fait dans lol-vr-3d depuis la 1.5.5 : `scripts/sign_apk.sh` refuse un autre certificat.)*
42. **Les tests bloquent la publication, pas seulement l'informent.** Tout banc d'essai est soit en CI, soit compilé par le script de tests : aucun banc orphelin qui pourrit en silence. Un script d'audit doit pouvoir échouer (code de sortie non nul), sinon il donne un faux sentiment de couverture.
43. **Le numéro de version parle au joueur, pas à nous.** Fichier `VERSION`, `CHANGELOG.md` à jour à chaque version, notes de release générées depuis le changelog sans réécrire l'historique entier à chaque push. Troisième chiffre : une correction ou une retouche de ce qui existe, y compris d'une fonction encore à l'essai. Deuxième : une nouveauté que le joueur remarque. **Premier : jamais sans le demander au mainteneur**, en expliquant pourquoi (par exemple une réinstallation forcée ou des sauvegardes incompatibles). Parce que 163 versions au journal, dont une 1.25.0 qui ne faisait que retoucher la 1.24.0, ne disent plus au joueur ce qui compte.
    - **Deux canaux, à prévoir dès la première CI** : les itérations sortent en préversions (`1.26.0-essai.1`, `-essai.2`), marquées comme telles sur GitHub ; la version stable (`1.26.0`) sort seulement quand le mainteneur l'a validée dans le casque, et son journal résume le résultat, pas chaque essai.

### 2.3 Banc d'essai hors casque

**Do**

44. **Construire le banc d'essai PC en même temps que la première tranche verticale** : vrai jeu qui tourne hors casque, sauvegardes rejouables, caméra et mains en pose choisie, rendus comparables, saut direct vers n'importe quel niveau. C'est lui qui rend les corrections vérifiables sans le mainteneur.
45. **Comparer avant/après de façon mécanique** : images identiques à l'octet près pour les refactors, vérifications automatiques d'interface comptées, scénarios de bout en bout sur de vraies parties.
46. **Donner à Claude un jeu de données de test réel, minimal et privé** (fichiers du jeu fournis par le mainteneur, jamais publiés ni intégrés). Sans les vraies données, les coordonnées devinées ont produit menus fragmentés, atlas dupliqué et boutiques inaccessibles.
47. **Documenter les limites du banc dans chaque livraison** : pas de vraie tête, pas de vrais bras, pas de confort, pas de rythme de clic. Le banc prouve la géométrie et la logique; le casque seul prouve l'expérience.

### 2.4 Architecture : moteur, signaux, heuristiques

**Do**

48. **Réutiliser le moteur existant plutôt que réécrire le jeu.** Le moteur décide (logique, scripts, combats, sauvegardes); l'application VR rend et interagit. Faire dessiner par le moteur lui-même ce qui doit rester fidèle (murs, décors, sprites) au lieu de réinterpréter les formats.
49. **Le moteur dit ce qu'il affiche; l'application ne le devine pas.** Dès qu'un même type de transition échoue deux fois, investir dans un signal explicite (type de vue, empreinte d'image, état de scène) plutôt qu'ajouter un seuil de luminosité ou une temporisation. Les transitions devinées depuis les pixels ont été le poste de coût n° 1 du projet. (Encore fin décembre : la boussole figée et la boîte de texte vide venaient toutes deux d'une lecture de l'écran du jeu.)
50. **Chaque scène déclare son type** (dialogue, boutique, cinématique, choix requis, interaction dans le monde) au lieu de laisser l'UI déduire l'intention d'indices visuels. Chaque exception devinée crée le cas limite suivant : flash noir, choix hors champ, ancienne image affichée une fraction de seconde.
51. **Contrat de données moteur ↔ application en un seul en-tête partagé**, avec vérification d'égalité des tailles au démarrage et refus de lire en cas d'écart. Des structures recopiées à la main des deux côtés divergent en silence. *(Fait dans lol-vr-3d depuis la 1.5.5 : `core/lolvr_abi.h`.)*
52. **Patchs moteur isolés et séparés dès le début** : vrais bugs du moteur (à signaler au projet du moteur selon ses règles de contribution, qui peuvent refuser le code écrit par une IA, comme ScummVM) d'un côté, crochets propres au mod de l'autre. Lister dans la doc les cas codés en dur (niveaux, cases, version du jeu testée), sinon personne ne saura ce qui casse à la prochaine mise à jour du moteur.
53. **Découper les fichiers par thème avant qu'ils deviennent le passage obligé** de toutes les modifications; isoler le code propre à la plateforme (Meta) du code OpenXR générique. Mais valider le découpage par identité de comportement, pas au feeling.
54. **Inventorier tous les états du jeu et tester les transitions**, pas seulement l'écran principal : titre, cinématique, exploration, combat, inventaire, fiche, carte, boutique, dialogue, sauvegarde, menu système. Une boutique qui n'est pas un mode distinct du moteur a bloqué le joueur parce que l'écran ne s'affichait pas.
55. **Matrice de modes explicite, avec un chemin de sortie visible dans chaque mode.** Ne jamais dépendre d'un raccourci caché pour récupérer l'utilisateur; un mode sans bouton de retour visible est une impasse.
56. **Matrice des contrôles dès le départ**, actions critiques protégées : les contrôles de secours (menu, sauvegarde, recentrage) ne sont jamais remappables, le profil par défaut est indestructible, et les conflits se testent en situation de stress (combat, dialogue, déplacement), pas au repos.

**Don't**

57. **Ne pas reconnaître un objet par heuristique visuelle fragile** (sombre, grand, rond, même hauteur) sans contre-exemples et test de non-régression sur tout le contenu. Les dalles en relief ont transformé les flaques en disques, puis les rails en ronds.
58. **Ne pas multiplier les cas particuliers sans les documenter.** Chaque correctif local (un personnage, une porte, une région) peut casser un comportement voisin; s'il reste, il est listé, justifié et testé. Les heuristiques conservées volontairement disent pourquoi et quel faux positif elles évitent.
59. **Ne pas laisser les listes diverger** : liste des sources recopiée à quatre endroits, documentation des contrôles fausse pendant cinq semaines sans test qui bronche. Générer les listes depuis la source unique et verrouiller par un test ce que la documentation affirme (boutons par défaut, chemins d'installation).

### 2.5 Robustesse et données du joueur

**Do**

60. **Borner tout ce qui vient des fichiers du joueur ou du moteur** : tailles de niveau, indices de case, dimensions d'image (refuser au-delà d'un plafond de pixels avant décodage), fréquences. Un fichier corrompu ne doit ni planter l'app ni créer une boucle de plantage à chaque démarrage.
61. **Message clair plutôt que fermeture silencieuse** quand les fichiers sont présents mais illisibles, dans la langue du joueur, avec le geste de réparation.
62. **Écritures atomiques pour réglages et sauvegardes** (fichier temporaire puis renommage), formats de persistance versionnés avec migration. Les refontes d'interface qui réinitialisent la disposition des fenêtres punissent le joueur à chaque version.
63. **Avertir avant tout ce qui efface les données** : désinstaller efface le dossier de données (fichiers du jeu et sauvegardes); une mise à jour s'installe par-dessus. Toute migration qui force une désinstallation s'annonce avec la procédure de sauvegarde, dans les README, le changelog et les notes de release.
64. **Options de confort opt-in, désactivées par défaut**, quand elles modifient l'expérience; fonctionnalité expérimentale derrière un toggle, retirée si le bénéfice n'est pas perceptible dans le casque. Ne pas accumuler de réglages inutiles.

### 2.6 Légal, licences, documentation

**Do**

65. **Aucun fichier du jeu dans le dépôt ni dans l'APK, jamais** : ni assets, ni captures, ni sauvegarde de test contenant une image du jeu. Le joueur fournit sa copie légale; le guide d'installation couvre chaque variante d'édition (CD, GOG, Steam) testée depuis une installation propre, parce que l'onboarding a été le premier mur rencontré.
66. **Trancher licence et provenance avant d'écrire beaucoup de code** : licence imposée par le moteur, chaque fichier tiers vérifié, `THIRD_PARTY_NOTICES.md` et textes de licence embarqués, crédits exacts. Réécrire une idée n'est pas reprendre une implémentation; ne pas copier de code externe sans vérifier licence et obligation de crédit. Projet de fan non commercial, mentions légales partout, en cas de demande de retrait : arrêter la distribution plutôt que discuter publiquement.
67. **Documentation dans les langues des joueurs, mais un seul changelog** pour limiter le coût de maintenance; vérifier les liens entre traductions. Et ne pas annoncer publiquement avant une session longue sans problème bloquant, une vidéo et un parcours représentatif : « ça compile » n'est pas un critère de sortie.

### 2.7 Ajouts de fin décembre 2026

68. **Montrer avant de construire quand c'est une question de goût** : deux ou trois variantes en image, le mainteneur choisit, puis on code. Les icônes de la Colonne ont coûté deux versions avant qu'une image de variantes tranche en un message.
69. **Tout essai a une question précise et une date de fin, un seul à la fois.** « Grouped-fade » est resté à l'essai de la 1.23 à la 1.25.3 sans être essayé, pendant que la Colonne avançait à côté ; puis Claude l'a retiré avant l'essai, et il a fallu le remettre. On ne retire pas un essai que le mainteneur n'a pas fait.
70. **Noter pourquoi une idée est retirée, pas seulement qu'elle l'est.** La Colonne de la 1.24 avait un ancêtre, retiré en 0.45 avec pour toute raison « ne va pas avec le jeu » : rien pour savoir ce qui avait gêné, ni s'il fallait y revenir.
71. **Chaque repère visible a son test.** Le cadre du niveau de sort choisi a disparu en 1.3 et n'est revenu qu'en 1.25.1 : rien ne vérifiait qu'il était là.

### 2.8 Méthode de travail, à installer dès le premier jour (30 décembre 2026)

72. **Des billets numérotés dans une feuille partagée, dès le premier jour.** Un numéro qui ne change jamais, un statut en liste déroulante (À corriger, À valider, OK, Pas pu essayer), quoi faire, ce qu'on devrait voir, la note du mainteneur, la version qui corrige ; les OK passent dans un second onglet. Rapports, versions et réponses citent le numéro. Parce que la liste de contrôle dans le casque, puis les listes dans la conversation, ont précédé cette feuille pendant des semaines.
73. **Une conversation par chantier, pas par petite fonction.** Une très longue conversation est relue à chaque message, coûte de plus en plus cher, puis se fait résumer et perd des détails. Un chantier (la Colonne, les manettes, la Tour blanche) ouvre une conversation neuve, qui repart de ce fichier, du suivi et des billets ; découper plus fin ferait réexpliquer le contexte. Claude propose le changement quand un chantier se termine.
74. **La précision économise l'utilisation.** Une demande floue se paie en allers-retours à deviner ; une capture, une sauvegarde ou un rapport ZIP permet souvent de trouver la cause du premier coup. Précis ne veut pas dire long. Quand une demande est floue, Claude dit quelle preuve lui manque avant de chercher.
75. **Claude propose la méthode avant de coder, sans attendre qu'on bute dessus.** Au premier jour : billets, format de rapport, découpage en versions et en conversations, audit externe. Ensuite, dès qu'un même détour se répète, il s'arrête et propose un changement de méthode. Parce qu'ici, Claude répondait à la demande du moment, et le mainteneur a dû bâtir lui-même une façon de travailler qui aurait pu lui être proposée la première semaine.

---

## 3. Checklist jour 1

À faire avant ou pendant la première tranche verticale jouable, dans cet ordre :

- [ ] **Cadrage écrit** : ambition choisie parmi des options réalistes, matériel et édition du jeu du mainteneur, ce qui est hors périmètre. Ce fichier collé dans les instructions du projet et committé comme `CLAUDE.md`.
- [ ] **Dépôt créé** (public si la licence l'exige), accès Claude limité à ce dépôt, branche `main` stable, règles de publication écrites : branche → CI verte → fusion → `VERSION` publie, jamais de tag manuel.
- [ ] **Clé de signature privée générée**, copie hors ligne chez le mainteneur, secrets CI posés, procédure écrite dans la doc de développement. Aucune clé dans le dépôt, pas même de debug partagée.
- [ ] **CI en deux jobs** dès le premier workflow : compilation/tests en lecture seule sans secret; publication séparée, sérialisée, non annulable, auto-réparatrice, SHA-256 publié, signature vérifiée.
- [ ] **Dépendances épinglées** (version + empreinte ou commit vérifié) : moteur, chargeur OpenXR, bibliothèques, NDK, actions. Tampons sur les dossiers locaux.
- [ ] **Licence et provenance** : licence du projet, `THIRD_PARTY_NOTICES.md`, `LICENSES/`, règle « aucun fichier du jeu » écrite dans le README.
- [ ] **Première tranche verticale jouable** : dépôt → compilation distante → APK → installation SideQuest → dossier de données → fichiers du joueur → lancement → contrôles de base. Rien d'autre avant que cette chaîne soit prouvée dans le casque.
- [ ] **Banc d'essai PC** branché sur les vraies données de test privées, avec au moins un test automatique qui bloque la publication.
- [ ] **Méthode de travail** proposée par Claude et acceptée : feuille des billets numérotés, format de rapport, une conversation par chantier (principes 72 à 75).
- [ ] **Outils de retour** : bouton « Signaler un bug » en un ZIP, journal de plantage avec symboles conservés en CI.
- [ ] **Matrices écrites** : modes et chemins de sortie, contrôles et actions protégées, états du jeu et transitions à tester.
- [ ] **Versionnage et changelog** dès la première release, README avec installation testée depuis zéro et avertissement « ne pas désinstaller pour mettre à jour ».
- [ ] **Rendez-vous d'audit externe** fixé à la première grande étape (avant diffusion publique), grille sécurité/robustesse/documentation/publication.

---

*Source : conversation lol-vr / lol-vr-3d du 15 novembre au 20 décembre 2026, rédigé par Muse (audit externe du 20 décembre 2026, 35 constats), relu et corrigé par Claude (versions 1.5.4 et 1.5.5). À mettre à jour à chaque leçon coûteuse du nouveau projet.*

---

## Annexe — propre à ce dépôt (lol-vr-3d)

*Dans un nouveau projet, remplacer cette annexe par la sienne ; les sections 1 à 3 restent valables telles quelles.*

- **Un jeu par dépôt.** Ce dépôt est celui de Lands of Lore. Eye of the Beholder (ou tout autre jeu) aura son propre dépôt, créé à partir d'une copie de celui-ci, avec son nom de paquet, ses versions et son CHANGELOG ; ce fichier y est recopié.
- **Publier** : section `[X.Y.Z]` dans `CHANGELOG.md`, même numéro dans `VERSION`, envoi sur `main`. Ne jamais pousser d'étiquette. La session de Claude ne peut ni créer d'étiquette, ni de publication, ni de secret, ni supprimer de branche : ces gestes passent par la CI ou par le mainteneur.
- **Modes d'emploi de Claude** : `.claude/skills/publier` (publier une version) et `.claude/skills/banc` (tester sans casque). Tout script qui sert deux fois va dans `scripts/dev`, pas dans l'espace temporaire (principe 26).
- **Clé de signature** : secrets `LOLVR_KEYSTORE_B64` et `LOLVR_KEYSTORE_PASS`, copie hors ligne chez le mainteneur ; empreinte attendue dans `scripts/sign_apk.sh`.
- **Moteur** : ScummVM épinglé dans `scripts/build.sh` ; patchs `0001` à `0004` dans `patches/` (`0003` = correctifs de vrais bogues de ScummVM, édité à la main, à garder à part ; ScummVM n'accepte pas de code écrit par une IA (règles `AI-GUIDELINES.md`, avril 2026) : ces bogues se signalent dans leurs mots par le mainteneur sur bugs.scummvm.org, ils ne se soumettent pas comme code ; `0004` regénéré par `scripts/dev/regen_patch.sh`).
- **Suivi** : [`docs/suivi.md`](docs/suivi.md) — décisions prises, bogues ouverts, ce qui vient. À lire au début d'une session, à mettre à jour à chaque version.
- **Banc d'essai** : `scripts/dev/README.md` ; `scene_test … uitest` doit dire « TOUT EST BON ».
- **Bilan détaillé** (outils, réflexes, limites de l'environnement de Claude, incidents) : [`docs/lecons-apprises.md`](docs/lecons-apprises.md). C'est la version de référence ; le document claude.ai d'origine (https://claude.ai/artifact/GyMkS7rWSEFUHSWWVbvn3L) n'est qu'une copie, qui peut ne plus être à jour ou ne plus être accessible.

