// Bots que juegan con los mismos mandos que una persona. Uso: test_core [nombre]; sin nombre, los ejecuta todos.
#include "Game.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <functional>
using namespace hera;

struct Bot {
	Game g; Input in; float t = 0;
	Bot() { g.headless = true; g.init(); press([&] { in.jump = true; }); tick(20); }
	void tick(int n = 1) { for (int i = 0; i < n; i++) { g.step(1 / 60.f, in); t += 1 / 60.f; } }
	void press(const std::function<void()>& f) { in = Input{}; tick(30); f(); tick(2); in = Input{}; tick(2); }
	void put(V3 p) { g.pl.p = p + V3(0, 0, 3); g.pl.v = {}; in = Input{}; tick(20); }
	float steer(V3 to, float slow = 60) { V3 d = to - g.pl.p; float l = len2D(d), k = l > 1 ? std::fmin(1.f, l / slow) / l : 0, c = std::cos(g.camYaw), s = std::sin(g.camYaw); in.my = (d.x * c + d.y * s) * k; in.mx = (-d.x * s + d.y * c) * k; return l; }
	bool walk(V3 to, float r = 40, float limit = 20) { float end = t + limit; while (t < end) { if (steer(to) < r) { in = Input{}; tick(4); return true; } tick(); } in = Input{}; return false; }
	// kind: 0 salto + hélice, 1 voltereta atrás, 2 salto largo
	bool hop(V3 to, int kind = 0, float tol = 90) {
		in = Input{}; if (kind == 1) { tick(12); in.crouch = true; tick(8); } else if (kind == 2) { steer(to); tick(14); in.crouch = true; tick(2); }
		in.jump = true; tick(2); in.crouch = false; bool hov = false;
		for (int i = 0; i < 260; i++) {
			float l = steer(to, 110); Player& p = g.pl;
			if (!hov && i > 6 && p.v.z < 0 && p.p.z < to.z + 130 && l > 60) { in.jump = false; tick(); in.jump = true; hov = true; }
			if (hov && l < 30) in.jump = false;
			tick(); if (p.grounded && i > 4) break; if (p.swimming) break;
		}
		in = Input{}; tick(3);
		bool ok = g.pl.grounded && len2D(g.pl.p - to) < tol && std::fabs(g.pl.p.z - to.z) < 60;
		if (!ok) printf("   salto fallido: en (%.0f %.0f %.0f), objetivo (%.0f %.0f %.0f)\n", g.pl.p.x, g.pl.p.y, g.pl.p.z, to.x, to.y, to.z);
		return ok;
	}
	void pound() { in = Input{}; in.jump = true; tick(14); in.jump = false; in.crouch = true; tick(3); in.crouch = false; tick(40); }
	V3 top(int s) const { const Solid& q = g.world.solids[size_t(s)]; return {q.c.x, q.c.y, q.top()}; }
	int solidAt(float x, float y, float minZ = -1e9f) const { for (size_t i = 0; i < g.world.solids.size(); i++) { const Solid& s = g.world.solids[i]; if (len2D(s.c - V3(x, y, 0)) < 5 && s.top() > minZ) return int(i); } return -1; }
};
#define CHECK(c) do { if (!(c)) { printf("   falla: %s (línea %d) pos (%.0f %.0f %.0f)\n", #c, __LINE__, b.g.pl.p.x, b.g.pl.p.y, b.g.pl.p.z); return false; } } while (0)

