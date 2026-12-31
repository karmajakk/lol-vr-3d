// lol-vr — rendu du décor 3D : bibliothèque, cadre, moniteur cathodique, gants, pointeur.

#include "scene.h"
#include "model3d.h"
#include "dungeon.h"
#include "gl_program.h"

#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <atomic>
#include <string>
#include <thread>
#include <vector>

#include <GLES3/gl3.h>

#include "mesh.h"
#include "proctex.h"
#include "room.h"

#ifdef __ANDROID__
#include <android/log.h>
#define SCENE_LOG(...) __android_log_print(ANDROID_LOG_INFO, "lolvr-scene", __VA_ARGS__)
#else
#define SCENE_LOG(...) (fprintf(stderr, __VA_ARGS__), fprintf(stderr, "\n"))
#endif

#ifndef GL_SRGB8_ALPHA8
#define GL_SRGB8_ALPHA8 0x8C43
#endif
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif

namespace lolvr {

namespace {

const int kMaxLights = 8;

// --- Shaders ---------------------------------------------------------------

const char *kLitVs = R"(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aUvl;
layout(location = 3) in vec4 aTint;
layout(location = 4) in vec4 aMisc;
uniform mat4 uViewProj;
uniform mat4 uModel;
uniform vec4 uLightPos[8];
uniform vec3 uLightCol[8];
uniform vec3 uAmbSky;
uniform vec3 uAmbGround;
uniform vec3 uCamPos;
out vec3 vUvl;
out vec3 vLight;
out vec3 vTint;
out float vEmissive;
void main() {
	vec4 wp = uModel * vec4(aPos, 1.0);
	vec3 n = normalize(mat3(uModel) * aNormal);
	vec3 light = mix(uAmbGround, uAmbSky, n.y * 0.5 + 0.5);
	for (int i = 0; i < 8; i++) {
		vec3 d = uLightPos[i].xyz - wp.xyz;
		float dist2 = dot(d, d);
		float r = uLightPos[i].w;
		float q = dist2 / (r * r);
		float att = 1.0 / (1.0 + q + 0.12 * q * q);
		float ndl = max((dot(n, d) * inversesqrt(dist2 + 0.0001) + 0.30) / 1.30, 0.0);
		light += uLightCol[i] * (att * ndl);
	}
	// Léger reflet rasant : donne du relief aux objets ronds.
	vec3 toCam = normalize(uCamPos - wp.xyz);
	float rim = pow(1.0 - max(dot(n, toCam), 0.0), 3.0);
	light *= 1.0 + 0.35 * rim;
	vLight = light * aMisc.x;
	vEmissive = aMisc.y;
	vTint = pow(aTint.rgb, vec3(2.2));
	vUvl = aUvl;
	gl_Position = uViewProj * wp;
}
)";

const char *kLitFs = R"(
precision highp float;
precision mediump sampler2DArray;
uniform sampler2DArray uTex;
uniform float uExposure;
uniform float uFade;
uniform float uAlphaMode;
in vec3 vUvl;
in vec3 vLight;
in vec3 vTint;
in float vEmissive;
out vec4 oColor;
void main() {
	vec4 t = texture(uTex, vUvl);
#ifdef MANUAL_SRGB
	t.rgb = pow(t.rgb, vec3(2.2));
#endif
	float tintAmount = mix(t.a, 1.0, uAlphaMode);
	vec3 base = t.rgb * mix(vec3(1.0), vTint, tintAmount);
	vec3 c = base * mix(vLight * uExposure, vec3(1.0), vEmissive);
	// Compression douce des hautes lumières
	c = c * (1.0 + c * 0.16) / (1.0 + c);
	c *= uFade * 1.30;
	float alpha = mix(1.0, t.a, uAlphaMode);
#ifdef MANUAL_SRGB
	c = pow(c, vec3(1.0 / 2.2));
#endif
	oColor = vec4(c, alpha);
}
)";

const char *kFxVs = R"(
layout(location = 0) in vec3 aCenter;
layout(location = 1) in vec2 aCorner;
layout(location = 2) in vec2 aUv;
layout(location = 3) in vec4 aColor;
layout(location = 4) in vec3 aParams;
uniform mat4 uViewProj;
uniform vec3 uCamRight;
uniform vec3 uCamUp;
uniform vec3 uCamPos;
out vec2 vUv;
out vec4 vColor;
out float vType;
out float vPhase;
void main() {
	vec3 p = aCenter;
	if (aParams.y > 1.5) {
		vec3 r = normalize(cross(vec3(0.0, 1.0, 0.0), uCamPos - aCenter));
		p += r * aCorner.x + vec3(0.0, aCorner.y, 0.0);
	} else if (aParams.y > 0.5) {
		p += uCamRight * aCorner.x + uCamUp * aCorner.y;
	}
	vUv = aUv;
	vColor = aColor;
	vType = aParams.x;
	vPhase = aParams.z;
	gl_Position = uViewProj * vec4(p, 1.0);
}
)";

const char *kFxFs = R"(
precision highp float;
uniform float uTime;
uniform float uFade;
in vec2 vUv;
in vec4 vColor;
in float vType;
in float vPhase;
out vec4 oColor;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}
void main() {
	vec3 col = vColor.rgb;
	float a = 0.0;
	float shadow = 0.0;
	if (vType < 0.5) {
		// Halo
		float d = length(vUv - 0.5) * 2.0;
		float k = max(1.0 - d, 0.0);
		a = k * k * (0.35 + 0.65 * k);
	} else if (vType < 1.5) {
		// Flamme
		float t = uTime * 1.25 + vPhase * 7.0;
		float n1 = noise(vec2(vUv.x * 3.5 + vPhase * 5.0, vUv.y * 2.6 - t * 2.0));
		float n2 = noise(vec2(vUv.x * 7.0 - vPhase * 3.0, vUv.y * 5.0 - t * 3.3));
		float x = (vUv.x - 0.5) * 2.0 + (n1 - 0.5) * 0.75 * vUv.y;
		float width = (1.0 - vUv.y) * (0.50 + 0.40 * n2) + 0.02;
		float body = smoothstep(width, width * 0.25, abs(x));
		body *= smoothstep(0.0, 0.10, vUv.y) * smoothstep(1.0, 0.55, vUv.y + (n2 - 0.5) * 0.35);
		float core = body * body;
		col = mix(vec3(1.0, 0.22, 0.02), vec3(1.0, 0.62, 0.14), core);
		col = mix(col, vec3(1.0, 0.92, 0.62), core * core * (1.0 - vUv.y));
		col *= vColor.rgb;
		a = body;
	} else if (vType < 2.5) {
		// Ombre de contact
		float d = length(vUv - 0.5) * 2.0;
		shadow = smoothstep(1.0, 0.25, d) * vColor.a;
	} else if (vType < 3.5) {
		// Faisceau : uv.x en travers, uv.y le long
		float across = max(1.0 - abs(vUv.x - 0.5) * 2.0, 0.0);
		float along = 1.0 - vUv.y;
		a = across * across * along * along;
	} else {
		// Rectangle à bords doux
		vec2 e = min(vUv, 1.0 - vUv);
		a = smoothstep(0.0, 0.30, e.x) * smoothstep(0.0, 0.30, e.y);
	}
	vec3 rgb = col * (a * vColor.a * uFade);
#ifdef MANUAL_SRGB
	rgb = pow(rgb, vec3(1.0 / 2.2));
#endif
	// Alpha prémultiplié : alpha 0 = lumière ajoutée, alpha > 0 = assombrissement (ombres).
	oColor = vec4(rgb, shadow * uFade);
}
)";

const char *kCrtVs = R"(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aUvl;
uniform mat4 uViewProj;
uniform mat4 uModel;
uniform vec3 uCamPos;
out vec2 vUv;
out float vFresnel;
void main() {
	vec4 wp = uModel * vec4(aPos, 1.0);
	vec3 n = normalize(mat3(uModel) * aNormal);
	vec3 toCam = normalize(uCamPos - wp.xyz);
	vFresnel = pow(1.0 - max(dot(n, toCam), 0.0), 3.0);
	vUv = aUvl.xy;
	gl_Position = uViewProj * wp;
}
)";

const char *kCrtFs = R"(
precision highp float;
uniform sampler2D uGame;
uniform vec2 uGameSize;
uniform float uTime;
uniform float uHasGame;
uniform float uGamma;
in vec2 vUv;
in float vFresnel;
out vec4 oColor;
void main() {
	// Agrandissement net des pixels du jeu (un peu plus doux à l'horizontale, comme un vrai tube).
	vec2 texel = vUv * uGameSize;
	vec2 ti = floor(texel);
	vec2 tf = texel - ti;
	vec2 sharp = vec2(2.0, 4.0);
	vec2 region = 0.5 - 0.5 / sharp;
	vec2 tc = tf - 0.5;
	vec2 fpp = (tc - clamp(tc, -region, region)) * sharp + 0.5;
	vec3 c = pow(texture(uGame, (ti + fpp) / uGameSize).rgb, vec3(uGamma)) * uHasGame;
#ifdef MANUAL_SRGB
	c = pow(c, vec3(2.2));
#endif
	// Lignes de balayage, estompées quand elles deviennent trop fines pour être dessinées proprement
	float line = vUv.y * uGameSize.y;
	float fw = fwidth(line);
	float strength = clamp(1.0 - (fw - 0.22) * 3.0, 0.0, 1.0) * 0.42;
	float scan = 1.0 - strength * (0.5 - 0.5 * cos(line * 6.2831853));
	// Grille de luminophores (très légère, visible de près)
	float px = vUv.x * uGameSize.x * 3.0;
	float fwx = fwidth(px);
	float mask = 1.0 - clamp(1.0 - (fwx - 0.25) * 3.0, 0.0, 1.0) * 0.10 * (0.5 - 0.5 * cos(px * 6.2831853));
	vec2 q = vUv - 0.5;
	float vig = 1.0 - dot(q, q) * 0.85;
	float flicker = 1.0 + 0.012 * sin(uTime * 53.0);
	c = (c * 1.22 + 0.010) * scan * mask * vig * flicker;
	// Reflet du verre
	vec3 refl = vec3(0.55, 0.60, 0.65) * (0.02 + 0.22 * vFresnel);
	float sheen = smoothstep(0.55, 0.0, length(vUv - vec2(0.22, 0.16)));
	c += refl + vec3(0.035) * sheen;
#ifdef MANUAL_SRGB
	c = pow(c, vec3(1.0 / 2.2));
#endif
	oColor = vec4(c, 1.0);
}
)";

// Panneau d'interface : une portion de l'image du jeu, agrandie avec des pixels nets, dans une
// bordure en laiton. uRect = portion (u0, v0, u1, v1) ; uBorder = largeur de la bordure en uv.
const char *kPanelVs = R"(
layout(location = 0) in vec3 aPos;
layout(location = 2) in vec3 aUvl;
uniform mat4 uViewProj;
out vec2 vUv;
void main() {
	vUv = aUvl.xy;
	gl_Position = uViewProj * vec4(aPos, 1.0);
}
)";

