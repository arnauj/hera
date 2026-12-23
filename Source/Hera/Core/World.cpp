#include "World.h"
#include <algorithm>

namespace hera {

namespace {
const V3 kVolcano(3800, 0, 0), kLagoon(500, 6000, 0), kVillage(-3200, 0, 0), kRuins(0, -6200, 0);
const Col kSand{.78f, .6f, .34f}, kGrass{.13f, .33f, .045f}, kGrassHi{.3f, .47f, .07f}, kRock{.23f, .2f, .18f}, kLavaRock{.085f, .07f, .072f}, kPath{.52f, .34f, .17f};
const Col kWood{.36f, .19f, .08f}, kWoodHi{.52f, .31f, .14f}, kStone{.5f, .46f, .38f}, kLeaf{.07f, .3f, .05f};
}

float World::shape(float x, float y) const {
	V3 p(x, y, 0);
	float ang = std::atan2(y, x), d = len(p);
	float R = 9000 + 750 * noise(V3(std::cos(ang), std::sin(ang), 0) * 2.1f + V3(5, 0, 0));
	float land = smooth(R + 900, R - 1500, d);
	float h = lerpf(-650, 260, land);
	h += smooth(R - 1200, R - 3500, d) * 190 * fbm(p * .00055f + V3(3, 9, 1), 4);
	h += 8 * noise(p * .006f);
	auto pad = [&](V3 c, float r, float z, float edge) { h = lerpf(z, h, smooth(r, r + edge, len2D(p - c))); };
	pad(kVillage, 950, 270, 700);
	pad(kRuins, 800, 240, 500);
	// Laguna interior
	h = lerpf(-320, h, smooth(1150, 1950, len2D(p - kLagoon) + 120 * noise(p * .002f)));
	// Volcán y cráter
	float r = len2D(p - kVolcano);
	if (r < 3800) h = std::max(h, 120 + 4400 * std::pow(1 - r / 3800, 1.35f) + 110 * fbm(p * .0022f, 3) * smooth(3800, 3000, r));
	h = lerpf(2250, h, smooth(860, 1120, r));
	// Sendero en espiral
	float best = 1e9f, z = 0;
	for (const V3& q : path) { float e = len2D(p - q); if (e < best) { best = e; z = q.z; } }
	h = lerpf(z, h, smooth(210, 430, best));
	return h;
}

float World::height(float x, float y) const {
	float u = clampf((x + kHalf) / kCell, 0, N - .001f), v = clampf((y + kHalf) / kCell, 0, N - .001f);
	int i = int(u), j = int(v); u -= float(i); v -= float(j);
	float a = at(i, j), b = at(i + 1, j), c = at(i, j + 1), d = at(i + 1, j + 1);
	return u + v < 1 ? a + (b - a) * u + (c - a) * v : d + (c - d) * (1 - u) + (b - d) * (1 - v); // mismos triángulos que la malla
}
V3 World::normal(float x, float y) const {
	const float e = kCell * .6f;
	return norm({height(x - e, y) - height(x + e, y), height(x, y - e) - height(x, y + e), 2 * e});
}

int World::addBox(V3 c, V3 h, float yaw, Surf surf) { Solid s; s.surf = surf; s.c = c; s.h = h; s.yaw = yaw; solids.push_back(s); return int(solids.size()) - 1; }
int World::addCyl(V3 b, float r, float hh, Surf surf) { Solid s; s.surf = surf; s.kind = Solid::Cyl; s.c = b + V3(0, 0, hh * .5f); s.h = {r, r, hh * .5f}; solids.push_back(s); return int(solids.size()) - 1; }

void World::build() {
	const int steps = 260;
	for (int i = 0; i <= steps; i++) { // 1,25 vueltas desde la pradera hasta el borde del cráter
		float t = float(i) / steps, a = kPi * (1 + 2.5f * t), r = lerpf(4000, 1230, t);
		path.push_back({kVolcano.x + std::cos(a) * r, kVolcano.y + std::sin(a) * r, lerpf(260, 2760, t)});
	}
	hgt_.resize(size_t((N + 1) * (N + 1)));
	for (int j = 0; j <= N; j++) for (int i = 0; i <= N; i++) hgt_[size_t(j * (N + 1) + i)] = shape(float(i) * kCell - kHalf, float(j) * kCell - kHalf);
	meshTerrain(); meshWater(); place(); placeSky(); scatter();
}

World::Cover World::cover(V3 p, V3 n) const {
	Cover k; float rv = len2D(p - kVolcano), pd = 1e9f;
	k.var = fbm(p * .0016f, 3); k.fine = noise(p * .011f);
	k.lava = smooth(3500, 2300, rv + k.var * 900);
	k.dry = smooth(95, 175, p.z + 60 * k.var + 14 * k.fine);
	k.flat = smooth(.66f, .84f, n.z);
	if (rv < 4600) for (const V3& q : path) pd = std::min(pd, len2D(p - q));
	k.trail = smooth(260, 150, pd + 40 * k.fine) * .85f;
	k.plaza = smooth(560, 380, len2D(p - kVillage) + 90 * k.fine) * .8f;
	return k;
}

Surf World::surface(float x, float y) const {
	V3 p = ground(x, y); if (p.z < 3) return Surf::Water; // orilla
	Cover k = cover(p, normal(x, y));
	if (std::max(k.trail, k.plaza) > .4f) return Surf::Dirt;
	if (k.flat < .5f) return Surf::Rock;
	if (k.dry < .5f) return Surf::Sand;
	return k.lava > .5f ? Surf::Gravel : Surf::Grass;
}

void World::meshTerrain() {
	const int C = 40;
	for (int cj = 0; cj < N; cj += C) for (int ci = 0; ci < N; ci += C) {
		Mesh m; m.mat = Mat::Ground;
		for (int j = 0; j <= C; j++) for (int i = 0; i <= C; i++) {
			float x = float(ci + i) * kCell - kHalf, y = float(cj + j) * kCell - kHalf, h = at(ci + i, cj + j);
			V3 p(x, y, h), n = normal(x, y);
			// Los mismos pesos gobiernan el color y las texturas a ambos lados de cada parche.
			const Cover k = cover(p, n);
			const float var = k.var, fine = k.fine, lava = k.lava, dry = k.dry, flat = k.flat, trail = k.trail, plaza = k.plaza, rv = len2D(p - kVolcano);
			Col c = mix(kGrass, kGrassHi, clampf(.45f + var * 1.3f + fine * .2f, 0, 1));
			c = mix(kSand, mix(c, kLavaRock, lava), dry);
			c = mix(rv < 3700 ? kLavaRock : kRock, c, flat);
			c = mix(mix(c, kPath, trail), kPath, plaza);
			if (h < 25) c = shade(c, lerpf(1, .55f, smooth(25, -40, h)));
			float natural = (1 - trail) * (1 - plaza);
			float grass = natural * flat * dry * (1 - lava);
			float rock = natural * (1 - flat + flat * dry * lava);
			m.v.push_back({p, n, shade(c, 1 + .1f * fine), rock, grass});
		}
		for (int j = 0; j < C; j++) for (int i = 0; i < C; i++) { int a = j * (C + 1) + i, b = a + 1, c = a + C + 1, d = c + 1; m.t.insert(m.t.end(), {a, b, c, b, d, c}); }
		meshes.push_back(std::move(m));
	}
}

void World::meshWater() {
	Mesh m; m.mat = Mat::Water; const int W = 200;
	auto k = [](int i) { float s = float(i) / float(W) * 2 - 1; return s * 13000 + std::pow(s, 9.f) * 200000; }; // denso cerca, inmenso hacia el horizonte
	for (int j = 0; j <= W; j++) for (int i = 0; i <= W; i++) {
		float x = k(i), y = k(j), depth = std::fabs(x) < kHalf && std::fabs(y) < kHalf ? -height(x, y) : 650;
		Col c = mix({.05f, .5f, .48f}, {.005f, .09f, .2f}, smooth(20, 600, depth));
		m.v.push_back({{x, y, 0}, {0, 0, 1}, c, smooth(0, 420, depth)}); // a: profundidad (0 orilla, 1 mar abierto)
	}
	for (int j = 0; j < W; j++) for (int i = 0; i < W; i++) { int a = j * (W + 1) + i, b = a + 1, c = a + W + 1, d = c + 1; m.t.insert(m.t.end(), {a, b, c, b, d, c}); }
	meshes.push_back(std::move(m));
}

void World::placeSky() {
	wings = village + V3(0, 0, 130);
	// Una vuelta a la isla: aldea, ruinas, costa, cráter, laguna, naufragio y vuelta a la playa.
	const V3 q[] = {{-4300, 0, 750}, {-4500, -3300, 1050}, {-2500, -5500, 950}, {0, -6200, 1700}, {3300, -6600, 950}, {6500, -4200, 800}, {8000, -200, 1100}, {6500, 3000, 2100}, {3800, 0, 3650}, {1500, 3500, 2700}, {500, 6000, 1150}, {-4000, 6700, 700}, {-7900, 7050, 1550}, {-7300, 3300, 700}};
	const size_t n = sizeof q / sizeof *q;
	for (size_t i = 0; i < n; i++) { V3 d = q[(i + 1) % n] - q[(i + n - 1) % n]; hoops.push_back({q[i], std::atan2(d.y, d.x)}); }
	for (V3 c : {V3(-4300, 1100, 1900), V3(-1700, -5000, 2100), V3(5400, -4700, 2300), V3(7300, 1900, 3000), V3(-200, 4300, 2500), V3(-6100, 5000, 2000), V3(3800, 0, 4300)}) thermals.push_back({ground(c.x, c.y), c.z});
}

void World::place() {
	Mesh prop, gold, glow, leaf; prop.mat = Mat::Prop; gold.mat = Mat::Gold; glow.mat = Mat::Glow; leaf.mat = Mat::Foliage;
	Mesh wood, turf;
	wood.surface = layer::Wood;
	prop.surface = layer::Stone;
	turf.mat = Mat::Ground; turf.surface = layer::Grass;
	leaf.surface = layer::Sail;
	glow.surface = layer::Lava;
	auto solidBox = [&](Mesh& target, V3 c, V3 h, float yaw, Col col, float bev = 6) { target.box(c, h, rotZ(yaw), col, bev); return addBox(c, h, yaw, &target == &wood ? Surf::Wood : Surf::Stone); };
	auto stack = [&](V3 b, float r, float hh, Col col) { // columna de roca con cima plana
		prop.cyl(b - V3(0, 0, 150), b + V3(0, 0, hh - 22), r * 1.05f, r * .97f, 18, col);
		turf.cyl(b + V3(0, 0, hh - 22), b + V3(0, 0, hh), r * 1.02f, r, 18, shade(kGrassHi, .9f));
		for (int i = 0; i < 6; i++) { float a = float(i) * 1.05f + b.x; prop.ball(b + V3(std::cos(a) * r * .8f, std::sin(a) * r * .8f, hh * .2f + 20 * float(i % 3)), {r * .4f, r * .4f, r * .5f}, 12, shade(col, .9f), .25f, a); }
		return addCyl(b - V3(0, 0, 150), r, hh + 150, Surf::Grass);
	};
	auto skyIsle = [&](V3 top, float r) { // isla flotante
		turf.cyl(top - V3(0, 0, 40), top, r * .98f, r, 26, kGrassHi);
		prop.ball(top - V3(0, 0, 40), {r * .92f, r * .92f, r * .8f}, 22, kRock, .22f, top.x * .01f);
		// Media bola superior oculta bajo el césped: se recorta aplastándola
		for (Vtx& q : prop.v) if (len2D(q.p - top) < r * 1.2f && q.p.z > top.z - 12 && q.p.z < top.z + r && q.c.g < .3f) q.p.z = top.z - 12;
		return addCyl(top - V3(0, 0, 55), r, 55, Surf::Grass);
	};
	auto trail = [&](V3 a, V3 b, int n, float up) { for (int i = 0; i < n; i++) { V3 p = lerp(a, b, n > 1 ? float(i) / float(n - 1) : 0); biscuits.push_back(ground(p.x, p.y, up)); } };
	auto sign = [&](float x, float y, const char* t, float r = 330) {
		V3 g = ground(x, y); signs.push_back({g, t, r});
		wood.box(g + V3(0, 0, 40), {5, 5, 48}, Quat(), kWood, 2); wood.box(g + V3(-6, 0, 92), {4, 46, 27}, Quat(), kWoodHi, 3);
		wood.box(g + V3(-11, 0, 92), {1.5f, 30, 3}, Quat(), kWood, 1); wood.box(g + V3(-11, 6, 82), {1.5f, 24, 3}, Quat(), kWood, 1);
	};

	spawn = ground(-7300, 0); village = ground(kVillage.x, kVillage.y); turtle = ground(-3500, 420); arena = {kVolcano.x, kVolcano.y, height(kVolcano.x, kVolcano.y)};
	trail({-6800, 0, 0}, {-4500, 0, 0}, 8, 45);
	sign(-6700, 230, "Mueve con WASD o el stick. ESPACIO/A salta: mantén para llegar más alto. Encadena tres saltos corriendo para el TRIPLE SALTO.");
	sign(-6000, -250, "Mantén MAYÚS/RT para ESPRINTAR a cuatro patas. Salta en plena carrera y llegarás mucho más lejos.");
	sign(-5200, 260, "En el aire, pulsa y MANTÉN salto otra vez: tus orejas-hélice te sostienen y su viento derriba a quien esté debajo.");
	sign(-4250, -250, "Clic izquierdo/X: COLA TORNADO. Clic derecho/B: MORDISCO. Ctrl/LT en el aire: PISOTÓN; salta justo al caer y rebotarás altísimo.");

	sign(-3950, -420, "La leyenda cuenta que Ícaro perdió aquí sus ALAS. Volverán a la plaza cuando alguien reúna 3 huesos dorados.");

	// --- Aldea: caseta, altar y tortuga ---
	V3 hut = village + V3(500, -650, 0);
	solidBox(wood, hut + V3(0, 0, 130), {190, 160, 130}, .5f, {.75f, .16f, .1f});
	for (float s : {-1.f, 1.f}) wood.box(hut + rotZ(.5f).rot({0, s * 105, 320}), {215, 135, 10}, rotZ(.5f) * rotX(-s * .72f), {.16f, .25f, .5f}, 4);
	addBox(hut + V3(0, 0, 330), {190, 60, 70}, .5f, Surf::Wood);
	wood.cyl(hut + rotZ(.5f).rot({-186, 0, 110}), hut + rotZ(.5f).rot({-194, 0, 110}), 85, 85, 24, {.02f, .015f, .012f});
	wood.box(hut + rotZ(.5f).rot({-194, 0, 225}), {4, 62, 17}, rotZ(.5f), {.9f, .85f, .7f}, 3);
	for (int i = 0; i < 8; i++) { // altar de los huesos
		float a = float(i) * kPi / 4 + kPi / 8; V3 g = ground(village.x + std::cos(a) * 300, village.y + std::sin(a) * 300);
		prop.cyl(g - V3(0, 0, 20), g + V3(0, 0, 62), 34, 26, 12, kStone); prop.cyl(g + V3(0, 0, 62), g + V3(0, 0, 74), 36, 36, 12, shade(kStone, 1.15f));
		addCyl(g - V3(0, 0, 20), 34, 94); altar.push_back(g + V3(0, 0, 112));
	}
	prop.cyl(village - V3(0, 0, 20), village + V3(0, 0, 14), 215, 205, 36, shade(kStone, .9f)); addCyl(village - V3(0, 0, 20), 208, 34);
	gold.cyl(village + V3(0, 0, 14), village + V3(0, 0, 17), 120, 118, 36, {1, .62f, .14f});
	bones[2] = village + V3(0, -120, 80); bones[3] = village + V3(0, 120, 80);
	for (int i = 0; i < 5; i++) puppyHomes.push_back(ground(village.x - 520 + float(i) * 60, village.y - 480 - float(i % 2) * 110));

	// --- Ruinas: pozo de saltos de pared (hueso 5) ---
	V3 ru = ground(kRuins.x, kRuins.y);
	solidBox(prop, ru + V3(0, 390, 460), {250, 250, 500}, 0, kStone, 14); // torre
	solidBox(prop, ru + V3(0, -190, 620), {250, 50, 660}, 0, shade(kStone, .85f), 10); // muro
	for (int i = 0; i < 9; i++) { prop.box(ru + V3(0, 390, 20 + float(i) * 110), {256, 256, 6}, Quat(), shade(kStone, .6f), 2); prop.box(ru + V3(0, -190, 20 + float(i) * 135), {256, 56, 6}, Quat(), shade(kStone, .55f), 2); }
	for (int i = 0; i < 7; i++) { // columnas caídas y en pie
		float a = .4f + float(i) * .75f, hh = i % 3 == 0 ? 330.f : 140.f + 40 * float(i % 4); V3 g = ground(ru.x + std::cos(a) * 780, ru.y + std::sin(a) * 780);
		prop.cyl(g - V3(0, 0, 30), g + V3(0, 0, hh), 46, 42, 14, kStone); prop.box(g + V3(0, 0, hh + 12), {58, 58, 13}, Quat(), kStone, 5); addCyl(g - V3(0, 0, 30), 50, hh + 55);
	}
	bones[5] = ru + V3(0, 390, 1030); sign(-420, -5750, "¡Paredes gemelas! Salta contra una y vuelve a saltar al tocarla: SALTO DE PARED.");
	trail({-2700, -1200, 0}, {-500, -5200, 0}, 9, 45);
	for (int i = 0; i < 5; i++) biscuits.push_back(ru + V3(0, i % 2 ? -60.f : 60.f, 180 + float(i) * 170));

	// --- Islas del cielo (hueso 1) ---
	V3 pd = ground(-2300, 2500); pads.push_back(pd);
	float sz = pd.z + 1050; V3 s0(-2300, 3050, sz), s1(-1500, 3500, sz + 170), s2(-300, 3150, sz + 330), s3(300, 2300, sz + 560);
	skyIsle(s0, 290); skyIsle(s1, 210); skyIsle(s2, 230); skyIsle(s3, 330);
	V3 side = s0 + V3(-820, 250, 130); skyIsle(side, 170); puppies.push_back(side);
	movers.push_back({s1 + V3(330, -40, 40), s2 + V3(-340, 60, 40), 6, {95, 95, 14}, addBox({}, {95, 95, 14}, 0, Surf::Wood)});
	V3 st = s2 + V3(170, -430, 200); skyIsle(st, 120);
	bones[1] = s3 + V3(60, -60, 80);
	for (V3 c : {s0, s1, s2}) for (int i = 0; i < 3; i++) biscuits.push_back(c + V3(std::cos(float(i) * 2.1f) * 110, std::sin(float(i) * 2.1f) * 110, 45));
	sign(-2650, 2250, "¡Salta sobre el muelle! Las islas del cielo guardan un hueso... y se oye un ladridito.");

	// --- Laguna contrarreloj (hueso 4) ---
	button = ground(450, 3930); sign(150, 3850, "PISOTÓN sobre el botón: las plataformas de luz solo duran 16 segundos. ¡Corre!");
	V3 mid(kLagoon.x, kLagoon.y, 0); stack(mid - V3(0, 0, 300), 190, 300 + 560, kRock);
	bones[4] = mid + V3(0, 0, 640);
	V3 tp[6] = {{450, 4330, 0}, {150, 4720, 0}, {420, 5100, 0}, {860, 5320, 0}, {1010, 5760, 0}, {820, 6120, 0}};
	float bz = std::max(button.z, 60.f);
	for (int i = 0; i < 6; i++) { float z = lerpf(bz + 20, 470, float(i) / 5); int k = addBox({tp[i].x, tp[i].y, z}, {100, 100, 12}, 0, Surf::Energy); solids[size_t(k)].on = false; timed.push_back(k); }
	trail({-1900, 1500, 0}, {300, 3700, 0}, 7, 45);

	// --- Naufragio (hueso 6) ---
	V3 ship(-7900, 7050, 0);
	{
		const float L = 620, W = 200;
		for (int i = 0; i < 14; i++) for (float s : {-1.f, 1.f}) { // cuadernas del casco
			float a = float(i) / 13 * 2 - 1, w = W * std::sqrt(std::max(.03f, 1 - a * a * .95f)); V3 q(ship.x + a * L, ship.y + s * w, 0);
			wood.box(q + V3(0, 0, 60), {50, 14, 180}, rotZ(-s * a * .75f) * rotX(s * .18f), i % 2 ? kWood : shade(kWoodHi, .8f), 5);
		}
		solidBox(wood, ship + V3(0, 0, 60), {560, 170, 180}, 0, shade(kWood, .85f)); shipDeck = ship + V3(0, 0, 240);
		for (int i = 0; i < 18; i++) wood.box(ship + V3(-535 + float(i) * 63, 0, 242), {28, 172, 3}, Quat(), i % 2 ? kWoodHi : shade(kWoodHi, .85f), 1);
		solidBox(wood, ship + V3(-430, 0, 330), {130, 165, 95}, 0, kWoodHi);
		wood.cyl(ship + V3(150, 0, 240), ship + V3(150, 0, 1120), 26, 18, 12, kWood); addCyl(ship + V3(150, 0, 240), 26, 880, Surf::Wood);
		solidBox(wood, ship + V3(-60, 90, 520), {90, 70, 12}, 0, kWoodHi); solidBox(wood, ship + V3(200, 170, 660), {90, 80, 12}, 0, kWoodHi);
		solidBox(wood, ship + V3(330, -90, 800), {80, 80, 12}, 0, kWoodHi);
		wood.cyl(ship + V3(150, 0, 925), ship + V3(150, 0, 945), 120, 130, 18, kWoodHi); addCyl(ship + V3(150, 0, 915), 128, 30, Surf::Wood);
		for (int i = 0; i < 9; i++) { V3 a = ship + V3(60 - float(i) * 34, 0, 900 - 12 * std::sin(float(i) * .7f)), b = a + V3(-34, 0, 0); // vela rasgada
			float hh = 330 - 55 * float((i * 7) % 4); V3 d(0, 40 * std::sin(float(i) * .8f), -hh); leaf.quad(a, b, b + d, a + d, {.8f, .74f, .6f}); leaf.quad(a, a + d, b + d, b, {.8f, .74f, .6f}); }
	}
	bones[6] = ship + V3(80, 0, 1025);
	V3 sh[4] = {{-6350, 5600, 0}, {-6600, 6000, 0}, {-6900, 6350, 0}, {-7200, 6780, 0}};
	for (int i = 0; i < 4; i++) { stack(V3(sh[i].x, sh[i].y, -300), i == 3 ? 110.f : 130.f, 300 + 110 + 55 * float(i), kRock); biscuits.push_back(sh[i] + V3(0, 0, 155 + 55 * float(i))); }
	for (int i = 0; i < 4; i++) biscuits.push_back(shipDeck + V3(-200 + float(i) * 160, -90, 45));
	sign(-5700, 5150, "Naufragio de la 'Croqueta Veloz'. El vigía escondió algo brillante en lo alto del mástil.");
	trail({-3700, 1200, 0}, {-5900, 5000, 0}, 7, 45);

	// --- Volcán: cumbre (hueso 0) y arena del jefe (hueso 7) ---
	for (size_t i = 20; i < path.size(); i += 24) biscuits.push_back(ground(path[i].x, path[i].y, 45));
	V3 pe = path.back(), dir = norm(V3(pe.x, pe.y, 0) - kVolcano); float a0 = std::atan2(dir.y, dir.x);
	for (int i = 0; i < 4; i++) { float a = a0 + .26f * float(i + 1); V3 b(kVolcano.x + std::cos(a) * 1230, kVolcano.y + std::sin(a) * 1230, 2560); stack(b, i == 3 ? 150.f : 105.f, 200 + 170 * float(i + 1), kLavaRock); if (i == 3) bones[0] = b + V3(0, 0, 200 + 680 + 80); }
	bones[7] = arena + V3(0, 0, 90); pads.push_back(arena + V3(-700, 0, 0));
	sign(-350, -330, "Sendero al cráter. Dicen que el REY CANGREJO duerme arriba y que solo despierta ante quien lleve 4 huesos.");
	for (int i = 0; i < 46; i++) { // grietas de lava alrededor de la arena
		float a = float(i) / 46 * 2 * kPi, w = 45 + 25 * noise({float(i), 0, 0}); V3 d(std::cos(a), std::sin(a), 0), s(-d.y, d.x, 0), c = arena + d * 845.f; c.z = height(c.x, c.y) + 7;
		glow.quad(c - s * 62 - d * w * .4f, c + d * w * .5f - s * 30, c + s * 62 + d * w * .2f, c - d * w * .5f + s * 20, {1, .2f, .02f});
	}
	for (int i = 0; i < 12; i++) { float a = float(i) * .52f; V3 g = ground(kVolcano.x + std::cos(a) * 1010, kVolcano.y + std::sin(a) * 1010); prop.ball(g, {110, 90, 120.f + 40 * float(i % 3)}, 14, kLavaRock, .3f, a * 3); addCyl(g - V3(0, 0, 60), 105, 220.f + 45 * float(i % 3)); }

	// --- Cachorros restantes (el primero está en el cielo) ---
	stack(ground(-4500, -3600), 140, 340, kRock); puppies.push_back(ground(-4500, -3600, 340));
	puppies.push_back(ground(3300, -6900)); puppies.push_back(ground(8150, 500));
	stack({-3000, -9700, -400}, 150, 520, kRock); puppies.push_back({-3000, -9700, 120});
	sign(-4200, -3250, "Agáchate quieta y salta: VOLTERETA ATRÁS. Agáchate corriendo y salta: SALTO LARGO.");
	trail({900, -6400, 0}, {3000, -6800, 0}, 5, 45); trail({4500, -6000, 0}, {7700, -400, 0}, 7, 45);

	for (V3 c : {V3(-5200, 900, 0), V3(-1900, -1700, 0), V3(-1200, -3900, 0), V3(1700, -6500, 0), V3(2600, -6500, 0), V3(-1000, 2100, 0), V3(-4300, 2600, 0), V3(-4900, 3700, 0), V3(6900, -2700, 0), V3(7700, 900, 0), V3(5600, 5200, 0)}) crabs.push_back(ground(c.x, c.y));
	for (size_t i : {70u, 130u, 190u}) crabs.push_back(ground(path[i].x, path[i].y));
	for (V3 c : {V3(-3600, -2300, 0), V3(-900, -4700, 0), V3(-600, 2850, 0), V3(-4700, 3300, 0), V3(3700, -6500, 0), V3(7900, -900, 0)}) urchins.push_back(ground(c.x, c.y));
	for (size_t i : {100u, 160u, 220u}) { V3 d = norm(V3(path[i].x, path[i].y, 0) - kVolcano); urchins.push_back(ground(path[i].x + d.x * 100, path[i].y + d.y * 100)); }

	meshes.push_back(std::move(wood)); meshes.push_back(std::move(turf));
	meshes.push_back(std::move(prop)); meshes.push_back(std::move(gold)); meshes.push_back(std::move(glow)); meshes.push_back(std::move(leaf));
}

void World::scatter() {
	Rng r(4242);
	const int G = 8; const float cs = 2 * kHalf / G;
	std::vector<Mesh> grass(G * G), props(G * G), fronds(G * G);
	auto cellOf = [&](V3 p) { return size_t(clampf(std::floor((p.y + kHalf) / cs), 0, G - 1) * G + clampf(std::floor((p.x + kHalf) / cs), 0, G - 1)); };
	auto pathDist = [&](V3 p) { float d = 1e9f; if (len2D(p - kVolcano) < 4700) for (size_t i = 0; i < path.size(); i += 3) d = std::min(d, len2D(p - path[i])); return d; };
	auto blocked = [&](V3 p, float m) { // no tapa caminos, objetos ni sólidos
		if (len2D(p - village) < 620 + m || len2D(p - spawn) < 260 + m || len2D(p - kRuins) < 420 + m || pathDist(p) < 260 + m) return true;
		for (const Solid& s : solids) if (len2D(p - s.c) < len2D(s.h) + m && s.bottom() < p.z + 200) return true;
		for (const auto* l : {&biscuits, &pads, &puppies, &urchins, &crabs}) for (V3 q : *l) if (len2D(p - q) < 60 + m) return true;
		for (const Sign& s : signs) if (len2D(p - s.p) < 60 + m) return true;
		return len2D(p - button) < 250 + m || len2D(p - turtle) < 90 + m;
	};
	auto palm = [&](V3 g, float hh, float yaw) {
		size_t c = cellOf(g); Mesh &tr = props[c], &lf = fronds[c]; V3 lean(std::cos(yaw), std::sin(yaw), 0), prev = g - V3(0, 0, 20);
		tr.surface = layer::Bark;
		const int S = 9;
		for (int i = 1; i <= S; i++) { float t = float(i) / S; V3 q = g + V3(0, 0, hh * t) + lean * (hh * .28f * t * t); tr.cyl(prev, q, lerpf(24, 13, t) * 1.08f, lerpf(22, 12, t), 9, shade({.4f, .27f, .15f}, i % 2 ? 1.f : .8f), false); prev = q; }
		for (int k = 0; k < 3; k++) { float a = yaw + float(k) * 2.1f; tr.ball(prev + V3(std::cos(a) * 15, std::sin(a) * 15, -10), {11, 11, 12}, 10, {.2f, .1f, .04f}); }
		for (int k = 0; k < 11; k++) {
			float a = yaw + float(k) * 2 * kPi / 11 + r.range(-.15f, .15f), L = r.range(200, 265), up = r.range(.25f, .75f); V3 d(std::cos(a), std::sin(a), 0), s(-d.y, d.x, 0);
			auto P = [&](float t) { return prev + d * (L * t * (1 - .15f * t)) + V3(0, 0, L * (up * t - 1.05f * t * t)); };
			Col gc = shade(kLeaf, r.range(.85f, 1.3f));
			for (int q = 0; q < 14; q++) { // folíolos a ambos lados del nervio
				float t = float(q + 1) / 15, w = 62 * std::sin(kPi * std::pow(t, .7f)) + 8; V3 a0 = P(t - .055f), a1 = P(t + .02f);
				for (float sd : {-1.f, 1.f}) { V3 tip = P(t + .07f) + s * (sd * w) - V3(0, 0, w * .35f); Col cc = mix(gc, kGrassHi, t * .35f);
					if (sd > 0) lf.tri(a0, a1, tip, cc, t * .5f, t * .5f, t); else lf.tri(a1, a0, tip, cc, t * .5f, t * .5f, t); }
			}
		}
		addCyl(g - V3(0, 0, 20), 24, hh * .55f, Surf::Wood);
	};
	int made = 0;
	for (int i = 0; i < 9000 && made < 150; i++) {
		V3 p = ground(r.range(-9500, 9500), r.range(-9500, 9500)); if (p.z < 60 || p.z > 520 || normal(p.x, p.y).z < .9f || blocked(p, 130)) continue;
		if (noise(p * .0007f + V3(8, 8, 8)) < -.1f && p.z > 200) continue; // se agrupan en bosquecillos y playa
		palm(p, r.range(380, 640), r.range(0, 6.28f)); made++;
	}
	made = 0;
	for (Mesh& m : props) m.surface = layer::Stone;
	for (int i = 0; i < 6000 && made < 130; i++) {
		V3 p = ground(r.range(-9800, 9800), r.range(-9800, 9800)); if (p.z < -150 || p.z > 1900 || blocked(p, 170)) continue;
		float s = r.range(35, 130); props[cellOf(p)].ball(p, {s, s * r.range(.7f, 1), s * r.range(.6f, .95f)}, 14, len2D(p - kVolcano) < 3600 ? kLavaRock : kRock, .28f, float(i));
		if (s > 60) addCyl(p - V3(0, 0, s * .5f), s * .78f, s * 1.05f);
		made++;
	}
	const Col petals[4] = {{.95f, .75f, .08f}, {.9f, .15f, .25f}, {.55f, .25f, .85f}, {.95f, .92f, .88f}};
	for (int i = 0; i < 46000; i++) { // hierba y flores
		V3 p = ground(r.range(-9000, 9000), r.range(-9000, 9000)); V3 n = normal(p.x, p.y);
		if (p.z < 165 || p.z > 640 || n.z < .87f || len2D(p - village) < 520 || len2D(p - kRuins) < 300) continue;
		if (noise(p * .0014f + V3(1, 2, 3)) < -.25f || pathDist(p) < 230) continue;
		Mesh& m = grass[cellOf(p)]; Col c = mix(kGrass, kGrassHi, r.range(.2f, 1.1f));
		for (int k = 0; k < 8; k++) {
			float a = r.range(0, 6.28f), hh = r.range(14, 36); V3 s(std::cos(a) * 3.2f, std::sin(a) * 3.2f, 0), o = p + V3(r.range(-34, 34), r.range(-34, 34), -3), tip = o + V3(-s.y, s.x, 0) * r.range(1, 4) + V3(0, 0, hh);
			int q = int(m.v.size()); // normales del suelo: la hierba se funde con el terreno
			m.v.push_back({o - s, n, shade(c, .7f), 0}); m.v.push_back({o + s, n, shade(c, .7f), 0}); m.v.push_back({tip, n, shade(c, 1.3f), 1}); m.t.insert(m.t.end(), {q, q + 1, q + 2});
		}
		if (i % 23 == 0) { V3 o = p + V3(0, 0, 34); Col pc = petals[(i / 23) % 4]; m.tri(p + V3(-1.5f, 0, 0), p + V3(1.5f, 0, 0), o, kLeaf, 0, 0, 1);
			for (int k = 0; k < 5; k++) { float a = float(k) * 1.2566f; m.tri(o, o + V3(std::cos(a) * 9, std::sin(a) * 9, 4), o + V3(std::cos(a + 1) * 9, std::sin(a + 1) * 9, 4), pc, 1, 1, 1); } }
	}
	for (auto* g : {&grass, &fronds, &props}) for (Mesh& m : *g) if (!m.v.empty()) { m.mat = g == &props ? Mat::Prop : Mat::Foliage; m.shadow = g != &grass; meshes.push_back(std::move(m)); }
}

} // namespace hera
