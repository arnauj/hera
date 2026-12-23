// Animación de Hera: poses con cinemática inversa, gestos de la cara y muelles para orejas, cola y pañuelo.
#include "Dog.h"
#include <algorithm>

namespace hera {

namespace {
const V3 kPivot[B_COUNT] = {
	{0, 0, 42}, {0, 0, 56}, {1, 0, 80}, {-1, -11, 107}, {-1, 11, 107},
	{0, -13, 72}, {0, -25, 60}, {0, 13, 72}, {0, 25, 60},
	{0, -7, 38}, {0, -8, 21}, {0, 7, 38}, {0, 8, 21}, {-11, 0, 46}, {13, 0, 93},
	{0, -8, 8}, {0, 8, 8}, {2, -33, 47}, {2, 33, 47}, {0, -13, 117}, {0, 13, 117}, {-17, 0, 58},
	{kEye.x, -kEye.y, kEye.z}, kEye, {kEye.x, -kEye.y, kEye.z}, kEye, {12, -7, 107}, {12, 7, 107}, {-12, 0, 76}, {14, 0, 75},
	{-13, -5, 70}, {-13, 5, 70}, {-14, -48, 84}, {-14, 48, 84}, {-14, -88, 79}, {-14, 88, 79}};
const int kParent[B_COUNT] = {-1, B_HIPS, B_CHEST, B_HEAD, B_HEAD, B_CHEST, B_ARML, B_CHEST, B_ARMR, B_HIPS, B_LEGL, B_HIPS, B_LEGR, B_HIPS, B_HEAD,
	B_SHINL, B_SHINR, B_FOREL, B_FORER, B_EARL, B_EARR, B_TAIL, B_HEAD, B_HEAD, B_HEAD, B_HEAD, B_HEAD, B_HEAD, B_CHEST, B_CHEST,
	B_CHEST, B_CHEST, B_WINGL, B_WINGR, B_WRISTL, B_WRISTR};

// Cabeza agrandada: se lee mejor de lejos y da carácter.
float scaleOf(int b) {
	switch (b) {
	case B_HEAD: case B_EARL: case B_EARR: case B_JAW: case B_TIPL: case B_TIPR: case B_EYEL: case B_EYER: case B_LIDL: case B_LIDR: case B_BROWL: case B_BROWR: return 1.24f;
	default: return 1;
	}
}

Quat nlerp(Quat x, Quat y, float a) {
	float d = x.x * y.x + x.y * y.y + x.z * y.z + x.w * y.w, s = d < 0 ? -1.f : 1.f;
	Quat r{lerpf(x.x, y.x * s, a), lerpf(x.y, y.y * s, a), lerpf(x.z, y.z * s, a), lerpf(x.w, y.w * s, a)};
	float l = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
	return {r.x / l, r.y / l, r.z / l, r.w / l};
}
Quat slerp(Quat x, Quat y, float a) { // a velocidad constante, aunque estén casi opuestos
	float d = x.x * y.x + x.y * y.y + x.z * y.z + x.w * y.w, s = d < 0 ? -1.f : 1.f, g = std::acos(std::min(1.f, d * s));
	if (g < .05f) return nlerp(x, y, a);
	float i = std::sin((1 - a) * g) / std::sin(g), j = std::sin(a * g) / std::sin(g) * s;
	return {x.x * i + y.x * j, x.y * i + y.y * j, x.z * i + y.z * j, x.w * i + y.w * j};
}
Pose mixPose(const Pose& a, const Pose& b, float k) {
	Pose o; for (int i = 0; i < B_COUNT; i++) o.q[i] = slerp(a.q[i], b.q[i], k);
	o.root = lerp(a.root, b.root, k); o.squash = lerpf(a.squash, b.squash, k); o.wing = lerpf(a.wing, b.wing, k);
	o.rootQ = slerp(a.rootQ, b.rootQ, k);
	return o;
}

// Un paso completo. u: vueltas desde que la pata toca el suelo; duty: parte del ciclo que pasa apoyada.
struct Step { float x, z, pitch; };
Step stride(float u, float duty, float reach, float lift) {
	u -= std::floor(u);
	if (u < duty) { // talón, planta y despegue de los dedos
		float k = u / duty; return {lerpf(reach, -reach, k), 0, -.3f * (1 - smooth(0, .22f, k)) + .75f * smooth(.62f, 1, k)};
	}
	float k = (u - duty) / (1 - duty); // vuelo: se recoge detrás y se estira delante
	return {lerpf(-reach, reach, smooth(0, 1, k)), lift * std::sin(kPi * k) * (1.25f - .5f * k), lerpf(.75f, -.3f, smooth(.1f, .9f, k))};
}

// Aletazo: 1 = alas arriba, -1 = abajo. Sube deprisa, empuja con fuerza y vuelve al planeo.
float beat(float t) {
	const float rest = .16f; if (t <= 0) return rest;
	if (t < .06f) return lerpf(rest, 1, smooth(0, .06f, t));
	if (t < .2f) return lerpf(1, -.85f, smooth(.06f, .2f, t));
	return lerpf(-.85f, rest, smooth(.2f, .48f, t));
}

struct Rig {
	Pose& o; float hips = 0, chest = 0; // cabeceo acumulado
	void body(float hipPitch, float chestPitch, V3 root, float hipYaw = 0, float chestYaw = 0, float roll = 0) {
		hips = hipPitch; chest = hipPitch + chestPitch; o.root = root;
		o.q[B_HIPS] = rotZ(hipYaw) * rotX(roll * .4f) * rotY(hipPitch); o.q[B_CHEST] = rotZ(chestYaw) * rotX(roll * .6f) * rotY(chestPitch);
	}
	// out: 0 = brazos en A; positivo los baja pegados al cuerpo; negativo los levanta
	void arm(int side, float swing, float out, float elbow, float hand = 0) {
		int b = side ? B_ARMR : B_ARML; float s = side ? -1.f : 1.f;
		o.q[b] = rotY(-swing) * rotX(out * s); o.q[b + 1] = rotY(-elbow); o.q[B_HANDL + side] = rotY(-hand);
	}
	void leg(int side, float swing, float knee, float toe = 0) {
		int b = side ? B_LEGR : B_LEGL; o.q[b] = rotY(-swing); o.q[b + 1] = rotY(knee); o.q[B_FOOTL + side] = rotY(toe);
	}
	// Coloca la planta en (x, z) sobre el suelo; el muslo, la rodilla y el tobillo salen solos.
	void foot(int side, Step s) {
		const float L1 = 17, L2 = 13; int b = side ? B_LEGR : B_LEGL;
		float ax = s.x + (s.pitch > 0 ? 9 * (1 - std::cos(s.pitch)) : 0), az = 8 + s.z + (s.pitch > 0 ? 9.f : -4.f) * std::sin(s.pitch);
		float dx = ax - (o.root.x - 4 * std::sin(hips)), dz = az - (o.root.z + 42 - 4 * std::cos(hips));
		float D = clampf(std::sqrt(dx * dx + dz * dz), 8, L1 + L2 - .15f), a0 = std::atan2(-dx, -dz);
		float a = a0 - std::acos(clampf((L1 * L1 + D * D - L2 * L2) / (2 * L1 * D), -1, 1)), c = a0 + std::acos(clampf((L2 * L2 + D * D - L1 * L1) / (2 * L2 * D), -1, 1));
		o.q[b] = rotX(-o.root.y / 34) * rotY(a - hips); o.q[b + 1] = rotY(c - a); o.q[B_FOOTL + side] = rotY(s.pitch - c);
	}
	// Igual con la mano, que hace de pata delantera: el codo dobla hacia atrás.
	void paw(int side, Step s) {
		const float L1 = 17, L2 = 15.3f; int b = side ? B_ARMR : B_ARML; float m = side ? -1.f : 1.f;
		float ax = s.x, az = 9.4f + s.z + (s.pitch > 0 ? 6.f : -3.f) * std::sin(s.pitch);
		float dx = ax - (o.root.x + 14 * std::sin(hips) + 16 * std::sin(chest)), dz = az - (o.root.z + 42 + 14 * std::cos(hips) + 16 * std::cos(chest));
		float D = clampf(std::sqrt(dx * dx + dz * dz), 8, L1 + L2 - .15f), a0 = std::atan2(-dx, -dz);
		float a = a0 + std::acos(clampf((L1 * L1 + D * D - L2 * L2) / (2 * L1 * D), -1, 1)), c = a0 - std::acos(clampf((L2 * L2 + D * D - L1 * L1) / (2 * L2 * D), -1, 1));
		Quat up = rotY(a) * rotX(.72f * m), fore = rotY(c) * rotX(.5f * m);
		o.q[b] = rotY(-chest) * up; o.q[b + 1] = up.inv() * fore; o.q[B_HANDL + side] = fore.inv() * (rotY(s.pitch) * rotX(.5f * m));
	}
};

// Lo que cuelga: cada hueso es un péndulo que empujan el viento y los tirones del cuerpo.
struct Dangle { int bone, frame; V3 dir; float freq, damp, wind, pull, max; };
const Dangle kDangles[Dog::kSprings] = {
	{B_EARL, B_HEAD, {0, -.3f, .95f}, 17, .32f, .75f, .5f, .8f}, {B_EARR, B_HEAD, {0, .3f, .95f}, 17, .32f, .75f, .5f, .8f},
	{B_TIPL, B_HEAD, {.7f, -.25f, -.65f}, 21, .25f, .6f, .7f, .8f}, {B_TIPR, B_HEAD, {.7f, .25f, -.65f}, 21, .25f, .6f, .7f, .8f},
	{B_TAIL, B_HIPS, {-.4f, 0, .9f}, 19, .35f, .3f, .4f, .5f}, {B_TAIL2, B_HIPS, {0, 0, 1}, 23, .25f, .3f, .6f, .6f},
	{B_KNOT, B_CHEST, {-.5f, 0, -.85f}, 13, .3f, 1.5f, .8f, 1.6f}, {B_BIB, B_CHEST, {.5f, 0, -.85f}, 15, .28f, .9f, .6f, 1.1f}};
}

Pose Dog::makePose(const PoseIn& in) {
	Pose o; Rig r{o};
	const float t = in.t, T = in.time, ph = in.phase, cyc = ph / (2 * kPi);
	const float dip = in.dip, wag = std::sin(T * 11);
	float mouth = in.jaw, lidL = 0, lidR = 0, brow = 0, frown = 0, gaze = 0, gazeUp = 0; // cara
	V3 wagK(.45f, 0, 0); // x: amplitud lateral, y: cola hacia atrás
	auto lids = [&](float k) { lidL = lidR = k; };
	auto fall = [&](float at) { return cyc - at / (2 * kPi); };
	auto head = [&](float pitch, float yaw = 0, float roll = 0) { o.q[B_HEAD] = rotZ(yaw) * rotX(roll) * rotY(pitch); };

	switch (in.anim) {
	case Anim::Idle: {
		float b = std::sin(T * 2.4f), sway = std::sin(T * .8f), heel = 0;
		float hp = .03f, cp = .025f * b, hy = 0, hx = .05f * std::sin(T * .9f), hz = 0, cz = 0, cx = 0;
		float sw = .08f, out = .34f + b * .04f, elbow = .3f, ear = 0;
		// Tras unos segundos quieta encadena gestos: curiosear, sacudirse, olfatear y desperezarse.
		if (t > 4) {
			float c = (t - 4) / 5.5f; int g = int(c) % 4; float u = (c - std::floor(c)) * 5.5f, e = smooth(.2f, .6f, u) * (1 - smooth(3.4f, 3.9f, u));
			if (g == 0) { float l = std::sin((u - .2f) * 1.75f); hz = .75f * l * e; cz = .2f * l * e; hx += .16f * l * e; gaze = .4f * l * e; brow = .5f * e; ear = .18f * e; }
			else if (g == 1) { e = smooth(.2f, .35f, u) * (1 - smooth(1.5f, 1.9f, u)); float s = std::sin(u * 36); hx = .42f * s * e; cx = -.2f * std::sin(u * 36 - .7f) * e; ear = .5f * std::sin(u * 36 - 1.2f) * e; lids(e); hp += .22f * e; out -= .25f * e; wagK.x += .3f * e; }
			else if (g == 2) { hy = (-.38f + .05f * std::sin(u * 22)) * e; hz = .35f * std::sin(u * 1.3f) * e; lids(.45f * e); mouth = std::max(mouth, .05f * e); cp -= .08f * e; }
			else { sw += 2.3f * e; out -= .5f * e; elbow += .5f * e * (1 - smooth(1, 2, u)); cp -= .2f * e; hy = -.35f * e; mouth = std::max(mouth, .85f * smooth(.6f, 1.3f, u) * (1 - smooth(2.6f, 3.2f, u))); lids(e); brow = e; heel = .45f * e; hz = .1f * std::sin(u * 9) * e; }
		}
		hz += in.look * .65f; cz += in.look * .2f; gaze += in.look * .5f;
		r.body(hp + .3f * dip, cp + .1f * dip, {-1.5f * dip, sway * 1.5f, -1.2f + b * .4f + 3 * heel - 11 * dip}, 0, cz, -cx);
		r.foot(0, {2, 0, heel}); r.foot(1, {-1, 0, heel});
		for (int s : {0, 1}) r.arm(s, sw + .05f * std::sin(T * 1.2f + float(s)), out - .7f * dip, elbow + .3f * dip, .15f + .1f * b);
		head(hy - cp - .25f * dip, hz, hx); o.squash = 1 + .006f * b;
		o.q[B_EARL] = rotX(ear); o.q[B_EARR] = rotX(t > 4 && std::fabs(ear) > .3f ? ear : -ear); // al sacudirse van las dos al mismo lado
		break;
	}
	case Anim::Run: { // andar y correr comparten fase: se mezclan según la velocidad
		const float mid = kRunFalls[0], s = std::sin(ph), k = in.speed;
		Pose walk; { // paseo ufano, con balanceo de cadera
			Rig w{walk}; float bob = std::cos(2 * (ph - mid) - 1.1f);
			w.body(.05f, -.02f, {0, 1.6f * std::cos(ph - mid - .9f), -3.6f - 1.1f * bob - 9 * dip}, .14f * s, -.24f * s, in.lean * .5f + .07f * std::cos(ph - mid - .9f));
			for (int i : {0, 1}) { w.foot(i, stride(fall(kRunFalls[i]), .56f, 13, 7)); float a = i ? s : -s; w.arm(i, .1f + a * .6f, .42f, .35f + .3f * std::max(0.f, a), .2f + .25f * a); }
			walk.q[B_HEAD] = rotZ(.1f * s + in.look * .5f) * rotX(-.06f * std::cos(ph - mid)) * rotY(-.03f + .03f * bob);
		}
		Pose run; { // carrera: dos fases de vuelo por ciclo, codos cerrados y torso torcido
			Rig w{run}; float bob = std::cos(2 * (ph - mid - .36f * kPi));
			w.body(.24f + .03f * bob, .07f, {0, 0, -6 - 2.2f * bob - 7 * dip}, .2f * s, -.42f * s, in.lean);
			for (int i : {0, 1}) { w.foot(i, stride(fall(kRunFalls[i]), .36f, 18, 15)); float a = i ? s : -s; w.arm(i, .1f + a * 1.05f, .4f, 1.25f + .4f * std::sin(ph + (i ? -.6f : kPi - .6f)), .3f - .35f * a); }
			run.q[B_HEAD] = rotZ(.2f * s + in.look * .3f) * rotX(-in.lean * .5f) * rotY(-.27f - .05f * bob); run.squash = 1 - .03f * bob;
		}
		o = mixPose(walk, run, smooth(.38f, .72f, k)); o.squash -= .06f * dip;
		mouth = std::max(mouth, .12f * smooth(.6f, 1, k) * (1 + std::sin(ph * 2))); brow = .25f; gaze = in.look * .4f; wagK = {.5f, -.25f * k, 0};
		break;
	}
	case Anim::Sprint: { // galope: el cuerpo se tumba y los brazos hacen de patas delanteras
		float flex = std::sin(ph - .2f), rise = std::cos(2 * (ph - 1.24f)); // el lomo se arquea al recoger y se estira al volar
		r.body(1.5f + .06f * flex, .1f * flex, {-14, 0, -11.6f + 2.6f * rise - 4 * dip}, 0, 0);
		o.q[B_CHEST] = rotZ(-in.lean * .8f) * o.q[B_CHEST];
		for (int i : {0, 1}) {
			Step h = stride(fall(kGallopFalls[i]), .3f, 17, 12), f = stride(fall(kGallopFalls[2 + i]), .3f, 14, 11);
			h.x -= 18; f.x += 15; r.foot(i, h); r.paw(i, f);
		}
		head(-1.4f - .13f * flex, in.lean * .3f); o.squash = 1 + .025f * rise;
		o.q[B_EARL] = o.q[B_EARR] = rotY(-.35f); wagK = {.2f, -.9f, 0};
		mouth = std::max(mouth, .2f + .1f * std::sin(ph * 2)); frown = .5f; lids(.12f); gazeUp = .1f;
		break;
	}
	case Anim::Skid: { // clava los talones
		float k = smooth(0, .08f, t), w = std::sin(T * 26);
		r.body(-.3f * k, .1f, {-9 * k, 0, -9 * k}, .25f * k, .1f, .05f * w);
		r.foot(0, {15 * k, 0, -.45f * k}); r.foot(1, {-1 + 5 * k, 0, -.3f * k});
		r.arm(0, .9f + .5f * w, -.35f, .3f, -.5f); r.arm(1, .7f - .5f * w, -.45f, .3f, -.5f);
		head(.3f * k, -.2f * k); lids(.3f); brow = .8f; mouth = std::max(mouth, .22f); wagK = {.2f, .4f, 0};
		break;
	}
	case Anim::Jump: { // impulso, rodilla arriba y puño al cielo; al frenar, el cuerpo se abre
		float up = smooth(0, .11f, t), apex = 1 - smooth(100, 650, in.vz); if (t < .1f) apex = 0;
		r.body(.1f - .12f * up, -.1f * up, {}, .18f * up, -.3f * up);
		r.leg(0, lerpf(-.3f, 1.25f - .45f * apex, up), lerpf(.1f, 1.5f - .5f * apex, up), .35f); r.leg(1, -.4f + .25f * apex, .35f + .5f * apex, .7f - .3f * apex);
		r.arm(1, lerpf(-.7f, 2.75f - .7f * apex, up), .2f - .55f * apex, .25f, .2f); r.arm(0, lerpf(-.7f, -.55f + .9f * apex, up), .1f - .5f * apex, .7f);
		head(-.28f * up + .25f * apex, .12f); o.squash = 1 + .13f * (1 - smooth(.05f, .28f, t)); brow = .5f; gazeUp = .25f * (1 - apex); mouth = std::max(mouth, .16f);
		break;
	}
	case Anim::Double: { // tijera en el aire batiendo los brazos
		float k = 1 - smooth(.35f, .7f, t), s = std::cos(t * 13);
		r.body(-.05f, -.12f, {}, .2f * s * k, -.2f * s * k); r.leg(0, .35f + .95f * s * k, .5f + .5f * (1 - k), .5f); r.leg(1, .35f - .95f * s * k, .5f + .5f * (1 - k), .5f);
		for (int i : {0, 1}) r.arm(i, -.15f + .2f * s * k, -.75f + .55f * std::sin(t * 17) * k, .25f + .2f * std::sin(t * 17 - 1), .3f * std::sin(t * 17 - 1.4f));
		head(-.22f); o.squash = 1 + .1f * (1 - smooth(.05f, .25f, t)); brow = .7f; mouth = std::max(mouth, .3f);
		break;
	}
	case Anim::Triple: case Anim::Backflip: { // agrupada para girar y se abre al salir
		bool back = in.anim == Anim::Backflip; float tuck = smooth(.03f, .16f, t) * (1 - smooth(.5f, .72f, t)), open = 1 - tuck;
		r.body(.5f * tuck - .12f * open, .35f * tuck, {});
		for (int i : {0, 1}) { float e = i ? -.12f : .12f; r.leg(i, 1.75f * tuck + (.15f + e) * open, 2.1f * tuck + .3f * open, .4f); r.arm(i, .75f * tuck + .2f * open, .3f * tuck - .85f * open, 1.55f * tuck + .15f * open, .5f * tuck); }
		head(.35f * tuck - .15f * open); lids(.5f * tuck); mouth = std::max(mouth, .35f * open);
		o.rootQ = back ? rotY(-smooth(.02f, .7f, t) * 2 * kPi) : rotY(smooth(0, .75f, t) * 4 * kPi); o.squash = 1 + .12f * (1 - smooth(.04f, .2f, t));
		break;
	}
	case Anim::LongJump: { // en plancha, ondulando el cuerpo
		float k = smooth(0, .12f, t), w = std::sin(t * 9), end = smooth(-200, -900, in.vz);
		r.body((1.12f - .45f * end) * k + .06f * w, -.12f + .06f * w, {0, 0, 6}, 0, 0, .06f * std::sin(t * 6));
		r.leg(0, -.35f + .12f * w + .9f * end, .25f + .1f * w, .9f - .6f * end); r.leg(1, -.2f - .12f * w + .9f * end, .4f - .1f * w, .9f - .6f * end);
		r.arm(0, 2.75f - .7f * end, .5f - .5f * end, .12f, .1f * w); r.arm(1, 2.75f - .7f * end, .5f - .5f * end, .12f, -.1f * w);
		head(-.85f + .3f * end); o.squash = 1 + .05f * (1 - smooth(0, .3f, t)); frown = .3f; mouth = std::max(mouth, .2f);
		break;
	}
	case Anim::Fall: { // molinetes con los brazos; si cae rápido, busca el suelo con los pies
		float w = T * 13, fast = smooth(-500, -1400, in.vz);
		r.body(.1f + .1f * fast, -.05f, {}, 0, 0, .06f * std::sin(w * .5f));
		for (int i : {0, 1}) { float p = w + float(i) * kPi; r.arm(i, .35f + .55f * std::sin(p), -.7f + .3f * std::cos(p) - .2f * fast, .35f + .2f * std::sin(p - .8f), .3f * std::sin(p - 1)); r.leg(i, .4f + .4f * std::sin(p * .8f) * (1 - .6f * fast), .7f - .3f * fast + .3f * std::cos(p * .8f) * (1 - fast), .1f - .25f * fast); }
		head(.2f + .12f * fast); lids(-.25f * fast); brow = .4f + .6f * fast; gazeUp = -.35f; mouth = std::max(mouth, .15f + .35f * fast); wagK = {.3f, .2f, 0}; o.squash = 1 + .04f * fast;
		break;
	}
	case Anim::Hover: { // orejas-hélice: el cuerpo cuelga y pedalea
		float s = std::sin(T * 14), y = std::sin(T * 4.5f);
		r.body(.12f, .02f, {0, y * 1.5f, 1.5f * std::sin(T * 9)}, .1f * s, -.1f * s, .09f * y);
		r.arm(0, .55f + .12f * std::sin(T * 9), -.25f, .95f, .4f * y); r.arm(1, .55f - .12f * std::sin(T * 9), -.25f, .95f, -.4f * y);
		r.leg(0, .25f + .55f * s, .75f + .4f * std::cos(T * 14), .35f + .25f * s); r.leg(1, .25f - .55f * s, .75f - .4f * std::cos(T * 14), .35f - .25f * s);
		head(-.12f, 0, -.09f * y);
		o.q[B_EARL] = rotZ(.5f * std::sin(T * 60)) * rotX(-.4f + .9f * std::sin(T * 47)); o.q[B_EARR] = rotZ(.5f * std::sin(T * 60)) * rotX(.4f - .9f * std::sin(T * 47));
		o.q[B_TIPL] = rotX(.5f * std::sin(T * 47 - 1)); o.q[B_TIPR] = rotX(-.5f * std::sin(T * 47 - 1));
		brow = .6f; mouth = std::max(mouth, .3f); gazeUp = -.2f; wagK = {.7f, 0, 0};
		break;
	}
	case Anim::Spin: { // pirueta sobre una pata: los brazos y las orejas salen despedidos
		float k = smooth(0, .07f, t) * (1 - smooth(.34f, .42f, t));
		r.body(.08f * k, 0, {0, 0, -2 * k}, 0, .35f * k, .1f * k); r.arm(0, .2f, .2f - 1.05f * k, .1f, -.2f); r.arm(1, -.2f, .2f - 1.05f * k, .1f, -.2f);
		r.leg(0, .1f, .25f, -.1f); r.leg(1, .75f * k, 1.55f * k, .7f * k); head(-.05f, .45f * k);
		o.q[B_EARL] = rotX(.75f * k); o.q[B_EARR] = rotX(-.75f * k); o.q[B_TAIL2] = rotX(.8f * k); o.q[B_KNOT] = rotY(1.1f * k); o.q[B_BIB] = rotY(-.6f * k);
		o.rootQ = rotZ(smooth(0, .42f, t) * 6 * kPi); o.squash = 1 - .05f * k; frown = .6f * k; lids(.2f * k); mouth = std::max(mouth, .12f);
		break;
	}
	case Anim::Pound: { // voltereta agrupada y caída a plomo de sentadilla
		float k = smooth(.12f, .26f, t);
		r.body(.45f * (1 - k), .3f * (1 - k), {0, 0, -4});
		for (int i : {0, 1}) { r.leg(i, 1.65f - .1f * k, 1.9f - 1.25f * k, -.35f * k); r.arm(i, .6f, .1f - 1.05f * k, 1.4f - .6f * k, .5f); }
		head(.3f - .25f * k); o.rootQ = rotY(smooth(0, .22f, t) * 2 * kPi); o.squash = 1 + .08f * k; frown = 1; lids(.25f); wagK = {.05f, .3f, 0};
		break;
	}
	case Anim::Land: { // el golpe contra el suelo: rodilla flexionada y puño en tierra
		float k = 1 - .35f * smooth(.08f, .2f, t);
		r.body(.75f * k, .25f * k, {-5 * k, 0, -15 * k}); r.foot(0, {13 * k, 0, 0}); r.foot(1, {-9 * k, 0, .55f * k});
		r.paw(1, {21, 0, 0}); r.arm(0, -.9f * k, -.5f, .25f, .3f); head(-.75f * k); o.squash = 1 - .14f * (1 - smooth(0, .12f, t)); frown = 1; lids(.15f); mouth = std::max(mouth, .15f);
		break;
	}
	case Anim::WallSlide: { // agarrada a la pared, con las patas derrapando
		float j = std::sin(T * 38) * .05f, b = std::sin(T * 5);
		r.body(-.08f, -.05f, {0, 0, .6f * j * 10}); r.arm(0, 2.45f + j, .05f, .35f, -.5f); r.arm(1, 1.85f - j, .1f, .5f, -.5f);
		r.leg(0, 1.05f + j, 1.5f, -.45f); r.leg(1, .4f - j + .06f * b, .95f, -.4f); head(-.05f, .9f, .1f * b); lids(.2f); brow = .7f; gaze = .3f; mouth = std::max(mouth, .1f); wagK = {.25f, 0, 0};
		break;
	}
	case Anim::Swim: { // quieta chapotea en vertical; al avanzar nada a crol
		float m = smooth(.15f, .5f, in.speed), s = std::sin(T * 7), roll = .3f * std::sin(T * 6.5f);
		Pose tread; { Rig w{tread}; w.body(.2f, 0, {0, 0, -14 + 1.5f * std::sin(T * 3)}); for (int i : {0, 1}) { float p = T * 5 + float(i) * kPi; w.arm(i, .85f + .3f * std::sin(T * 4), -.05f + .4f * std::cos(T * 4), .5f, .4f * std::sin(T * 4)); w.leg(i, .45f + .5f * std::sin(p), .8f + .4f * std::cos(p), .5f); } tread.q[B_HEAD] = rotY(-.25f + .04f * s); }
		Pose crawl; { Rig w{crawl}; w.body(1, .05f, {0, 0, -14 + std::sin(T * 13)}, 0, 0, roll);
			for (int i : {0, 1}) { float a = T * 6.5f + float(i) * kPi; w.arm(i, 1.7f + 1.35f * std::sin(a), .25f - .75f * std::max(0.f, std::cos(a)), .25f + .75f * std::max(0.f, std::cos(a)), -.2f); w.leg(i, -.1f + .35f * std::sin(T * 17 + float(i) * kPi), .25f + .15f * std::cos(T * 17 + float(i) * kPi), .9f); }
			crawl.q[B_HEAD] = rotX(-roll * .7f) * rotY(-.9f); }
		o = mixPose(tread, crawl, m); mouth = std::max(mouth, .1f + .08f * s); brow = .3f; wagK = {.7f, 0, 0};
		break;
	}
	case Anim::Hurt: { // latigazo hacia atrás con los ojos apretados
		float k = 1 - .5f * smooth(.15f, .5f, t), w = std::sin(t * 30) * std::exp(-t * 5);
		r.body(-.6f * k, -.2f * k, {}, .2f * w, .3f * w); r.arm(0, .9f + .4f * w, -.8f * k, .2f, -.4f); r.arm(1, .7f - .4f * w, -.8f * k, .2f, -.4f);
		r.leg(0, 1.05f * k, .45f, .2f); r.leg(1, .75f * k + .2f * w, .6f, .2f); head(.55f * k, .35f * w, .3f * w); lids(1 - smooth(.35f, .5f, t)); brow = 1; frown = -.8f; mouth = std::max(mouth, .5f * k); o.squash = 1 - .1f * (1 - smooth(0, .15f, t)); wagK = {0, -.6f, 0};
		break;
	}
	case Anim::Victory: { // giro, salto y puño en alto; remata con un guiño
		float spin = smooth(.05f, .5f, t), j = std::max(0.f, std::sin(kPi * clampf((t - .05f) / .5f, 0, 1))), k = smooth(.45f, .65f, t), b = k * std::fabs(std::sin((t - .5f) * 6.5f));
		o.rootQ = rotZ(spin * 2 * kPi); float land = k * (1 - b);
		r.body(-.05f, -.06f, {0, 0, j * 16 + b * 4 - 3 * land}, .12f * k * std::sin(t * 6.5f), 0, .1f * k * std::sin(t * 6.5f));
		if (j > .05f) { r.leg(0, .9f * j, 1.4f * j, .4f); r.leg(1, -.2f * j, .7f * j, .5f); } else { r.foot(0, {3, b * 2, .3f * b}); r.foot(1, {-2, b * 4, .45f * b}); }
		r.arm(1, 2.75f + .18f * std::sin(t * 13) * k, .3f, .2f + .5f * (1 - k) + .3f * land, .2f); r.arm(0, .5f, .25f - .3f * k, 1.5f, .7f); // el otro brazo en jarras
		head(-.22f + .06f * b, -.12f * k, .14f * k * std::sin(t * 6.5f)); brow = .8f; mouth = std::max(mouth, .38f + .1f * b); lidR = smooth(1, 1.12f, t) * (1 - smooth(1.65f, 1.8f, t)); wagK = {.8f, 0, 0}; o.squash = 1 - .06f * land + .06f * j;
		break;
	}
	case Anim::Crouch: { // agazapada; si avanza, pasos de cazadora
		float m = smooth(.06f, .2f, in.speed), b = std::sin(T * 3), s = std::sin(ph);
		r.body(.72f, .12f, {-7, 0, -15.5f + .5f * b * (1 - m) + std::cos(2 * ph) * m - 3 * dip}, .1f * s * m, -.16f * s * m);
		for (int i : {0, 1}) { Step st = stride(fall(kRunFalls[i]), .6f, 9, 6); st.x *= m; st.z *= m; st.pitch *= m; st.x += (i ? -2.f : 4.f) * (1 - m); r.foot(i, st); r.arm(i, .75f + (i ? s : -s) * .5f * m, .3f, 1.05f + .1f * b, .5f); }
		head(-.72f, .1f * std::sin(T * 1.7f) * (1 - m)); frown = .4f; lids(.15f); wagK = {.65f, 0, 0};
		break;
	}
	case Anim::Fly: { // tumbada al avanzar, casi erguida al pararse, en flecha al caer en picado
		float fast = smooth(.25f, 1, in.speed), d = in.dive, push = in.flap < .48f ? std::sin(kPi * in.flap / .48f) : 0, s = std::sin(T * 3.1f), climb = smooth(100, 700, in.vz);
		float pitch = lerpf(.4f, 1.28f, fast) + .75f * d - .22f * climb * (1 - d);
		r.body(.1f * push, -.12f * push - .05f, {0, 0, 5 * std::sin(T * 2.3f) * (1 - d) + 6 * beat(in.flap - .1f) * push * -1}, 0, 0);
		for (int i : {0, 1}) { float m = i ? -1.f : 1.f;
			r.arm(i, lerpf(lerpf(.35f, -.35f, fast), -.6f, d) + .1f * s * m + .35f * push, lerpf(.05f, .45f, std::max(fast, d)), .35f * (1 - d) + .3f * push, .2f);
			r.leg(i, lerpf(.35f, -.08f, fast) * (1 - d) + .1f * s * m + .35f * push, lerpf(.7f, .2f, fast) * (1 - d) + .5f * push, .7f); }
		head(-clampf(pitch * .82f, 0, 1.3f) - .1f * climb, .5f * clampf(in.look, -.8f, .8f) - .35f * in.bank, 0);
		o.rootQ = rotX(in.bank + in.roll) * rotY(pitch); frown = .5f * d; brow = .6f * (1 - d); lids(.25f * d); mouth = std::max(mouth, .16f + .12f * push + .1f * d); wagK = {.3f, -.3f * fast, 0};
		break;
	}
	case Anim::Bite: { // toma impulso, se lanza, cierra la boca y zarandea
		float wind = 1 - smooth(.02f, .08f, t), k = smooth(.03f, .1f, t) * (1 - smooth(kBiteSnap + .1f, kBiteTime, t)), shut = smooth(kBiteSnap - .02f, kBiteSnap + .02f, t), shake = shut * k * std::sin((t - kBiteSnap) * 48);
		r.body(.7f * k - .15f * wind, .2f * k, {8 * k - 4 * wind, 0, -8 * k}, 0, .1f * shake); r.foot(0, {15 * k, 0, 0}); r.foot(1, {-11 * k, 0, .6f * k});
		r.arm(0, -1.1f * k, .05f, .5f, -.5f); r.arm(1, -1.1f * k, .05f, .5f, -.5f);
		head(lerpf(-1.15f, -.6f, shut) * k - .2f * wind, .4f * shake, .3f * shake); frown = 1; lids(.2f + .3f * shut); o.squash = 1 - .04f * k; wagK = {.15f, .3f, 0};
		o.q[B_EARL] = o.q[B_EARR] = rotY(-.3f * k);
		break;
	}
	}

	// --- Alas: el ala exterior va con retraso, como en un ave ---
	{
		const float w = in.wing, d = in.dive * w, idle = .05f * std::sin(T * 2.4f); o.wing = lerpf(.5f, 1, w);
		for (int e : {0, 1}) {
			float s = e ? -1.f : 1.f, inner = .12f * in.bank * s; // al virar, el ala de dentro se recoge un poco
			Quat fold = rotZ(-.72f * s) * rotX((.42f + idle) * s);
			Quat open = rotZ(-(beat(in.flap) * .85f - .1f * d + .04f * std::sin(T * 9)) * s) * rotX((1.0f * d + inner) * s);
			o.q[B_WINGL + e] = slerp(fold, open, w);
			o.q[B_WRISTL + e] = slerp(rotX(.55f * s), rotZ(-(beat(in.flap - .05f) - .16f) * .55f * s) * rotX((-.55f * d + inner) * s), w);
			o.q[B_WTIPL + e] = slerp(rotX(.35f * s), rotZ(-((beat(in.flap - .09f) - .16f) * .5f + .12f + .03f * std::sin(T * 13 + float(e))) * s) * rotX(.35f * d * s), w);
		}
	}

	// --- Cara y cola ---
	float f = std::fmod(T + 1, 3.7f), blink = clampf(1 - std::fabs(f - .08f) / .08f, 0, 1);
	if (int(T / 3.7f) % 3 == 1) blink = std::max(blink, clampf(1 - std::fabs(f - .3f) / .08f, 0, 1)); // a veces, doble
	o.q[B_LIDL] = rotY(1.6f * std::max(lidL, blink)); o.q[B_LIDR] = rotY(1.6f * std::max(lidR, blink));
	o.q[B_EYEL] = o.q[B_EYER] = rotZ(clampf(gaze + .06f * std::sin(std::floor(T * 1.3f) * 4.1f), -.45f, .45f)) * rotY(-gazeUp);
	o.q[B_BROWL] = rotX(.45f * frown) * rotY(-.28f * brow + .2f * std::max(0.f, frown)); o.q[B_BROWR] = rotX(-.45f * frown) * rotY(-.28f * brow + .2f * std::max(0.f, frown));
	o.q[B_TAIL] = rotY(wagK.y) * rotX(wagK.x * wag); o.q[B_TAIL2] = o.q[B_TAIL2] * rotX(wagK.x * .8f * std::sin(T * 11 - 1)); // la punta llega tarde
	o.q[B_JAW] = rotY(mouth);
	return o;
}

void Dog::skinTo(const Pose& p, Mesh& out) const { deform(p, bind_, skin_, out); }

Mesh Dog::bakeWings(float scale) const {
	PoseIn in; in.wing = 1; Mesh posed = wingBind_, out; deform(makePose(in), wingBind_, wingSkin_, posed);
	out.mat = Mat::Fur; out.add(posed, Xf{V3(12, 0, -72) * scale, {}, scale}); return out;
}

void Dog::deform(const Pose& p, const Mesh& bind, const std::vector<Skin>& skin, Mesh& out, V3* tips) const {
	Xf w[B_COUNT]; auto size = [&](int b) { return b >= B_WINGL ? p.wing : scaleOf(b); };
	const V3 mid(0, 0, 58); // los giros completos rotan alrededor del centro del cuerpo
	for (int b = 0; b < B_COUNT; b++) {
		if (kParent[b] < 0) { w[b].q = p.rootQ * p.q[b]; w[b].p = p.root + mid + p.rootQ.rot(kPivot[b] - mid); }
		else { const Xf& a = w[kParent[b]]; w[b].q = a.q * p.q[b]; w[b].p = a.p + a.q.rot((kPivot[b] - kPivot[kParent[b]]) * size(kParent[b])); }
	}
	// Estirar y aplastar conservando el volumen, con los pies en el suelo.
	const float sz = p.squash, sx = 1 / std::sqrt(sz); const V3 S(sx, sx, sz), I(1 / sx, 1 / sx, 1 / sz);
	V3 rx[B_COUNT], ry[B_COUNT], rz[B_COUNT], tr[B_COUNT];
	for (int b = 0; b < B_COUNT; b++) {
		float k = size(b);
		rx[b] = w[b].q.rot({k, 0, 0}); ry[b] = w[b].q.rot({0, k, 0}); rz[b] = w[b].q.rot({0, 0, k});
		tr[b] = w[b].p - w[b].q.rot(kPivot[b] * k);
	}
	if (tips) for (int e : {0, 1}) { int b = B_WTIPL + e; tips[e] = (w[b].p + w[b].q.rot(V3(0, e ? 34.f : -34.f, -40) * p.wing)) * S; }
	for (size_t i = 0; i < bind.v.size(); i++) {
		const Vtx& s = bind.v[i]; V3 P, N;
		for (int k = 0; k < 4; k++) {
			float wt = skin[i].w[k]; int b = skin[i].b[k];
			if (wt < .004f) continue;
			P += (rx[b] * s.p.x + ry[b] * s.p.y + rz[b] * s.p.z + tr[b]) * wt;
			N += (rx[b] * s.n.x + ry[b] * s.n.y + rz[b] * s.n.z) * wt;
		}
		out.v[i].p = P * S; out.v[i].n = norm(N * I);
	}
}

void Dog::dangle(const PoseIn& in, float dt) {
	if (dt <= 0) { for (Spring& s : springs_) s = Spring{}; lastVel_ = in.vel; lastRoot_ = cur_.root; return; }
	Quat hips = cur_.rootQ * cur_.q[B_HIPS], chest = hips * cur_.q[B_CHEST], head = chest * cur_.q[B_HEAD];
	V3 bob = (cur_.root - lastRoot_) * (3 / dt), jolt = (in.vel + bob - lastVel_) * .001f; lastRoot_ = cur_.root; lastVel_ = in.vel + bob;
	if (len(jolt) > 1.2f) jolt = norm(jolt) * 1.2f;
	V3 wind = in.vel * -.001f; float gust = std::min(1.f, len(wind));
	const int sub = std::max(1, int(std::ceil(dt * 120 - .01f))); const float h = dt / float(sub);
	for (size_t i = 0; i < size_t(kSprings); i++) {
		const Dangle& d = kDangles[i]; Spring& s = springs_[i];
		Quat inv = (d.frame == B_HEAD ? head : d.frame == B_CHEST ? chest : hips).inv();
		V3 goal = cross(d.dir, inv.rot(wind)) * d.wind; if (len(goal) > d.max) goal = norm(goal) * d.max;
		goal += V3(.05f, .1f, .04f) * (gust * std::sin(in.time * 24 + float(i) * 1.9f)); // flameo
		s.v += cross(d.dir, inv.rot(-jolt)) * (d.pull * d.freq);
		for (int k = 0; k < sub; k++) { s.v += ((goal - s.a) * (d.freq * d.freq) - s.v * (2 * d.damp * d.freq)) * h; s.a += s.v * h; }
		float l = len(s.a); if (l > d.max * 1.25f) { s.a *= d.max * 1.25f / l; s.v *= .5f; }
		if (d.bone == B_BIB && s.a.y > .04f) { s.a.y = .04f; s.v.y = std::min(0.f, s.v.y); } // no atraviesa el pecho
		if (in.anim == Anim::Hover && d.frame == B_HEAD) continue; // las orejas ya hacen de hélice
		l = len(s.a); if (l > 1e-4f) cur_.q[d.bone] = Quat::axis(s.a * (1 / l), l) * cur_.q[d.bone];
	}
}

void Dog::animate(const PoseIn& in, float dt) {
	Pose target = makePose(in);
	// Al cambiar de estado guarda la diferencia con la pose anterior y la deja decaer: no hay tirones y,
	// como el movimiento nuevo se aplica entero desde el principio, los pasos cuadran con su sonido.
	if (in.anim != last_) {
		for (int b = 0; b < B_COUNT; b++) gap_.q[b] = base_.q[b] * target.q[b].inv();
		gap_.rootQ = base_.rootQ * target.rootQ.inv(); gap_.root = base_.root - target.root; gap_.squash = base_.squash - target.squash; gap_.wing = base_.wing - target.wing;
		fade_ = 0; last_ = in.anim;
	}
	fade_ += dt;
	bool quick = in.anim == Anim::Bite || in.anim == Anim::Spin || in.anim == Anim::Jump || in.anim == Anim::Double || in.anim == Anim::Hurt || in.anim == Anim::Land || in.anim == Anim::Skid || in.anim == Anim::Pound;
	const float left = dt > 0 ? 1 - smooth(0, quick ? .07f : .16f, fade_) : 0; base_ = target;
	if (left <= 0) fade_ = 1;
	else {
		for (int b = 0; b < B_COUNT; b++) base_.q[b] = slerp(Quat{}, gap_.q[b], left) * target.q[b];
		base_.rootQ = slerp(Quat{}, gap_.rootQ, left) * target.rootQ; base_.root += gap_.root * left; base_.squash += gap_.squash * left; base_.wing += gap_.wing * left;
	}
	cur_ = base_; dangle(in, dt);
	skinTo(cur_, mesh);
	if (winged) deform(cur_, wingBind_, wingSkin_, wings, wingTip);
}

Mesh Dog::bakeStill(const PoseIn& in, float scale, Col tint) const {
	Mesh posed = bind_, out;
	skinTo(makePose(in), posed);
	out.mat = Mat::Fur;
	out.add(posed, Xf{{}, {}, scale}, tint);
	return out;
}

} // namespace hera