const char *kPanelFs = R"(
precision highp float;
uniform sampler2D uGame;
uniform vec2 uGameSize;
uniform vec4 uRect;
uniform vec2 uBorder;
uniform float uAlpha;
uniform vec4 uHot;
uniform float uMode;
uniform float uGlow;
uniform sampler2D uPrev;   // (mode cinéma) une image d'avant, en fondu par-dessus
uniform float uPrevMix;
uniform float uGamma;     // la luminosité de l'image du jeu (le confort ; 1 pour les fenêtres de l'application)
uniform float uDim;       // (1.12.2) la lumière du donjon, pour la vue en direct posée sur un mur
uniform float uFine; // (1.28.2) dessous, des pixels deux fois plus fins
uniform float uEdgeBrown; // un bord brun (pixels du jeu) : la zone de texte, sans les lignes claires de son cadre
uniform vec4 uEdgeBlack; // (mode cinéma) épaisseur, en pixels du jeu, d'un bord noir à gauche, en haut, à droite, en bas
in vec2 vUv;
out vec4 oColor;
void main() {
	vec3 c;
	if (uMode > 0.5) {
		// Poignée : barrette de laiton striée, plus claire quand on la vise.
		vec3 brass = mix(vec3(0.30, 0.17, 0.04), vec3(0.90, 0.62, 0.20), smoothstep(0.0, 1.0, vUv.y));
		float groove = smoothstep(0.30, 0.40, abs(fract(vUv.x * 7.0) - 0.5));
		brass *= 0.70 + 0.30 * groove;
		vec2 e = min(vUv, 1.0 - vUv);
		brass *= 0.55 + 0.45 * smoothstep(0.0, 0.12, min(e.x * 4.0, e.y));
		brass = brass * (1.0 + 1.6 * uGlow) + vec3(0.25, 0.18, 0.06) * uGlow;
		oColor = vec4(brass * uAlpha, uAlpha);
		return;
	}
	if (uGlow > 4.5) { // (1.30.2) une ouverture : la couche du casque se voit dessous
		oColor = vec4(0.0);
		return;
	}
	if (uGlow > 2.5) {
		// Découpe (le curseur du jeu) : pixels nets, le fond transparent n'est pas dessiné.
		// (1.4 : jamais hors de l'image : au bord du quad, l'échantillon débordait d'un pixel sur le reste de
		// la texture, opaque — un liseré presque invisible autour du vide découpé)
		vec2 half_ = 0.5 / uGameSize;
		vec4 t = texture(uGame, clamp((floor(vUv * uGameSize) + 0.5) / uGameSize, uRect.xy + half_, uRect.zw - half_));
		if (t.a < 0.5)
			discard;
		// (1.25.1) L'encadré jaune (le niveau de sort choisi) : perdu depuis que les personnages sont découpés (1.3)
		if (uGlow > 3.5 && vUv.x > uHot.x && vUv.x < uHot.z && vUv.y > uHot.y && vUv.y < uHot.w) {
			vec2 edge = min(vUv - uHot.xy, uHot.zw - vUv) * uGameSize;
			if (min(edge.x, edge.y) < 1.0)
				t.rgb = vec3(1.0, 0.85, 0.20);
		}
		oColor = vec4(t.rgb * uAlpha, uAlpha);
		return;
	}
	vec2 outside = max(uRect.xy - vUv, vUv - uRect.zw);
	if (outside.x > 0.0 || outside.y > 0.0) {
		// Une ligne sombre, sobre, comme celles qui entourent les zones de l'interface du jeu (un
		// soupçon de brun au bord extérieur pour qu'elle ne soit pas qu'un trou noir).
		float e = clamp(max(outside.x / uBorder.x, outside.y / uBorder.y), 0.0, 1.0);
		c = mix(vec3(0.035, 0.025, 0.018), vec3(0.17, 0.12, 0.08), smoothstep(0.55, 1.0, e));
		if (uEdgeBrown > 1.25) // (1.28.1) la boîte de texte de la colonne : une ligne claire entre deux sombres
			c = e > 0.33 && e < 0.72 ? vec3(0.56, 0.44, 0.33) : vec3(0.07, 0.045, 0.03);
	} else {
		// Pixels nets quand l'image est grande ; quand un pixel du jeu tient sur moins de deux
		// pixels du casque (fenêtre lointaine ou vue de biais), une moyenne de plusieurs prises :
		// sinon les traits d'un pixel (les lettres l, r, i) tombent entre deux et disparaissent.
		vec2 size = uGameSize * (vUv.y > uFine ? 2.0 : 1.0);
		vec2 texel = vUv * size;
		vec2 dd = fwidth(vUv) * size;
		float spp = max(max(dd.x, dd.y), 1e-4);
		if (spp > 0.5) {
			vec2 o = dd * 0.25;
			c = (texture(uGame, clamp((texel + vec2(-o.x, -o.y)) / size, uRect.xy, uRect.zw)).rgb +
			     texture(uGame, clamp((texel + vec2(o.x, -o.y)) / size, uRect.xy, uRect.zw)).rgb +
			     texture(uGame, clamp((texel + vec2(-o.x, o.y)) / size, uRect.xy, uRect.zw)).rgb +
			     texture(uGame, clamp((texel + vec2(o.x, o.y)) / size, uRect.xy, uRect.zw)).rgb) * 0.25;
		} else {
			float k = 1.0 / spp;
			vec2 ti = floor(texel);
			vec2 tc = texel - ti - 0.5;
			vec2 region = vec2(0.5 - 0.5 / k);
			vec2 fpp = (tc - clamp(tc, -region, region)) * k + 0.5;
			c = texture(uGame, clamp((ti + fpp) / size, uRect.xy, uRect.zw)).rgb;
		}
		c = pow(c * uDim, vec3(uGamma));
		if (uGlow > 0.5 && uGlow < 1.5)
			c = vec3(0.0);
		if (uPrevMix > 0.0)
			c = mix(c, texture(uPrev, clamp(vUv, uRect.xy, uRect.zw)).rgb, uPrevMix);
		// Le tour de l'écran du mode cinéma : un pixel du jeu tout noir (le bord de l'image — une rangée
		// claire, sous l'image de l'auberge — se voyait en lumière sur la lueur)
		vec2 lo = (vUv - uRect.xy) * vec2(320.0, 200.0), hi = (uRect.zw - vUv) * vec2(320.0, 200.0);
		if (lo.x < uEdgeBlack.x || lo.y < uEdgeBlack.y || hi.x < uEdgeBlack.z || hi.y < uEdgeBlack.w)
			c = vec3(0.0);
		if (min(min(lo.x, lo.y), min(hi.x, hi.y)) < uEdgeBrown)
			c = vec3(0.259, 0.173, 0.129);
		if (vUv.x > uHot.x && vUv.x < uHot.z && vUv.y > uHot.y && vUv.y < uHot.w) {
			if (uGlow < -0.5) {
				// (0.91) La touche visée du clavier : bien éclairée, et un liseré doré de deux pixels
				vec2 edge = min(vUv - uHot.xy, uHot.zw - vUv) * uGameSize;
				c = mix(c, vec3(1.0, 0.86, 0.45), 0.50) + vec3(0.10, 0.07, 0.0);
				if (min(edge.x, edge.y) < 2.0)
					c = vec3(1.0, 0.85, 0.20);
			} else if (uGlow > 1.5) {
				// Simple encadré jaune, épais d'un pixel et demi du jeu
				vec2 edge = min(vUv - uHot.xy, uHot.zw - vUv) * uGameSize;
				if (min(edge.x, edge.y) < 1.5)
					c = vec3(1.0, 0.85, 0.20);
			} else {
				c = mix(c, vec3(1.0, 0.80, 0.40), 0.30) + vec3(0.06, 0.04, 0.0);
			}
		}
	}
	oColor = vec4(c * uAlpha, uAlpha);
}
)";

// Halo du mode cinéma : autour de l'écran courbe, une lueur douce des couleurs de ses bords, qui
// s'éteint dans le noir. aUvl : position dans l'écran (-1..1 à l'intérieur, au-delà dans le halo).
const char *kHaloVs = R"(
layout(location = 0) in vec3 aPos;
layout(location = 2) in vec3 aUvl;
uniform mat4 uViewProj;
out vec2 vP;
void main() {
	vP = aUvl.xy;
	gl_Position = uViewProj * vec4(aPos, 1.0);
}
)";

const char *kHaloFs = R"(
precision highp float;
uniform vec2 uHalf;    // demi-largeur (le long de la courbe) et demi-hauteur, en mètres
uniform float uReach;  // portée du halo, en mètres
uniform float uAlpha;
uniform vec3 uEdge[4]; // gauche, droite, haut, bas
uniform float uBandTop; // le haut de la zone de texte sous l'image (-1..1) ; -1 : pas de zone de texte
in vec2 vP;
out vec4 oColor;
void main() {
	float dx = max(abs(vP.x) - 1.0, 0.0) * uHalf.x;
	float dy = max(abs(vP.y) - 1.0, 0.0) * uHalf.y;
	float d = length(vec2(dx, dy));
	// Une lueur faible qui s'évanouit doucement jusqu'à rien (plus vive près du bord, elle faisait
	// comme une rangée de pixels allumée tout autour de l'image).
	float x = clamp(d / uReach, 0.0, 1.0);
	float f = 0.45 * exp(-1.5 * x) * (1.0 - x) * (1.0 - x);
	// Le bord le plus proche donne sa couleur (un mélange dans les coins).
	vec3 cx = vP.x < 0.0 ? uEdge[0] : uEdge[1];
	vec3 cy = vP.y > 0.0 ? uEdge[2] : uEdge[3];
	float wx = dx + 1e-4, wy = dy + 1e-4;
	vec3 c = (cx * wx + cy * wy) / (wx + wy);
	// (rien sous l'écran : les fenêtres du jeu y sont, la lueur y débordait)
	if (vP.y < -1.0) f = 0.0;
	// (ni autour de la zone de texte : à l'auberge, une lueur blanche l'entourait)
	if (vP.y < uBandTop) f *= clamp(1.0 - (uBandTop - vP.y) * 8.0, 0.0, 1.0);
	c *= f * 0.12 * uAlpha;
#ifdef MANUAL_SRGB
	c = pow(c, vec3(1.0 / 2.2));
#endif
	oColor = vec4(c, 0.0);
}
)";

const char *kFlatVs = R"(
layout(location = 0) in vec3 aPos;
uniform mat4 uMvp;
void main() {
	gl_Position = uMvp * vec4(aPos, 1.0);
}
)";

// (1.27) Les manettes du casque. (1.28) Reconnues, elles s'habillent comme les gants : la plaque de fer rivetée, la poignée de
// cuir et ses sangles cousues, le laiton pour ce qu'on enfonce ; les lettres restent celles de leur image. Sinon, telles que
// le casque les donne.
const char *kModelVs = R"(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;
layout(location = 3) in float aKind;
uniform mat4 uViewProj;
uniform mat4 uModel;
uniform vec3 uCamPos;
uniform float uSide;
uniform float uPress[7]; // (1.34.1) ce qu'on enfonce, de 0 à 1
uniform vec2 uStick;
uniform float uDressV;
out vec2 vUv;
out float vKind;
out vec3 vP, vN, vW, vWn;
vec3 turned(vec3 v, vec3 k, float a) { return v * cos(a) + cross(k, v) * sin(a) + k * dot(k, v) * (1.0 - cos(a)); }
void main() {
	vP = vec3(aPos.x * uSide, aPos.yz);
	vN = vec3(aNormal.x * uSide, aNormal.yz);
	// (1.34.1) Les pièces bougent en direct, dans le repère de la gauche : le joystick penche, la gâchette et le grip pivotent, les
	// boutons s'enfoncent.
	vec3 m = vP, n = vN;
	int kind = int(aKind + 0.5);
	if (uDressV > 0.5) {
		const vec3 up = vec3(0.0, 0.7915, -0.6112), top = vec3(0.0, -0.6112, -0.7915);
		if (kind == 1) {
			vec3 c = vec3(0.0123, -0.0233, -0.0387), k = vec3(-0.9814, -0.1094, -0.1580);
			m = c + turned(m - c, k, 0.3157 * uPress[1]);
			n = turned(n, k, 0.3157 * uPress[1]);
		} else if (kind == 2) {
			vec3 c = vec3(0.0109, 0.0132, -0.0248), k = vec3(0.0849, -0.9359, 0.3418);
			m = c + turned(m - c, k, 0.1390 * uPress[2]);
			n = turned(n, k, 0.1390 * uPress[2]);
		} else if (kind == 3) {
			vec2 s = vec2(uStick.x * uSide, uStick.y);
			float a = min(length(s), 1.0);
			vec3 c = vec3(-0.0089, -0.0087, -0.0269);
			if (a > 0.02) {
				vec3 k = normalize(cross(up, vec3(s.x, 0.0, 0.0) + top * s.y));
				m = c + turned(m - c, k, 0.35 * a);
				n = turned(n, k, 0.35 * a);
			}
			m -= up * 0.0010 * uPress[3];
		} else if (kind == 4 || kind == 5) {
			m -= up * 0.0011 * uPress[kind];
		}
	}
	m.x *= uSide;
	n.x *= uSide;
	vec4 p = uModel * vec4(m, 1.0);
	vW = uCamPos - p.xyz;
	vWn = mat3(uModel) * n;
	vUv = aUv;
	vKind = aKind;
	gl_Position = uViewProj * p;
}
)";