static bool camino(Bot& b) { // playa -> aldea -> sendero -> borde del cráter, todo a pie
	CHECK(b.g.mode == Mode::Play && b.g.pl.grounded);
	CHECK(b.walk({-5000, 100, 0})); CHECK(b.walk({-3700, 0, 0})); CHECK(b.walk({-3350, 330, 0})); CHECK(b.walk({-2500, 300, 0}));
	for (size_t i = 0; i < b.g.world.path.size(); i += 6) { b.g.pl.invuln = 1; CHECK(b.walk(b.g.world.path[i], 90, 12)); }
	CHECK(b.g.pl.p.z > 2600); CHECK(b.g.biscuitCount() >= 10); return true;
}
static bool cumbre(Bot& b) {
	V3 e = b.g.world.path.back(); b.put(b.g.world.ground(e.x, e.y));
	float a0 = std::atan2(e.y, e.x - 3800);
	for (int i = 0; i < 4; i++) { float a = a0 + .26f * float(i + 1); int s = b.solidAt(3800 + std::cos(a) * 1230, std::sin(a) * 1230, 2500); CHECK(s >= 0); CHECK(b.hop(b.top(s), 1)); }
	b.tick(20); CHECK(b.g.boneGot[0]); return true;
}
static bool cielo(Bot& b) {
	World& w = b.g.world; V3 p = w.pads[0]; float z = p.z + 1050;
	b.put(w.ground(p.x, p.y - 260)); V3 s0(-2300, 3050, z);
	b.in.my = 0; for (int i = 0; i < 400 && b.g.pl.p.z < z + 60; i++) { b.steer(p, 200); b.tick(); }
	for (int i = 0; i < 300 && !b.g.pl.grounded; i++) { b.steer(s0, 150); b.tick(); }
	CHECK(std::fabs(b.g.pl.p.z - z) < 5);
	V3 side = w.puppies[0]; CHECK(b.walk(s0 + V3(-190, 60, 0))); CHECK(b.hop(side)); b.tick(5); CHECK(b.g.puppyGot[0]);
	CHECK(b.walk(side + V3(100, -30, 0), 30)); CHECK(b.hop(s0 + V3(-150, 50, 0), 0, 160));
	V3 s1(-1500, 3500, z + 170), s2(-300, 3150, z + 330), s3(300, 2300, z + 560), st = s2 + V3(170, -430, 200);
	CHECK(b.walk(s0 + V3(220, 125, 0), 30)); CHECK(b.hop(s1 + V3(-90, -50, 0), 0, 150)); CHECK(b.walk(s1 + V3(140, -20, 0), 25));
	int m = w.movers[0].solid;
	for (int i = 0; i < 900 && len2D(b.top(m) - w.movers[0].a) > 60; i++) b.tick();
	CHECK(b.hop(b.top(m), 0, 110));
	for (int i = 0; i < 900 && len2D(b.top(m) - w.movers[0].b) > 40; i++) { b.steer(b.top(m)); b.tick(); CHECK(b.g.pl.grounded); }
	CHECK(b.hop(s2 + V3(-110, 0, 0), 0, 150)); CHECK(b.walk(s2 + V3(60, -140, 0), 30)); CHECK(b.hop(st, 1)); CHECK(b.hop(s3 + V3(-60, 210, 0), 1, 160)); CHECK(b.walk(w.bones[1], 60)); b.tick(20); CHECK(b.g.boneGot[1]); return true;
}
static bool laguna(Bot& b) {
	World& w = b.g.world; b.put(w.ground(w.button.x, w.button.y)); b.pound(); CHECK(b.g.timedLeft > 10);
	for (int k : w.timed) CHECK(b.hop(b.top(k)));
	int mid = b.solidAt(500, 6000, 300); CHECK(mid >= 0); CHECK(b.hop(b.top(mid) + V3(80, 30, 0), 0, 150)); b.walk(w.bones[4], 60, 3); b.tick(10); CHECK(b.g.boneGot[4]);
	printf("   sobraron %.1f s\n", b.g.timedLeft); return true;
}
static bool ruinas(Bot& b) {
	World& w = b.g.world; b.put(w.ground(-60, -6200)); V3 bone = w.bones[5]; Player& p = b.g.pl;
	b.in.jump = true; b.tick(16); b.in.jump = false; float dir = 1; int kicks = 0;
	for (int i = 0; i < 1500; i++) {
		V3 t(p.p.x, p.p.y + dir * 300, 0); if (p.p.z > bone.z - 60) t = bone; b.steer(t); b.tick();
		if (p.wallT > .1f && p.p.z < bone.z - 90) { b.in.jump = true; b.tick(3); b.in.jump = false; dir = p.v.y > 0 ? 1.f : -1.f; kicks++; }
		if (b.g.boneGot[5]) { printf("   %d saltos de pared\n", kicks); return true; }
	}
	CHECK(b.g.boneGot[5]); return true;
}
static bool naufragio(Bot& b) {
	World& w = b.g.world; b.put(w.ground(-6060, 5260)); V3 s(-7900, 7050, 0);
	const float sx[4] = {-6350, -6600, -6900, -7200}, sy[4] = {5600, 6000, 6350, 6780};
	for (int i = 0; i < 4; i++) CHECK(b.hop(b.top(b.solidAt(sx[i], sy[i])), 0, 110));
	CHECK(b.hop(s + V3(450, 60, 240), 0, 150)); CHECK(b.walk(s + V3(60, 90, 0), 30)); CHECK(b.walk(s + V3(-200, 60, 0), 30));
	CHECK(b.hop(s + V3(-60, 90, 532), 1)); CHECK(b.hop(s + V3(200, 170, 672))); CHECK(b.hop(s + V3(330, -90, 812))); CHECK(b.hop(s + V3(230, -30, 945), 0, 110));
	for (V3 q : {V3(170, -90, 0), V3(90, -60, 0), V3(80, 0, 0)}) b.walk(s + q, 25, 2);
	b.tick(10); CHECK(b.g.boneGot[6]); return true;
}
static bool cachorros(Bot& b) {
	World& w = b.g.world; b.put(w.puppies[2] + V3(-300, 200, 60)); b.g.pl.invuln = 9; CHECK(b.walk(w.puppies[2], 70)); b.put(w.puppies[3] + V3(-300, 0, 60)); CHECK(b.walk(w.puppies[3], 70));
	b.put(w.ground(-4500, -3330)); CHECK(b.hop(w.puppies[1], 1, 130));
	b.put(w.ground(-2700, -9000, 40)); for (int i = 0; i < 900 && len2D(b.g.pl.p - w.puppies[4]) > 215; i++) { b.steer(w.puppies[4]); b.tick(); } CHECK(b.g.pl.swimming); CHECK(b.hop(w.puppies[4], 0, 150));
	b.tick(5); CHECK(b.g.puppyCount() == 4); b.put(w.puppies[0]); b.tick(10); CHECK(b.g.puppyCount() == 5); CHECK(b.g.boneOut[2]);
	b.put(w.ground(w.village.x - 400, -120)); b.walk(w.bones[2], 60, 6); b.tick(30); CHECK(b.g.boneGot[2]); return true;
}
static bool galletas(Bot& b) { // todas flotan en un sitio alcanzable: ni enterradas ni dentro de un sólido
	World& w = b.g.world; int bad = 0;
	for (V3 c : w.biscuits) { if (c.z < w.height(c.x, c.y) + 5) { bad++; printf("   enterrada (%.0f %.0f)\n", c.x, c.y); } for (const Solid& s : w.solids) if (s.on && s.kind == Solid::Cyl && len2D(c - s.c) < s.h.x && c.z < s.top() && c.z > s.bottom()) { bad++; printf("   en sólido (%.0f %.0f %.0f)\n", c.x, c.y, c.z); } }
	CHECK(bad == 0); for (V3 c : w.biscuits) { b.g.pl.invuln = 1; b.g.pl.hp = 4; b.g.pl.p = c - V3(0, 0, 40); b.g.pl.v = {}; b.tick(1); }
	CHECK(b.g.biscuitCount() == int(w.biscuits.size())); CHECK(b.g.boneOut[3]); return true;
}
static bool jefe(Bot& b) {
	Game& g = b.g; b.put(g.world.arena + V3(-420, 200, 0)); b.tick(60); CHECK(g.boss.s == Game::BossS::Sleep); // sin huesos no despierta
	for (int i : {0, 1, 4, 5}) g.boneGot[i] = true;
	int lost = 0, hp = g.pl.hp; float side = 1;
	for (int i = 0; i < 60 * 90 && g.boss.s != Game::BossS::Dead; i++) {
		V3 to = g.boss.p - g.pl.p; V3 d = norm({to.x, to.y, 0}), o = g.pl.p - g.world.arena; b.in = Input{};
		if (g.boss.s == Game::BossS::Dizzy) { b.steer(g.boss.p, 1); if (len2D(to) < 255) b.in.spin = i % 4 < 2; }
		else if (g.boss.s == Game::BossS::Charge || g.boss.s == Game::BossS::Tell) { V3 q(-d.y * side, d.x * side, 0); if (len2D(o + q * 200) > 700) { side = -side; q = -q; } b.steer(g.pl.p + q * 300, 1); if (g.boss.s == Game::BossS::Charge && len2D(to) < 480) b.in.jump = true; }
		else { V3 q = -d * 1.f - norm({o.x, o.y, 0}) * (len2D(o) / 500); b.steer(g.pl.p + q * 300, 1); if (g.boss.ring > 0 && len2D(to) - g.boss.ring < 170 && len2D(to) > g.boss.ring) b.in.jump = true; }
		if (b.in.jump == false && !g.pl.grounded && g.pl.v.z > 0) b.in.jump = true;
		b.tick(); if (g.pl.hp < hp) lost++; hp = g.pl.hp;
	}
	CHECK(g.boss.s == Game::BossS::Dead); printf("   vencido, golpes recibidos: %d\n", lost); b.in = Input{}; b.tick(40);
	CHECK(b.walk(g.world.bones[7], 80) || g.boneGot[7]); b.tick(20); CHECK(g.boneGot[7]);
	b.tick(150); for (int i = 0; i < 500 && g.pl.p.z < g.world.arena.z + 900; i++) { b.steer(g.world.pads[1], 150); b.tick(); } CHECK(g.pl.p.z > g.world.arena.z + 800); return true; // el muelle permite salir
}
static bool camara(Bot& b) { // en la arena, la cámara nunca queda dentro del suelo ni de una roca
	Game& g = b.g; for (int i : {0, 1, 4, 5}) g.boneGot[i] = true;
	for (int k = 0; k < 96; k++) {
		float a = float(k % 12) * kPi / 6, r = k < 48 ? 640.f : 350.f; g.boss = Game::Boss{}; g.boss.p = g.world.arena; g.pl.v = {};
		g.pl.p = g.world.arena + V3(std::cos(a) * r, std::sin(a) * r, 5); g.camYaw = float(k / 12 % 4) * kPi / 2 + a;
		for (int i = 0; i < 60; i++) { g.pl.invuln = 9; b.tick(); if (i < 30) continue; V3 c = g.camPos; CHECK(c.z > g.world.height(c.x, c.y) + 30);
			for (const Solid& s : g.world.solids) CHECK(!(s.on && s.kind == Solid::Cyl && s.h.x > 40 && len2D(c - s.c) < s.h.x && c.z < s.top() && c.z > s.bottom())); }
	}
	return true;
}
static bool esprint(Bot& b) {
	Game& g = b.g; g.headless = false; V3 a = g.world.ground(-6700, -120); b.put(a);
	auto low = [&](float x0, float x1) { float z = 1e9f; for (const Vtx& v : g.dog.mesh.v) if (v.p.x > x0 && v.p.x < x1) z = std::min(z, v.p.z); return z; };
	auto lit = [&] { float w = 0; for (size_t i = 0; i < g.trail.v.size(); i++) w = std::max(w, g.trail.v[i].a); return w; };
	b.in.my = 1; b.tick(40); float run = len2D(g.pl.v); CHECK(run > 780 && run < 840 && g.pl.anim == Anim::Run && lit() < .01f); int s0 = g.steps; b.tick(60); int walkSteps = g.steps - s0;
	b.put(a); b.in.my = 1; b.in.sprint = true; b.tick(40); CHECK(len2D(g.pl.v) > 1300 && g.pl.anim == Anim::Sprint && lit() > .8f && g.fov > 80); s0 = g.steps;
	float front = 1e9f, back = 1e9f, top = 0; for (int i = 0; i < 60; i++) { b.tick(); front = std::min(front, low(18, 60)); back = std::min(back, low(-60, 0)); for (const Vtx& v : g.dog.mesh.v) top = std::max(top, v.p.z); }
	printf("   patas delanteras a %.1f cm del suelo, traseras a %.1f; altura %.0f; pasos/s %d corriendo, %d al galope\n", front, back, top, walkSteps, g.steps - s0);
	CHECK(front > -7 && front < 7 && back > -7 && back < 7); CHECK(top < 112); CHECK(g.steps - s0 > walkSteps);
	b.in.sprint = false; b.tick(70); CHECK(len2D(g.pl.v) < 840 && g.pl.anim == Anim::Run && lit() < .01f && g.fov < 76);
	b.in = Input{}; b.in.sprint = true; b.tick(30); CHECK(!g.pl.sprinting && g.pl.anim == Anim::Idle); return true; // sin dirección no esprinta
}
static bool pasos(Bot& b) {
	Game& g = b.g; World& w = g.world; g.timedLeft = 99;
	auto walkOn = [&](V3 p, V3 dir, Surf want) { b.put(p); g.pl.invuln = 9; int n = g.steps; bool ok = false; for (int i = 0; i < 25 && !ok; i++) { b.steer(g.pl.p + dir * 300); b.tick(); ok = g.steps > n && g.stepSurf == want; } if (!ok) printf("   en (%.0f %.0f %.0f) suena %d, se esperaba %d (%d pasos)\n", p.x, p.y, p.z, int(g.stepSurf), int(want), g.steps - n); return ok; };
	CHECK(walkOn(w.ground(-5000, 300), {1, 0, 0}, Surf::Grass)); CHECK(walkOn(w.path[130], norm(w.path[132] - w.path[130]), Surf::Dirt));
	CHECK(walkOn(w.shipDeck, {0, 1, 0}, Surf::Wood)); CHECK(walkOn(w.arena + V3(300, 0, 0), {0, 1, 0}, Surf::Gravel)); CHECK(walkOn(w.village + V3(-110, 0, 20), {1, 0, 0}, Surf::Metal));
	CHECK(walkOn(w.village + V3(160, -60, 20), {0, 1, 0}, Surf::Stone)); CHECK(walkOn(b.top(w.timed[0]) - V3(60, 0, 0), {1, 0, 0}, Surf::Energy));
	V3 beach, shore; for (float x = -7000; x > -10500; x -= 10) { float h = w.height(x, 0); if (h > 25 && h < 60) beach = w.ground(x, 0); if (h > -30 && h < -20) shore = w.ground(x, 0); }
	CHECK(walkOn(beach, {0, 1, 0}, Surf::Sand)); CHECK(walkOn(shore, {0, 1, 0}, Surf::Water));
	b.put(w.ground(-5000, 300)); int n = g.steps; b.in = Input{}; b.tick(60); CHECK(g.steps == n); // quieta, en silencio
	float bright[int(Surf::COUNT)]; // brillo medio: cruces por cero ponderados
	for (int s = 0; s < int(Surf::COUNT); s++) { Synth y; y.music = false; std::vector<int16_t> a(22050 * 2); y.step(Surf(s), 0); y.render(a.data(), 22050); double e = 0, d = 0; int pk = 0; for (size_t i = 2; i < a.size(); i += 2) { e += double(a[i]) * a[i]; double q = a[i] - a[i - 2]; d += q * q; pk = std::max(pk, std::abs(int(a[i]))); } bright[s] = float(std::sqrt(d / e)); printf("   superficie %d: pico %d, brillo %.3f\n", s, pk, double(bright[s])); CHECK(pk > 1500 && pk < 24000); }
	CHECK(bright[int(Surf::Grass)] > bright[int(Surf::Sand)] * 1.5f && bright[int(Surf::Stone)] > bright[int(Surf::Wood)] * 1.5f && bright[int(Surf::Dirt)] < bright[int(Surf::Rock)]); return true;
}
static bool animacion(Bot& b) {
	Dog& d = b.g.dog; const int N = int(Anim::Fly) + 1; const float dt = 1 / 60.f;
	auto pose = [](int a, float t) { PoseIn p; p.anim = Anim(a); p.t = t; p.time = 5 + t; p.speed = 1; float run = p.anim == Anim::Sprint ? 1360.f : 820.f; p.phase = std::fmod(t * run * (p.anim == Anim::Sprint ? .0145f : .021f), 2 * kPi); p.vel = {run, 0, 0}; return p; };
	// Todas se mueven, sin valores raros ni vértices disparados.
	for (int a = 0; a < N; a++) {
		d.animate(pose(a, 0), 0); std::vector<Vtx> first = d.mesh.v; float moved = 0, far = 0;
		for (int i = 1; i <= 40; i++) { d.animate(pose(a, float(i) * dt), dt); for (size_t k = 0; k < first.size(); k += 7) { const Vtx& v = d.mesh.v[k]; CHECK(std::isfinite(v.p.x + v.p.y + v.p.z + v.n.x)); moved = std::max(moved, len(v.p - first[k].p)); far = std::max(far, len(v.p - V3(0, 0, 58))); } }
		if (moved < 3 || far > 125) { printf("   animación %d: se mueve %.1f, alcanza %.0f\n", a, moved, far); CHECK(false); }
	}
	// Ningún cambio de estado da un tirón, ni siquiera a mitad de una voltereta.
	for (int a = 0; a < N; a++) for (int c : {int(Anim::Idle), int(Anim::Run), int(Anim::Sprint), int(Anim::Fall), int(Anim::Hover)}) if (a != c) {
		d.animate(pose(a, .2f), 0); for (int i = 1; i < 8; i++) d.animate(pose(a, .2f + float(i) * dt), dt);
		float jump = 0; for (int i = 0; i < 12; i++) { std::vector<Vtx> was = d.mesh.v; d.animate(pose(c, float(i) * dt), dt); for (size_t k = 0; k < was.size(); k += 31) jump = std::max(jump, len(d.mesh.v[k].p - was[k].p)); }
		if (jump > 48) { printf("   de %d a %d: salto de %.0f cm\n", a, c, jump); CHECK(false); }
	}
	// Las patas pisan el suelo justo cuando suena el paso y nunca lo atraviesan.
	struct Gait { Anim a; float speed; int feet; const float* falls; } gaits[] = {{Anim::Run, .3f, 2, kRunFalls}, {Anim::Run, 1, 2, kRunFalls}, {Anim::Crouch, .3f, 2, kRunFalls}, {Anim::Sprint, 1, 4, kGallopFalls}};
	for (const Gait& g : gaits) {
		PoseIn p; p.anim = g.a; p.speed = g.speed; p.time = 5; float deep = 9;
		for (int i = 0; i < 48; i++) { p.phase = float(i) * kPi / 24; d.animate(p, 0); for (const Vtx& v : d.mesh.v) deep = std::min(deep, v.p.z); }
		float worst = 0; for (int f = 0; f < g.feet; f++) { p.phase = g.falls[f] + .12f; d.animate(p, 0); float z = 1e9f; for (const Vtx& v : d.mesh.v) if ((v.p.y > 0) == (f % 2 == 1)) z = std::min(z, v.p.z); worst = std::max(worst, std::fabs(z)); }
		printf("   marcha %d a %.1f: hunde %.1f cm, contacto a %.1f cm\n", int(g.a), g.speed, -deep, worst); CHECK(deep > -4 && worst < 4);
	}
	// Parpadea, y al frenar en seco derrapa.
	float shut = 0; for (int i = 0; i < 300; i++) { PoseIn p; p.time = float(i) * dt; shut = std::max(shut, Dog::makePose(p).q[B_LIDL].y); } CHECK(shut > .6f);
	b.g.headless = false; b.put(b.g.world.ground(-6000, 100)); b.in.my = 1; b.tick(30); b.in.my = -1; b.tick(4); CHECK(b.g.pl.anim == Anim::Skid); b.tick(40); CHECK(b.g.pl.anim == Anim::Run); return true;
}
static bool vuelo(Bot& b) {
	Game& g = b.g; World& w = g.world; Player& p = g.pl;
	auto tap = [&](int gap) { b.in.jump = true; b.tick(2); b.in.jump = false; b.tick(gap); };
	auto air = [&](V3 q) { b.put(q); p.p = q; p.v = {}; p.grounded = false; p.ground = -1; p.coyote = 0; };
	// Sin tres huesos no hay alas y el salto en el aire sigue siendo la hélice.
	b.put(w.village); CHECK(!g.wings); b.put(w.ground(-5000, 300)); tap(10); b.in.jump = true; b.tick(3); CHECK(p.hovering && !p.flying); b.in = Input{}; b.tick(60);
	g.boneGot[5] = g.boneGot[6] = g.boneGot[4] = true; CHECK(g.wingsOut()); b.put(w.village + V3(-350, 0, 0)); CHECK(!g.wings); b.walk(w.village, 60, 5); CHECK(g.wings && g.wantsSave); b.tick(150);
	{ auto h = std::make_unique<Game>(); h->headless = true; h->init(g.save()); CHECK(h->wings && h->save() == g.save()); std::string old = g.save().substr(0, g.save().find(" ALAS")); auto o = std::make_unique<Game>(); o->headless = true; o->init(old); CHECK(!o->wings && o->bonesCount() == 3); }
	// Cada pulsación sube un poco más, también las muy seguidas.
	V3 base = w.ground(-5000, 300); b.put(base); tap(12); float z = p.p.z; for (int i = 0; i < 6; i++) { tap(20); CHECK(p.flying && p.p.z > z + 60); z = p.p.z; }
	b.put(base); tap(12); int flaps = 0; float last = 9; for (int i = 0; i < 88; i++) { b.in.jump = i < 80 && i % 8 < 4; b.tick(); if (p.flapT < last) flaps++; last = p.flapT; } b.in = Input{}; CHECK(flaps == 10);
	// Quieta frena y baja suave; con el stick mantiene rumbo y velocidad.
	b.tick(150); CHECK(len2D(p.v) < 60 || p.grounded); air(base + V3(0, 0, 2500)); tap(5); b.in.my = 1; b.tick(120); CHECK(p.flying && len2D(p.v) > 900 && p.v.z > -140); float z0 = p.p.z;
	// El picado gana velocidad y al soltarlo recupera buena parte de la altura.
	b.in.crouch = true; b.tick(50); float low = p.p.z, fast = len2D(p.v); CHECK(p.v.z < -1500 && fast > 1500); b.in.crouch = false; float top = low; for (int i = 0; i < 90; i++) { b.tick(); top = std::max(top, p.p.z); }
	printf("   picado: de %.0f a %.0f cm a %.0f cm/s, remonta a %.0f\n", z0, low, fast, top); CHECK(top > low + (z0 - low) * .35f && top < z0);
	// Las corrientes suben sin aletear.
	const Thermal& t = w.thermals[0]; air(t.p + V3(0, 0, 500)); b.in = Input{}; tap(4); z = p.p.z; b.tick(90); CHECK(p.flying && p.p.z > z + 700);
	// El sol derrite la cera, las alas se cierran y luego se recuperan.
	air({-5000, 300, 5600}); p.heat = 0; bool closed = false; for (int i = 0; i < 40 && !closed; i++) { tap(12); closed = p.melted; } CHECK(closed && !p.flying); for (int i = 0; i < 300 && p.melted; i++) b.tick(); CHECK(!p.melted && !p.grounded); tap(3); CHECK(p.flying);
	// Aterriza y, al caer al agua, deja de volar.
	b.in = Input{}; for (int i = 0; i < 1800 && !p.grounded; i++) b.tick(); CHECK(p.grounded && !p.flying); air({-10500, 0, 300}); b.tick(3); tap(3); CHECK(p.flying); for (int i = 0; i < 400 && !p.swimming; i++) b.tick(); CHECK(p.swimming && !p.flying);
	// Los aros están despejados y un bot completa la vuelta con los mandos.
	for (const Hoop& h : w.hoops) { CHECK(w.height(h.p.x, h.p.y) < h.p.z - 230); for (const Solid& s : w.solids) CHECK(len2D(s.c - h.p) > len2D(s.h) + 40 || s.top() < h.p.z - 120 || s.bottom() > h.p.z + 230); }
	b.put(base); b.tick(20); b.in.jump = true; b.tick(2); b.in.jump = false; b.tick(10); float start = b.t; int n = int(w.hoops.size()), passed = 0; int wait = 0;
	while (b.t < start + 200 && g.bestLap <= 0) {
		V3 to = w.hoops[size_t(g.lapT < 0 ? 0 : g.hoopNext)].p; float d = b.steer(to, 200); passed = std::max(passed, g.hoopNext);
		float need = to.z - p.p.z - 55; b.in.sprint = d > 2500; b.in.jump = false; if (--wait <= 0 && (need > d * .1f || p.grounded || p.swimming)) { b.in.jump = true; wait = 9; } b.in.crouch = need < -500 && d < -need * 1.2f; b.tick();
	}
	printf("   vuelta: %d/%d aros, %.0f s\n", passed, n, g.bestLap); CHECK(g.bestLap > 20 && g.bestLap < 120);
	b.in = Input{}; tap(3); CHECK(g.hud.marks.size() >= 3); for (const Mark& m : g.hud.marks) CHECK(std::fabs(m.ang) <= kPi && m.dist > 0);
	return true;
}
static bool mordisco(Bot& b) {
	Game& g = b.g; int hp = g.pl.hp;
	auto nip = [&] { b.in = Input{}; b.in.bite = true; b.tick(3); b.in = Input{}; b.tick(25); };
	b.put(g.crabs[0].p + V3(-230, 0, 0)); g.pl.p = g.crabs[0].p + V3(-230, 0, 0); g.pl.yaw = 0; nip(); CHECK(g.crabs[0].dead > 0 && g.pl.hp == hp);
	V3 c = g.crabs[1].p; g.pl.p = c + V3(-230, 0, 0); g.pl.yaw = kPi; g.pl.invuln = 9; nip(); CHECK(g.crabs[1].dead <= 0); // de espaldas no muerde
	V3 u = g.world.urchins[0]; b.put(u + V3(-220, 0, 0)); g.pl.yaw = 0; g.pl.invuln = 0; nip(); CHECK(!g.instances.empty() && g.pl.hp == hp); b.walk(u, 30, 2); CHECK(g.pl.hp == hp); // el erizo ya no está
	b.put(g.world.arena + V3(-330, 0, 0)); g.boss.s = Game::BossS::Dizzy; g.boss.t = -5; g.pl.yaw = 0; int bh = g.boss.hp; nip(); CHECK(g.boss.hp == bh - 1);
	g.headless = false; b.put(g.world.ground(-6000, 100)); b.in.bite = true; b.tick(8); Pose p = Dog::makePose(PoseIn{Anim::Bite, .1f, 0, 0, 0, 0, .95f}); CHECK(g.pl.anim == Anim::Bite && p.q[B_JAW].y > .4f); return true;
}
static bool partida(Bot& b) { // daño, muerte, guardado, final y pausa
	Game& g = b.g; int hp = g.pl.hp; b.put(g.world.urchins[0] + V3(-250, 0, 60)); b.walk(g.world.urchins[0], 60, 2); CHECK(g.pl.hp == hp - 1);
	g.pl.hp = 1; g.pl.invuln = 0; b.put(g.world.urchins[1] + V3(-250, 0, 60)); for (int i = 0; i < 100 && g.pl.hp == 1; i++) { b.steer(g.world.urchins[1]); b.tick(); } CHECK(g.pl.hp == 4 && len2D(g.pl.p - g.world.village) < 500);
	b.put(g.world.crabs[0] + V3(0, 0, 260)); g.pl.p = g.crabs[0].p + V3(0, 0, 260); b.tick(40); CHECK(g.crabs[0].dead > 0);
	for (int i = 0; i < 7; i++) g.boneGot[i] = true;
	g.boneOut[7] = true; g.boss.s = Game::BossS::Dead; g.puppyGot[2] = true; b.put(g.world.arena); b.tick(20); CHECK(g.mode == Mode::Ending && g.wantsSave);
	std::string s = g.save(); auto h = std::make_unique<Game>(); h->init(s); CHECK(h->save() == s && h->bonesCount() == 8 && h->puppyGot[2]); h->init("basura 1 2"); 
	b.in = Input{}; b.in.start = true; b.tick(); CHECK(g.hud.paused); V3 p = g.pl.p; b.tick(30); CHECK(len(p - g.pl.p) < .01f); return true;
}
static bool caos(Bot& b) { // mandos aleatorios: nunca atraviesa el suelo, ni NaN, ni se escapa
	Rng r(5); Game& g = b.g;
	for (int k = 0; k < 60 * 60 * 8; k++) {
		if (k % 11 == 0) { b.in.mx = r.range(-1, 1); b.in.my = r.range(-.6f, 1); b.in.jump = r.u() < .5f; b.in.spin = r.u() < .1f; b.in.crouch = r.u() < .15f; b.in.sprint = r.u() < .4f; b.in.bite = r.u() < .15f; b.in.camYaw = r.range(-.03f, .03f); }
		if (k == 60 * 60 * 4) g.wings = true; // la segunda mitad, volando
		if (k % 3600 == 0) { V3 q = g.world.crabs[size_t(k / 3600) % g.world.crabs.size()]; g.pl.p = q + V3(0, 0, 400); }
		g.step(k % 7 == 0 ? .05f : 1 / 60.f, b.in); V3 p = g.pl.p;
		CHECK(std::isfinite(p.x + p.y + p.z + g.camPos.x + g.camPos.z)); CHECK(p.z >= g.world.height(p.x, p.y) - 2); CHECK(len2D(p) < 13500 && p.z < 8000); CHECK(g.pl.hp >= 1 && g.pl.hp <= 4);
	}
	return true;
}
static bool texturas(Bot& b) {
	bool sand = false, grass = false, rock = false;
	bool seen[int(Mat::COUNT)][4] = {};
	auto checkMesh = [&](const Mesh& m) {
		if (m.mat == Mat::Ground) {
			for (const Vtx& v : m.v) {
				CHECK(v.surface >= 0 && v.a >= 0 && v.surface + v.a <= 1.00001f);
				sand |= v.surface + v.a < .01f;
				grass |= v.surface > .99f;
				rock |= v.a > .99f;
			}
			return true;
		}
		// Un triángulo no puede interpolar entre dos índices de textura.
		for (size_t i = 0; i < m.t.size(); i += 3) {
			float k = m.v[size_t(m.t[i])].surface;
			CHECK(k >= 0 && k <= 3 && k == std::floor(k));
			CHECK(k == m.v[size_t(m.t[i+1])].surface && k == m.v[size_t(m.t[i+2])].surface);
			seen[int(m.mat)][int(k)] = true;
		}
		return true;
	};
	for (const Mesh& m : b.g.world.meshes) CHECK(checkMesh(m));
	for (const Mesh& m : b.g.library) CHECK(checkMesh(m));
	CHECK(checkMesh(b.g.partSolid) && checkMesh(b.g.partGlow));
	CHECK(sand && grass && rock);
	for (Mat mat : {Mat::Prop, Mat::Glow, Mat::Detail}) {
		CHECK(seen[int(mat)][0] && seen[int(mat)][1] && seen[int(mat)][2]);
	}
	CHECK(seen[int(Mat::Detail)][int(layer::Glass)]);
	CHECK(seen[int(Mat::Foliage)][int(layer::Leaf)] && seen[int(Mat::Foliage)][int(layer::Sail)]);
	// Al hornear los cachorros y al animar a Hera deben conservarse las tres superficies.
	const auto& puppy = b.g.library[LM_Puppy0].v;
	b.g.dog.animate(PoseIn{Anim::Run}, 0);
	CHECK(checkMesh(b.g.dog.mesh));
	CHECK(puppy.size() == b.g.dog.mesh.v.size());
	for (size_t i = 0; i < puppy.size(); i++) CHECK(puppy[i].surface == b.g.dog.mesh.v[i].surface);
	CHECK(seen[int(Mat::Fur)][0] && seen[int(Mat::Fur)][1] && seen[int(Mat::Fur)][2]);
	return true;
}

