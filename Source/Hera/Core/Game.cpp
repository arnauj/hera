#include "Game.h"
#include <algorithm>
#include <cstdio>
#include <functional>
#include <sstream>

namespace hera {

namespace {
// Tacto del salto: subir rápido, caer más rápido (cm y s).
constexpr float kRun = 820, kSprint = 1360, kAccel = 5200, kAirAccel = 2300, kGrav = 2200, kFallGrav = 2900, kMaxFall = 2100;
constexpr float kJump[3] = {890, 1030, 1330};
constexpr float kBackflip = 1360, kLongUp = 780, kLongFwd = 1320, kKickUp = 1010, kKickOut = 620, kPoundJump = 1480, kPadUp = 2450;
constexpr float kHoverTime = 1.15f, kWalkable = .68f, kStep = 32, kTimed = 16;
// Vuelo con las alas de Ícaro
constexpr float kFlapUp = 720, kFlapGrav = 1500, kCruise = 1000, kFastCruise = 1350, kDiveFall = 1750, kDiveFwd = 2100, kSunZ = 5000, kHoopR = 215;
constexpr float kCrabR = 48, kTrailLife = .42f, kPrintLife = .9f;
const Col kDust{.75f, .66f, .5f}, kSpark{1, .7f, .15f}, kFoam{.8f, .92f, 1};
const char* const kBoneNames[Game::kBones] = {"Cumbre del volcán", "Islas del cielo", "La manada reunida", "Galletera mayor", "Carrera en la laguna", "Paredes gemelas", "Vigía del naufragio", "El Rey Cangrejo"};
V3 fwd(float yaw) { return {std::cos(yaw), std::sin(yaw), 0}; }
}

int Game::bonesCount() const { return int(std::count(boneGot, boneGot + kBones, true)); }
int Game::puppyCount() const { return int(std::count(puppyGot, puppyGot + kPuppies, true)); }
int Game::biscuitCount() const { return int(std::count(got_.begin(), got_.end(), true)); }

void Game::init(const std::string& s) {
	world.build(); dog.build(); buildLibrary();
	got_.assign(world.biscuits.size(), false); urchinDead_.assign(world.urchins.size(), 0);
	for (V3 c : world.crabs) { Crab k; k.home = k.p = c; k.t = rng_.range(0, 5); crabs.push_back(k); }
	for (int i = 0; i < kBones; i++) boneOut[i] = i != 2 && i != 3 && i != 7;
	std::istringstream is(s); std::string tag, a, b, c;
	if (is >> tag >> a >> b >> c && tag == "HERA1" && a.size() == size_t(kBones) && b.size() == size_t(kPuppies) && c.size() == got_.size()) {
		for (int i = 0; i < kBones; i++) boneGot[i] = a[size_t(i)] == '1';
		for (int i = 0; i < kPuppies; i++) puppyGot[i] = b[size_t(i)] == '1';
		for (size_t i = 0; i < got_.size(); i++) got_[i] = c[i] == '1';
		std::string w; float lap = 0; // campos añadidos después: las partidas antiguas no los traen
		if (is >> w && w == "ALAS") { wings = true; if (is >> lap && lap > 0 && lap < 9999) bestLap = lap; }
	}
	if (puppyCount() == kPuppies) boneOut[2] = true;
	if (biscuitCount() >= kGoalBiscuits) boneOut[3] = true;
	boss.p = world.arena; boss.yaw = kPi;
	if (boneGot[7]) boss.s = BossS::Dead;
	pl.p = pl.safe = world.spawn; camZ_ = pl.p.z;
	for (int g = 0; g < 2; g++) {
		parts_[g].assign(size_t(kMaxParts), Part{});
		Mesh& m = g ? partGlow : partSolid; m.mat = g ? Mat::Glow : Mat::Detail;
		m.v.assign(size_t(kMaxParts) * 6, Vtx{}); // octaedros
		for (Vtx& v : m.v) v.surface = g ? layer::Spark : layer::Biscuit;
		for (int i = 0; i < kMaxParts; i++) { int o = i * 6; for (int q : {0, 2, 4, 2, 1, 4, 1, 3, 4, 3, 0, 4, 2, 0, 5, 1, 2, 5, 3, 1, 5, 0, 3, 5}) m.t.push_back(o + q); }
	}
	buildTrail();
	camYaw = 0; camera(1, Input{}); camPos = camLook - V3(600, 0, -200);
	updateParts(0); updateTrail(0); dog.animate(PoseIn{}, 0); sync();
}

std::string Game::save() const {
	std::string s = "HERA1 ";
	for (bool b : boneGot) s += b ? '1' : '0';
	s += ' '; for (bool b : puppyGot) s += b ? '1' : '0';
	s += ' '; for (bool b : got_) s += b ? '1' : '0';
	if (wings) { char t[24]; std::snprintf(t, sizeof t, " ALAS %d", int(bestLap + .5f)); s += t; }
	return s;
}

void Game::step(float dt, const Input& in) {
	dt = clampf(dt, 0, .1f);
	bool je = in.jump && !prevJump_, se = in.spin && !prevSpin_, ce = in.crouch && !prevCrouch_, st = in.start && !prevStart_, be = in.bite && !prevBite_;
	prevJump_ = in.jump; prevSpin_ = in.spin; prevCrouch_ = in.crouch; prevStart_ = in.start; prevBite_ = in.bite;
	if (mode == Mode::Title) {
		time_ += dt; endT_ += dt;
		float a = endT_ * .06f + 2.4f; camLook = V3(-3400, 0, 650); camPos = V3(std::cos(a) * 9500, std::sin(a) * 9500, 2600);
		if (endT_ > .4f && (je || st)) {
			mode = Mode::Play; endT_ = 0; camYaw = 0; pl.yaw = 0; camera(1, Input{}); camPos = camLook - V3(620, 0, -220);
			synth.play(Sfx::Puppy); banner("HERA y la Isla de los Huesos", 3);
			say("¡El Rey Cangrejo ha escondido los 8 huesos dorados y ha dispersado a tus 5 cachorros! Explora la isla.", 7);
		}
		things(0); updateParts(dt); sync(); return;
	}
	if (st) hud.paused = !hud.paused;
	if (hud.paused) { synth.hover = false; return; }
	int n = std::max(1, int(std::ceil(dt * 120 - .01f)));
	for (int i = 0; i < n; i++) tick(dt / float(n), in, je && i == 0, se && i == 0, ce && i == 0, be && i == 0);
	camera(dt, in);
	animatePlayer(dt, in);
	updateParts(dt); updateTrail(dt); sync();
}

void Game::tick(float dt, const Input& in, bool je, bool se, bool ce, bool be) {
	time_ += dt;
	for (const Mover& m : world.movers) { // plataformas móviles
		Solid& s = world.solids[size_t(m.solid)]; V3 np = lerp(m.a, m.b, .5f - .5f * std::cos(time_ * 2 * kPi / m.period)); np.z -= s.h.z;
		s.delta = s.c.z == 0 ? V3() : np - s.c; s.c = np;
	}
	movePlayer(dt, in, je, se, ce, be);
	things(dt); sky(dt); bossTick(dt);
	msgT_ -= dt; banT_ -= dt;
	if (mode == Mode::Ending) { endT_ += dt; if (std::fmod(endT_, .45f) < dt && endT_ < 40) { float a = rng_.range(0, 6.28f); burst(world.village + V3(std::cos(a) * 700, std::sin(a) * 700, rng_.range(500, 1000)), 34, {rng_.range(.3f, 1), rng_.range(.2f, 1), rng_.range(.2f, 1)}, 520, 11, true, 300); } }
}

// ---------------------------------------------------------------- Movimiento
void Game::movePlayer(float dt, const Input& in, bool je, bool se, bool ce, bool be) {
	Player& P = pl;
	for (float* t : {&P.coyote, &P.buffer, &P.spinT, &P.spinCd, &P.invuln, &P.chainT, &P.poundStun, &P.poundBoost, &P.noCtrl, &P.biteT, &P.biteCd, &P.flapCd, &P.swoop, &P.wallT, &P.celebrate}) *t = std::max(0.f, *t - dt);
	if (P.grounded && P.ground >= 0) P.p += world.solids[size_t(P.ground)].delta;
	V3 f = fwd(camYaw), r(-f.y, f.x, 0), wish = f * in.my + r * in.mx;
	float mag = std::min(1.f, len(wish)); wish = norm(wish);
	if (P.poundStun > 0 || P.celebrate > 0 || (P.pounding && !P.grounded)) mag = 0;
	if (je) P.buffer = .13f;
	float speed = len2D(P.v);
	bool crouch = in.crouch && P.grounded;

	// --- Esprint: arranca en el suelo y conserva el impulso en el aire ---
	bool dash = in.sprint && !P.flying && mag > .1f && !in.crouch && !P.swimming && !P.hovering && !P.pounding && P.noCtrl <= 0 && (P.grounded || P.sprinting);
	if (dash && !P.sprinting) { synth.play(Sfx::Dash); flash_ = 0; flashP_ = P.p + V3(0, 0, 45); flashX_ = norm({P.v.x, P.v.y, 0}); if (len(flashX_) < .5f) flashX_ = fwd(P.yaw);
		for (int i = 0; i < 16; i++) { float a = float(i) * kPi / 8; V3 o = V3(-flashX_.y, flashX_.x, 0) * std::cos(a) + V3(0, 0, std::sin(a)); star(flashP_ + o * 20, o * rng_.range(180, 420) - flashX_ * 120, rng_.range(9, 18), rng_.range(.3f, .6f), kSpark); } }
	P.sprinting = dash;
	const float top = dash ? kSprint : kRun;

	// --- Aceleración horizontal ---
	if (P.noCtrl <= 0 && !P.flying) {
		V3 tgt = wish * (mag * (crouch ? 260 : (P.swimming ? 520 : top))), hv(P.v.x, P.v.y, 0);
		float a = P.grounded || P.swimming ? (crouch ? 1500 : kAccel) : kAirAccel;
		if (P.grounded && dot(tgt, hv) < 0) a *= 1.8f; // giro seco
		if (P.longJump && !P.grounded) { tgt = mag > .1f ? wish * std::max(kRun, speed * .98f) : hv * .9f; a = 1100; }
		if (P.pounding) { tgt = {}; a = 9000; }
		V3 d = tgt - hv; float dl = len(d); hv += dl > a * dt ? d * (a * dt / dl) : d;
		P.v.x = hv.x; P.v.y = hv.y;
		if (mag > .1f) { float want = std::atan2(wish.y, wish.x); P.yaw = wrapPi(P.yaw + clampf(wrapPi(want - P.yaw), -1, 1) * std::min(1.f, dt * (P.grounded ? 14 : 7))); P.lean = lerpf(P.lean, clampf(wrapPi(want - P.yaw), -.4f, .4f), dt * 8); }
		else P.lean *= 1 - std::min(1.f, dt * 8);
	}

	auto jump = [&](float vz, Anim a, Sfx s) {
		P.v.z = vz; P.grounded = false; P.ground = -1; P.swimming = false; P.coyote = 0; P.buffer = 0; P.jumpHeld = true; P.hovering = false; P.pounding = false; P.hover = kHoverTime;
		P.poundBoost = 0; setAnim(a); P.animT = 0; synth.play(s); burst(P.p, 6, kDust, 150, 9, false, 100);
	};
	// --- Saltos ---
	bool started = false;
	if (P.buffer > 0 && P.celebrate <= 0) {
		if ((P.grounded || P.coyote > 0) && P.poundStun <= 0) {
			started = true;
			if (P.poundBoost > 0) { jump(kPoundJump, Anim::Double, Sfx::Triple); P.chain = 0; }
			else if (in.crouch && P.grounded && speed > 330) {
				V3 d = norm({P.v.x, P.v.y, 0}); jump(kLongUp, Anim::LongJump, Sfx::Double); P.v.x = d.x * std::max(kLongFwd, speed); P.v.y = d.y * std::max(kLongFwd, speed); P.yaw = std::atan2(d.y, d.x); P.longJump = true; P.chain = 0;
			} else if (in.crouch && P.grounded) { jump(kBackflip, Anim::Backflip, Sfx::Triple); V3 b = fwd(P.yaw) * -230; P.v.x = b.x; P.v.y = b.y; P.chain = 0; }
			else {
				P.chain = P.chainT > 0 && speed > 300 ? (P.chain + 1) % 3 : 0;
				jump(kJump[P.chain], P.chain == 0 ? Anim::Jump : P.chain == 1 ? Anim::Double : Anim::Triple, P.chain == 0 ? Sfx::Jump : P.chain == 1 ? Sfx::Double : Sfx::Triple);
			}
		} else if (P.swimming) { started = true; jump(940, Anim::Jump, Sfx::Splash); P.chain = 0; }
		else if (P.wallT > 0 && !P.flying) {
			started = true; V3 w = P.wallN; jump(kKickUp, Anim::Double, Sfx::Kick); P.v.x = w.x * kKickOut; P.v.y = w.y * kKickOut; P.yaw = std::atan2(w.y, w.x); P.noCtrl = .22f; P.wallT = 0; P.longJump = false; P.chain = 0;
		}
	}
	// --- Alas de Ícaro: cada pulsación en el aire es un aletazo; sin ellas, orejas-hélice ---
	const bool canFlap = wings && !started && !P.grounded && !P.swimming && !P.pounding && P.celebrate <= 0 && !P.melted;
	P.flapQueued = canFlap && (je || P.flapQueued); // las pulsaciones muy seguidas esperan su turno: ninguna se pierde
	if (P.flapQueued && P.flapCd <= 0) { P.flapQueued = false; flap(wish * mag); }
	if (je && !wings && !started && !P.grounded && !P.swimming && !P.pounding && P.hover > 0) { P.hovering = true; P.longJump = false; }
	if (P.hovering) { P.hover -= dt; if (!in.jump || P.hover <= 0 || P.grounded || P.swimming) P.hovering = false; }
	// --- Pisotón y cola tornado ---
	if (ce && !P.flying && !P.grounded && !P.swimming && !P.pounding) { P.pounding = true; P.hovering = false; P.longJump = false; P.v = {0, 0, 260}; P.noCtrl = 0; setAnim(Anim::Pound); P.animT = 0; synth.play(Sfx::Spin, .6f); }
	if (be && P.biteCd <= 0 && P.spinT <= 0 && !P.pounding && P.celebrate <= 0) bite();
	if (se && P.spinCd <= 0 && P.biteT <= 0 && !P.pounding && P.celebrate <= 0) { P.spinT = .42f; P.spinCd = .6f; P.animT = 0; synth.play(Sfx::Spin); if (!P.grounded && !P.swimming) P.v.z = std::max(P.v.z, 240.f); }

	// --- Vertical ---
	P.flapT += dt;
	if (P.swimming) P.v.z = lerpf(P.v.z, 0, std::min(1.f, dt * 7));
	else if (P.flying) fly(dt, in, wish, mag);
	else {
		if (P.jumpHeld && !in.jump && P.v.z > 0 && (P.anim == Anim::Jump || P.anim == Anim::Double)) P.v.z -= 2600 * dt; // salto variable
		if (P.hovering) P.v.z = lerpf(P.v.z, 75, std::min(1.f, dt * 14));
		else P.v.z -= (P.v.z > 0 ? kGrav : P.pounding ? 6500 : kFallGrav) * dt;
		if (P.wallT > .1f && P.v.z < -230 && !P.pounding) P.v.z = -230; // resbalar por la pared
		P.v.z = std::max(P.v.z, P.pounding ? -2600 : -kMaxFall);
	}
	bool was = P.grounded;
	P.p += P.v * dt;
	collide(was);

	// Mar adentro la corriente devuelve a la isla.
	float d = len2D(P.p); if (d > 11300) { P.v.x -= P.p.x / d * 3800 * dt; P.v.y -= P.p.y / d * 3800 * dt; }
	if (P.grounded && P.ground < 0 && P.p.z > 30) P.safe = P.p;
}

// ---------------------------------------------------------------- Vuelo
void Game::flap(V3 wish) {
	Player& P = pl; const float power = 1 - .75f * P.heat; float sp = len2D(P.v);
	if (!P.flying) { P.flying = true; P.hovering = P.longJump = P.sprinting = P.jumpHeld = false; P.wallT = 0; P.bank = 0; P.animT = 0; if (len(wish) > .1f && sp < 200) P.yaw = std::atan2(wish.y, wish.x); }
	P.v.z = std::min(std::max(P.v.z, 0.f) * .55f + kFlapUp * power, 1050.f); // siempre sube, aunque venga cayendo
	if (len(wish) > .1f && sp < kFastCruise) { V3 d = fwd(P.yaw); P.v.x += d.x * 110; P.v.y += d.y * 110; }
	P.flapT = 0; P.flapCd = .1f; P.swoop = 0; synth.play(Sfx::Flap);
	burst(P.p + V3(0, 0, 60), 5, {1, .93f, .78f}, 260, 7, false, 160); // plumón
	float g = std::max(world.height(P.p.x, P.p.y), 0.f); if (P.p.z - g < 260) burst({P.p.x, P.p.y, g + 5}, 8, g > 0 ? kDust : kFoam, 330, 8, false, 200);
}

void Game::fly(float dt, const Input& in, V3 wish, float mag) {
	Player& P = pl; const bool ctl = P.noCtrl <= 0; float sp = len2D(P.v);
	const bool dive = in.crouch && ctl;
	if (dive) P.diveT = P.diving ? P.diveT + dt : 0;
	if (P.diving && !dive && P.v.z < -500 && P.diveT > .3f) { P.swoop = std::min(1.f, P.diveT * 1.2f); synth.play(Sfx::Dash, .5f); } // al soltar, la caída se convierte en subida
	P.diving = dive; P.dive = approach(P.dive, dive ? 1.f : 0.f, dt * 4.5f);

	// Rumbo: gira hacia donde apunta el stick, más cerrado cuanto más despacio, y se inclina en la curva.
	float turn = 0, align = 1, hard = 0;
	if (ctl && mag > .1f) {
		float d = wrapPi(std::atan2(wish.y, wish.x) - P.yaw), rate = lerpf(5, 2.4f, smooth(400, 1900, sp));
		turn = clampf(d * 4, -rate, rate); P.yaw = wrapPi(P.yaw + turn * dt); align = std::max(.2f, std::cos(d * .6f)); hard = smooth(.7f, 1.8f, std::fabs(d));
	}
	P.bank = lerpf(P.bank, clampf(-turn * .3f, -.85f, .85f), 1 - std::exp(-dt * 6));
	float goal = dive ? (mag > .1f || sp > 500 ? kDiveFwd : 250.f) : mag * align * (in.sprint ? kFastCruise : kCruise);
	float rate = dive ? 1500.f : sp > goal ? (mag > .1f ? 330.f + 2200 * hard : 750.f) : 1100.f; // el impulso ganado se pierde despacio
	if (ctl) { V3 d = lerp(norm({P.v.x, P.v.y, 0}), fwd(P.yaw), 1 - std::exp(-dt * 7)); d = len(d) > .05f ? norm(d) : fwd(P.yaw); sp = approach(sp, goal, rate * dt); P.v.x = d.x * sp; P.v.y = d.y * sp; } // el morro manda y la trayectoria lo sigue

	// Altura: aletazo, planeo, picado y remontada
	float sink = in.jump ? -70.f : lerpf(-230, -105, smooth(200, 900, sp)) - (in.sprint ? 60.f : 0.f);
	if (dive) P.v.z = approach(P.v.z, -kDiveFall, 3400 * dt);
	else if (P.swoop > 0) P.v.z = approach(P.v.z, clampf(sp * .5f, 200, 1000), 5200 * dt);
	else P.v.z = approach(P.v.z, sink, (P.v.z > sink ? kFlapGrav : 3200.f) * dt);
	for (const Thermal& t : world.thermals) if (!dive && len2D(P.p - t.p) < World::kThermalR && P.p.z < t.top) P.v.z = approach(P.v.z, std::max(P.v.z, 820.f), 3600 * dt);

	// Los aros atraen un poco si va hacia ellos: basta con apuntar bien, no hace falta clavarlo.
	for (const Hoop& h : world.hoops) { V3 to = h.p - P.p - V3(0, 0, 55); float l = len(to); if (l > 1100 || l < 60) continue; V3 n = norm(P.v); float along = dot(to, n); if (along < l * .6f) continue; P.p += (to - n * along) * (1.5f * dt); }

	// El sol de Ícaro: demasiado alto, la cera se derrite y las alas se cierran un momento.
	if (P.p.z > kSunZ) {
		float was = P.heat; P.heat = std::min(1.f, P.heat + dt * (.16f + (P.p.z - kSunZ) * .0006f));
		if (was < .25f && P.heat >= .25f) say("¡La cera se derrite! Ícaro cayó por acercarse tanto al sol: baja un poco.", 3.5f);
		if (rng_.u() < dt * 30 * P.heat) burst(P.p + V3(0, 0, 60), 1, {1, .7f, .25f}, 90, 6, false, 1200);
		if (P.heat >= 1) { P.flying = P.diving = false; P.melted = true; synth.play(Sfx::Hurt, .6f); burst(P.p + V3(0, 0, 60), 26, {1, .93f, .78f}, 380, 9, false, 120); say("¡Las alas se han reblandecido! En cuanto se enfríen podrás volver a aletear.", 3); }
	}
	float g = world.height(P.p.x, P.p.y); // al rozar el mar levanta una cortina de agua
	if (g < 0 && P.p.z < 130 && sp > 600 && rng_.u() < dt * 50) burst({P.p.x, P.p.y, 4}, 2, kFoam, 260, 8, false, 700);
}

void Game::sky(float dt) { // alas, aros y corrientes de aire
	Player& P = pl; const V3 mid = P.p + V3(0, 0, 55);
	if (!P.flying) { P.heat = std::max(0.f, P.heat - dt * .7f); P.dive = approach(P.dive, 0, dt * 6); P.bank *= 1 - std::min(1.f, dt * 8); P.diving = false; }
	else if (P.p.z < kSunZ) P.heat = std::max(0.f, P.heat - dt * .5f);
	if (P.heat < .3f) P.melted = false;
	P.wingOpen = approach(P.wingOpen, P.flying ? 1.f : 0.f, dt * (P.flying ? 9 : 4));
	if (wingsOut() && len(world.wings - mid) < 150) {
		wings = true; wantsSave = true; P.celebrate = 1.6f; P.v = {0, 0, std::min(0.f, P.v.z)}; P.flying = P.hovering = P.pounding = false; P.flapT = 0;
		synth.play(Sfx::Win); burst(world.wings, 44, kSpark, 520, 11, true, 300); banner("¡ALAS DE ÍCARO!", 3.2f);
		say("En el aire, cada pulsación de ESPACIO/A es un aletazo que te eleva. Ctrl/LT: picado; suéltalo para remontar. Sigue los aros y las corrientes de aire.", 10);
	}
	if (!wings) return;
	hoopCd_ -= dt; if (lapT >= 0) lapT += dt;
	const int n = int(world.hoops.size());
	for (int i = 0; i < n; i++) if (P.flying && hoopCd_ <= 0 && len(world.hoops[size_t(i)].p - mid) < kHoopR) {
		hoopCd_ = .6f; synth.play(Sfx::Hoop); V3 f = fwd(P.yaw); float sp = std::max(len2D(P.v), 1750.f); P.v.x = f.x * sp; P.v.y = f.y * sp; P.v.z = std::max(P.v.z, 260.f);
		burst(world.hoops[size_t(i)].p, 26, kSpark, 520, 9, true, 100); for (int k = 0; k < 10; k++) star(mid + V3(rng_.range(-60, 60), rng_.range(-60, 60), rng_.range(-60, 60)), P.v * .3f, rng_.range(9, 18), rng_.range(.4f, .8f), kSpark);
		if (i == 0 && lapT < 0) { lapT = 0; hoopNext = 1; banner("¡Vuelta de Ícaro!", 1.8f); }
		else if (lapT >= 0 && i == hoopNext) {
			if (++hoopNext < n) { if (hoopNext % 4 == 0) banner("Aro " + std::to_string(hoopNext) + "/" + std::to_string(n), 1.2f); }
			else {
				bool record = bestLap <= 0 || lapT < bestLap; if (record) bestLap = lapT;
				banner(record ? "¡Vuelta completa! Récord: " + std::to_string(int(lapT + .5f)) + " s" : "¡Vuelta completa! " + std::to_string(int(lapT + .5f)) + " s", 4); // para mejorar, otra vuelta
				synth.play(Sfx::Win); P.hp = 4; lapT = -1; hoopNext = 0; wantsSave = true; burst(mid, 60, kSpark, 700, 12, true, 200);
			}
		}
	}
	if (lapT > 240) { lapT = -1; hoopNext = 0; }
	draftDebt_ += dt * 26; // motas que suben girando y delatan la corriente más cercana
	const Thermal* near = nullptr; float bd = 5000; for (const Thermal& t : world.thermals) { float d = len2D(t.p - P.p); if (d < bd) { bd = d; near = &t; } }
	while (draftDebt_ > 1) { draftDebt_ -= 1; if (!near) continue;
		float a = rng_.range(0, 2 * kPi), rad = World::kThermalR * std::sqrt(rng_.u()) * .9f, z0 = std::max(near->p.z, 0.f), z = clampf(P.p.z + rng_.range(-700, 900), z0, near->top); Part& q = parts_[1][partN_[1]++ % size_t(kMaxParts)];
		q.p = {near->p.x + std::cos(a) * rad, near->p.y + std::sin(a) * rad, z}; q.v = V3(-std::sin(a), std::cos(a), 0) * 260.f + V3(0, 0, 620); q.max = q.life = rng_.range(.7f, 1.4f); q.size = rng_.range(5, 10); q.grav = -500; q.c = {.75f, .92f, 1}; }
}

void Game::compass() { // qué hay alrededor, en ángulos de cámara
	hud.marks.clear(); hud.flying = pl.flying; hud.speed = len(pl.v) * .01f; hud.altitude = std::max(0.f, pl.p.z * .01f); hud.wax = 1 - pl.heat;
	if (!wings) return;
	auto add = [&](Mark::Kind k, V3 q) { V3 d = q - pl.p; hud.marks.push_back({k, wrapPi(std::atan2(d.y, d.x) - camYaw), len(d) * .01f}); };
	auto nearest = [&](Mark::Kind k, int n, const std::function<bool(int)>& ok, const std::function<V3(int)>& at) { int best = -1; float bd = 1e9f; for (int i = 0; i < n; i++) if (ok(i)) { float d = len(at(i) - pl.p); if (d < bd) { bd = d; best = i; } } if (best >= 0) add(k, at(best)); };
	nearest(Mark::Bone, kBones, [&](int i) { return boneOut[i] && !boneGot[i]; }, [&](int i) { return world.bones[i]; });
	nearest(Mark::Puppy, kPuppies, [&](int i) { return !puppyGot[i]; }, [&](int i) { return world.puppies[size_t(i)]; });
	if (!world.hoops.empty()) add(Mark::Hoop, world.hoops[size_t(hoopNext)].p);
	add(Mark::Village, world.village);
}

void Game::land(float impact) {
	Player& P = pl; P.dipV += clampf(-impact * .02f, 0, 30);
	if (P.flying && P.diving && impact < -1000) { P.poundStun = .12f; stomped_ = true; synth.play(Sfx::Pound); burst(P.p, 26, kDust, 480, 15, false, 250); } // aterrizar en picado golpea como un pisotón
	if (P.pounding) {
		P.pounding = false; P.poundStun = .16f; P.poundBoost = .5f; stomped_ = true;
		synth.play(Sfx::Pound); burst(P.p, 22, kDust, 420, 15, false, 250);
	} else if (impact < -300) { footstep(0, 1.5f); footstep(1, 1.3f); synth.play(Sfx::Land, .35f); burst(P.p, 7, kDust, 170, 10, false, 100); }
	P.chainT = .2f; P.longJump = false; P.hovering = false; P.hover = kHoverTime; P.noCtrl = 0;
}

Surf Game::footing() const {
	const V3 p = pl.p;
	auto on = [&](V3 c, float r) { return len2D(p - c) < r && std::fabs(p.z - c.z) < 45; };
	if (on(world.button, 84) || on(world.village, 120)) return Surf::Metal; // botón y placa dorada de la plaza
	for (V3 q : world.pads) if (on(q, 88)) return Surf::Metal;
	return pl.ground >= 0 ? world.solids[size_t(pl.ground)].surf : world.surface(p.x, p.y);
}

void Game::footstep(int foot, float vol) {
	static const Col dust[int(Surf::COUNT)] = {{.85f, .7f, .42f}, {.2f, .42f, .08f}, {.6f, .44f, .27f}, {.4f, .37f, .34f}, {.2f, .17f, .17f}, {.6f, .45f, .3f}, {.7f, .66f, .58f}, {.8f, .75f, .6f}, {.3f, .8f, 1}, {.8f, .92f, 1}};
	stepSurf = footing(); steps++; synth.step(stepSurf, foot, vol);
	if (pl.sprinting) { // huella de luz donde ha pisado cada pata
		V3 n = pl.ground >= 0 ? V3(0, 0, 1) : world.normal(pl.p.x, pl.p.y), f = fwd(pl.yaw), x = norm(f - n * dot(f, n)), y = cross(n, x);
		Print& q = prints_[printN_++ % size_t(kPrints)]; q.x = x; q.y = y; q.life = kPrintLife;
		q.p = pl.p + x * (foot < 2 ? 2.f : 32.f) + y * (foot % 2 ? 10.f : -10.f) + n * 2.5f;
	}
	if (len2D(pl.v) > 500) burst(pl.p, pl.sprinting ? 4 : 2, dust[int(stepSurf)], pl.sprinting ? 190 : 90, stepSurf == Surf::Water ? 8 : 7, false, stepSurf == Surf::Water ? 900 : 120);
}

// ---------------------------------------------------------------- Mordisco
void Game::bite() { // se lanza hacia el enemigo más cercano que tenga delante
	Player& P = pl; V3 best; float bd = 330; const V3 f = fwd(P.yaw);
	auto aim = [&](V3 e) { V3 d(e.x - P.p.x, e.y - P.p.y, 0); float l = len(d); if (l < bd && std::fabs(e.z - P.p.z) < 130 && dot(d, f) > l * .3f) { bd = l; best = d; } };
	for (const Crab& c : crabs) if (c.dead <= 0) aim(c.p);
	for (size_t i = 0; i < world.urchins.size(); i++) if (urchinDead_[i] <= 0) aim(world.urchins[i]);
	if (boss.s == BossS::Dizzy) aim(boss.p);
	if (bd < 330) P.yaw = std::atan2(best.y, best.x);
	V3 d = fwd(P.yaw); float v = P.swimming ? 500 : std::max(len2D(P.v), 760.f); P.v.x = d.x * v; P.v.y = d.y * v;
	P.biteT = kBiteTime; P.biteCd = .5f; P.noCtrl = std::max(P.noCtrl, .14f); P.hovering = false; synth.play(Sfx::Bite);
}

bool Game::biting(V3 e, float reach) const {
	V3 d(e.x - pl.p.x, e.y - pl.p.y, 0); float l = len(d);
	return pl.biteT > 0 && l < reach && std::fabs(e.z - pl.p.z) < 100 && (l < 60 || dot(d, fwd(pl.yaw)) > l * .35f);
}

void Game::collide(bool was) {
	Player& P = pl; const float vz = P.v.z;
	bool g = false; int gi = -1;
	for (size_t i = 0; i < world.solids.size(); i++) {
		const Solid& s = world.solids[i];
		if (!s.on) continue;
		V3 d = P.p - s.c;
		float reach = (s.kind == Solid::Cyl ? s.h.x : s.h.x + s.h.y) + kR;
		if (std::fabs(d.x) > reach || std::fabs(d.y) > reach || P.p.z > s.top() + 40 || P.p.z + kH < s.bottom()) continue;
		V3 out; float pen; bool foot; // separación horizontal
		if (s.kind == Solid::Cyl) { float l = len2D(d); out = l > .01f ? V3(d.x / l, d.y / l, 0) : V3(1, 0, 0); pen = s.h.x + kR - l; foot = l < s.h.x + kR * .55f; }
		else {
			Quat q = rotZ(s.yaw); V3 l = q.inv().rot({d.x, d.y, 0}); float ex = std::fabs(l.x) - s.h.x, ey = std::fabs(l.y) - s.h.y;
			if (ex > 0 && ey > 0) { float e = std::sqrt(ex * ex + ey * ey); pen = kR - e; out = q.rot({(l.x > 0 ? ex : -ex) / e, (l.y > 0 ? ey : -ey) / e, 0}); }
			else if (ex > ey) { pen = kR - ex; out = q.rot({l.x > 0 ? 1.f : -1.f, 0, 0}); }
			else { pen = kR - ey; out = q.rot({0, l.y > 0 ? 1.f : -1.f, 0}); }
			foot = std::max(ex, ey) < kR * .55f;
		}
		if (pen <= 0) continue;
		float top = s.top(), tol = was ? kStep : std::max(14.f, -vz * .03f);
		if (foot && vz <= 0 && P.p.z >= top - tol) { // encima
			if (P.p.z <= top + (was ? 12 : .5f)) { P.p.z = top; g = true; gi = int(i); }
			continue;
		}
		if (P.p.z >= top - (was ? kStep : 6.f)) continue; // escalón bajo: se sube andando
		if (foot && vz > 0 && P.p.z + kH < s.bottom() + 45 && P.p.z < s.bottom()) { P.p.z = s.bottom() - kH; P.v.z = 0; continue; } // techo
		P.p += out * pen;
		float vn = dot(P.v, out); if (vn < 0) P.v -= out * vn;
		if (!was && top - P.p.z > 70 && P.noCtrl < .12f) { P.wallN = out; P.wallT = .16f; }
	}
	if (g) P.v.z = 0;
	float h = world.height(P.p.x, P.p.y); V3 n = world.normal(P.p.x, P.p.y);
	if (!g) {
		bool snap = was && vz <= 0 && P.p.z - h < 26;
		if (P.p.z <= h || snap) {
			if (n.z >= kWalkable) { if (vz <= 0 || P.p.z < h) { P.p.z = h; if (vz <= 0) { P.v.z = 0; g = true; } } }
			else if (P.p.z <= h) { // ladera demasiado empinada: resbala
				P.p.z = h; float vn = dot(P.v, n); if (vn < 0) P.v -= n * vn;
				if (P.pounding) land(vz);
			}
		}
	} else if (h > P.p.z) P.p.z = h;
	// Agua: Hera flota con la cabeza fuera
	const float surf = -52;
	if (!g && h < surf && P.p.z < surf + (P.swimming ? 6 : 0) && P.v.z <= 1) {
		if (!P.swimming) { synth.play(Sfx::Splash); burst({P.p.x, P.p.y, 0}, 26, kFoam, 380, 9, false, 1100); }
		P.swimming = true; P.pounding = P.hovering = P.longJump = false; P.hover = kHoverTime;
		P.p.z = lerpf(P.p.z, surf + 4 * std::sin(time_ * 2), .12f); if (P.v.z < 0) P.v.z *= .6f;
	} else if (g || P.p.z > surf + 20) P.swimming = false;
	P.grounded = g; P.ground = gi;
	if (g && !was) land(vz);
	if (g || P.swimming) P.flying = false;
	if (g) P.coyote = .1f;
}

void Game::hurt(V3 from) {
	Player& P = pl;
	if (P.invuln > 0 || P.celebrate > 0) return;
	P.hp--; P.invuln = 1.6f; synth.play(Sfx::Hurt);
	V3 d = norm({P.p.x - from.x, P.p.y - from.y, 0}); P.v = d * 560 + V3(0, 0, 560); P.noCtrl = .35f; P.grounded = false; P.hovering = P.pounding = P.longJump = P.flying = false; setAnim(Anim::Hurt);
	burst(P.p + V3(0, 0, 60), 10, {1, .25f, .2f}, 300, 8, true);
	if (P.hp > 0) return;
	P.hp = 4; P.v = {}; P.invuln = 2; // vuelve al sitio más cercano entre playa y aldea sin perder nada
	P.p = world.ground(world.village.x - 380, 0, 5); camZ_ = P.p.z; banner("¡Ay! Hera vuelve a la aldea", 2.5f);
}

// ---------------------------------------------------------------- Objetos y enemigos
void Game::giveBone(int i) {
	boneGot[i] = true; pl.hp = 4; if (!pl.flying) { pl.celebrate = 2.2f; pl.v = {0, 0, std::min(0.f, pl.v.z)}; } // en vuelo no se interrumpe
	pl.hovering = pl.pounding = false; pl.invuln = 3;
	synth.play(Sfx::Bone); burst(world.bones[i], 40, kSpark, 480, 10, true, 500);
	int n = bonesCount(); banner(std::string("¡HUESO DORADO! ") + kBoneNames[i], 3.2f); wantsSave = true;
	if (n == kWingBones && !wings) say("¡Tres huesos! Las ALAS DE ÍCARO han aparecido en la plaza de la aldea.", 7);
	if (n == kBossBones && !boneGot[7]) say("Con 4 huesos ya puedes despertar al Rey Cangrejo en el cráter.", 6);
	if (n == kBones) { mode = Mode::Ending; endT_ = 0; synth.play(Sfx::Win); banner("¡FIN! La manada vuelve a estar unida", 9); say("Gracias por jugar. Puedes seguir correteando por la isla.", 12); }
}

void Game::things(float dt) {
	if (dt <= 0) return;
	Player& P = pl; V3 mid = P.p + V3(0, 0, 55);
	bool stomp = stomped_; stomped_ = false;
	for (size_t i = 0; i < got_.size(); i++) if (!got_[i] && len(world.biscuits[i] - mid) < 85) {
		got_[i] = true; synth.play(Sfx::Coin); burst(world.biscuits[i], 7, kSpark, 200, 6, true, 300);
		int n = biscuitCount(); if (n % 10 == 0) { P.hp = std::min(4, P.hp + 1); wantsSave = true; }
		if (n == kGoalBiscuits) { boneOut[3] = true; synth.play(Sfx::Win); say("¡50 galletas! Ha aparecido un hueso dorado en la aldea.", 6); }
	}
	for (int i = 0; i < kBones; i++) if (boneOut[i] && !boneGot[i] && len(world.bones[i] - mid) < 110) giveBone(i);
	for (int i = 0; i < kPuppies; i++) if (!puppyGot[i] && len(world.puppies[size_t(i)] + V3(0, 0, 40) - mid) < 105) {
		puppyGot[i] = true; synth.play(Sfx::Puppy); synth.play(Sfx::Heart); burst(world.puppies[size_t(i)] + V3(0, 0, 50), 18, {1, .3f, .5f}, 300, 8, true, 200); wantsSave = true;
		int n = puppyCount(); banner("¡Cachorro rescatado! " + std::to_string(n) + "/5", 2.5f);
		if (n == kPuppies) { boneOut[2] = true; say("¡Toda la manada a salvo! Te espera un hueso dorado en la aldea.", 6); }
	}
	for (Heart& h : hearts_) { h.life -= dt; h.vz -= 1500 * dt; h.p.z += h.vz * dt; float g = world.height(h.p.x, h.p.y) + 35; if (h.p.z < g) { h.p.z = g; h.vz = 0; } if (len(h.p - mid) < 85) { h.life = 0; P.hp = std::min(4, P.hp + 1); synth.play(Sfx::Heart); } }
	hearts_.erase(std::remove_if(hearts_.begin(), hearts_.end(), [](const Heart& h) { return h.life <= 0; }), hearts_.end());

	for (size_t i = 0; i < world.pads.size(); i++) if ((i == 0 || boss.s == BossS::Sleep || boss.s == BossS::Dead) && len2D(world.pads[i] - P.p) < 85 && P.v.z <= 0 && P.p.z < world.pads[i].z + 40 && P.p.z > world.pads[i].z - 30) {
		P.v.z = kPadUp; P.grounded = false; P.ground = -1; P.pounding = P.longJump = false; P.jumpHeld = false; P.hover = kHoverTime; P.coyote = 0; setAnim(Anim::Triple); P.animT = 0; synth.play(Sfx::Pad); burst(P.p, 16, kSpark, 300, 8, true);
	}
	// Botón de la laguna
	if (stomp && len2D(world.button - P.p) < 120 && std::fabs(P.p.z - world.button.z) < 60) { timedLeft = kTimed; synth.play(Sfx::Button); for (int k : world.timed) burst(world.solids[size_t(k)].c, 10, {.2f, .8f, 1}, 220, 8, true, 0); }
	if (timedLeft > 0) { timedLeft -= dt; tickT_ -= dt; if (tickT_ <= 0) { synth.play(Sfx::Tick); tickT_ = timedLeft < 5 ? .25f : .5f; } }
	for (int k : world.timed) world.solids[size_t(k)].on = timedLeft > 0;

	auto wind = [&](V3 e, float r) { return (P.hovering || (P.flying && P.flapT < .3f)) && len2D(e - P.p) < r + 40 && e.z < P.p.z && P.p.z - e.z < 330; };
	for (Crab& c : crabs) {
		if (c.dead > 0) { c.dead -= dt; if (c.dead <= 0) { if (len2D(P.p - c.home) < 1500) c.dead = 2; else c.p = c.home; } continue; }
		c.t += dt; V3 to = P.p - c.p; float d = len2D(to); bool chase = d < 750 && std::fabs(to.z) < 250 && len2D(c.p - c.home) < 1000;
		V3 goal = chase ? P.p : c.home + V3(std::cos(c.t * .7f) * 170, std::sin(c.t * .7f) * 170, 0), dir = norm({goal.x - c.p.x, goal.y - c.p.y, 0});
		V3 np = c.p + dir * ((chase ? 330 : 120) * dt); np.z = world.height(np.x, np.y);
		if (np.z > 20 && world.normal(np.x, np.y).z > .72f) c.p = np;
		c.yaw += clampf(wrapPi(std::atan2(dir.y, dir.x) - c.yaw), -1, 1) * std::min(1.f, dt * 6);
		float dz = P.p.z - c.p.z; bool kill = false;
		if (d < kCrabR + kR + 12 && dz > 22 && dz < 80 && P.v.z < 0) { kill = true; if (!P.pounding) { P.v.z = prevJump_ ? 1100 : 700; P.hover = kHoverTime; P.jumpHeld = false; setAnim(Anim::Double); } }
		else if (P.spinT > 0 && d < 150 && std::fabs(dz) < 100) kill = true;
		else if (biting(c.p, 165)) kill = true;
		else if (stomp && d < 230 && std::fabs(dz) < 60) kill = true;
		else if (wind(c.p, kCrabR)) kill = true;
		else if (d < kCrabR + kR - 6 && dz > -60 && dz <= 45) hurt(c.p);
		if (kill) { c.dead = 25; synth.play(Sfx::Kill); burst(c.p + V3(0, 0, 30), 20, {.95f, .3f, .1f}, 420, 11, false); if (hearts_.size() < 8 && P.hp < 4) hearts_.push_back({c.p + V3(0, 0, 60), 600, 12}); }
	}
	for (size_t i = 0; i < world.urchins.size(); i++) { // los erizos no se pueden pisar: usa la cola o el viento
		V3 u = world.urchins[i]; if (urchinDead_[i] > 0) { urchinDead_[i] = std::max(len2D(u - P.p) < 1200 ? 1.f : 0.f, urchinDead_[i] - dt); continue; }
		float d = len2D(u - P.p), dz = P.p.z - u.z;
		if ((P.spinT > 0 && d < 150 && std::fabs(dz) < 100) || biting(u, 165) || wind(u, 45)) { urchinDead_[i] = 30; synth.play(Sfx::Kill); burst(u + V3(0, 0, 35), 18, {.25f, .1f, .4f}, 420, 10, false); }
		else if (d < 45 + kR && dz > -80 && dz < 75) hurt(u);
	}
	for (const Sign& s : world.signs) if (len2D(s.p - P.p) < s.r && std::fabs(s.p.z - P.p.z) < 200 && msgT_ <= 0) say(s.text, .3f);
	if (len2D(world.turtle - P.p) < 260 && msgT_ <= 0) {
		int n = bonesCount(); std::string t = "Tortuga Tula: ";
		if (n == kBones) t += "¡Lo lograste, Hera! La isla entera menea la cola.";
		else if (wingsOut()) t += "¡Las alas de Ícaro brillan en la plaza! Póntelas y verás la isla como las gaviotas.";
		else if (!boneGot[5]) t += "Al oeste, en las ruinas, hay un hueso entre dos paredes. Tienes " + std::to_string(n) + " de 8.";
		else if (!boneGot[1]) t += "El muelle del este te lleva a las islas del cielo. Tienes " + std::to_string(n) + " de 8.";
		else if (n >= kBossBones && !boneGot[7]) t += "Sube al cráter: cuando el Rey Cangrejo embista, apártate y pégale mareado.";
		else t += "Tienes " + std::to_string(n) + " huesos, " + std::to_string(puppyCount()) + " cachorros y " + std::to_string(biscuitCount()) + " galletas. ¡No pares!";
		say(t, .3f);
	}
}

// ---------------------------------------------------------------- Rey Cangrejo
void Game::bossHit() {
	Boss& b = boss; b.hp--; b.t = 0; synth.play(Sfx::Boss); burst(b.p + V3(0, 0, 160), 40, {1, .4f, .1f}, 700, 18, false);
	V3 away = norm({pl.p.x - b.p.x, pl.p.y - b.p.y, 0}); pl.v = away * 620 + V3(0, 0, 900); pl.noCtrl = .3f; pl.grounded = false; pl.pounding = false; pl.hover = kHoverTime; pl.invuln = .8f; setAnim(Anim::Double);
	if (b.hp > 0) { b.s = BossS::Slam; return; }
	b.s = BossS::Dead; boneOut[7] = true; world.bones[7] = b.p + V3(0, 0, 90); burst(b.p + V3(0, 0, 120), 90, kSpark, 900, 16, true); synth.play(Sfx::Win); say("¡El Rey Cangrejo se rinde y suelta su hueso!", 5);
}

void Game::bossTick(float dt) {
	Boss& b = boss; Player& P = pl; b.t += dt;
	V3 to(P.p.x - b.p.x, P.p.y - b.p.y, 0); float d = len(to); V3 dir = norm(to);
	bool in = len2D(P.p - world.arena) < World::kArenaR + 130 && P.p.z < world.arena.z + 420;
	bool fighting = b.s != BossS::Sleep && b.s != BossS::Dead; synth.danger = fighting; hud.bossHp = fighting ? b.hp : 0;
	if (fighting && len2D(P.p - world.arena) > 1500) { b = Boss{}; b.p = world.arena; b.yaw = kPi; return; }
	auto face = [&](float k) { b.yaw = wrapPi(b.yaw + clampf(wrapPi(std::atan2(dir.y, dir.x) - b.yaw), -1, 1) * std::min(1.f, dt * k)); };
	float rage = float(3 - b.hp);
	switch (b.s) {
	case BossS::Sleep:
		if (in && P.grounded) { if (bonesCount() >= kBossBones) { b.s = BossS::Intro; b.t = 0; synth.play(Sfx::Boss); banner("REY CANGREJO", 2.2f); } else if (msgT_ <= 0) say("Zzz... El Rey Cangrejo ni se inmuta. Vuelve con 4 huesos (llevas " + std::to_string(bonesCount()) + ").", .3f); }
		return;
	case BossS::Dead: return;
	case BossS::Intro: face(3); if (b.t > 1.8f) { b.s = BossS::Chase; b.t = 0; } return;
	case BossS::Chase: face(4); b.p += fwd(b.yaw) * ((240 + 60 * rage) * dt); if (b.t > 2.4f - .4f * rage) { b.s = BossS::Tell; b.t = 0; synth.play(Sfx::Boss, .6f); } break;
	case BossS::Tell: face(5); b.dir = fwd(b.yaw); if (b.t > .85f - .1f * rage) { b.s = BossS::Charge; b.t = 0; } break;
	case BossS::Charge: {
		b.p += b.dir * ((1000 + 130 * rage) * dt); V3 o(b.p.x - world.arena.x, b.p.y - world.arena.y, 0);
		if (len(o) > World::kArenaR - 170 && dot(o, b.dir) > 0) { V3 e = norm(o) * (World::kArenaR - 170); b.p.x = world.arena.x + e.x; b.p.y = world.arena.y + e.y; b.s = BossS::Dizzy; b.t = 0; synth.play(Sfx::Pound); burst(b.p + V3(0, 0, 80), 30, kDust, 600, 20, false); }
		break;
	}
	case BossS::Dizzy:
		if (d < 270 && P.p.z < b.p.z + 330 && (P.spinT > 0 || P.biteT > 0 || P.pounding || stomped_ || (P.v.z < -100 && P.p.z > b.p.z + 90 && d < 200))) { bossHit(); return; }
		if (b.t > 3.6f) { b.s = BossS::Chase; b.t = 0; }
		return; // mareado no hace daño
	case BossS::Slam: { // salta y cae con una onda expansiva
		float u = b.t / 1.1f; if (b.t < 1.1f) { b.p.z = world.arena.z + 420 * 4 * u * (1 - u); face(3); }
		else { b.p.z = world.arena.z; b.ring = 60; b.s = BossS::Chase; b.t = 0; synth.play(Sfx::Pound); burst(b.p, 40, kDust, 800, 20, false); }
		break;
	}
	}
	if (b.ring > 0) { b.ring += 720 * dt; if (std::fabs(d - b.ring) < 45 && P.p.z < world.arena.z + 40) hurt(b.p); if (b.ring > 1100) b.ring = -1; }
	if (d < 175 + kR && std::fabs(P.p.z - b.p.z) < 200) hurt(b.p);
}

// ---------------------------------------------------------------- Cámara y animación
void Game::camera(float dt, const Input& in) {
	if (std::fabs(in.camYaw) + std::fabs(in.camPitch) > 1e-4f) camIdle_ = 1.6f; else camIdle_ -= dt;
	camYaw = wrapPi(camYaw + in.camYaw); camPitch = clampf(camPitch + in.camPitch, -.35f, 1.25f);
	if (in.center) { camYaw = wrapPi(camYaw + wrapPi(pl.yaw - camYaw) * std::min(1.f, dt * 10)); camPitch = lerpf(camPitch, .28f, std::min(1.f, dt * 8)); }
	else if (camIdle_ <= (pl.flying ? .9f : 0.f) && len2D(pl.v) > 200 && dt < .5f) { // acompaña suavemente los giros
		float d = wrapPi(std::atan2(pl.v.y, pl.v.x) - camYaw); if (std::fabs(d) < 2.3f) camYaw = wrapPi(camYaw + std::sin(d) * dt * (pl.flying ? 1.7f : .9f));
	}
	if (pl.flying && camIdle_ <= 0) camPitch = lerpf(camPitch, clampf(.24f - pl.v.z * .00022f, .1f, .62f), 1 - std::exp(-dt * 1.8f)); // en picado mira hacia abajo
	// La altura solo sigue de verdad al aterrizar o alejarse: los saltos no marean
	float dz = pl.p.z - camZ_, rate = pl.flying ? 8.f : pl.grounded || pl.swimming ? 7.f : (std::fabs(dz) > 260 || dz < -40 ? 5.f : 1.f);
	camZ_ += dz * (1 - std::exp(-dt * rate)); camZ_ = clampf(camZ_, pl.p.z - 420, pl.p.z + 160);
	fov = lerpf(fov, pl.flying ? lerpf(76, 96, smooth(700, 2300, len(pl.v))) : pl.sprinting && len2D(pl.v) > 900 ? 86.f : 74.f, 1 - std::exp(-dt * 6));
	bool arena = boss.s != BossS::Sleep && boss.s != BossS::Dead;
	if (arena && camIdle_ <= 0) camPitch = lerpf(camPitch, .55f, 1 - std::exp(-dt * 2)); // vista más cenital contra el jefe
	V3 look(pl.p.x, pl.p.y, camZ_ + 95); float dist = arena ? 950.f : lerpf(640, 860, pl.wingOpen);
	V3 back = fwd(camYaw) * -std::cos(camPitch) + V3(0, 0, std::sin(camPitch));
	float ok = dist; // acorta si hay algo sólido en medio
	for (float t = 60; t <= dist; t += 25) {
		V3 q = look + back * t; bool hit = t > 230 && q.z < world.height(q.x, q.y) - 60; // colinas suaves: basta con subir la cámara
		if (!hit) for (const Solid& s : world.solids) { if (!s.on || len2D(s.h) < 60 || q.z > s.top() + 15 || q.z < s.bottom() - 15) continue; V3 e = q - s.c;
			if (s.kind == Solid::Cyl) hit = len2D(e) < s.h.x + 15; else { V3 l = rotZ(-s.yaw).rot({e.x, e.y, 0}); hit = std::fabs(l.x) < s.h.x + 15 && std::fabs(l.y) < s.h.y + 15; }
			if (hit) break; }
		if (hit) { ok = std::max(110.f, t - 30); break; }
	}
	V3 want = look + back * ok; want.z = std::max(want.z, std::max(world.height(want.x, want.y) + 55, 35.f));
	auto lift = [&](V3& c) { // al subir por una ladera puede acabar dentro de una roca: pasa por encima
		for (const Solid& s : world.solids) if (s.on && s.kind == Solid::Cyl && s.h.x > 40 && len2D(c - s.c) < s.h.x + 20 && c.z < s.top() + 30 && c.z > std::max(s.bottom(), s.top() - 330)) c.z = s.top() + 30;
	};
	lift(want);
	float k = 1 - std::exp(-dt * 16); camPos = lerp(camPos, want, k); camLook = lerp(camLook, look, 1 - std::exp(-dt * 22));
	camPos.z = std::max(camPos.z, world.height(camPos.x, camPos.y) + 40); lift(camPos);
}

void Game::animatePlayer(float dt, const Input& ctl) {
	Player& P = pl; P.animT += dt; const float sp = len2D(P.v), stick = std::sqrt(ctl.mx * ctl.mx + ctl.my * ctl.my);
	const V3 f = fwd(P.yaw), side(-f.y, f.x, 0), cf = fwd(camYaw), wish = cf * ctl.my + V3(-cf.y, cf.x, 0) * ctl.mx;
	bool brake = P.grounded && ((stick > .1f && dot(wish, P.v) < -.35f * stick * sp) || (stick <= .1f && P.anim != Anim::Idle)) && sp > (P.anim == Anim::Skid ? 120.f : 420.f);
	for (float left = dt; left > 1e-5f; left -= 1 / 120.f) { float h = std::min(left, 1 / 120.f); P.dipV += (-P.dip * 300 - P.dipV * 19) * h; P.dip = clampf(P.dip + P.dipV * h, -.25f, 1); }
	if (P.celebrate > 0 && P.grounded) setAnim(Anim::Victory);
	else if (P.flying) setAnim(Anim::Fly);
	else if (P.spinT > 0) setAnim(Anim::Spin);
	else if (P.biteT > 0 && !(P.sprinting && P.grounded)) setAnim(Anim::Bite);
	else if (P.swimming) setAnim(Anim::Swim);
	else if (P.grounded) {
		if (P.poundStun > 0) setAnim(Anim::Land);
		else if (prevCrouch_) setAnim(Anim::Crouch);
		else if (brake) { if (P.anim != Anim::Skid) burst(P.p + f * 20, 8, kDust, 200, 9, false, 60); setAnim(Anim::Skid); }
		else if (P.sprinting && sp > 500) setAnim(Anim::Sprint);
		else if (sp > 60 && (stick > .1f || sp > 200)) setAnim(Anim::Run); else setAnim(Anim::Idle);
	} else if (P.pounding) setAnim(Anim::Pound);
	else if (P.hovering) setAnim(Anim::Hover);
	else if (P.wallT > .08f && P.v.z < 0) setAnim(Anim::WallSlide);
	else if (P.anim == Anim::Hurt || P.anim == Anim::LongJump || (P.anim == Anim::Triple && P.animT < .8f) || (P.anim == Anim::Backflip && P.animT < .75f)) {}
	else if (P.v.z < -150 || P.anim == Anim::Run || P.anim == Anim::Fly || P.anim == Anim::Skid || P.anim == Anim::Land || P.anim == Anim::Sprint || P.anim == Anim::Bite || P.anim == Anim::Idle || P.anim == Anim::Hover || P.anim == Anim::Spin || P.anim == Anim::Crouch || P.anim == Anim::WallSlide || P.anim == Anim::Swim || P.anim == Anim::Victory) setAnim(Anim::Fall);
	if (P.grounded) { // una pisada por cada pata que toca el suelo
		bool gallop = P.anim == Anim::Sprint; float a = P.phase, b = a + sp * dt * (gallop ? .0145f : lerpf(.042f, .021f, smooth(150, 700, sp))); // andando, pasos más cortos
		const float* falls = gallop ? kGallopFalls : kRunFalls; int n = gallop ? 4 : 2;
		if (gallop || P.anim == Anim::Run || (P.anim == Anim::Crouch && sp > 60)) for (int i = 0; i < n; i++)
			if (std::floor((b - falls[i]) / (2 * kPi)) > std::floor((a - falls[i]) / (2 * kPi))) footstep(i, P.anim == Anim::Crouch ? .4f : gallop ? (i < 2 ? .85f : 1.05f) : lerpf(.5f, 1.f, clampf(sp / kRun, 0, 1)));
		P.phase = std::fmod(b, 2 * kPi);
	}
	synth.hover = P.hovering; synth.wind = P.flying ? smooth(500, 2600, len(P.v)) : 0;
	// La mirada busca algo interesante delante: enemigos, huesos o cachorros.
	float bd = 950, goal = 0;
	auto notice = [&](V3 q) { V3 d = q - P.p; float l = len(d), a = wrapPi(std::atan2(d.y, d.x) - P.yaw); if (l < bd && l > 60 && std::fabs(a) < 1.7f) { bd = l; goal = clampf(a, -1.1f, 1.1f); } };
	for (const Crab& c : crabs) if (c.dead <= 0) notice(c.p);
	for (int i = 0; i < kBones; i++) if (boneOut[i] && !boneGot[i]) notice(world.bones[i]);
	for (int i = 0; i < kPuppies; i++) if (!puppyGot[i]) notice(world.puppies[size_t(i)]);
	P.look = lerpf(P.look, goal, 1 - std::exp(-dt * 5));
	PoseIn in; in.anim = P.anim; in.vz = P.v.z; in.dip = P.dip; in.look = P.look; in.vel = {dot(P.v, f), dot(P.v, side), P.v.z}; in.t = P.animT; in.phase = P.phase; in.speed = clampf(sp / kRun, 0, 1); in.time = time_; in.lean = P.lean; in.jaw = P.biteT > kBiteTime - kBiteSnap ? .95f : 0;
	in.wing = smooth(0, 1, P.wingOpen); in.flap = P.flapT; in.dive = P.dive; in.bank = P.bank; in.roll = P.flying && P.spinT > 0 ? smooth(0, .42f, .42f - P.spinT) * 2 * kPi : 0; // la cola tornado es un tonel
	dog.winged = wings;
	if (!headless) dog.animate(in, dt);
}

// ---------------------------------------------------------------- Partículas y dibujo
void Game::burst(V3 p, int n, Col c, float sp, float size, bool glow, float grav) {
	size_t g = glow ? 1 : 0;
	for (int i = 0; i < n; i++) {
		Part& q = parts_[g][partN_[g]++ % size_t(kMaxParts)]; V3 d = norm({rng_.range(-1, 1), rng_.range(-1, 1), rng_.range(-.2f, 1)});
		q.p = p + d * 12; q.v = d * (sp * rng_.range(.4f, 1)); q.max = q.life = rng_.range(.35f, .85f); q.size = size * rng_.range(.6f, 1.3f); q.grav = grav; q.c = shade(c, rng_.range(.8f, 1.2f));
	}
}

void Game::updateParts(float dt) {
	static const V3 dirs[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
	for (int g = 0; g < 2; g++) for (size_t i = 0; i < size_t(kMaxParts); i++) {
		Part& q = parts_[g][i]; q.life -= dt; q.v.z -= q.grav * dt; q.v *= 1 - std::min(1.f, dt * 1.6f); q.p += q.v * dt;
		float s = q.life > 0 ? q.size * std::sqrt(q.life / q.max) : 0; Mesh& m = g ? partGlow : partSolid; V3 c = q.life > 0 ? q.p : pl.p;
		for (size_t k = 0; k < 6; k++) { Vtx& w = m.v[i * 6 + k]; w.p = c + dirs[k] * s; w.n = dirs[k]; w.c = q.c; }
	}
}

// ---------------------------------------------------------------- Destello del esprint
// Todo va en una sola malla translúcida: el alfa de cada vértice vale 1 en el núcleo y 0 en los bordes.
namespace {
constexpr int kDash = 6, kRibbons = kDash + 2, kPadSeg = 8, kPads = 5, kFlashSeg = 40;
constexpr size_t kStarV = 9, kFlashV = size_t(3 * kFlashSeg);
// Reposo, almohadilla central y cuatro dedos: centro y radios (cm).
constexpr float kPad[kPads][4] = {{-2, 0, 5.2f, 6}, {5.5f, -7, 3.2f, 2.5f}, {8.8f, -2.5f, 3.5f, 2.5f}, {8.8f, 2.5f, 3.5f, 2.5f}, {5.5f, 7, 3.2f, 2.5f}};
Col heat(float k) { // blanco dorado -> naranja -> magenta -> violeta
	const Col c[4] = {{1, .86f, .45f}, {1, .42f, .06f}, {.85f, .08f, .22f}, {.3f, .05f, .5f}};
	float x = clampf(k, 0, 1) * 3; int i = std::min(2, int(x)); return mix(c[i], c[i + 1], x - float(i));
}
}

void Game::buildTrail() {
	trail = Mesh{}; trail.mat = Mat::Trail; trail.shadow = false; std::vector<int>& t = trail.t;
	const int kP = int(kPrints), kS = int(kStars);
	for (int r = 0; r < kRibbons; r++) for (int i = 0; i + 1 < kTrail; i++) for (int j = 0; j < 2; j++) { int o = (r * kTrail + i) * 3 + j; t.insert(t.end(), {o, o + 1, o + 3, o + 1, o + 4, o + 3}); }
	int o = kRibbons * kTrail * 3;
	for (int p = 0; p < kP * kPads; p++, o += 1 + 2 * kPadSeg) for (int i = 0; i < kPadSeg; i++) { int a = o + 1 + i, b = o + 1 + (i + 1) % kPadSeg; t.insert(t.end(), {o, a, b, a, a + kPadSeg, b, b, a + kPadSeg, b + kPadSeg}); }
	for (int p = 0; p < kS; p++, o += int(kStarV)) for (int i = 0; i < 8; i++) t.insert(t.end(), {o, o + 1 + i, o + 1 + (i + 1) % 8});
	for (int j = 0; j < 2; j++) for (int i = 0; i < kFlashSeg; i++) { int a = o + j * kFlashSeg + i, b = o + j * kFlashSeg + (i + 1) % kFlashSeg; t.insert(t.end(), {a, a + kFlashSeg, b, b, a + kFlashSeg, b + kFlashSeg}); }
	trail.v.assign(size_t(o) + kFlashV, Vtx{});
}

void Game::star(V3 p, V3 v, float size, float life, Col c) {
	Star& q = stars_[starN_++ % size_t(kStars)]; q.p = p; q.v = v; q.size = size; q.life = q.max = life; q.rot = rng_.range(0, kPi); q.c = c;
}

void Game::updateTrail(float dt) {
	const V3 f = fwd(pl.yaw), here = pl.p - f * 30 + V3(0, 0, 40); const float sp = len2D(pl.v);
	const bool on = pl.sprinting && sp > 900;
	for (Trace& m : marks_) m.age += dt;
	while (!marks_.empty() && marks_.back().age > kTrailLife) marks_.pop_back();
	if (on) {
		run_ += sp * dt;
		if (marks_.empty() || len(marks_.front().p - here) > 17) marks_.insert(marks_.begin(), Trace{here, V3(-f.y, f.x, 0), 0, run_});
		if (marks_.size() > size_t(kTrail - 1)) marks_.pop_back();
		starDebt_ += dt * 42; // chispas que se desprenden de la estela y quedan flotando
		while (starDebt_ > 1) { starDebt_ -= 1; V3 o(rng_.range(-22, 22), rng_.range(-22, 22), rng_.range(-26, 26)); star(here + o, pl.v * .16f + o * 2.2f + V3(0, 0, 30), rng_.range(5, 14), rng_.range(.35f, .8f), rng_.u() < .35f ? Col{1, .95f, .75f} : heat(rng_.range(.1f, .5f))); }
	}
	Vtx* v = trail.v.data();
	auto put = [&](V3 p, V3 n, Col c, float a) { v->p = p; v->n = n; v->c = c; v->a = clampf(a, 0, 1); v++; };

	// Cintas: halo ancho, núcleo, dos hélices que se cruzan y dos rastros a la altura de las patas.
	const size_t n = marks_.size() + (on ? 1 : 0); std::vector<Trace> path; path.reserve(n);
	if (on) path.push_back({here, V3(-f.y, f.x, 0), 0, run_});
	path.insert(path.end(), marks_.begin(), marks_.end());
	const float width[kDash] = {34, 9, 9, 9, 5, 5}, glow[kDash] = {.3f, 1, .95f, .95f, .6f, .6f};
	for (int r = 0; r < kDash; r++) {
		auto at = [&](size_t i) { const Trace& m = path[std::min(i, n - 1)]; float a = m.s * .021f + (r == 3 ? kPi : 0), R = 21 * smooth(0, .12f, m.age + .03f);
			return m.p + (r == 2 || r == 3 ? m.side * (std::cos(a) * R) + V3(0, 0, std::sin(a) * R) : r >= 4 ? m.side * (r == 4 ? -12.f : 12.f) - V3(0, 0, 33) : V3()); };
		for (size_t i = 0; i < size_t(kTrail); i++) {
			if (n < 2) { for (int j = 0; j < 3; j++) put(pl.p, {0, 0, 1}, {}, 0); continue; }
			V3 p = at(i), tan = norm(at(i > 0 ? i - 1 : 0) - at(i + 1)), eye = norm(camPos - p), across = norm(cross(tan, eye)); // de cara a la cámara
			float k = i < n ? clampf(path[i].age / kTrailLife, 0, 1) : 1, w = width[r] * (.35f + .65f * smooth(0, .25f, k)) * (1 - k * k), a = glow[r] * std::pow(1 - k, 1.4f) * (i + 1 < n ? 1.f : 0.f);
			Col c = heat(r == 0 ? .3f + .7f * k : r == 1 ? k * .8f : .22f + k * .85f);
			put(p - across * w, eye, c, 0); put(p, eye, c, a); put(p + across * w, eye, c, 0);
		}
	}
	// Hilos de vapor en la punta de cada ala al ir deprisa
	const bool fast = pl.flying && !headless && len(pl.v) > 1150 && dt > 0;
	for (int e = 0; e < 2; e++) {
		std::vector<Trace>& q = tips_[e]; const float life = .7f; V3 tip = pl.p + rotZ(pl.yaw).rot(dog.wingTip[e]);
		for (Trace& m : q) m.age += dt;
		while (!q.empty() && q.back().age > life) q.pop_back();
		if (fast && (q.empty() || len(q.front().p - tip) > 26)) q.insert(q.begin(), Trace{tip, {}, 0, 0});
		if (q.size() > size_t(kTrail)) q.pop_back();
		for (size_t i = 0; i < size_t(kTrail); i++) {
			if (q.size() < 2) { for (int j = 0; j < 3; j++) put(pl.p, {0, 0, 1}, {}, 0); continue; }
			auto at = [&](size_t j) { return j == 0 && fast ? tip : q[std::min(j, q.size() - 1)].p; };
			V3 p = at(i), tan = norm(at(i > 0 ? i - 1 : 0) - at(i + 1)), eye = norm(camPos - p), across = norm(cross(tan, eye)); float k = clampf(q[std::min(i, q.size() - 1)].age / life, 0, 1), w = 5 + 6 * k;
			Col c = mix({1, .9f, .6f}, {.7f, .88f, 1}, k); put(p - across * w, eye, c, 0); put(p, eye, c, i + 1 < q.size() ? .6f * (1 - k) : 0); put(p + across * w, eye, c, 0);
		}
	}
	// Huellas de luz
	for (Print& q : prints_) {
		q.life = std::max(0.f, q.life - dt); float k = q.life / kPrintLife, a = smooth(0, .7f, k), s = k > 0 ? 1.05f + .25f * smooth(.8f, 1, k) : 0; V3 z = cross(q.x, q.y); Col c = heat(.85f * (1 - k));
		for (const float (&d)[4] : kPad) {
			V3 m = q.p + (q.x * d[0] + q.y * d[1]) * s; put(m, z, c, a * .9f);
			for (float e : {.72f, 1.25f}) for (int i = 0; i < kPadSeg; i++) { float g = 2 * kPi * float(i) / kPadSeg; put(m + (q.x * (std::cos(g) * d[2]) + q.y * (std::sin(g) * d[3])) * (s * e), z, c, e < 1 ? a * .75f : 0); }
		}
	}
	// Estrellas de cuatro puntas que titilan
	for (Star& q : stars_) {
		q.life = std::max(0.f, q.life - dt); q.v *= 1 - std::min(1.f, dt * 3); q.p += q.v * dt; q.rot += dt * 1.6f;
		V3 eye = norm(camPos - q.p), x = norm(cross(V3(0, 0, 1), eye)), y = cross(eye, x); float k = q.life / q.max, s = q.size * smooth(0, .3f, k) * (.75f + .25f * std::sin(q.life * 45 + q.rot * 5));
		put(q.p, eye, mix(q.c, {1, 1, 1}, .5f), k > 0 ? 1.f : 0.f);
		for (int i = 0; i < 8; i++) { float g = q.rot * .25f + float(i) * kPi / 4, l = s * (i % 2 ? .2f : i % 4 ? .65f : 1.f); put(q.p + (x * std::cos(g) + y * std::sin(g)) * l, eye, q.c, i % 2 && k > 0 ? .35f : 0); }
	}
	// Anillo del arranque
	flash_ += dt; float k = clampf(flash_ / .38f, 0, 1), R = 25 + 120 * (1 - (1 - k) * (1 - k)), T = 20 * (1 - k); V3 fy(-flashX_.y, flashX_.x, 0), c0 = flashP_ + flashX_ * (flash_ < .38f ? 40 * k : 0);
	for (int j = 0; j < 3; j++) for (int i = 0; i < kFlashSeg; i++) { float g = 2 * kPi * float(i) / kFlashSeg; put(c0 + (fy * std::cos(g) + V3(0, 0, std::sin(g))) * (k < 1 ? R + float(j - 1) * T : 0), flashX_, heat(k * .7f), j == 1 ? 1 - k : 0); }
}

void Game::buildLibrary() {
	library.resize(LM_COUNT); auto L = [&](int i, Mat m) -> Mesh& { library[size_t(i)].mat = m; return library[size_t(i)]; };
	auto boneShape = [](float s, Col c, float cell) { return sculpt({limb({-24 * s, 0, 0}, {24 * s, 0, 0}, 8 * s, 8 * s, c, 0, 5 * s), blob({-28 * s, 0, 8 * s}, {11 * s, 9 * s, 11 * s}, c, 0, 5 * s), blob({-28 * s, 0, -8 * s}, {11 * s, 9 * s, 11 * s}, c, 0, 5 * s), blob({28 * s, 0, 8 * s}, {11 * s, 9 * s, 11 * s}, c, 0, 5 * s), blob({28 * s, 0, -8 * s}, {11 * s, 9 * s, 11 * s}, c, 0, 5 * s)}, cell * s); };
	library[LM_Biscuit] = boneShape(.62f, {.8f, .4f, .11f}, 3); library[LM_Biscuit].mat = Mat::Detail;
	for (Vtx& v : library[LM_Biscuit].v) v.surface = layer::Biscuit;
	library[LM_Bone] = boneShape(1.6f, {1, .6f, .1f}, 2.6f); library[LM_Bone].mat = Mat::Gold;

	auto crab = [](Col shell, Col belly, bool crown) {
		std::vector<Prim> p{blob({0, 0, 30}, {33, 44, 22}, shell, 0, 6), blob({4, 0, 22}, {30, 39, 14}, belly, 0, 6)};
		for (float s : {-1.f, 1.f}) {
			for (int i = 0; i < 3; i++) { float x = -16 + float(i) * 15; p.push_back(limb({x, s * 34, 26}, {x * 1.3f, s * 58, 30}, 5, 4, shell, 0, 4)); p.push_back(limb({x * 1.3f, s * 58, 30}, {x * 1.6f, s * 68, 2}, 4, 2, shell, 0, 2)); }
			p.push_back(limb({20, s * 32, 32}, {42, s * 46, 40}, 6, 6, shell, 0, 4)); p.push_back(limb({44, s * 46, 44}, {68, s * 38, 56}, 13, 5, shell, 0, 5)); p.push_back(limb({44, s * 46, 38}, {68, s * 38, 34}, 9, 4, belly, 0, 3));
			p.push_back(limb({22, s * 13, 44}, {27, s * 14, 64}, 3.5f, 3.5f, shell, 0, 3));
		}
		Mesh m = sculpt(p, 2.6f, [](V3 q, V3, Col b) { return shade(b, 1 + .22f * noise(q * .13f)); });
		m.mat = Mat::Detail;
		for (float s : {-1.f, 1.f}) {
			m.surface = layer::Glass;
			m.ball({28, s * 14, 69}, {8, 8, 9}, 14, {.92f, .92f, .9f});
			m.ball({33.5f, s * 14, 69}, {3.6f, 4.4f, 5.4f}, 10, {.01f, .01f, .012f});
			m.surface = layer::Shell;
			m.box({30, s * 14, 80}, {8, 9, 2.2f}, rotX(s * .45f), shade(shell, .4f), 1);
		}
		m.surface = layer::Metal;
		if (crown) for (int i = 0; i < 9; i++) { float a = float(i) * 2 * kPi / 9; V3 d(std::cos(a) * 17, std::sin(a) * 17, 0), c(-6, 0, 50); m.box(c + d, {3, 6.4f, 6}, rotZ(a), {1, .6f, .08f}, 1); m.cyl(c + d + V3(0, 0, 6), c + d * 1.15f + V3(0, 0, 20), 5, .5f, 8, {1, .6f, .08f}); }
		return m;
	};
	library[LM_Crab] = crab({.85f, .13f, .035f}, {.95f, .55f, .28f}, false); library[LM_Boss] = crab({.36f, .035f, .2f}, {.9f, .35f, .2f}, true);

	Mesh& u = L(LM_Urchin, Mat::Detail); u.ball({0, 0, 32}, {30, 30, 27}, 16, {.13f, .05f, .24f});
	for (int i = 0; i < 70; i++) { float z = 1 - 1.75f * (float(i) + .5f) / 70, r = std::sqrt(1 - z * z), a = float(i) * 2.39996f; V3 d(r * std::cos(a), r * std::sin(a), z); u.cyl(V3(0, 0, 32) + d * 22, V3(0, 0, 32) + d * 56, 4.2f, .2f, 5, {.42f, .16f, .6f}, false); }
	u.surface = layer::Glass;
	for (float s : {-1.f, 1.f}) { u.ball({28, s * 10, 38}, {5, 7, 8}, 10, {.95f, .95f, .9f}); u.ball({32, s * 10, 37}, {2.5f, 3, 4}, 8, {.01f, .01f, .01f}); }
	Mesh& h = library[LM_Heart]; h = sculpt({limb({0, 0, -18}, {0, -9, 6}, 3, 11, {1, .06f, .12f}, 0, 4), limb({0, 0, -18}, {0, 9, 6}, 3, 11, {1, .06f, .12f}, 0, 4)}, 2.2f); h.mat = Mat::Glow;

	const Col tints[5] = {{1, 1, 1}, {1, .78f, .55f}, {.62f, .62f, .7f}, {1, .9f, .7f}, {.8f, .6f, .5f}};
	for (int i = 0; i < 5; i++) { PoseIn q; q.anim = i % 2 ? Anim::Victory : Anim::Idle; q.time = .25f; q.t = i % 2 ? .75f : .25f; library[size_t(LM_Puppy0 + i)] = dog.bakeStill(q, .55f, tints[i]); }

	const Col sk{.33f, .45f, .16f}, sh{.3f, .17f, .07f};
	std::vector<Prim> tp{blob({0, 0, 62}, {66, 56, 46}, sh, 0, 5), blob({0, 0, 34}, {68, 58, 18}, {.72f, .6f, .32f}, 0, 6), limb({55, 0, 50}, {88, 0, 86}, 17, 15, sk, 0, 8), blob({98, 0, 98}, {26, 22, 21}, sk, 0, 8)};
	for (float s : {-1.f, 1.f}) for (float x : {-38.f, 38.f}) tp.push_back(limb({x, s * 40, 30}, {x * 1.25f, s * 56, 9}, 15, 14, sk, 0, 6));
	Mesh& t = library[LM_Turtle]; t = sculpt(tp, 3, [](V3 q, V3, Col b) { float e = std::fabs(std::sin(q.x * .1f) * std::sin(q.y * .1f + 1.2f)); return b.r == .3f ? mix(b, {.55f, .36f, .13f}, smooth(.15f, .5f, e)) : b; }); t.mat = Mat::Detail;
	for (float s : {-1.f, 1.f}) {
		t.surface = layer::Glass;
		t.ball({115, s * 12, 105}, {7, 7, 8}, 12, {.95f, .95f, .9f});
		t.ball({120, s * 12.5f, 105}, {3, 4, 5}, 10, {.01f, .01f, .01f});
		t.surface = layer::Metal;
		t.cyl({121, s * 12.5f, 105}, {123, s * 12.5f, 105}, 11, 11, 16, {.8f, .6f, .1f});
		t.surface = layer::Glass;
		t.cyl({122.9f, s * 12.5f, 105}, {123.4f, s * 12.5f, 105}, 9, 9, 16, {.85f, .92f, .95f});
	}

	Mesh& pf = L(LM_Plat, Mat::Prop); for (int i = 0; i < 5; i++) pf.box({-76 + float(i) * 38, 0, 0}, {18, 95, 14}, Quat(), i % 2 ? Col{.5f, .3f, .13f} : Col{.42f, .24f, .1f}, 4);
	Mesh& tm = L(LM_Timed, Mat::Glow); tm.box({}, {100, 100, 12}, Quat(), {.08f, .45f, .8f}, 8);
	Mesh& bt = L(LM_Button, Mat::Detail); bt.surface = layer::Metal; bt.cyl({0, 0, -10}, {0, 0, 9}, 84, 78, 28, {.4f, .38f, .35f}); bt.cyl({0, 0, 9}, {0, 0, 24}, 60, 56, 28, {.05f, .4f, .85f});
	Mesh& pd = L(LM_Pad, Mat::Detail); pd.surface = layer::Metal; pd.cyl({0, 0, -10}, {0, 0, 10}, 88, 80, 28, {.22f, .22f, .26f}); for (int i = 0; i < 24; i++) { float a = float(i) * .7f, b = a + .7f; pd.cyl({std::cos(a) * 40, std::sin(a) * 40, 10 + float(i) * .9f}, {std::cos(b) * 40, std::sin(b) * 40, 10.9f + float(i) * .9f}, 5, 5, 6, {.7f, .7f, .74f}); } pd.cyl({0, 0, 32}, {0, 0, 40}, 70, 66, 28, {.95f, .45f, .05f});
	library[LM_Wings] = dog.bakeWings(1.05f);
	Mesh& hp = L(LM_Hoop, Mat::Glow); hp.surface = layer::Spark; // aro alado, de cara a su eje X
	for (int i = 0; i < 48; i++) { float a = 2 * kPi * float(i) / 48, b = 2 * kPi * float(i + 1) / 48; V3 p(0, std::cos(a) * 200, std::sin(a) * 200), q(0, std::cos(b) * 200, std::sin(b) * 200); hp.cyl(p, q, 9, 9, 10, i % 6 < 3 ? Col{1, .62f, .1f} : Col{1, .85f, .4f}, false); }
	for (float e : {-1.f, 1.f}) for (int i = 0; i < 5; i++) { float a = .12f + float(i) * .2f; V3 o(0, e * 205, 10 + float(i) * 9); hp.cyl(o, o + V3(-10, e * std::cos(a) * (95 - float(i) * 9), std::sin(a) * (95 - float(i) * 9)), 9, 1.5f, 8, {1, .92f, .7f}); }
	Mesh& th = L(LM_Thermal, Mat::Trail); th.shadow = false; // columna de 1 cm de alto que se escala: cuatro espirales de aire
	for (int k = 0; k < 4; k++) for (int i = 0; i < 90; i++) {
		auto at = [&](int j, float up) { float q = float(j) / 90, a = q * 9 + float(k) * kPi * .5f, R = World::kThermalR * (.55f + .4f * q); return V3(std::cos(a) * R, std::sin(a) * R, q * .97f + up); };
		auto fade = [](int j) { float q = float(j) / 90; return .3f * smooth(0, .12f, q) * smooth(1, .75f, q); };
		int o = int(th.v.size()); const Col c{.7f, .9f, 1};
		for (int j : {i, i + 1}) for (int q : {0, 1, 2}) { V3 p = at(j, float(q) * .012f); th.v.push_back({p, norm(V3(p.x, p.y, 0)), c, q == 1 ? fade(j) : 0.f, 0}); }
		for (int q : {0, 1}) th.t.insert(th.t.end(), {o + q, o + q + 3, o + q + 1, o + q + 1, o + q + 3, o + q + 4});
	}
	auto ring = [](Mesh& m, float r0, float r1, float z, int n, Col c) { for (int i = 0; i < n; i++) { float a = 2 * kPi * float(i) / float(n), b = 2 * kPi * float(i + 1) / float(n); m.quad({std::cos(a) * r0, std::sin(a) * r0, 0}, {std::cos(a) * r1, std::sin(a) * r1, z}, {std::cos(b) * r1, std::sin(b) * r1, z}, {std::cos(b) * r0, std::sin(b) * r0, 0}, c); } };
	ring(L(LM_Ring, Mat::Glow), 1.05f, .95f, 35, 64, {1, .35f, .05f}); Mesh in; ring(in, .85f, .95f, 35, 64, {1, .5f, .1f}); library[LM_Ring].add(in, Xf{});
	ring(L(LM_Shadow, Mat::Detail), 34, 28, 0, 28, {.02f, .02f, .03f}); // aro de aterrizaje
	for (Vtx& v : library[LM_Shadow].v) v.n = {0, 0, 1};
	if (cross(library[LM_Shadow].v[1].p - library[LM_Shadow].v[0].p, library[LM_Shadow].v[2].p - library[LM_Shadow].v[0].p).z < 0) for (size_t i = 0; i < library[LM_Shadow].t.size(); i += 3) std::swap(library[LM_Shadow].t[i], library[LM_Shadow].t[i + 1]);
}

void Game::sync() { // el orden de las instancias es constante: Unreal reutiliza un componente por posición
	size_t n = 0;
	auto put = [&](int mesh, V3 p, Quat q = Quat(), V3 s = {1, 1, 1}, bool vis = true) { if (n == instances.size()) instances.emplace_back(); instances[n++] = {mesh, p, q, s, vis}; };
	for (size_t i = 0; i < got_.size(); i++) put(LM_Biscuit, world.biscuits[i] + V3(0, 0, 6 * std::sin(time_ * 3 + float(i))), rotZ(time_ * 2 + float(i) * .4f) * rotY(-.4f), {1, 1, 1}, !got_[i]);
	for (int i = 0; i < kBones; i++) { // en el mundo y, al conseguirlo, en su pedestal
		if (boneGot[i]) put(LM_Bone, world.altar[size_t(i)], rotZ(time_ + float(i)) * rotY(-.5f), {.7f, .7f, .7f});
		else put(LM_Bone, world.bones[i] + V3(0, 0, 10 * std::sin(time_ * 2)), rotZ(time_ * 1.8f) * rotY(-.5f), {1, 1, 1}, boneOut[i]);
	}
	for (int i = 0; i < kPuppies; i++) { V3 p = puppyGot[i] ? world.puppyHomes[size_t(i)] : world.puppies[size_t(i)]; V3 d = pl.p - p; put(LM_Puppy0 + i, p + V3(0, 0, std::fabs(std::sin(time_ * 5 + float(i))) * 14), rotZ(std::atan2(d.y, d.x))); }
	for (const Crab& c : crabs) { float w = std::sin(c.t * 14); put(LM_Crab, c.p + V3(0, 0, std::fabs(w) * 3), rotZ(c.yaw) * rotX(w * .07f), {1, 1, 1}, c.dead <= 0); }
	{
		float t = boss.t, sq = boss.s == BossS::Sleep ? .82f + .04f * std::sin(time_ * 1.5f) : boss.s == BossS::Tell ? .85f + .05f * std::sin(t * 50) : 1.f; Quat q = rotZ(boss.yaw);
		if (boss.s == BossS::Dizzy) q = q * rotX(.25f * std::sin(t * 6)) * rotY(.2f * std::cos(t * 6)); else if (boss.s != BossS::Sleep) q = q * rotX(.06f * std::sin(t * 16));
		put(LM_Boss, boss.p, q, V3(3.9f, 3.9f, 3.9f * sq), boss.s != BossS::Dead);
		float r = std::max(1.f, boss.ring); put(LM_Ring, world.arena + V3(boss.p.x - world.arena.x, boss.p.y - world.arena.y, 4), Quat(), {r, r, 1}, boss.ring > 0);
	}
	for (size_t i = 0; i < world.urchins.size(); i++) { V3 d = pl.p - world.urchins[i]; put(LM_Urchin, world.urchins[i], rotZ(std::atan2(d.y, d.x)), {1, 1, 1.f + .05f * std::sin(time_ * 4)}, urchinDead_[i] <= 0); }
	for (size_t i = 0; i < 8; i++) { bool on = i < hearts_.size(); put(LM_Heart, on ? hearts_[i].p : V3(), rotZ(time_ * 3), {1, 1, 1}, on); }
	{ V3 d = pl.p - world.turtle; put(LM_Turtle, world.turtle, rotZ(len2D(d) < 900 ? std::atan2(d.y, d.x) : 2.6f), {1, 1, 1.f + .02f * std::sin(time_ * 2)}); }
	for (const Mover& m : world.movers) put(LM_Plat, world.solids[size_t(m.solid)].c);
	for (int k : world.timed) put(LM_Timed, world.solids[size_t(k)].c, Quat(), {1, 1, 1}, timedLeft > 3 || (timedLeft > 0 && std::fmod(timedLeft, .3f) > .1f));
	put(LM_Button, world.button, Quat(), {1, 1, timedLeft > 0 ? .5f : 1.f});
	for (V3 p : world.pads) put(LM_Pad, p);
	{ // aro en el suelo que marca dónde caerá Hera
		float g = std::max(world.height(pl.p.x, pl.p.y), -1.f); V3 nn = g < 0 ? V3(0, 0, 1) : world.normal(pl.p.x, pl.p.y);
		for (const Solid& s : world.solids) if (s.on && s.top() <= pl.p.z + 5 && s.top() > g) { V3 l = rotZ(-s.yaw).rot({pl.p.x - s.c.x, pl.p.y - s.c.y, 0}); if (s.kind == Solid::Cyl ? len2D(l) < s.h.x : std::fabs(l.x) < s.h.x && std::fabs(l.y) < s.h.y) { g = s.top(); nn = {0, 0, 1}; } }
		V3 ax = cross({0, 0, 1}, nn); float sn = len(ax); put(LM_Shadow, {pl.p.x, pl.p.y, g + 5}, sn > .01f ? Quat::axis(norm(ax), std::asin(clampf(sn, 0, 1))) : Quat(), {1, 1, 1}, !pl.grounded && !pl.swimming && mode != Mode::Title);
	}
	put(LM_Wings, world.wings + V3(0, 0, 10 * std::sin(time_ * 2)), rotZ(time_ * .9f), {1, 1, 1}, wingsOut());
	for (size_t i = 0; i < world.hoops.size(); i++) { bool next = int(i) == hoopNext; float k = next ? 1.08f + .06f * std::sin(time_ * 6) : lapT >= 0 ? .6f : .85f; put(LM_Hoop, world.hoops[i].p, rotZ(world.hoops[i].yaw) * rotX(next ? time_ * .6f : 0), {k, k, k}, wings); }
	for (const Thermal& t : world.thermals) { float z = std::max(t.p.z, 0.f); put(LM_Thermal, {t.p.x, t.p.y, z}, rotZ(time_ * 1.3f), {1, 1, t.top - z}, wings); }
	compass();
	hud.hp = pl.hp; hud.biscuits = biscuitCount(); hud.bones = bonesCount(); hud.puppies = puppyCount(); hud.timer = timedLeft > 0 ? timedLeft : std::max(0.f, lapT);
	hud.message = msgT_ > 0 ? msg_ : ""; hud.banner = banT_ > 0 ? ban_ : ""; hud.title = mode == Mode::Title;
}

} // namespace hera