const char *kModelFs = R"(
precision highp float;
precision mediump sampler2DArray;
uniform sampler2D uTex;
uniform sampler2DArray uMat;
uniform vec2 uLayers;
uniform vec4 uColor;
uniform float uDress;
uniform float uPlate;
uniform float uCut; // (1.35) 1 : sa transparence compte
uniform float uLit[7];
uniform sampler2D uLetters;
uniform float uSideF;
in vec2 vUv;
in float vKind;
in vec3 vP, vN, vW, vWn;
out vec4 oColor;
vec3 lin(vec3 c) { return pow(c, vec3(2.2)); }
// (1.34.1) Un signe de l'image des lettres, posé à plat sur le plateau, autour d'un point : 1 sur l'encre.
float mark(vec3 at, float cell, float size) {
	vec3 d = vP - at;
	vec2 q = vec2(d.x * uSideF, -dot(d, vec3(0.0, -0.6112, -0.7915))) / (2.0 * size) + 0.5;
	if (q.x < 0.0 || q.x > 1.0 || q.y < 0.0 || q.y > 1.0)
		return 0.0;
	return textureLod(uLetters, vec2((cell + q.x) / 6.0, q.y), 0.0).a;
}
vec3 layer(vec2 uv, float l) {
	vec3 c = texture(uMat, vec3(uv, l)).rgb;
#ifdef MANUAL_SRGB
	c = lin(c);
#endif
	return c;
}
vec3 matter(float l, float k, vec3 n) {
	vec3 w = pow(abs(n), vec3(4.0));
	w /= w.x + w.y + w.z;
	return layer(vP.zy * k, l) * w.x + layer(vP.xz * k, l) * w.y + layer(vP.xy * k, l) * w.z;
}
void main() {
	vec4 t = texture(uTex, vUv) * uColor;
	if (uCut > 0.5 && t.a < 0.35)
		discard;
	vec3 n = length(vN) > 0.0001 ? normalize(vN) : vec3(0.0, 1.0, 0.0), wn = length(vWn) > 0.0001 ? normalize(vWn) : vec3(0.0, 1.0, 0.0);
	vec3 v = normalize(vW);
	if (uDress < 0.5) {
		oColor = vec4(t.rgb * (length(vN) > 0.0001 ? 0.68 + 0.34 * max(dot(wn, normalize(vW + vec3(0.0, 0.35, 0.0))), 0.0) : 1.0), 1.0);
		return;
	}
	vec3 src = t.rgb;
#ifdef MANUAL_SRGB
	src = lin(src);
#endif
	float lum = dot(src, vec3(0.33));
	// Le plan du plateau : h au-dessus de la paume, e le long de la poignée
	const vec3 up = vec3(0.0, 0.7915, -0.6112), along = vec3(0.0, 0.6112, 0.7915);
	float h = dot(vP, up), e = dot(vP, along), facing = dot(n, up);
	int kind = int(vKind + 0.5);
	vec3 leather = matter(uLayers.x, 26.0, n) * lin(vec3(0.47, 0.265, 0.145));
	vec3 dark = matter(uLayers.x, 26.0, n) * lin(vec3(0.33, 0.20, 0.125));
	vec3 steel = matter(uLayers.y, 16.0, n) * lin(vec3(0.42, 0.42, 0.43));
	vec3 brass = matter(uLayers.y, 14.0, n) * lin(vec3(0.90, 0.66, 0.31));
	const vec3 ink = vec3(0.012, 0.007, 0.004);
	float letter = smoothstep(0.10, 0.28, lum) * step(0.94, facing);
	float menu = length(vec2(vP.x + 0.0118, e + 0.0075)); // (le bouton menu fait partie du plateau)
	vec3 c = leather;
	float metal = 0.0, lit = uLit[kind];
	if (kind == 1 || kind == 2) {
		c = brass;
		metal = 1.0;
	} else if (kind == 3) {
		c = dark * 0.9;
	} else if (kind == 4 || kind == 5) {
		letter = facing > 0.7 ? (kind == 4 ? mark(vec3(0.0020, 0.0085, -0.0180), uSideF > 0.0 ? 2.0 : 0.0, 0.0040) : mark(vec3(0.0130, 0.0005, -0.0280), uSideF > 0.0 ? 3.0 : 1.0, 0.0040)) : 0.0;
		c = mix(vec3(0.016, 0.016, 0.018), vec3(0.80, 0.78, 0.72), letter); // (1.34.1 : noir et lisse, comme le vrai bouton ; sa lettre, claire, est posée dessus)
		metal = 0.6;
	} else if (h > 0.0125) {
		// (1.36) Le dessus : une seule matière, sertie de filets de laiton.
		vec2 f = vec2(vP.x - 0.0040, e + 0.0163), st = vec2(vP.x + 0.0090, e + 0.0265);
		float r = length(f), well = length(st), px = max(fwidth(vP.x) + fwidth(e), 0.00012);
		float bL = length(vec2(vP.x - 0.0020, e + 0.0091)), bU = length(vec2(vP.x - 0.0130, e + 0.0219));
		float th = atan(f.y, f.x), ts = atan(st.y, st.x), keep = min(min(bL - 0.0068, bU - 0.0068), menu - 0.0068);
		float line = 0.0; // (le laiton, de 0 à 1)
		#define FILET(x, w) (1.0 - smoothstep((w) - px * 0.5, (w) + px * 0.5, abs(x)))
		vec3 top;
		float shine = 0.0;
		if (uPlate < 0.5) { // l'orfèvre : un acier bleui, poli, gravé de rosaces
			top = vec3(0.030, 0.040, 0.062) * (0.8 + 0.35 * layer(vP.xz * 16.0, uLayers.y).r);
			shine = 1.0;
			float free = smoothstep(0.0, 0.0008, keep);
			line = max(line, FILET(r - 0.0268, 0.00045));
			line = max(line, 0.75 * free * FILET(r - (0.0247 + 0.0009 * cos(18.0 * th)), 0.00020) * step(0.0142, well));
			line = max(line, 0.75 * free * FILET(r - (0.0247 - 0.0009 * cos(18.0 * th)), 0.00020) * step(0.0142, well));
			line = max(line, 0.75 * free * FILET(well - (0.0121 + 0.0010 * cos(12.0 * ts)), 0.00020));
			line = max(line, 0.75 * free * FILET(well - (0.0121 - 0.0010 * cos(12.0 * ts)), 0.00020));
		} else if (uPlate < 1.5) { // le sellier : un cuir sombre tendu, cousu, bordé d'un jonc de laiton
			top = matter(uLayers.x, 20.0, n) * lin(vec3(0.30, 0.17, 0.11));
			line = max(line, FILET(r - 0.0275, 0.00055));
			float seam = FILET(r - 0.0252, 0.00030) * step(0.35, fract(th * 9.0)) * step(0.0115, well) * step(0.0, keep);
			top *= 1.0 - 0.45 * FILET(r - 0.0252, 0.0009);
			top = mix(top, lin(vec3(0.80, 0.68, 0.48)), seam);
		} else { // l'ébéniste : un noyer verni, marqueté d'un double filet
			float ring = vP.x * 1.0 + 0.0016 * sin(e * 210.0) + 0.0009 * sin(e * 530.0 + vP.x * 300.0);
			float grain = 0.5 + 0.5 * sin(ring * 2100.0), fine = 0.5 + 0.5 * sin(ring * 11000.0 + e * 90.0);
			top = mix(lin(vec3(0.27, 0.145, 0.075)), lin(vec3(0.43, 0.245, 0.125)), 0.38 * grain + 0.14 * fine);
			shine = 0.6;
			line = max(line, FILET(r - 0.0270, 0.00040));
			line = max(line, 0.8 * FILET(r - 0.0254, 0.00018) * step(0.0112, well) * step(0.0, keep));
		}
		line = max(line, FILET(well - 0.0092, 0.00060));
		line = max(line, FILET(bL - 0.0057, 0.00038));
		line = max(line, FILET(bU - 0.0057, 0.00038));
		c = mix(top, brass, line);
		c *= 1.0 - 0.45 * (1.0 - smoothstep(0.0, 0.0009, abs(well - 0.0102))) * (1.0 - line);
		metal = max(line, shine);
		if (well < 0.0086) {
			c = dark * 0.5;
			metal = 0.0;
		}
		if (menu < 0.0058) { // menu à gauche, accueil à droite : de vrais boutons, comme les autres
			lit = uLit[6];
			letter = mark(vec3(-0.0118, 0.0101, -0.0172), uSideF > 0.0 ? 4.0 : 5.0, 0.0034);
			c = mix(vec3(0.016, 0.016, 0.018) * (1.0 + 1.6 * smoothstep(0.0034, 0.0046, menu)), vec3(0.80, 0.78, 0.72), letter);
			c = mix(c, brass, FILET(menu - 0.0052, 0.00045));
			metal = 0.6;
		}
	} else {
		// deux sangles, comme aux doigts et au poignet du gant, cousues de clair
		float d = min(abs(vP.z - 0.034 + vP.y * 0.25), abs(vP.z - 0.056 + vP.y * 0.15));
		c = d < 0.0032 ? dark * 0.75 : leather;
		c *= 1.0 - 0.55 * (1.0 - smoothstep(0.0, 0.0009, abs(d - 0.0034)));
		if (abs(d - 0.0024) < 0.00028 && fract(atan(vP.y + 0.004, vP.x - 0.004) * 9.0) > 0.45)
			c = lin(vec3(0.72, 0.60, 0.42)) * 0.8;
		c *= mix(0.55, 1.0, smoothstep(0.25, 0.85, lum)); // (les creux dessinés dans l'image d'origine)
	}
	vec3 l1 = normalize(vec3(-0.45, 0.85, 0.55)), l2 = normalize(vec3(0.8, 0.1, 0.5));
	float dif = 0.42 + 0.95 * max(dot(wn, l1), 0.0) + 0.30 * max(dot(wn, l2), 0.0) + 0.25 * max(dot(wn, v), 0.0);
	float sp = pow(max(dot(wn, normalize(l1 + v)), 0.0), 26.0);
	c = c * dif * vec3(1.06, 1.0, 0.90) + c * sp * (metal > 0.5 ? 2.2 : 0.35);
	c = c * (1.0 + c * 0.16) / (1.0 + c) * 1.45;
	// Enfoncé : il rougeoie, sa lettre reste sombre
	c = mix(c, (0.55 + 0.45 * max(dot(wn, v), 0.0)) * vec3(1.0, 0.22, 0.03) * (1.0 - 0.9 * letter * step(3.5, vKind)), 0.85 * lit);
#ifdef MANUAL_SRGB
	c = pow(c, vec3(1.0 / 2.2));
#endif
	oColor = vec4(c, 1.0);
}
)";

const char *kFlatFs = R"(
precision mediump float;
uniform vec4 uColor;
out vec4 oColor;
void main() {
	oColor = uColor;
}
)";

// La vignette (le confort) : les bords de la vue assombris pendant un pas ou un virage. Le quad
// couvre tout l'œil ; la distance au centre du regard se mesure en tangente de l'angle (uProj : les
// termes de la projection, champ de vision asymétrique compris).
const char *kVignetteVs = R"(
layout(location = 0) in vec3 aPos;
out vec2 vNdc;
void main() {
	vNdc = aPos.xy;
	gl_Position = vec4(aPos.xy, 0.0, 1.0);
}
)";

// (1.16) Le voile du mode cinéma quand le donjon reste deviné autour de la scène : opaque contre l'image, puis
// de moins en moins en s'en éloignant (un angle), sans jamais laisser passer plus que uAround.
const char *kVeilFs = R"(
precision highp float;
uniform vec4 uProj;
uniform mat3 uToScreen; // de l'œil au repère de l'écran courbe
uniform vec4 uHalf;     // demi-angles de l'image (large, haut), début et fin de la montée
uniform vec4 uColor;    // la teinte du noir, la part visible au plus
uniform float uCine;    // le mode cinéma qui vient (0..1)
in vec2 vNdc;
out vec4 oColor;
void main() {
	vec3 d = normalize(uToScreen * vec3((vNdc.x + uProj.z) / uProj.x, (vNdc.y + uProj.w) / uProj.y, -1.0));
	vec2 a = abs(vec2(atan(d.x, -d.z), asin(clamp(d.y, -1.0, 1.0))));
	float away = length(max(a - uHalf.xy, vec2(0.0)));
	float open = uColor.a * smoothstep(uHalf.z, uHalf.w, away);
	oColor = vec4(uColor.rgb, uCine * (1.0 - open));
}
)";

const char *kVignetteFs = R"(
precision mediump float;
uniform vec4 uProj;   // m[0], m[5], m[8], m[9]
uniform vec3 uVig;    // force, bord intérieur, bord extérieur (tangentes)
uniform vec3 uVigColor; // (noir ; rouge pour un coup dans le dos)
in vec2 vNdc;
out vec4 oColor;
void main() {
	vec2 t = vec2((vNdc.x + uProj.z) / uProj.x, (vNdc.y + uProj.w) / uProj.y);
	float a = smoothstep(uVig.y, uVig.z, length(t)) * uVig.x;
	oColor = vec4(uVigColor, a);
}
)";

GLuint link(const char *vs, const char *fs, bool manualSrgb) {
	std::string head = "#version 300 es\n";
	if (manualSrgb)
		head += "#define MANUAL_SRGB 1\n";
	return glslLink(head + vs, head + fs, [](const char *what, const char *log) { SCENE_LOG("erreur de %s : %s", what, log); });
}

struct GlMesh {
	GLuint vao = 0, vbo = 0;
	GLsizei count = 0;
};

void setupLitMesh(GlMesh &m) {
	glGenVertexArrays(1, &m.vao);
	glGenBuffers(1, &m.vbo);
	glBindVertexArray(m.vao);
	glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
	const GLsizei stride = (GLsizei)sizeof(Vertex);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (const void *)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (const void *)12);
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, (const void *)24);
	glEnableVertexAttribArray(3);
	glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, (const void *)36);
	glEnableVertexAttribArray(4);
	glVertexAttribPointer(4, 4, GL_UNSIGNED_BYTE, GL_TRUE, stride, (const void *)40);
	glBindVertexArray(0);
}

void uploadLitMesh(GlMesh &m, const std::vector<Vertex> &verts, GLenum usage) {
	glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts.size() * sizeof(Vertex)), verts.empty() ? nullptr : verts.data(), usage);
	m.count = (GLsizei)verts.size();
}

void setupFxMesh(GlMesh &m) {
	glGenVertexArrays(1, &m.vao);
	glGenBuffers(1, &m.vbo);
	glBindVertexArray(m.vao);
	glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
	const GLsizei stride = (GLsizei)sizeof(FxVertex);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (const void *)0);
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, (const void *)12);
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (const void *)20);
	glEnableVertexAttribArray(3);
	glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, (const void *)28);
	glEnableVertexAttribArray(4);
	glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, stride, (const void *)44);
	glBindVertexArray(0);
}

float hash01(uint32_t x) {
	x ^= x >> 16;
	x *= 0x7feb352dU;
	x ^= x >> 15;
	x *= 0x846ca68bU;
	x ^= x >> 16;
	return (float)(x & 0xFFFFFF) / 16777216.0f;
}

// Tâche de fond : calcul des textures procédurales.
struct TexJob {
	std::thread thread;
	std::atomic<bool> done{false};
	int theme = 0;
	std::vector<int> layers;
	std::vector<std::vector<uint8_t>> pixels;
};

} // namespace

struct Scene::Impl {
	bool srgb = true;
	const Dungeon *dungeon = nullptr;
	GLuint litProgram = 0, fxProgram = 0, crtProgram = 0, flatProgram = 0, panelProgram = 0, haloProgram = 0, vignetteProgram = 0, veilProgram = 0;
	GLint veilProj = -1, veilToScreen = -1, veilHalf = -1, veilColor = -1, veilCine = -1;
	GLint vigProj = -1, vigParams = -1, vigColor = -1;
	struct {
		GLint viewProj, half, reach, alpha, edge, bandTop;
	} halo;
	// Mode cinéma : l'écran courbe et son halo (reconstruits quand l'écran bouge), le voile noir.
	GlMesh cinemaMesh, cinemaBandMesh, haloMesh, fullMesh;
	float cinemaBandKey[4] = {0};
	float cinemaKey[12] = {0};
	bool manualSrgb = false;
	GLuint modelProgram = 0; // (1.27) les manettes
	struct ModelGl {
		GLuint vao = 0, vbo = 0, ibo = 0;
		std::vector<GLuint> tex;
		std::vector<Model3D::Part> parts;
	} controllers[2];
	GLuint whiteTex = 0;
	struct {
		GLint viewProj, game, gameSize, rect, border, alpha, hot, mode, glow, edgeBlack, edgeBrown, prev, prevMix, gamma, dim, fine;
	} panel;
	// Panneaux et poignées à dessiner pour l'image courante (triés du plus loin au plus près).
	struct PanelDraw {
		int first = 0, count = 0;
		float rect[4] = {0, 0, 1, 1}, border[2] = {0.01f, 0.01f}, alpha = 1.0f, hot[4] = {0, 0, 0, 0};
		float mode = 0.0f, glow = 0.0f, edgeBrown = 0.0f;
		bool onTop = false, game = false; // (game : l'image du jeu, éclaircie par la luminosité)
		int layer = 0;
		float light = 1.0f;
		GLuint texture = 0;
		float texSize[2] = {320, 200};
		float fine = 2.0f;
		int sharp = -1;
		Vec3 center = {0, 0, 0};
	};
	std::vector<PanelDraw> panelDraws;
	float frameAspect = 0.75f;
	float keepFrameAspect = 0.0f;
	bool frameCurved = false;
	double lastRebuild = -1.0;
	Mat4 holeMat;
	RoomOptions roomOptions;
	bool roomDirty = false;
	struct {
		GLint viewProj, model, lightPos, lightCol, ambSky, ambGround, camPos, tex, exposure, fade, alphaMode;
	} lit;
	struct {
		GLint viewProj, camRight, camUp, camPos, time, fade;
	} fx;
	struct {
		GLint viewProj, model, camPos, game, gameSize, time, hasGame, gamma;
	} crt;
	struct {
		GLint mvp, color;
	} flat;

	GLuint texArray = 0;
	bool texturesReady = false;
	double readyTime = -1.0;
	TexJob *job = nullptr;
	int loadedTheme = -1;

	GlMesh roomSolid, roomAlpha, frameMesh, keepFrameMesh, crtBody, crtGlass, dynMesh, fxMesh, holeMesh, panelMesh;
	RoomInfo roomInfo;

	// État préparé pour l'image courante
	float lightPos[kMaxLights * 4];
	float lightCol[kMaxLights * 3];
	float ambSky[3], ambGround[3];
	Mat4 roomMat, screenMat;
	float fade = 0.0f;
	MeshBuilder dynBuilder;
	FxBuilder fxBuilder;
	int fxAmbientCount = 0;

	void startJob(int theme, bool all);
	void finishJob();
	void rebuildRoom();
	void panelUniforms(const PanelDraw &pd, float gamma);
	void buildFx(const SceneState &s);
};

void Scene::Impl::startJob(int theme, bool all) {
	job = new TexJob();
	job->theme = theme;
	for (int l = 0; l < kTexProcCount; l++)
		if (all || layerDependsOnTheme(l))
			job->layers.push_back(l);
	job->pixels.resize(job->layers.size());
	TexJob *j = job;
	job->thread = std::thread([j]() {
		for (size_t i = 0; i < j->layers.size(); i++) {
			j->pixels[i].resize((size_t)kTexSize * kTexSize * 4);
			generateTexture(j->layers[i], j->theme, j->pixels[i].data());
		}
		j->done.store(true);
	});
}

