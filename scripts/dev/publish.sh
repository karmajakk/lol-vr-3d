#!/usr/bin/env bash
# Commits, has the CI check the work branch, then sends it to main; the CI publishes when VERSION changed.
# Usage: publish.sh --check               the checks only: no commit, nothing sent
#        publish.sh --branch < message    commit and work branch, stops once its CI is green (publishes nothing)
#        publish.sh < message             the whole way, and checks the published release
#        publish.sh --resume              after an interruption: no commit, the rest of the way
# Never pushes a tag. Never forces main. Takes 10 to 15 minutes: run it in the background, with a log.
source "$(dirname "$0")/common.sh"
cd "$ROOT"
REPO=karmajakk/lol-vr-3d
WORK=principes-claude # the work branch, rewritten at will
MODE="${1:-}"
case "$MODE" in ""|--check|--branch|--resume) ;; *) sed -n 2,8p "$0"; exit 2 ;; esac
V="$(cat VERSION)"
stop() { echo "ARRÊT : $*"; exit 1; }

wait_ci() { # wait_ci BRANCH: the run of this commit on this branch (it can take minutes to appear), then its result
	local h r="" i
	h="$(git rev-parse HEAD)"
	for i in $(seq 60); do
		r="$(gh run list --commit "$h" --branch "$1" --json databaseId -q '.[0].databaseId // empty' || true)"
		[ -n "$r" ] && break
		sleep 10
	done
	[ -n "$r" ] || stop "aucune CI apparue en 10 minutes sur $1 (rien ne dit qu'elle est rouge) ; reprendre avec --resume"
	echo "CI $1 : $r"
	if ! gh run watch "$r" --exit-status > /dev/null 2>&1; then
		# (the watch itself can be cut off: only the run's own result counts)
		while [ "$(gh run view "$r" --json status -q .status)" != completed ]; do sleep 15; done
		if [ "$(gh run view "$r" --json conclusion -q .conclusion)" != success ]; then
			gh run view "$r" --log-failed | grep -i "error\|fail" | head -20 || true
			stop "CI ROUGE sur $1"
		fi
	fi
	echo "CI $1 verte"
}

if [ -z "$MODE" ] || [ "$MODE" = --resume ]; then
	grep -q "^## \[$V\]" CHANGELOG.md || stop "pas de section [$V] dans CHANGELOG.md"
	LAST="$(gh api "repos/$REPO/releases/latest" --jq .tag_name)"
	[ "$LAST" != "v$V" ] || stop "$LAST est déjà publiée (new_version.py d'abord)"
fi

if [ "$MODE" != --resume ]; then
	# The engine: no test traces left, and the patches give exactly the tree used here
	if grep -rlE "ZZ(JOUE|VOIX|PAS|CLIC)" "$SCUMMVM/engines/kyra" --include=*.cpp; then stop "traces de test dans le moteur"; fi
	scripts/dev/regen_patch.sh | tail -1 | sed 's/^/patch 0004 : /'
	T="$(mktemp -d)"
	trap 'git -C "$SCUMMVM" worktree remove --force "$T/w" 2>/dev/null || true; rm -rf "$T"' EXIT
	git -C "$SCUMMVM" worktree prune
	git -C "$SCUMMVM" worktree add -q --detach "$T/w" HEAD
	for p in patches/000*.patch; do git -C "$T/w" apply "$ROOT/$p" || stop "$p ne s'applique pas"; done
	D="$(diff -rq "$T/w/engines/kyra" "$SCUMMVM/engines/kyra" | grep -vE 'Only in|\.o( |$)' || true)"
	[ -z "$D" ] || stop "le moteur d'ici diffère des patchs : $D"
	# Never a game file, a save, a capture, a key or an archive
	BAD="$(git ls-files -m -o --exclude-standard | grep -iE '\.(pak|lol|voc|vqa|wsa|cps|tlk|ppm|zip|jks|keystore|p12|pem|b64|apk|mp4)$|(^|/)lol\.[0-9]+$' || true)"
	[ -z "$BAD" ] || stop "fichiers qui ne doivent pas être publiés : $BAD"
	echo "fichiers du commit :"; git status --short
	[ "$MODE" = --check ] && { echo "vérifications bonnes, rien envoyé"; exit 0; }
	M="$(cat)"
	[ -n "$M" ] || stop "message de commit vide"
	git add -A
	git commit -q -m "$M"
fi

git push -q -f origin "HEAD:refs/heads/$WORK"
wait_ci "$WORK"
[ "$MODE" = --branch ] && { echo "branche $WORK à jour, rien publié"; exit 0; }
git push -q origin HEAD:refs/heads/main
wait_ci main
gh api "repos/$REPO/releases/latest" --jq '.tag_name, (.assets[] | "\(.name) \(.size)")' | tee "$DEV/release.txt"
grep -qx "v$V" "$DEV/release.txt" && grep -q "\.apk " "$DEV/release.txt" && grep -q "sha256" "$DEV/release.txt" || stop "la version $V n'est pas publiée au complet"
echo "PUBLIÉE : https://github.com/$REPO/releases/tag/v$V"
