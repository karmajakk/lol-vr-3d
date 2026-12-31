// lol-vr-3d — le donjon en 3D : les grands escaliers (1.36), vers le bas comme vers le haut. Les marches vont d'un mur à l'autre
// jusqu'au vrai étage où elles mènent, dessiné autour de l'arrivée d'après le jeu (voir le moteur : lolvrFindStairs).
#include "dungeon_internal.h"
#include "vecmath.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>

namespace lolvr {
using namespace dungeonimpl;

// Combien de marches : dans la Tour, un très grand escalier ; ailleurs, assez court pour qu'on en voie le bout.
static const int kGrand = 60, kPlain = 15;
static const int kDx[4] = {0, 1, 0, -1}, kDz[4] = {-1, 0, 1, 0}, kStep4[4] = {-32, 1, 32, -1};

// Où s'enfonce un escalier : à l'opposé de son seul côté ouvert (-1 : aucun, ou plusieurs).
static int stairsWay(const uint8_t *walls, const DungeonGfx &g, int b) {
	int way = -1;
	for (int k = 0; k < 4; k++) {
		if ((k == 1 && (b & 31) == 31) || (k == 3 && (b & 31) == 0) || b + kStep4[k] < 0 || b + kStep4[k] > 1023 || isSolidBlock(walls, b + kStep4[k], g))
			continue;
		if (way >= 0)
			return -1;
		way = (k + 2) & 3;
	}
	return way;
}

int stairsMainBlock(const LolvrStairs *stairs, int count, int party) {
	int best[2] = {-1, -1}, bestD[2] = {1 << 30, 1 << 30};
	for (int i = 0; i < count; i++) {
		// (de la case devant ses marches ; sur les marches mêmes, tout près aussi)
		const int up = stairs[i].up ? 1 : 0, w = stairs[i].toDir & 3;
		const int x = (stairs[i].block & 31) - kDx[w] - (party & 31), y = (stairs[i].block >> 5) - kDz[w] - (party >> 5);
		if (x * x + y * y < bestD[up]) {
			bestD[up] = x * x + y * y;
			best[up] = stairs[i].block;
		}
	}
	return (best[0] + 1) | (best[1] + 1) << 11;
}

// Deux escaliers du même sens se gênent-ils ? Chacun prend sa longueur, puis une salle de neuf cases de large.
static bool stairsCross(int a, int wayA, int b, int wayB, int steps) {
	const int len = steps / 6; // (six marches et demie par case)
	auto box = [len](int s, int w, int part, int o[4]) {
		const int R = (w + 1) & 3, f0 = part ? len : 0, f1 = part ? len + 7 : len + 2, q = part ? 4 : 0;
		const int x = s & 31, y = s >> 5;
		const int xa = x + kDx[w] * f0 - abs(kDx[R]) * q, xb = x + kDx[w] * f1 + abs(kDx[R]) * q, ya = y + kDz[w] * f0 - abs(kDz[R]) * q, yb = y + kDz[w] * f1 + abs(kDz[R]) * q;
		o[0] = std::min(std::min(xa, xb), std::min(x + kDx[w] * f1 - abs(kDx[R]) * q, x + kDx[w] * f0 + abs(kDx[R]) * q));
		o[1] = std::max(std::max(xa, xb), std::max(x + kDx[w] * f1 - abs(kDx[R]) * q, x + kDx[w] * f0 + abs(kDx[R]) * q));
		o[2] = std::min(std::min(ya, yb), std::min(y + kDz[w] * f1 - abs(kDz[R]) * q, y + kDz[w] * f0 + abs(kDz[R]) * q));
		o[3] = std::max(std::max(ya, yb), std::max(y + kDz[w] * f1 - abs(kDz[R]) * q, y + kDz[w] * f0 + abs(kDz[R]) * q));
	};
	for (int p = 0; p < 2; p++)
		for (int q = 0; q < 2; q++) {
			int A[4], B[4];
			box(a, wayA, p, A);
			box(b, wayB, q, B);
			if (A[0] <= B[1] && B[0] <= A[1] && A[2] <= B[3] && B[2] <= A[3])
				return true;
		}
	return false;
}

int drawStairway(const uint8_t *walls, const DungeonGfx &g, const DungeonTextures &tex, std::vector<DungeonVertex> &out, int b, int k, float fx, float fz, float shade0) {
	const LolvrStairs *lead = nullptr;
	for (int i = 0; i < g.stairsCount; i++)
		if (g.stairs[i].block == b && g.stairs[i].below < g.lowerCount)
			lead = &g.stairs[i];
	const int way = stairsWay(walls, g, b);
	if (!lead || way < 0 || tex.baseWallLayer < 0 || tex.floorLayer < 0)
		return kStairsNone;
	if (k != ((way + 2) & 3))
		return kStairsWall;
	const int after = b + kStep4[way];
	if (after < 0 || after > 1023 || !isSolidBlock(walls, after, g))
		return kStairsNone;
	const bool up = lead->up != 0, grand = g.stairsGrand, stub = lead->below < 0;
	// (deux escaliers dont les étages se croiseraient : le plus proche du groupe, seul ; l'autre reste un mur)
	for (int i = 0; i < g.stairsCount; i++) {
		const int o = g.stairs[i].block, main = ((up ? g.stairsMain >> 11 : g.stairsMain) & 2047) - 1;
		if (stub || o == b || (g.stairs[i].up != 0) != up || o != main)
			continue;
		const int wo = stairsWay(walls, g, o);
		if (wo >= 0 && stairsCross(b, way, o, wo, grand ? kGrand : kPlain))
			return kStairsWall;
	}

	const float S = kBlockSize, H = kWallHeight, vB = (float)kDunWallRows / kDunTexSize;
	const float nx = (float)kDx[k], nz = (float)kDz[k], rx = nz, rz = -nx;
	// (dans la Tour, la pierre nue du type 2 : les arches du mur ordinaire, empilées, n'allaient pas à un puits)
	const float WL = (float)(grand && tex.typeLayer[2] >= 0 ? tex.typeLayer[2] : tex.baseWallLayer), FL = (float)tex.floorLayer, CL = tex.ceilingLayer >= 0 ? (float)tex.ceilingLayer : WL;
	// (un coin : de côté, en hauteur, en profondeur ; puis sa place dans l'image)
	struct P {
		float lat, y, d, u, v;
	};
	auto quad = [&](P p0, P p1, P p2, P p3, float layer, float shade) { // (vu des deux côtés)
		const P *order[12] = {&p0, &p1, &p2, &p0, &p2, &p3, &p0, &p2, &p1, &p0, &p3, &p2};
		for (const P *p : order) {
			DungeonVertex v;
			v.pos[0] = fx + rx * p->lat - nx * p->d;
			v.pos[1] = p->y;
			v.pos[2] = fz + rz * p->lat - nz * p->d;
			v.uvl[0] = p->u;
			v.uvl[1] = p->v;
			v.uvl[2] = layer;
			v.shade = shade;
			out.push_back(v);
		}
	};
	const float A = -0.5f * S, B = 0.5f * S;
	auto flat = [&](float la, float lb, float da, float db, float ya, float yb, float layer, float shade, float v0 = 0.0f, float span = 1.0f) { // (un sol, un plafond, à plat ou en pente)
		const float v1 = std::min(1.0f, v0 + (db - da) / S * span);
		quad({la, ya, da, 0, v0}, {lb, ya, da, 1, v0}, {lb, yb, db, 1, v1}, {la, yb, db, 0, v1}, layer, shade);
	};
	auto across = [&](float ya, float yb, float d, float va, float vb, float shade, float layer) { // (un mur de face, de ya à yb)
		quad({A, ya, d, 0, va}, {B, ya, d, 1, va}, {B, yb, d, 1, vb}, {A, yb, d, 0, vb}, layer, shade);
	};

	// Six marches dans la case de l'escalier, puis la suite. (La montée, un peu plus raide, passe au-dessus du plafond de la
	// case d'après.)
	const int n = stub ? 15 : grand ? kGrand : kPlain, inside = 6;
	const float d0 = 0.10f * S, step = (S - 0.04f - d0) / inside, rise = (up ? 0.080f : -0.075f) * H, end = d0 + step * n, yEnd = rise * n;
	// Le haut : dans la Tour, un puits, le plafond le plus haut que la roche au-dessus le permet ; ailleurs, il suit les marches.
	int rock = 1;
	for (int o = after + kStep4[way]; rock < 4 && o >= 0 && o < 1024 && isSolidBlock(walls, o, g); o += kStep4[way])
		rock++;
	const float dHigh = std::min(end, S * (float)(1 + rock)), dk = d0 + step * inside;
	auto roof = [&](float d) {
		if (up)
			return grand ? yEnd + H : d <= d0 ? H : H + yEnd * (d - d0) / (end - d0);
		if (grand)
			return d < dHigh - 0.01f ? H : -0.12f;
		if (d <= d0)
			return H;
		return d <= dk ? H + (0.3f * H - H) * (d - d0) / (dk - d0) : 0.3f * H + (yEnd + H - 0.3f * H) * (d - dk) / (end - dk);
	};
	// (dans la case, la lumière du groupe ; au-delà de 2, la teinte ne connaît pas la pénombre de la distance : la lumière de l'étage)
	auto wallsAt = [&](float da, float db, float y0, float t0, float t1, float in, float lit) {
		for (float row = floorf(std::min(y0, std::min(t0, t1)) / H) * H; row < std::max(t0, t1); row += H) {
			const float lo = std::max(row, y0), h0 = std::min(row + H, t0), h1 = std::min(row + H, t1);
			if (h0 <= lo && h1 <= lo)
				continue;
			const float high = clampf((lo - y0) / 6.0f, 0.0f, 1.0f);
			const float sh = in > 0.0f ? in * (lo < -0.01f ? 0.80f - 0.60f * db / S : 0.70f) : 2.0f + (lit * (1.0f - high) + 0.20f * high) * 0.85f;
			const float u0 = fmodf(da / S, 1.0f), u1 = std::min(1.0f, u0 + (db - da) / S);
			auto v = [&](float y) { return vB * (1.0f - (y - row) / H); };
			for (float la : {A + 0.01f, B - 0.01f})
				quad({la, lo, da, u0, v(lo)}, {la, lo, db, u1, v(lo)}, {la, std::max(lo, h1), db, u1, v(std::max(lo, h1))}, {la, std::max(lo, h0), da, u0, v(std::max(lo, h0))}, WL, sh);
		}
	};
	const float sh0 = shade0 * 0.85f;
	flat(A, B, 0.0f, d0, 0.0f, 0.0f, FL, sh0); // (le palier)
	wallsAt(0.0f, d0, 0.0f, roof(0.0f), roof(d0), sh0, 0.0f);
	for (int i = 0; i < n; i++) {
		const float da = d0 + step * i, db = da + step, ya = rise * i, yb = ya + rise, mid = 0.5f * (da + db);
		const bool in = i < inside;
		const float f = in ? 0.0f : ((float)(i - inside) + 0.5f) / (n - inside), lit = 0.17f + 0.26f * f, near = (float)(i + 1) / inside;
		const float v = 0.12f * (float)(i % 5);
		// (dans la Tour, la contremarche est de la pierre du sol : les arches du mur y faisaient des morceaux)
		across(std::min(ya, yb), std::max(ya, yb), da, grand ? 0.40f : v + 0.10f, grand ? 0.32f : v, in ? sh0 * (1.35f - 0.85f * near) * 0.55f : 2.0f + lit * 0.5f, grand ? FL : WL);
		flat(A, B, da, db, yb, yb, FL, in ? sh0 * (1.35f - 0.85f * near) : 2.0f + lit * 1.2f, grand ? 0.28f : 0.0f);
		// le nez clair de la marche (au-delà de 1,5, la teinte veut dire autre chose)
		const float edge = up ? da : da - 0.10f, ye = std::max(ya, yb) + 0.004f;
		flat(A, B, edge, edge + 0.10f, ye, ye, FL, in ? std::min(1.45f, sh0 * (2.3f - 1.3f * near)) : 2.0f + lit * 2.0f, 0.60f);
		const bool level = grand;
		wallsAt(da, db, yb, level ? roof(mid) : roof(da), level ? roof(mid) : roof(db), in ? sh0 : 0.0f, lit);
		if (!grand)
			flat(A, B, da, db, roof(da), roof(db), WL, in ? sh0 * (up ? 0.40f : 0.16f) : 2.0f + lit * 0.5f, vB * (float)(i % 6) / 6.0f, vB);
	}
	if (grand) {
		const float top = roof(0.0f), to = up ? end : dHigh;
		for (float d = 0.0f; d < to - 0.01f; d += S)
			flat(A, B, d, std::min(d + S, to), top, top, CL, up || d > 0.0f ? 2.22f : sh0 * 0.6f);
		if (!up && dHigh < end - 0.01f) { // (sa retombée, puis juste sous le sol)
			across(-0.12f, H, dHigh, vB, 0.1f * vB, 2.26f, WL);
			for (float d = dHigh; d < end - 0.01f; d += S)
				flat(A, B, d, std::min(d + S, end), -0.12f, -0.12f, CL, 2.16f);
		}
		const float over = up ? yEnd + H : dHigh < end - 0.01f ? -0.12f : H; // (le mur au-dessus de l'ouverture du bout)
		for (float y = yEnd + H; y < over - 0.01f; y += H)
			across(y, std::min(y + H, over), end, vB, vB * (1.0f - (std::min(y + H, over) - y) / H), 2.30f, WL);
	} else {
		flat(A, B, 0.0f, d0, H, H, CL, sh0 * 0.6f);
	}

	if (stub) { // (un autre escalier, vu depuis l'étage où mène celui-ci : ses marches, puis le noir)
		across(std::min(yEnd, 0.0f), std::max(yEnd, 0.0f) + H, end, vB, 0.0f, 0.0f, WL);
		return kStairsDrawn;
	}

	// L'étage où l'on arrive : construit comme le niveau lui-même, ses portes comprises, puis tourné pour y arriver droit devant
	// (f : devant, q : à droite).
	const LolvrLowerLevel &low = g.lower[lead->below];
	const int F = lead->toDir & 3, Rt = (F + 1) & 3, R = 4;
	auto solidType = [&](uint8_t t) { return t && low.vmpMap[t] && !(low.wallFlags[t] & 8); };
	auto solidAt = [&](int c) {
		for (int w = 0; w < 4; w++)
			if (!solidType(low.walls[c * 4 + w]))
				return false;
		return true;
	};
	auto placeOf = [&](int c, int &f, int &q) {
		const int x = (c & 31) - (lead->toBlock & 31), y = (c >> 5) - (lead->toBlock >> 5);
		f = x * kDx[F] + y * kDz[F];
		q = x * kDx[Rt] + y * kDz[Rt];
	};
	std::vector<int> away(1024, -1), todo = {lead->toBlock}; // (à combien de cases de l'arrivée ; -1 : hors de portée)
	away[(size_t)lead->toBlock] = 0;
	for (size_t i = 0; i < todo.size(); i++)
		for (int w = 0; w < 4; w++) {
			const int c = todo[i], nb = c + kStep4[w];
			int f, q;
			if ((w == 1 && (c & 31) == 31) || (w == 3 && (c & 31) == 0) || nb < 0 || nb > 1023 || away[(size_t)nb] >= 0 || solidAt(nb))
				continue;
			placeOf(nb, f, q);
			if (f < 0 || f > R || abs(q) > R)
				continue;
			away[(size_t)nb] = away[(size_t)c] + 1;
			todo.push_back(nb);
		}
	const uint8_t plain = g.vmpMap[1] == 1 ? 1 : 2; // (la pierre du niveau : ce qui n'est pas dessiné comme ici, et tout ce qu'on ne voit pas)
	std::vector<uint8_t> walls2(4096, plain);
	std::vector<LolvrStairs> others;
	auto copy = [&](int c) {
		for (int w = 0; w < 4; w++) {
			uint8_t t = low.walls[c * 4 + w];
			if (low.vmpMap[t] == 3 && t >= 3 && t <= 22) // (une porte se montre ouverte : on voit où mène l'étage)
				t = (uint8_t)(t - (t - 3) % 5 + 4);
			walls2[(size_t)(c * 4 + w)] = !t || low.same[t] ? t : solidType(t) ? plain : 0;
		}
	};
	for (int c : todo) {
		copy(c);
		for (int w = 0; w < 4; w++) {
			const int nb = c + kStep4[w];
			if ((w == 1 && (c & 31) == 31) || (w == 3 && (c & 31) == 0) || nb < 0 || nb > 1023 || away[(size_t)nb] >= 0 || !solidAt(nb))
				continue;
			copy(nb);
			const uint8_t t = low.walls[nb * 4];
			if (low.same[t] && low.wallFlags[t] == 4 && (low.vmpMap[t] == 4 || low.vmpMap[t] == 5) && others.size() < 8)
				others.push_back({(int16_t)nb, -1, 0, (int16_t)w, (int16_t)(low.vmpMap[t] == 4), 0});
		}
	}
	const int back = lead->toBlock - kStep4[F];
	if (back >= 0 && back < 1024)
		memset(&walls2[(size_t)back * 4], 0, 4); // (par où l'on arrive : ouvert ; rien n'en est gardé)
	DungeonGfx g2 = g;
	g2.stairs = others.data();
	g2.stairsCount = (int)others.size();
	g2.lower = nullptr;
	g2.lowerCount = 0;
	g2.stairsMain = 0;
	std::vector<DungeonVertex> room;
	buildDungeonMesh(walls2.data(), g2, tex, room, F, -1);
	const float cx = ((float)(lead->toBlock & 31) + 0.5f) * S, cz = ((float)(lead->toBlock >> 5) + 0.5f) * S;
	for (size_t i = 0; i + 2 < room.size(); i += 3) {
		float d[3], l[3], dm = 0.0f, lm = 0.0f;
		for (int v = 0; v < 3; v++) {
			const float x = room[i + v].pos[0] - cx, z = room[i + v].pos[2] - cz;
			d[v] = x * kDx[F] + z * kDz[F] + S * 0.5f;
			l[v] = x * kDx[Rt] + z * kDz[Rt];
			dm += d[v] / 3.0f;
			lm += l[v] / 3.0f;
		}
		if (dm < 0.005f || dm > S * (float)(R + 4) || fabsf(lm) > S * (float)(R + 4) + 1.0f)
			continue;
		// (la lumière : celle de sa case ; les branches d'un carrefour sont éclairées, pour qu'on les devine des marches)
		const int q = (int)lroundf(lm / S), far = (int)(dm / S) + abs(q);
		const float lit = q != 0 ? std::max(0.10f, (g.stairsGrand ? 0.95f : 0.70f) - 0.12f * (float)far) : std::max(0.10f, 0.55f - 0.05f * (float)far);
		for (int v = 0; v < 3; v++) {
			DungeonVertex o = room[i + v];
			const float along = end + d[v];
			o.pos[0] = fx + rx * l[v] - nx * along;
			o.pos[1] += yEnd;
			o.pos[2] = fz + rz * l[v] - nz * along;
			o.shade = 2.0f + std::min(1.0f, lit * 1.1f * (o.shade > 1.5f ? (o.shade - 2.0f) * 2.0f : o.shade));
			out.push_back(o);
		}
	}
	return kStairsDrawn;
}

} // namespace lolvr