void Scene::Impl::finishJob() {
	job->thread.join();
	glBindTexture(GL_TEXTURE_2D_ARRAY, texArray);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	for (size_t i = 0; i < job->layers.size(); i++)
		glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, job->layers[i], kTexSize, kTexSize, 1, GL_RGBA, GL_UNSIGNED_BYTE, job->pixels[i].data());
	glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	loadedTheme = job->theme;
	delete job;
	job = nullptr;

	rebuildRoom();
}

void Scene::Impl::rebuildRoom() {
	MeshBuilder solid, alpha;
	buildRoom(solid, alpha, roomInfo, loadedTheme, roomOptions);
	uploadLitMesh(roomSolid, solid.verts, GL_STATIC_DRAW);
	uploadLitMesh(roomAlpha, alpha.verts, GL_STATIC_DRAW);
	roomDirty = false;
	SCENE_LOG("décor prêt (thème %s, %d sommets)", themeInfo(loadedTheme).name, (int)solid.verts.size());
}

// Copie une image du joueur dans deux couches du tableau de textures (moitié gauche, moitié droite).
void Scene::setImage(int slot, const unsigned char *rgba, int w, int h) {
	if (slot < 0 || slot > 5 || !rgba || w < 2 || h < 2 || !d->texArray)
		return;
	const int base = kTexImgWindowA + slot * 2;
	const int N = kTexSize;
	const float m = kImgMargin;
	std::vector<uint8_t> px((size_t)N * N * 4);
	glBindTexture(GL_TEXTURE_2D_ARRAY, d->texArray);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	for (int half = 0; half < 2; half++) {
		for (int y = 0; y < N; y++) {
			float sv = (((float)y + 0.5f) / (float)N - m) / (1.0f - 2.0f * m);
			float fy = clampf((1.0f - sv) * (float)h - 0.5f, 0.0f, (float)(h - 1));
			int y0 = (int)fy, y1 = y0 + 1 < h ? y0 + 1 : y0;
			float ty = fy - (float)y0;
			for (int x = 0; x < N; x++) {
				float su = (((float)x + 0.5f) / (float)N - m) / (1.0f - 2.0f * m);
				float fx = clampf(((float)half + su) * 0.5f * (float)w - 0.5f, 0.0f, (float)(w - 1));
				int x0 = (int)fx, x1 = x0 + 1 < w ? x0 + 1 : x0;
				float tx = fx - (float)x0;
				const unsigned char *p00 = rgba + ((size_t)y0 * w + x0) * 4, *p10 = rgba + ((size_t)y0 * w + x1) * 4;
				const unsigned char *p01 = rgba + ((size_t)y1 * w + x0) * 4, *p11 = rgba + ((size_t)y1 * w + x1) * 4;
				uint8_t *o = &px[((size_t)y * N + x) * 4];
				for (int k = 0; k < 3; k++) {
					float top = (float)p00[k] + ((float)p10[k] - (float)p00[k]) * tx;
					float bot = (float)p01[k] + ((float)p11[k] - (float)p01[k]) * tx;
					o[k] = (uint8_t)(top + (bot - top) * ty + 0.5f);
				}
				o[3] = 0; // couleur propre : jamais teintée par le sommet
			}
		}
		glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, base + half, N, N, 1, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
	}
	glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	float aspect = (float)w / (float)h;
	if (slot == 0) {
		d->roomOptions.windowImage = true;
		d->roomOptions.windowAspect = aspect;
	} else if (slot >= 2) {
		d->roomOptions.paintingImage[slot - 2] = true;
		d->roomOptions.paintingAspect[slot - 2] = aspect;
	} else {
		d->roomOptions.portraitImage = true;
		d->roomOptions.portraitAspect = aspect;
	}
	d->roomDirty = true;
	SCENE_LOG("image du joueur %d : %d x %d", slot, w, h);
}

Scene::Scene() : d(new Impl()) {}

Scene::~Scene() {
	if (d->job) {
		d->job->thread.join();
		delete d->job;
	}
	delete d;
}

// (1.27) Le modèle d'une manette, tel que le casque le donne (0 : la gauche).
void Scene::setController(int hand, const Model3D &model) {
	Impl::ModelGl &m = d->controllers[hand ? 1 : 0];
	if (!m.vao) {
		glGenVertexArrays(1, &m.vao);
		glGenBuffers(1, &m.vbo);
		glGenBuffers(1, &m.ibo);
	}
	if (!m.tex.empty())
		glDeleteTextures((GLsizei)m.tex.size(), m.tex.data());
	auto upload = [&](const uint8_t *px, int w, int h) {
		GLuint t = 0;
		glGenTextures(1, &t);
		glBindTexture(GL_TEXTURE_2D, t);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glTexImage2D(GL_TEXTURE_2D, 0, d->manualSrgb ? GL_RGBA8 : GL_SRGB8_ALPHA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
		glGenerateMipmap(GL_TEXTURE_2D);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glBindTexture(GL_TEXTURE_2D, 0);
		return t;
	};
	static const uint8_t white[4] = {255, 255, 255, 255};
	if (!d->whiteTex)
		d->whiteTex = upload(white, 1, 1);
	m.tex.assign(model.images.size(), 0);
	for (size_t i = 0; i < model.images.size(); i++)
		if (!model.images[i].rgba.empty())
			m.tex[i] = upload(model.images[i].rgba.data(), model.images[i].w, model.images[i].h);
	m.parts = model.parts;
	glBindVertexArray(m.vao);
	glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(model.verts.size() * sizeof(Model3D::Vert)), model.verts.data(), GL_STATIC_DRAW);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.ibo);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(model.index.size() * 4), model.index.data(), GL_STATIC_DRAW);
	static const int sizes[4] = {3, 3, 2, 1};
	size_t at = 0;
	for (int k = 0; k < 4; k++) {
		glEnableVertexAttribArray((GLuint)k);
		glVertexAttribPointer((GLuint)k, sizes[k], GL_FLOAT, GL_FALSE, sizeof(Model3D::Vert), (const void *)(at * sizeof(float)));
		at += (size_t)sizes[k];
	}
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

void Scene::setDungeon(const Dungeon *dungeon) {
	d->dungeon = dungeon;
}

bool Scene::ready() const {
	return d->texturesReady;
}

bool Scene::init(bool srgbTarget) {
	d->srgb = srgbTarget;
	bool manual = !srgbTarget;
	d->manualSrgb = manual;
	d->litProgram = link(kLitVs, kLitFs, manual);
	d->fxProgram = link(kFxVs, kFxFs, manual);
	d->crtProgram = link(kCrtVs, kCrtFs, manual);
	d->flatProgram = link(kFlatVs, kFlatFs, false);
	d->modelProgram = link(kModelVs, kModelFs, manual);
	d->vignetteProgram = link(kVignetteVs, kVignetteFs, false);
	d->veilProgram = link(kVignetteVs, kVeilFs, false);
	d->veilProj = glGetUniformLocation(d->veilProgram, "uProj");
	d->veilToScreen = glGetUniformLocation(d->veilProgram, "uToScreen");
	d->veilHalf = glGetUniformLocation(d->veilProgram, "uHalf");
	d->veilColor = glGetUniformLocation(d->veilProgram, "uColor");
	d->veilCine = glGetUniformLocation(d->veilProgram, "uCine");
	d->vigProj = glGetUniformLocation(d->vignetteProgram, "uProj");
	d->vigParams = glGetUniformLocation(d->vignetteProgram, "uVig");
	d->vigColor = glGetUniformLocation(d->vignetteProgram, "uVigColor");
	// L'image du jeu et la destination ont le même encodage : pas de conversion à faire.
	d->panelProgram = link(kPanelVs, kPanelFs, false);
	d->panel.viewProj = glGetUniformLocation(d->panelProgram, "uViewProj");
	d->panel.game = glGetUniformLocation(d->panelProgram, "uGame");
	d->panel.gameSize = glGetUniformLocation(d->panelProgram, "uGameSize");
	d->panel.rect = glGetUniformLocation(d->panelProgram, "uRect");
	d->panel.border = glGetUniformLocation(d->panelProgram, "uBorder");
	d->panel.alpha = glGetUniformLocation(d->panelProgram, "uAlpha");
	d->panel.hot = glGetUniformLocation(d->panelProgram, "uHot");
	d->panel.mode = glGetUniformLocation(d->panelProgram, "uMode");
	d->panel.glow = glGetUniformLocation(d->panelProgram, "uGlow");
	d->panel.edgeBlack = glGetUniformLocation(d->panelProgram, "uEdgeBlack");
	d->panel.edgeBrown = glGetUniformLocation(d->panelProgram, "uEdgeBrown");
	d->panel.fine = glGetUniformLocation(d->panelProgram, "uFine");
	d->panel.prev = glGetUniformLocation(d->panelProgram, "uPrev");
	d->panel.prevMix = glGetUniformLocation(d->panelProgram, "uPrevMix");
	d->panel.gamma = glGetUniformLocation(d->panelProgram, "uGamma");
	d->panel.dim = glGetUniformLocation(d->panelProgram, "uDim");
	d->haloProgram = link(kHaloVs, kHaloFs, manual);
	d->halo.viewProj = glGetUniformLocation(d->haloProgram, "uViewProj");
	d->halo.half = glGetUniformLocation(d->haloProgram, "uHalf");
	d->halo.reach = glGetUniformLocation(d->haloProgram, "uReach");
	d->halo.alpha = glGetUniformLocation(d->haloProgram, "uAlpha");
	d->halo.edge = glGetUniformLocation(d->haloProgram, "uEdge");
	d->halo.bandTop = glGetUniformLocation(d->haloProgram, "uBandTop");
	d->lit.viewProj = glGetUniformLocation(d->litProgram, "uViewProj");
	d->lit.model = glGetUniformLocation(d->litProgram, "uModel");
	d->lit.lightPos = glGetUniformLocation(d->litProgram, "uLightPos");
	d->lit.lightCol = glGetUniformLocation(d->litProgram, "uLightCol");
	d->lit.ambSky = glGetUniformLocation(d->litProgram, "uAmbSky");
	d->lit.ambGround = glGetUniformLocation(d->litProgram, "uAmbGround");
	d->lit.camPos = glGetUniformLocation(d->litProgram, "uCamPos");
	d->lit.tex = glGetUniformLocation(d->litProgram, "uTex");
	d->lit.exposure = glGetUniformLocation(d->litProgram, "uExposure");
	d->lit.fade = glGetUniformLocation(d->litProgram, "uFade");
	d->lit.alphaMode = glGetUniformLocation(d->litProgram, "uAlphaMode");
	d->fx.viewProj = glGetUniformLocation(d->fxProgram, "uViewProj");
	d->fx.camRight = glGetUniformLocation(d->fxProgram, "uCamRight");
	d->fx.camUp = glGetUniformLocation(d->fxProgram, "uCamUp");
	d->fx.camPos = glGetUniformLocation(d->fxProgram, "uCamPos");
	d->fx.time = glGetUniformLocation(d->fxProgram, "uTime");
	d->fx.fade = glGetUniformLocation(d->fxProgram, "uFade");
	d->crt.viewProj = glGetUniformLocation(d->crtProgram, "uViewProj");
	d->crt.model = glGetUniformLocation(d->crtProgram, "uModel");
	d->crt.camPos = glGetUniformLocation(d->crtProgram, "uCamPos");
	d->crt.game = glGetUniformLocation(d->crtProgram, "uGame");
	d->crt.gameSize = glGetUniformLocation(d->crtProgram, "uGameSize");
	d->crt.time = glGetUniformLocation(d->crtProgram, "uTime");
	d->crt.hasGame = glGetUniformLocation(d->crtProgram, "uHasGame");
	d->crt.gamma = glGetUniformLocation(d->crtProgram, "uGamma");
	d->flat.mvp = glGetUniformLocation(d->flatProgram, "uMvp");
	d->flat.color = glGetUniformLocation(d->flatProgram, "uColor");

	// Tableau de textures, rempli plus tard par la tâche de fond.
	glGenTextures(1, &d->texArray);
	glBindTexture(GL_TEXTURE_2D_ARRAY, d->texArray);
	int levels = 1;
	for (int s = kTexSize; s > 1; s >>= 1)
		levels++;
	glTexStorage3D(GL_TEXTURE_2D_ARRAY, levels, srgbTarget ? GL_SRGB8_ALPHA8 : GL_RGBA8, kTexSize, kTexSize, kTexCount);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
	const char *ext = (const char *)glGetString(GL_EXTENSIONS);
	if (ext && strstr(ext, "texture_filter_anisotropic"))
		glTexParameterf(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_ANISOTROPY_EXT, 4.0f);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);

	setupLitMesh(d->roomSolid);
	setupLitMesh(d->roomAlpha);
	setupLitMesh(d->frameMesh);
	setupLitMesh(d->keepFrameMesh);
	setupLitMesh(d->crtBody);
	setupLitMesh(d->crtGlass);
	setupLitMesh(d->dynMesh);
	setupLitMesh(d->panelMesh);
	setupLitMesh(d->cinemaMesh);
	setupLitMesh(d->cinemaBandMesh);
	setupLitMesh(d->haloMesh);
	setupFxMesh(d->fxMesh);

	MeshBuilder frame, body, glass;
	buildScreenFrame(frame, d->frameAspect);
	uploadLitMesh(d->frameMesh, frame.verts, GL_STATIC_DRAW);
	buildCrt(body, glass);
	uploadLitMesh(d->crtBody, body.verts, GL_STATIC_DRAW);
	uploadLitMesh(d->crtGlass, glass.verts, GL_STATIC_DRAW);

	// Rectangle de l'écran (largeur 1, hauteur 0,75) pour « percer » le décor.
	const float hole[] = {-0.5f, -0.375f, 0, 0.5f, -0.375f, 0, 0.5f, 0.375f, 0, -0.5f, -0.375f, 0, 0.5f, 0.375f, 0, -0.5f, 0.375f, 0};
	glGenVertexArrays(1, &d->holeMesh.vao);
	glGenBuffers(1, &d->holeMesh.vbo);
	glBindVertexArray(d->holeMesh.vao);
	glBindBuffer(GL_ARRAY_BUFFER, d->holeMesh.vbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(hole), hole, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, nullptr);
	glBindVertexArray(0);
	d->holeMesh.count = 6;
	// Tout l'écran du casque (le voile noir du mode cinéma)
	const float full[] = {-1, -1, 0, 1, -1, 0, 1, 1, 0, -1, -1, 0, 1, 1, 0, -1, 1, 0};
	glGenVertexArrays(1, &d->fullMesh.vao);
	glGenBuffers(1, &d->fullMesh.vbo);
	glBindVertexArray(d->fullMesh.vao);
	glBindBuffer(GL_ARRAY_BUFFER, d->fullMesh.vbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(full), full, GL_STATIC_DRAW);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, nullptr);
	glBindVertexArray(0);
	d->fullMesh.count = 6;

	d->startJob(0, true);
	return true;
}