static bool mallas(Bot& b) { // orientación hacia fuera y dog con normales válidas
	auto chk = [](const Mesh& m) { size_t bad = 0; for (size_t i = 0; i < m.t.size(); i += 3) { const Vtx &p = m.v[size_t(m.t[i])], &q = m.v[size_t(m.t[i + 1])], &r = m.v[size_t(m.t[i + 2])]; if (dot(cross(q.p - p.p, r.p - p.p), p.n + q.n + r.n) < -1e-2f) bad++; } return float(bad) / float(m.t.size() / 3); };
	for (size_t i = 0; i < b.g.world.meshes.size(); i++) if (b.g.world.meshes[i].mat != Mat::Foliage) { float f = chk(b.g.world.meshes[i]); if (f > .02f) { printf("   malla %zu mat %d: %.3f invertida\n", i, int(b.g.world.meshes[i].mat), f); CHECK(false); } }
	for (size_t i = 0; i < b.g.library.size(); i++) if (i != LM_Ring) { float f = chk(b.g.library[i]); if (f > .03f) { printf("   biblioteca %zu: %.3f invertida\n", i, f); CHECK(false); } }
	Synth s; std::vector<int16_t> a(44100 * 2); s.play(Sfx::Bone); s.render(a.data(), 44100); int peak = 0; for (int16_t v : a) peak = std::max(peak, std::abs(int(v))); CHECK(peak > 4000 && peak < 32000); return true;
}

int main(int argc, char** argv) {
	struct T { const char* n; bool (*f)(Bot&); } ts[] = {{"camino", camino}, {"cumbre", cumbre}, {"cielo", cielo}, {"laguna", laguna}, {"ruinas", ruinas}, {"naufragio", naufragio}, {"cachorros", cachorros}, {"galletas", galletas}, {"jefe", jefe}, {"camara", camara}, {"esprint", esprint}, {"pasos", pasos}, {"mordisco", mordisco}, {"vuelo", vuelo}, {"animacion", animacion}, {"partida", partida}, {"caos", caos}, {"mallas", mallas}, {"texturas", texturas}};
	int bad = 0, ran = 0;
	for (T& t : ts) { if (argc > 1 && std::strcmp(argv[1], t.n)) continue; auto b = std::make_unique<Bot>(); bool ok = t.f(*b); printf("%s %s\n", ok ? "OK   " : "FALLA", t.n); bad += !ok; ran++; }
	return bad || !ran;
}