void Scene::Impl::buildFx(const SceneState &s) {
	FxBuilder &fx = fxBuilder;
	fx.verts.clear();
	const float t = (float)s.time;
	const ThemeInfo &th = themeInfo(loadedTheme < 0 ? 0 : loadedTheme);
	Vec3 screenN = rotate(s.screenRot, {0, 0, 1});

	if (isLibraryEnv(s.environment) && texturesReady) {
		auto toWorld = [&](Vec3 p) { return transformPoint(roomMat, p); };
		// Ombres de contact
		for (const RoomShadow &sh : roomInfo.shadows) {
			const float col[4] = {0, 0, 0, sh.strength};
			Vec3 c = sh.pos;
			fx.quad(toWorld(c + Vec3{-sh.sx, 0, sh.sz}), toWorld(c + Vec3{sh.sx, 0, sh.sz}), toWorld(c + Vec3{sh.sx, 0, -sh.sz}),
			        toWorld(c + Vec3{-sh.sx, 0, -sh.sz}), col, kFxShadow);
		}
		// Tache de lumière de la fenêtre sur le plancher
		{
			float wz = roomInfo.windowCenter.z;
			const float col[4] = {th.windowLight[0], th.windowLight[1], th.windowLight[2], 0.20f};
			fx.quad(toWorld({-kRoomHalfX + 0.2f, 0.014f, wz + 0.80f}), toWorld({-kRoomHalfX + 2.5f, 0.014f, wz + 1.15f}),
			        toWorld({-kRoomHalfX + 2.5f, 0.014f, wz - 1.15f}), toWorld({-kRoomHalfX + 0.2f, 0.014f, wz - 0.80f}), col, kFxSoftRect);
		}
		// Feu de cheminée
		{
			Vec3 f = roomInfo.firePos;
			const float tint[4] = {th.fireTint[0], th.fireTint[1], th.fireTint[2], 1.0f};
			fx.sprite(toWorld(f + Vec3{0.00f, 0.30f, -0.14f}), 0.50f, 0.66f, tint, kFxFlame, 2, 0.13f);
			fx.sprite(toWorld(f + Vec3{0.05f, 0.25f, 0.12f}), 0.46f, 0.56f, tint, kFxFlame, 2, 0.57f);
			fx.sprite(toWorld(f + Vec3{-0.05f, 0.21f, 0.00f}), 0.40f, 0.46f, tint, kFxFlame, 2, 0.91f);
			float pulse = 0.85f + 0.15f * sinf(t * 9.0f) * sinf(t * 5.3f);
			const float glow[4] = {1.0f * th.fireTint[0], 0.45f * th.fireTint[1], 0.12f * th.fireTint[2], 0.50f * pulse};
			fx.sprite(toWorld(f + Vec3{-0.05f, 0.25f, 0.0f}), 1.9f, 1.6f, glow, kFxGlow, 1);
		}
		// Bougies
		for (size_t i = 0; i < roomInfo.candleFlames.size(); i++) {
			Vec3 p = toWorld(roomInfo.candleFlames[i]);
			float ph = hash01((uint32_t)i * 977u + 13u);
			const float white[4] = {1.0f, 0.95f, 0.85f, 1.0f};
			fx.sprite(p, 0.030f, 0.075f, white, kFxFlame, 2, ph);
			float pulse = 0.85f + 0.15f * sinf(t * (7.0f + 5.0f * ph) + ph * 20.0f);
			const float glow[4] = {1.0f, 0.62f, 0.25f, 0.34f * pulse};
			fx.sprite(p, 0.34f, 0.34f, glow, kFxGlow, 1);
		}
		// Fioles lumineuses
		for (const RoomGlow &g : roomInfo.glows) {
			const float col[4] = {g.color.x, g.color.y, g.color.z, 0.55f};
			fx.sprite(toWorld(g.pos), g.size, g.size, col, kFxGlow, 1);
		}
		// Particules : poussière dans la lumière, lucioles ou braises selon la zone
		Vec3 win = roomInfo.windowCenter + Vec3{0.9f, -0.5f, 0.0f};
		for (int i = 0; i < 70; i++) {
			uint32_t h = (uint32_t)i * 2654435761u;
			Vec3 base{mixf(-kRoomHalfX + 0.2f, kRoomHalfX - 0.2f, hash01(h + 1)), mixf(0.3f, kRoomHeight - 0.4f, hash01(h + 2)),
			          mixf(kRoomFrontZ + 0.2f, kRoomBackZ - 0.2f, hash01(h + 3))};
			if (i < 40)
				base = win + Vec3{(hash01(h + 4) - 0.3f) * 1.8f, (hash01(h + 5) - 0.5f) * 1.6f, (hash01(h + 6) - 0.5f) * 1.5f};
			Vec3 p = base + Vec3{sinf(t * 0.07f + hash01(h + 7) * 6.28f) * 0.30f, sinf(t * 0.05f + hash01(h + 8) * 6.28f) * 0.22f,
			                     cosf(t * 0.06f + hash01(h + 9) * 6.28f) * 0.30f};
			float dw = length(p - win);
			float lit = expf(-dw * dw / 1.4f);
			float tw = 0.6f + 0.4f * sinf(t * 1.3f + hash01(h + 10) * 6.28f);
			const float col[4] = {th.windowLight[0] + 0.05f, th.windowLight[1] + 0.04f, th.windowLight[2] + 0.03f, (0.10f + 0.9f * lit) * tw * 0.6f};
			fx.sprite(toWorld(p), 0.014f, 0.014f, col, kFxGlow, 1);
		}
		if (th.particles == 1) {
			for (int i = 0; i < 14; i++) {
				uint32_t h = (uint32_t)i * 40503u + 99u;
				Vec3 base = roomInfo.windowCenter + Vec3{0.3f + hash01(h + 1) * 2.6f, (hash01(h + 2) - 0.6f) * 1.6f, (hash01(h + 3) - 0.5f) * 3.0f};
				Vec3 p = base + Vec3{sinf(t * 0.31f + hash01(h + 4) * 6.28f) * 0.5f, sinf(t * 0.43f + hash01(h + 5) * 6.28f) * 0.3f,
				                     cosf(t * 0.27f + hash01(h + 6) * 6.28f) * 0.5f};
				float blink = powf(0.5f + 0.5f * sinf(t * (0.9f + hash01(h + 7)) + hash01(h + 8) * 6.28f), 3.0f);
				const float col[4] = {0.65f, 1.0f, 0.25f, 0.9f * blink};
				fx.sprite(toWorld(p), 0.05f, 0.05f, col, kFxGlow, 1);
			}
		} else if (th.particles == 2) {
			for (int i = 0; i < 18; i++) {
				uint32_t h = (uint32_t)i * 7919u + 5u;
				float life = fmodf(t * (0.10f + 0.10f * hash01(h + 1)) + hash01(h + 2), 1.0f);
				Vec3 p = roomInfo.firePos + Vec3{-0.15f - life * 0.5f + sinf(t + hash01(h + 3) * 6.28f) * 0.1f, 0.2f + life * 1.5f,
				                                 (hash01(h + 4) - 0.5f) * 0.8f + sinf(t * 0.7f + hash01(h + 5) * 6.28f) * 0.15f};
				const float col[4] = {1.0f, 0.42f, 0.08f, (1.0f - life) * 0.9f};
				fx.sprite(toWorld(p), 0.022f, 0.022f, col, kFxGlow, 1);
			}
		}
		// Aura de l'écran magique
		{
			const float col[4] = {s.screenGlow.x + 0.02f, s.screenGlow.y + 0.02f, s.screenGlow.z + 0.03f, 0.10f};
			fx.sprite(s.screenPos - screenN * 0.04f, s.screenWidth * 2.1f, s.screenWidth * 1.75f, col, kFxGlow, 1);
		}
	}

	if (isCrtEnv(s.environment) && texturesReady) {
		Vec3 led = transformPoint(screenMat, crtLedPosition());
		const float col[4] = {0.2f, 1.0f, 0.3f, 0.5f};
		fx.sprite(led + screenN * 0.004f, 0.05f * s.screenWidth, 0.05f * s.screenWidth, col, kFxGlow, 1);
	}

	fxAmbientCount = (int)fx.verts.size(); // tout ce qui suit est dessiné par-dessus l'image du jeu
	// Pointeur : un filet de lumière qui part du bout de l'index, et une lueur là où il touche l'écran.
	for (int h = 0; h < 2; h++) {
		const HandState &hand = s.hands[h];
		if (!hand.visible || !hand.pointing)
			continue;
		Vec3 tip = hand.pos + rotate(hand.rot, gloveFingertip(h == 0, hand.trigger));
		Vec3 dir = rotate(hand.rot, {0, 0, -1});
		Vec3 start = tip + dir * 0.012f;
		// Court quand on vise l'écran ou un panneau (la lueur suffit) ; entier sinon, pour bien
		// voir où l'on vise et attraper les poignées.
		float len = s.pointerLong ? 3.5f : 0.34f;
		if (s.hitValid)
			len = fminf(len, fmaxf(0.02f, length(s.hit - start) * (s.pointerLong ? 1.0f : 0.9f)));
		Vec3 end = start + dir * len;
		Vec3 side = normalize(cross(dir, {0, 1, 0}));
		if (dot(side, side) < 0.5f)
			side = {1, 0, 0};
		Vec3 up = normalize(cross(side, dir));
		const float w = s.pointerLong ? 0.007f : 0.011f;
		const float col[4] = {1.0f, 0.82f, 0.45f, 0.55f + 0.45f * s.clickPulse};
		fx.quad(start - side * w, start + side * w, end + side * w, end - side * w, col, kFxBeam);
		fx.quad(start - up * w, start + up * w, end + up * w, end - up * w, col, kFxBeam);
		const float spark[4] = {1.0f, 0.85f, 0.55f, 0.5f + 0.5f * s.clickPulse};
		fx.sprite(tip, 0.030f, 0.030f, spark, kFxGlow, 1);
	}
	// (Essai) La lame de lumière de celui qui est prêt à frapper ; elle s'éteint pendant sa recharge.
	if (s.bladeHand >= 0 && s.hands[s.bladeHand].visible) {
		const HandState &hand = s.hands[s.bladeHand];
		const Vec3 along = rotate(hand.rot, normalize(Vec3{0, 0.50f, -0.86f})), side = rotate(hand.rot, {1, 0, 0}), flat = cross(side, along);
		const Vec3 a = hand.pos + along * 0.06f, b = a + along * 0.62f;
		const float col[4] = {0.55f, 0.72f, 1.0f, 0.55f};
		if (s.bladeShoots) { // la flèche : une hampe fine, sa pointe, ses plumes, là où pointe la main
			const Vec3 d = rotate(hand.rot, {0, 0, -1}), v = rotate(hand.rot, {0, 1, 0}), t = hand.pos + d * 0.08f, e = t + d * 0.52f;
			const float shot[4] = {0.60f, 1.0f, 0.70f, 0.60f};
			for (const Vec3 &w : {side, v}) {
				fx.quad(t - w * 0.006f, t + w * 0.006f, e + w * 0.006f, e - w * 0.006f, shot, kFxBeam);
				fx.quad(e - w * 0.030f, e + w * 0.030f, e + d * 0.08f, e + d * 0.08f, shot, kFxBeam);
				fx.quad(t - w * 0.028f - d * 0.03f, t + w * 0.028f - d * 0.03f, t + w * 0.004f + d * 0.06f, t - w * 0.004f + d * 0.06f, shot, kFxBeam);
			}
		} else {
		fx.quad(a - flat * 0.022f, a + flat * 0.022f, b + flat * 0.012f, b - flat * 0.012f, col, kFxBeam);
		fx.quad(a - side * 0.012f, a + side * 0.012f, b + side * 0.006f, b - side * 0.006f, col, kFxBeam);
		fx.quad(a - side * 0.075f - along * 0.01f, a + side * 0.075f - along * 0.01f, a + side * 0.075f + along * 0.01f, a - side * 0.075f + along * 0.01f, col, kFxBeam);
		}
	}
	// La lumière du sort : plus grosse à chaque niveau, un point de plus au-dessus d'elle.
	if (s.orbHand >= 0 && s.hands[s.orbHand].visible) {
		const HandState &hand = s.hands[s.orbHand];
		const Vec3 at = hand.pos + rotate(hand.rot, Vec3{0, 0.02f, -0.13f}), side = rotate(hand.rot, {1, 0, 0}), up = rotate(hand.rot, {0, 1, 0});
		const float size = (0.10f + 0.055f * (float)s.orbLevel) * clampf(s.orbAge * 8.0f, 0.3f, 1.0f) * (1.0f + 0.06f * sinf((float)s.time * 9.0f));
		const float halo[4] = {0.40f, 0.60f, 1.0f, 0.80f}, core[4] = {1.0f, 1.0f, 1.0f, 0.95f};
		fx.sprite(at, size, size, halo, kFxGlow, 1);
		fx.sprite(at, size * 0.45f, size * 0.45f, core, kFxGlow, 1);
		for (int k = 0; k <= s.orbLevel; k++)
			fx.sprite(at + side * (((float)k - 0.5f * (float)s.orbLevel) * 0.028f) + up * (0.035f + size * 0.32f), 0.022f, 0.022f, core, kFxGlow, 1);
	}
	if (s.hitValid) {
		Vec3 sx = rotate(s.screenRot, {1, 0, 0}), sy = rotate(s.screenRot, {0, 1, 0});
		float r = s.screenWidth * (0.014f + 0.030f * s.clickPulse);
		Vec3 nrm = screenN;
		if (s.hitRadius > 0.0f) {
			sx = s.hitRight;
			sy = s.hitUp;
			r = s.hitRadius * (1.0f + 1.8f * s.clickPulse);
			nrm = cross(sx, sy);
		}
		r *= 1.35f; // (1.4 : un peu plus grande, sans la flèche du jeu)
		Vec3 c = s.hit + nrm * 0.006f;
		const float col[4] = {1.0f, 0.84f, 0.50f, 0.38f + 0.5f * s.clickPulse};
		fx.quad(c - sx * r - sy * r, c + sx * r - sy * r, c + sx * r + sy * r, c - sx * r + sy * r, col, kFxGlow);
	}
}

void Scene::prepare(const SceneState &s) {
	// Textures : fin de la tâche en cours, puis changement de thème si nécessaire.
	if (d->job && d->job->done.load()) {
		d->finishJob();
		if (!d->texturesReady) {
			d->texturesReady = true;
			d->readyTime = s.time;
		}
	}
	if (!d->job && d->texturesReady && s.theme != d->loadedTheme && s.theme >= 0 && s.theme < kThemeCount)
		d->startJob(s.theme, false);
	// Pas plus d'une reconstruction tous les 80 ms (table tenue à la main).
	if (!d->job && d->texturesReady && d->roomDirty && fabs(s.time - d->lastRebuild) > 0.08) {
		d->lastRebuild = s.time;
		d->rebuildRoom();
	}

	// Le cadre suit le format de l'image affichée (image entière ou vue du donjon seule).
	// (jusqu'à 0.1 : la question « quitter le jeu ? », très large, avait un trou plus haut qu'elle, deux
	// bandes noires dessus et dessous)
	float aspect = isCrtEnv(s.environment) ? 0.75f : clampf(s.screenAspect, 0.1f, 1.5f);
	if (fabsf(aspect - d->frameAspect) > 1e-4f || s.screenCurved != d->frameCurved) {
		d->frameAspect = aspect;
		if (s.screenCurved != d->frameCurved) { // (le trou où paraît l'image du jeu, plat ou courbé comme elle)
			d->frameCurved = s.screenCurved;
			std::vector<float> hole;
			const int n = s.screenCurved ? 24 : 1;
			const float A = atanf(0.5f / kScreenCurve);
			for (int i = 0; i < n; i++) {
				Vec3 e[2];
				for (int k = 0; k < 2; k++) {
					const float u = (float)(i + k) / (float)n * 2.0f - 1.0f;
					e[k] = s.screenCurved ? cinemaPoint(kScreenCurve, u * A, 0.0f) : Vec3{u * 0.5f, 0, 0};
				}
				const float h = 0.375f;
				const float q[] = {e[0].x, -h, e[0].z, e[1].x, -h, e[1].z, e[1].x, h, e[1].z, e[0].x, -h, e[0].z, e[1].x, h, e[1].z, e[0].x, h, e[0].z};
				hole.insert(hole.end(), q, q + 18);
			}
			glBindBuffer(GL_ARRAY_BUFFER, d->holeMesh.vbo);
			glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(hole.size() * sizeof(float)), hole.data(), GL_STATIC_DRAW);
			glBindBuffer(GL_ARRAY_BUFFER, 0);
			d->holeMesh.count = 6 * n;
		}
		MeshBuilder frame;
		buildScreenFrame(frame, aspect);
		if (s.screenCurved)
			bendMesh(frame, kScreenCurve);
		uploadLitMesh(d->frameMesh, frame.verts, GL_DYNAMIC_DRAW);
	}

	if (s.keepFrame && fabsf(s.keepAspect - d->keepFrameAspect) > 1e-4f) {
		d->keepFrameAspect = s.keepAspect;
		MeshBuilder frame;
		buildScreenFrame(frame, s.keepAspect);
		uploadLitMesh(d->keepFrameMesh, frame.verts, GL_DYNAMIC_DRAW);
	}

	d->fade = d->texturesReady ? clampf((float)(s.time - d->readyTime) / 1.6f, 0.0f, 1.0f) : 0.0f;
	d->roomMat = poseMatrix(s.roomPos, quatYaw(s.roomYaw));
	d->screenMat = poseMatrix(s.screenPos, s.screenRot, s.screenWidth);
	{
		Mat4 stretch = identity();
		stretch.m[5] = d->frameAspect / 0.75f;
		d->holeMat = multiply(d->screenMat, stretch);
	}

	// Lumières
	memset(d->lightPos, 0, sizeof(d->lightPos));
	memset(d->lightCol, 0, sizeof(d->lightCol));
	for (int i = 0; i < kMaxLights; i++)
		d->lightPos[i * 4 + 3] = 1.0f;
	const float t = (float)s.time;
	int n = 0;
	Vec3 screenN = rotate(s.screenRot, {0, 0, 1});
	if (isLibraryEnv(s.environment)) {
		const ThemeInfo &th = themeInfo(d->loadedTheme < 0 ? 0 : d->loadedTheme);
		for (size_t i = 0; i < d->roomInfo.lights.size() && n < kMaxLights - 1; i++, n++) {
			const RoomLight &l = d->roomInfo.lights[i];
			Vec3 p = transformPoint(d->roomMat, l.pos);
			float ph = (float)i * 2.4f;
			float fl = 1.0f + l.flicker * 0.20f * (sinf(t * 11.3f + ph) * 0.45f + sinf(t * 17.7f + ph * 2.0f) * 0.25f + sinf(t * 5.1f + ph * 3.0f) * 0.30f);
			d->lightPos[n * 4 + 0] = p.x; d->lightPos[n * 4 + 1] = p.y; d->lightPos[n * 4 + 2] = p.z; d->lightPos[n * 4 + 3] = l.radius;
			d->lightCol[n * 3 + 0] = l.color.x * fl; d->lightCol[n * 3 + 1] = l.color.y * fl; d->lightCol[n * 3 + 2] = l.color.z * fl;
		}
		for (int k = 0; k < 3; k++) {
			d->ambSky[k] = th.ambient[k] * 1.25f;
			d->ambGround[k] = th.ambient[k] * 0.75f;
		}
	} else {
		// Réalité mixte : éclairage neutre, venant d'en haut et de face.
		Vec3 key = s.screenPos + Vec3{0.3f, 1.4f, 0.0f} + screenN * 1.6f;
		d->lightPos[0] = key.x; d->lightPos[1] = key.y; d->lightPos[2] = key.z; d->lightPos[3] = 3.0f;
		d->lightCol[0] = 1.25f; d->lightCol[1] = 1.18f; d->lightCol[2] = 1.05f;
		n = 1;
		d->ambSky[0] = 0.40f; d->ambSky[1] = 0.42f; d->ambSky[2] = 0.46f;
		d->ambGround[0] = 0.20f; d->ambGround[1] = 0.19f; d->ambGround[2] = 0.18f;
	}
	// La lueur de l'écran éclaire les mains et les objets proches.
	{
		Vec3 p = s.screenPos + screenN * (0.30f * s.screenWidth);
		float k = isLibraryEnv(s.environment) ? 1.3f : 0.9f;
		d->lightPos[n * 4 + 0] = p.x; d->lightPos[n * 4 + 1] = p.y; d->lightPos[n * 4 + 2] = p.z; d->lightPos[n * 4 + 3] = 0.6f * s.screenWidth;
		d->lightCol[n * 3 + 0] = s.screenGlow.x * k; d->lightCol[n * 3 + 1] = s.screenGlow.y * k; d->lightCol[n * 3 + 2] = s.screenGlow.z * k;
	}

	// Gants
	d->dynBuilder.verts.clear();
	if (d->texturesReady) {
		for (int h = 0; h < 2; h++) {
			const HandState &hand = s.hands[h];
			// (1.13 à 1.18 : pas de gants en réalité mixte)
			if (!hand.visible)
				continue;
			d->dynBuilder.setTransform(poseMatrix(hand.pos, hand.rot));
			buildGlove(d->dynBuilder, h == 0, hand.trigger, hand.grip);
		}
	}
	// (1.28) Les fils de laiton entre une manette et ses étiquettes
	d->dynBuilder.resetTransform();
	for (int h = 0; h < 2 && d->texturesReady; h++)
		for (int k = 0; k < s.controllers[h].wires && s.controllers[h].visible; k++)
			d->dynBuilder.rod(s.controllers[h].wire[k][0], s.controllers[h].wire[k][1], s.controllers[h].wireR, s.controllers[h].wireR, 5, mat(kTexWhite, {0.90f, 0.70f, 0.36f}, 1.0f, 0.55f), false);
	// Panneaux flottants et poignées
	MeshBuilder panel;
	d->panelDraws.clear();
	for (int i = 0; i < SceneState::kMaxPanels && d->texturesReady; i++) {
		const SceneState::Panel &pn = s.panels[i];
		GLuint tex = pn.texture ? pn.texture : s.gameTexture;
		if (!pn.visible || pn.alpha <= 0.01f || !tex)
			continue;
		Impl::PanelDraw pd;
		const float b = pn.cutout ? 0.0f : pn.border;
		float du = (pn.u1 - pn.u0) * b / (2.0f * pn.halfW), dv = (pn.v1 - pn.v0) * b / (2.0f * pn.halfH);
		Vec3 r = pn.right * (pn.halfW + b), u = pn.up * (pn.halfH + b);
		pd.first = (int)panel.verts.size();
		if (pn.bands && pn.bandCount > 0) {
			for (int k = 0; k < pn.bandCount; k++) {
				const float fa = pn.bands[k][0], fb = pn.bands[k][1];
				const Vec3 a = pn.center + r * (2.0f * fa - 1.0f), z = pn.center + r * (2.0f * fb - 1.0f);
				panel.quad(a - u, z - u, z + u, a + u, mat(kTexWhite), pn.u0 + (pn.u1 - pn.u0) * fa, pn.bands[k][2], pn.u0 + (pn.u1 - pn.u0) * fb, pn.v0);
			}
		} else if (pn.bend > 0.05f) {
			const Vec3 n = normalize(cross(pn.right, pn.up));
			const float A = atanf((pn.halfW + b) / pn.bend);
			const int N = 24;
			for (int k = 0; k < N; k++) {
				const float f0 = (float)k / N, f1 = (float)(k + 1) / N;
				const Vec3 p0 = cinemaPoint(pn.bend, (2.0f * f0 - 1.0f) * A, 0.0f), p1 = cinemaPoint(pn.bend, (2.0f * f1 - 1.0f) * A, 0.0f);
				const Vec3 a = pn.center + pn.right * p0.x + n * p0.z, z = pn.center + pn.right * p1.x + n * p1.z;
				const float w = pn.u1 - pn.u0 + 2.0f * du;
				panel.quad(a - u, z - u, z + u, a + u, mat(kTexWhite), pn.u0 - du + w * f0, pn.v1 + dv, pn.u0 - du + w * f1, pn.v0 - dv);
			}
		} else {
			panel.quad(pn.center - r - u, pn.center + r - u, pn.center + r + u, pn.center - r + u, mat(kTexWhite),
			           pn.u0 - du, pn.v1 + dv, pn.u1 + du, pn.v0 - dv);
		}
		pd.count = (int)panel.verts.size() - pd.first;
		pd.rect[0] = pn.u0; pd.rect[1] = pn.v0; pd.rect[2] = pn.u1; pd.rect[3] = pn.v1;
		pd.border[0] = du; pd.border[1] = dv;
		pd.alpha = pn.alpha;
		pd.glow = pn.cutout ? (pn.hotOutline ? 4.0f : 3.0f) : pn.blank ? 1.0f : pn.hotKey ? -1.0f : (pn.hotOutline ? 2.0f : 0.0f); // 1 éteint, 2 zone encadrée, 3 découpe, -1 touche visée
		for (int k = 0; k < 4; k++)
			pd.hot[k] = pn.hot[k];
		pd.texture = tex;
		pd.game = pn.texture == 0 || pn.likeGame;
		pd.fine = pn.fine;
		pd.sharp = pn.sharp;
		pd.texSize[0] = (float)(pn.texture ? pn.texW : s.gameWidth);
		pd.texSize[1] = (float)(pn.texture ? pn.texH : s.gameHeight);
		pd.center = pn.center;
		pd.onTop = pn.onTop;
		pd.edgeBrown = pn.edgeBrown;
		pd.layer = pn.layer;
		pd.light = pn.light;
		d->panelDraws.push_back(pd);
	}
	for (int i = 0; i < SceneState::kMaxHandles && d->texturesReady; i++) {
		const SceneState::Handle &hn = s.handles[i];
		if (!hn.visible || hn.alpha <= 0.01f)
			continue;
		Impl::PanelDraw pd;
		Vec3 r = hn.right * hn.halfW, u = hn.up * hn.halfH;
		pd.first = (int)panel.verts.size();
		panel.quad(hn.center - r - u, hn.center + r - u, hn.center + r + u, hn.center - r + u, mat(kTexWhite), 0, 0, 1, 1);
		pd.count = (int)panel.verts.size() - pd.first;
		pd.alpha = hn.alpha;
		pd.mode = 1.0f;
		pd.glow = hn.glow;
		pd.center = hn.center;
		d->panelDraws.push_back(pd);
	}
	uploadLitMesh(d->panelMesh, panel.verts, GL_DYNAMIC_DRAW);
	uploadLitMesh(d->dynMesh, d->dynBuilder.verts, GL_DYNAMIC_DRAW);

	// Mode cinéma : l'écran courbe, une grille régulière (prête pour un relief plus tard), et son halo
	// tout autour, sur le même cylindre. Reconstruits seulement quand l'écran bouge.
	if (s.cinema > 0.0f) {
		const float key[12] = {s.cinemaPos.x, s.cinemaPos.y, s.cinemaPos.z, s.cinemaRot.x, s.cinemaRot.y, s.cinemaRot.z, s.cinemaRot.w,
		                       s.cinemaRadius, s.cinemaHalfAngle, s.cinemaHalfH, s.cinemaRect[0] + s.cinemaRect[2] * 3.0f, s.cinemaRect[1] + s.cinemaRect[3] * 3.0f + s.cinemaBandFrac * 7.0f};
		const float bandKey[4] = {s.cinemaBandRect[0], s.cinemaBandRect[1], s.cinemaBandRect[2], s.cinemaBandRect[3]};
		if (memcmp(key, d->cinemaKey, sizeof(key)) != 0 || memcmp(bandKey, d->cinemaBandKey, sizeof(bandKey)) != 0) {
			memcpy(d->cinemaBandKey, bandKey, sizeof(bandKey));
			memcpy(d->cinemaKey, key, sizeof(key));
			const Mat4 m = poseMatrix(s.cinemaPos, s.cinemaRot);
			const float R = s.cinemaRadius, A = s.cinemaHalfAngle, H = s.cinemaHalfH;
			auto vert = [&](std::vector<Vertex> &out, float a, float y, float u, float v) {
				Vertex vx{};
				const Vec3 p = transformPoint(m, cinemaPoint(R, a, y));
				vx.pos[0] = p.x; vx.pos[1] = p.y; vx.pos[2] = p.z;
				vx.uvl[0] = u; vx.uvl[1] = v;
				out.push_back(vx);
			};
			const float *rc = s.cinemaRect;
			float yTop = H, yBot = -H; // (la partie de l'écran que couvre rc)
			auto grid = [&](std::vector<Vertex> &out, int nx, int ny, float a0, float a1, float y0, float y1, bool screen) {
				for (int j = 0; j < ny; j++)
					for (int i = 0; i < nx; i++) {
						float aa[2] = {a0 + (a1 - a0) * i / nx, a0 + (a1 - a0) * (i + 1) / nx};
						float yy[2] = {y0 + (y1 - y0) * j / ny, y0 + (y1 - y0) * (j + 1) / ny};
						const int order[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
						for (const auto &o : order) {
							const float a = aa[o[0]], y = yy[o[1]];
							if (screen) {
								// (u, v) dans l'image du jeu : v vers le bas
								const float fu = (a / A + 1.0f) * 0.5f, fv = (yTop - y) / (yTop - yBot);
								vert(out, a, y, rc[0] + (rc[2] - rc[0]) * fu, rc[1] + (rc[3] - rc[1]) * fv);
							} else {
								vert(out, a, y, a / A, y / H);
							}
						}
					}
			};
			std::vector<Vertex> scr, band, halo;
			const float bf = s.cinemaBandFrac > 0.0f && s.cinemaBandFrac < 0.8f ? s.cinemaBandFrac : 0.0f;
			const float yb = H - 2.0f * H * (1.0f - bf); // (le haut de la zone de texte)
			yTop = H; yBot = yb;
			grid(scr, 48, 24, -A, A, yb, H, true);
			if (bf > 0.0f) {
				rc = s.cinemaBandRect;
				yTop = yb; yBot = -H;
				grid(band, 48, 6, -A, A, -H, yb, true);
			}
			uploadLitMesh(d->cinemaBandMesh, band, GL_DYNAMIC_DRAW);
			const float reach = 0.10f * R * A + 0.05f * H; // (à l'échelle de l'écran)
			const float ma = reach / R;
			grid(halo, 40, 12, -A - ma, A + ma, -H - reach, H + reach, false);
			uploadLitMesh(d->cinemaMesh, scr, GL_DYNAMIC_DRAW);
			uploadLitMesh(d->haloMesh, halo, GL_DYNAMIC_DRAW);
		}
	}

	d->buildFx(s);
	glBindBuffer(GL_ARRAY_BUFFER, d->fxMesh.vbo);
	glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(d->fxBuilder.verts.size() * sizeof(FxVertex)),
	             d->fxBuilder.verts.empty() ? nullptr : d->fxBuilder.verts.data(), GL_DYNAMIC_DRAW);
	d->fxMesh.count = (GLsizei)d->fxBuilder.verts.size();
	glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Scene::Impl::panelUniforms(const PanelDraw &pd, float gamma) {
	glBindTexture(GL_TEXTURE_2D, pd.texture);
	glUniform2f(panel.gameSize, pd.texSize[0], pd.texSize[1]);
	glUniform4f(panel.rect, pd.rect[0], pd.rect[1], pd.rect[2], pd.rect[3]);
	glUniform2f(panel.border, pd.border[0], pd.border[1]);
	glUniform1f(panel.alpha, pd.alpha);
	glUniform4f(panel.hot, pd.hot[0], pd.hot[1], pd.hot[2], pd.hot[3]);
	glUniform1f(panel.mode, pd.mode);
	glUniform1f(panel.glow, pd.glow);
	glUniform1f(panel.edgeBrown, pd.edgeBrown);
	glUniform1f(panel.fine, pd.fine);
	glUniform1f(panel.gamma, pd.game ? gamma : 1.0f);
	glUniform1f(panel.dim, manualSrgb ? powf(clampf(pd.light, 0.0f, 1.0f), 1.0f / 2.2f) : clampf(pd.light, 0.0f, 1.0f));
}

const SceneState::Panel *Scene::renderSharp(const SceneState &s, int slot, int w, int h) {
	const SceneState::Panel *pn = nullptr;
	for (const SceneState::Panel &p : s.panels)
		if (p.visible && p.sharp == slot)
			pn = &p;
	const Impl::PanelDraw *pd = nullptr;
	for (const Impl::PanelDraw &q : d->panelDraws)
		if (q.sharp == slot)
			pd = &q;
	if (!pn || !pd || d->panelMesh.count <= 0)
		return nullptr;
	// Le panneau vu exactement de face : son plan remplit l'image.
	const Vec3 x = pn->right * (1.0f / (pn->halfW + pn->border)), y = pn->up * (1.0f / (pn->halfH + pn->border));
	Mat4 m;
	memset(m.m, 0, sizeof(m.m));
	m.m[0] = x.x; m.m[4] = x.y; m.m[8] = x.z; m.m[12] = -dot(x, pn->center);
	m.m[1] = y.x; m.m[5] = y.y; m.m[9] = y.z; m.m[13] = -dot(y, pn->center);
	m.m[15] = 1.0f;
	glViewport(0, 0, w, h);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_BLEND);
	glUseProgram(d->panelProgram);
	glUniformMatrix4fv(d->panel.viewProj, 1, GL_FALSE, m.m);
	glUniform1i(d->panel.game, 0);
	glUniform1f(d->panel.prevMix, 0.0f);
	glUniform4f(d->panel.edgeBlack, 0.0f, 0.0f, 0.0f, 0.0f);
	glActiveTexture(GL_TEXTURE0);
	glBindVertexArray(d->panelMesh.vao);
	d->panelUniforms(*pd, s.gamma);
	glDrawArrays(GL_TRIANGLES, pd->first, pd->count);
	glBindTexture(GL_TEXTURE_2D, 0);
	glBindVertexArray(0);
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_CULL_FACE);
	return pn;
}

void Scene::render(const Mat4 &view, const Mat4 &proj, const SceneState &s) {
	Mat4 viewProj = multiply(proj, view);
	Vec3 camRight{view.m[0], view.m[4], view.m[8]}, camUp{view.m[1], view.m[5], view.m[9]}, camBack{view.m[2], view.m[6], view.m[10]};
	Vec3 camPos = (camRight * view.m[12] + camUp * view.m[13] + camBack * view.m[14]) * -1.0f;
	const Mat4 ident = identity();
	const bool inDungeon = s.dungeonVisible && d->dungeon && d->dungeon->hasContent();
	bool library = isLibraryEnv(s.environment) && !inDungeon;
	bool crt = isCrtEnv(s.environment);

	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glDepthMask(GL_TRUE);
	glEnable(GL_CULL_FACE);
	glCullFace(GL_BACK);
	glFrontFace(GL_CCW);
	glDisable(GL_BLEND);
	glClearColor(0, 0, 0, 0);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	// --- Le donjon en 3D, tout autour : l'interface (écran, fenêtres, mains) passe toujours devant. ---
	// Mode cinéma : le monde s'efface au noir (tout noir : il n'est plus dessiné du tout).
	const float cine = clampf(s.cinema, 0.0f, 1.0f);
	const bool worldHidden = cine >= 0.999f;
	const bool around = inDungeon && cine > 0.0f && s.cinemaAround > 0.001f && d->veilProgram;
	if (inDungeon && (!worldHidden || around)) {
		d->dungeon->render(viewProj, s.dungeonModel, camPos, s.dungeonLight, s.dungeonReach, s.dungeonTint, s.gamma);
		glClear(GL_DEPTH_BUFFER_BIT);
		glEnable(GL_CULL_FACE);
	}
	if (cine > 0.0f) {
		// Un voile noir opaque (il cache aussi la vraie pièce en réalité mixte).
		glDisable(GL_DEPTH_TEST);
		glDepthMask(GL_FALSE);
		glEnable(GL_BLEND);
		glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		Vec3 tint = s.cinemaVoid;
		if (d->manualSrgb)
			tint = {powf(tint.x, 1.0f / 2.2f), powf(tint.y, 1.0f / 2.2f), powf(tint.z, 1.0f / 2.2f)};
		if (around) {
			const Quat inv = conjugate(s.cinemaRot);
			const Vec3 cx = rotate(inv, camRight), cy = rotate(inv, camUp), cz = rotate(inv, camBack);
			const float m[9] = {cx.x, cx.y, cx.z, cy.x, cy.y, cy.z, cz.x, cz.y, cz.z};
			// (le mélange se fait en lumière linéaire dans le casque, sur les valeurs codées sinon)
			const float seen = d->manualSrgb ? s.cinemaAround : powf(s.cinemaAround, 2.2f);
			glUseProgram(d->veilProgram);
			glUniform4f(d->veilProj, proj.m[0], proj.m[5], proj.m[8], proj.m[9]);
			glUniformMatrix3fv(d->veilToScreen, 1, GL_FALSE, m);
			glUniform4f(d->veilHalf, s.cinemaHalfAngle, atanf(s.cinemaHalfH / s.cinemaRadius), 0.03f, 0.55f);
			glUniform4f(d->veilColor, tint.x, tint.y, tint.z, seen);
			glUniform1f(d->veilCine, cine);
		} else {
			glUseProgram(d->flatProgram);
			glUniformMatrix4fv(d->flat.mvp, 1, GL_FALSE, ident.m);
			glUniform4f(d->flat.color, tint.x * cine, tint.y * cine, tint.z * cine, cine);
		}
		glBindVertexArray(d->fullMesh.vao);
		glDrawArrays(GL_TRIANGLES, 0, d->fullMesh.count);
		glDisable(GL_BLEND);
		glDepthMask(GL_TRUE);
		glEnable(GL_DEPTH_TEST);
	}

	// --- Objets opaques ---
	if (d->texturesReady) {
		glUseProgram(d->litProgram);
		glUniformMatrix4fv(d->lit.viewProj, 1, GL_FALSE, viewProj.m);
		glUniform4fv(d->lit.lightPos, kMaxLights, d->lightPos);
		glUniform3fv(d->lit.lightCol, kMaxLights, d->lightCol);
		glUniform3fv(d->lit.ambSky, 1, d->ambSky);
		glUniform3fv(d->lit.ambGround, 1, d->ambGround);
		glUniform3f(d->lit.camPos, camPos.x, camPos.y, camPos.z);
		glUniform1f(d->lit.exposure, 1.0f);
		glUniform1f(d->lit.fade, d->fade);
		glUniform1f(d->lit.alphaMode, 0.0f);
		glUniform1i(d->lit.tex, 0);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D_ARRAY, d->texArray);
		if (library && d->roomSolid.count > 0 && !worldHidden) {
			glUniform1f(d->lit.fade, d->fade * (1.0f - cine));
			glUniformMatrix4fv(d->lit.model, 1, GL_FALSE, d->roomMat.m);
			glBindVertexArray(d->roomSolid.vao);
			glDrawArrays(GL_TRIANGLES, 0, d->roomSolid.count);
			glUniform1f(d->lit.fade, d->fade);
		}
		glUniformMatrix4fv(d->lit.model, 1, GL_FALSE, d->screenMat.m);
		if (s.screenVisible && !s.screenFrameless) {
			GlMesh &around = crt ? d->crtBody : d->frameMesh;
			glBindVertexArray(around.vao);
			glDrawArrays(GL_TRIANGLES, 0, around.count);
		}
		if (s.keepFrame && d->keepFrameMesh.count > 0) {
			const Mat4 at = poseMatrix(s.keepPos, s.keepRot, s.keepW);
			glUniformMatrix4fv(d->lit.model, 1, GL_FALSE, at.m);
			glBindVertexArray(d->keepFrameMesh.vao);
			glDrawArrays(GL_TRIANGLES, 0, d->keepFrameMesh.count);
		}
		if (d->dynMesh.count > 0) {
			glUniformMatrix4fv(d->lit.model, 1, GL_FALSE, ident.m);
			glBindVertexArray(d->dynMesh.vao);
			glDrawArrays(GL_TRIANGLES, 0, d->dynMesh.count);
		}
	}

	// (1.27) Les vraies manettes, à côté de la page des contrôles
	for (int h = 0; h < 2; h++) {
		const Impl::ModelGl &m = d->controllers[h];
		if (!s.controllers[h].visible || !m.vao)
			continue;
		glUseProgram(d->modelProgram);
		glUniformMatrix4fv(glGetUniformLocation(d->modelProgram, "uViewProj"), 1, GL_FALSE, viewProj.m);
		glUniformMatrix4fv(glGetUniformLocation(d->modelProgram, "uModel"), 1, GL_FALSE, s.controllers[h].at.m);
		glUniform3f(glGetUniformLocation(d->modelProgram, "uCamPos"), camPos.x, camPos.y, camPos.z);
		glUniform1i(glGetUniformLocation(d->modelProgram, "uTex"), 0);
		glActiveTexture(GL_TEXTURE0);
		// (1.28 : les matières du décor, une fois prêtes ; d'ici là, l'aspect d'origine)
		glUniform1f(glGetUniformLocation(d->modelProgram, "uDress"), s.controllers[h].dressed && d->texturesReady ? 1.0f : 0.0f);
		glUniform1f(glGetUniformLocation(d->modelProgram, "uSide"), h ? -1.0f : 1.0f);
		glUniform2f(glGetUniformLocation(d->modelProgram, "uLayers"), (float)kTexLeather, (float)kTexMetal);
		glUniform1fv(glGetUniformLocation(d->modelProgram, "uLit"), 7, s.controllers[h].lit);
		glUniform1fv(glGetUniformLocation(d->modelProgram, "uPress"), 7, s.controllers[h].press);
		glUniform2fv(glGetUniformLocation(d->modelProgram, "uStick"), 1, s.controllers[h].stick);
		glUniform1f(glGetUniformLocation(d->modelProgram, "uDressV"), s.controllers[h].dressed ? 1.0f : 0.0f);
		glUniform1i(glGetUniformLocation(d->modelProgram, "uMat"), 2);
		glUniform1f(glGetUniformLocation(d->modelProgram, "uPlate"), (float)s.controllers[h].plate);
		glUniform1f(glGetUniformLocation(d->modelProgram, "uSideF"), h ? -1.0f : 1.0f);
		glUniform1i(glGetUniformLocation(d->modelProgram, "uLetters"), 3);
		glActiveTexture(GL_TEXTURE3);
		glBindTexture(GL_TEXTURE_2D, s.controllers[h].letters);
		glActiveTexture(GL_TEXTURE2);
		glBindTexture(GL_TEXTURE_2D_ARRAY, d->texArray);
		glActiveTexture(GL_TEXTURE0);
		glDisable(GL_CULL_FACE); // (des pièces à deux faces)
		glBindVertexArray(m.vao);
		for (const Model3D::Part &p : m.parts) {
			const GLuint t = p.image >= 0 && (size_t)p.image < m.tex.size() ? m.tex[(size_t)p.image] : 0;
			glBindTexture(GL_TEXTURE_2D, t ? t : d->whiteTex);
			glUniform4fv(glGetUniformLocation(d->modelProgram, "uColor"), 1, p.color);
			// (1.35) Une matière opaque l'est entièrement : la transparence de son image y dit autre chose, et trouait les boutons,
			// la gâchette et le grip.
			glUniform1f(glGetUniformLocation(d->modelProgram, "uCut"), p.blend || p.mask ? 1.0f : 0.0f);
			glDrawElements(GL_TRIANGLES, (GLsizei)p.count, GL_UNSIGNED_INT, (const void *)((size_t)p.first * 4));
		}
		glBindVertexArray(0);
		glBindTexture(GL_TEXTURE_2D, 0);
		glEnable(GL_CULL_FACE);
	}

	// --- Écran du jeu ---
	if (!s.screenVisible) {
		// Écran caché : ni dalle, ni trou.
	} else if (crt) {
		// Dalle bombée du moniteur, avec l'image du jeu.
		glUseProgram(d->crtProgram);
		glUniformMatrix4fv(d->crt.viewProj, 1, GL_FALSE, viewProj.m);
		glUniformMatrix4fv(d->crt.model, 1, GL_FALSE, d->screenMat.m);
		glUniform3f(d->crt.camPos, camPos.x, camPos.y, camPos.z);
		glUniform2f(d->crt.gameSize, (float)s.gameWidth, (float)s.gameHeight);
		glUniform1f(d->crt.time, (float)fmod(s.time, 1000.0));
		glUniform1f(d->crt.hasGame, s.gameTexture ? 1.0f : 0.0f);
		glUniform1f(d->crt.gamma, s.gamma);
		glUniform1i(d->crt.game, 0);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, s.gameTexture);
		glBindVertexArray(d->crtGlass.vao);
		glDrawArrays(GL_TRIANGLES, 0, d->crtGlass.count);
		glBindTexture(GL_TEXTURE_2D, 0);
	} else {
		// « Trou » transparent : l'image nette du jeu (calque quad) apparaît à travers.
		glUseProgram(d->flatProgram);
		Mat4 mvp = multiply(viewProj, d->holeMat);
		glUniformMatrix4fv(d->flat.mvp, 1, GL_FALSE, mvp.m);
		glUniform4f(d->flat.color, 0, 0, 0, 0);
		glBindVertexArray(d->holeMesh.vao);
		glDrawArrays(GL_TRIANGLES, 0, d->holeMesh.count);
	}

	// --- Mode cinéma : le halo, puis l'écran courbe (il apparaît pendant que le monde s'éteint) ---
	const float cineScreen = cine * clampf(s.cinemaScreenAlpha, 0.0f, 1.0f);
	const GLuint cineTex = s.cinemaTexture ? (GLuint)s.cinemaTexture : (GLuint)s.gameTexture;
	if (cineScreen > 0.0f && cineTex && d->cinemaMesh.count > 0) {
		glEnable(GL_BLEND);
		glDisable(GL_CULL_FACE);
		glDepthMask(GL_FALSE);
		glUseProgram(d->haloProgram);
		glUniformMatrix4fv(d->halo.viewProj, 1, GL_FALSE, viewProj.m);
		glUniform2f(d->halo.half, s.cinemaRadius * s.cinemaHalfAngle, s.cinemaHalfH);
		glUniform1f(d->halo.reach, 0.10f * s.cinemaRadius * s.cinemaHalfAngle + 0.05f * s.cinemaHalfH);
		glUniform1f(d->halo.alpha, cineScreen);
		float edge[12];
		for (int k = 0; k < 4; k++) {
			edge[k * 3 + 0] = s.cinemaEdge[k].x; edge[k * 3 + 1] = s.cinemaEdge[k].y; edge[k * 3 + 2] = s.cinemaEdge[k].z;
			// (jamais blanche : un bord clair — l'auberge — donnait une lueur blanche ; la couleur reste,
			// plus sombre)
			const float m = fmaxf(edge[k * 3 + 0], fmaxf(edge[k * 3 + 1], edge[k * 3 + 2]));
			if (m > 0.4f)
				for (int c = 0; c < 3; c++)
					edge[k * 3 + c] *= 0.4f / m;
		}
		glUniform3fv(d->halo.edge, 4, edge);
		{
			const float bf = s.cinemaBandFrac > 0.0f && s.cinemaBandFrac < 0.8f ? s.cinemaBandFrac : 0.0f;
			glUniform1f(d->halo.bandTop, bf > 0.0f ? 2.0f * bf - 1.0f : -1.0f);
		}
		glBlendFuncSeparate(GL_ONE, GL_ONE, GL_ZERO, GL_ONE);
		glBindVertexArray(d->haloMesh.vao);
		glDrawArrays(GL_TRIANGLES, 0, d->haloMesh.count);
		// L'écran n'écrit pas la profondeur : les fenêtres du jeu passent toujours par-dessus.
		glUseProgram(d->panelProgram);
		glUniformMatrix4fv(d->panel.viewProj, 1, GL_FALSE, viewProj.m);
		glUniform1i(d->panel.game, 0);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, cineTex);
		glUniform2f(d->panel.gameSize, (float)s.gameWidth, (float)s.gameHeight);
		glUniform4f(d->panel.rect, s.cinemaRect[0], s.cinemaRect[1], s.cinemaRect[2], s.cinemaRect[3]);
		glUniform2f(d->panel.border, 0.001f, 0.001f);
		glUniform1f(d->panel.alpha, cineScreen);
		glUniform4f(d->panel.hot, 0, 0, 0, 0);
		glUniform1f(d->panel.mode, 0.0f);
		glUniform1f(d->panel.glow, s.cinemaBlack ? 1.0f : 0.0f);
		glUniform1f(d->panel.gamma, s.gamma);
		glUniform1f(d->panel.dim, 1.0f);
		glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		// (un pixel du jeu tout noir autour ; avec la bande de texte dessous, le bas passe à elle)
		const bool band = d->cinemaBandMesh.count > 0;
		glUniform4f(d->panel.edgeBlack, 1.0f, 1.0f, 1.0f, band ? 0.0f : 1.0f);
		glUniform1f(d->panel.edgeBrown, 0.0f);
		glUniform1f(d->panel.fine, 2.0f);
		if (s.cinemaPrevTexture && s.cinemaPrevMix > 0.0f) {
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D, (GLuint)s.cinemaPrevTexture);
			glActiveTexture(GL_TEXTURE0);
			glUniform1i(d->panel.prev, 1);
			glUniform1f(d->panel.prevMix, s.cinemaPrevMix);
		}
		glBindVertexArray(d->cinemaMesh.vao);
		glDrawArrays(GL_TRIANGLES, 0, d->cinemaMesh.count);
		if (s.cinemaPrevTexture && s.cinemaPrevMix > 0.0f) {
			glUniform1f(d->panel.prevMix, 0.0f);
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D, 0);
			glActiveTexture(GL_TEXTURE0);
		}
		if (band) {
			glUniform4f(d->panel.rect, s.cinemaBandRect[0], s.cinemaBandRect[1], s.cinemaBandRect[2], s.cinemaBandRect[3]);
			glUniform4f(d->panel.edgeBlack, 1.0f, 0.0f, 1.0f, 1.0f);
			glBindVertexArray(d->cinemaBandMesh.vao);
			glDrawArrays(GL_TRIANGLES, 0, d->cinemaBandMesh.count);
		}
		glUniform4f(d->panel.edgeBlack, 0.0f, 0.0f, 0.0f, 0.0f);
		glBindTexture(GL_TEXTURE_2D, 0);
		glDepthMask(GL_TRUE);
		glEnable(GL_CULL_FACE);
		glDisable(GL_BLEND);
	}

	// --- Transparences ---
	glEnable(GL_BLEND);
	glDepthMask(GL_FALSE);
	if (library && d->texturesReady && d->roomAlpha.count > 0 && !worldHidden) {
		glUseProgram(d->litProgram);
		glUniform1f(d->lit.alphaMode, 1.0f);
		glUniformMatrix4fv(d->lit.model, 1, GL_FALSE, d->roomMat.m);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D_ARRAY, d->texArray);
		glUniform1f(d->lit.fade, d->fade * (1.0f - cine));
		glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
		glBindVertexArray(d->roomAlpha.vao);
		glDrawArrays(GL_TRIANGLES, 0, d->roomAlpha.count);
	}
	const int fxTotal = d->fxMesh.count;
	const int fxAmbient = d->fxAmbientCount < fxTotal ? d->fxAmbientCount : fxTotal;
	auto drawFx = [&](int first, int count, bool pointer = false) {
		if (count <= 0)
			return;
		glUseProgram(d->fxProgram);
		glUniformMatrix4fv(d->fx.viewProj, 1, GL_FALSE, viewProj.m);
		glUniform3f(d->fx.camRight, camRight.x, camRight.y, camRight.z);
		glUniform3f(d->fx.camUp, camUp.x, camUp.y, camUp.z);
		glUniform3f(d->fx.camPos, camPos.x, camPos.y, camPos.z);
		glUniform1f(d->fx.time, (float)fmod(s.time, 1000.0));
		glUniform1f(d->fx.fade, (library ? d->fade : 1.0f) * (pointer ? 1.0f : 1.0f - cine)); // (1.12.2 : sans décor, le pointeur est au début de la liste : il s'éteignait dans le noir)
		glDisable(GL_CULL_FACE);
		glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
		glActiveTexture(GL_TEXTURE0);
		glBindVertexArray(d->fxMesh.vao);
		glDrawArrays(GL_TRIANGLES, first, count);
		glEnable(GL_CULL_FACE);
	};
	// 1. Lueurs, flammes, ombres du décor (pas dans le donjon)
	if (!inDungeon && !worldHidden)
		drawFx(0, fxAmbient);
	// 2. L'image du jeu doit rester pure : on efface tout ce que les lueurs du décor ont déposé
	//    sur elle (sauf là où un objet solide, comme un gant, passe devant).
	if (!crt && s.screenVisible) {
		glDisable(GL_BLEND);
		glUseProgram(d->flatProgram);
		Mat4 mvp = multiply(viewProj, d->holeMat);
		glUniformMatrix4fv(d->flat.mvp, 1, GL_FALSE, mvp.m);
		glUniform4f(d->flat.color, 0, 0, 0, 0);
		glBindVertexArray(d->holeMesh.vao);
		glDrawArrays(GL_TRIANGLES, 0, d->holeMesh.count);
		glEnable(GL_BLEND);
	}
	// 3. Panneaux et poignées
	if (d->panelMesh.count > 0 && !d->panelDraws.empty()) {
		// Du plus loin au plus près de l'œil, pour que les panneaux se recouvrent correctement.
		std::vector<int> order(d->panelDraws.size());
		for (size_t i = 0; i < order.size(); i++)
			order[i] = (int)i;
		std::sort(order.begin(), order.end(), [&](int a, int b) {
			if (d->panelDraws[a].onTop != d->panelDraws[b].onTop)
				return d->panelDraws[b].onTop; // par-dessus tout : en dernier
			// Du plus loin au plus proche ; « layer » rapproche (positif) ou éloigne (négatif) un panneau
			// de quelques centimètres dans cet ordre seulement : l'onglet passe après l'inventaire, le
			// cadre d'un groupe avant ses fenêtres, sans passer devant un clavier plus proche.
			const float la = length(d->panelDraws[a].center - camPos) - 0.04f * (float)d->panelDraws[a].layer;
			const float lb = length(d->panelDraws[b].center - camPos) - 0.04f * (float)d->panelDraws[b].layer;
			return la > lb;
		});
		glUseProgram(d->panelProgram);
		glUniformMatrix4fv(d->panel.viewProj, 1, GL_FALSE, viewProj.m);
		glUniform1i(d->panel.game, 0);
		glActiveTexture(GL_TEXTURE0);
		glDisable(GL_CULL_FACE);
		glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		glBindVertexArray(d->panelMesh.vao);
		for (int idx : order) {
			const Impl::PanelDraw &pd = d->panelDraws[idx];
			d->panelUniforms(pd, s.gamma);
			if (pd.sharp >= 0 && s.sharpReady[pd.sharp]) {
				glUniform1f(d->panel.glow, 5.0f);
				glDisable(GL_BLEND);
				glDrawArrays(GL_TRIANGLES, pd.first, pd.count);
				glEnable(GL_BLEND);
				continue;
			}
			if (pd.onTop)
				glDisable(GL_DEPTH_TEST);
			glDrawArrays(GL_TRIANGLES, pd.first, pd.count);
			if (pd.onTop)
				glEnable(GL_DEPTH_TEST);
		}
		glUniform1f(d->panel.edgeBrown, 0.0f);
		glUniform1f(d->panel.fine, 2.0f);
		glUniform1f(d->panel.dim, 1.0f);
		glBindTexture(GL_TEXTURE_2D, 0);
		glEnable(GL_CULL_FACE);
	}
	// 4. Pointeur
	drawFx(fxAmbient, fxTotal - fxAmbient, true);
	// 5. La vignette (le confort), par-dessus tout : elle suit la tête. Puis l'éclair rouge d'un coup
	//    dans le dos, discret, sur les bords seulement.
	if ((s.vignette > 0.001f || s.flash > 0.001f) && d->vignetteProgram) {
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_CULL_FACE);
		glUseProgram(d->vignetteProgram);
		glUniform4f(d->vigProj, proj.m[0], proj.m[5], proj.m[8], proj.m[9]);
		glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
		glBindVertexArray(d->fullMesh.vao);
		if (s.vignette > 0.001f) {
			glUniform3f(d->vigParams, clampf(s.vignette, 0.0f, 1.0f), s.vignetteInner, s.vignetteOuter);
			glUniform3f(d->vigColor, 0.0f, 0.0f, 0.0f);
			glDrawArrays(GL_TRIANGLES, 0, d->fullMesh.count);
		}
		if (s.flash > 0.001f) {
			// (0.89 : nettement visible — avant, presque tout hors du champ de vision du casque)
			Vec3 red = {0.75f, 0.01f, 0.01f};
			if (d->manualSrgb)
				red = {powf(red.x, 1.0f / 2.2f), powf(red.y, 1.0f / 2.2f), powf(red.z, 1.0f / 2.2f)};
			glUniform3f(d->vigParams, 0.8f * clampf(s.flash, 0.0f, 1.0f), 0.30f, 1.00f);
			glUniform3f(d->vigColor, red.x, red.y, red.z);
			glDrawArrays(GL_TRIANGLES, 0, d->fullMesh.count);
		}
		glEnable(GL_DEPTH_TEST);
	}
	// 6. (1.25.1) Le fondu au noir de la fermeture, par-dessus tout, la vraie pièce et le grand écran compris.
	if (s.blackout > 0.001f) {
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_CULL_FACE);
		glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		glUseProgram(d->flatProgram);
		glUniformMatrix4fv(d->flat.mvp, 1, GL_FALSE, ident.m);
		glUniform4f(d->flat.color, 0.0f, 0.0f, 0.0f, clampf(s.blackout, 0.0f, 1.0f));
		glBindVertexArray(d->fullMesh.vao);
		glDrawArrays(GL_TRIANGLES, 0, d->fullMesh.count);
	}
	glBindVertexArray(0);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	glUseProgram(0);
	glDisable(GL_BLEND);
	glDepthMask(GL_TRUE);
	glDisable(GL_CULL_FACE);
	glDisable(GL_DEPTH_TEST);
}

} // namespace lolvr
