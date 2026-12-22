#include "Dog.h"
#include <algorithm>

namespace hera {

namespace {
const V3 kPivot[B_COUNT] = {
	{0, 0, 42}, {0, 0, 56}, {1, 0, 80}, {-1, -11, 107}, {-1, 11, 107},
	{0, -13, 72}, {0, -25, 60}, {0, 13, 72}, {0, 25, 60},
	{0, -7, 38}, {0, -8, 21}, {0, 7, 38}, {0, 8, 21}, {-11, 0, 46}, {13, 0, 93}};
const int kParent[B_COUNT] = {-1, B_HIPS, B_CHEST, B_HEAD, B_HEAD, B_CHEST, B_ARML, B_CHEST, B_ARMR, B_HIPS, B_LEGL, B_HIPS, B_LEGR, B_HIPS, B_HEAD};

const Col kWhite{.86f, .82f, .74f}, kBlack{.022f, .02f, .02f}, kTan{.46f, .19f, .055f}, kRed{.72f, .03f, .025f}, kCream{.8f, .68f, .52f};

// Cabeza agrandada: se lee mejor de lejos y da carácter.
float scaleOf(int b) { return b == B_HEAD || b == B_EARL || b == B_EARR || b == B_JAW ? 1.24f : 1.f; }
float dogWave(float x) { return std::sin(x); }
}

void Dog::build() {
	std::vector<Prim> p;
	// Tronco
	p.push_back(blob({0, 0, 45}, {13, 13, 13}, kWhite, B_HIPS, 7));
	p.push_back(blob({1, 0, 60}, {14, 14.5f, 16}, kWhite, B_CHEST, 9));
	p.push_back(blob({5, 0, 66}, {10, 11, 11}, kWhite, B_CHEST, 6));
	p.push_back(limb({1, 0, 70}, {2, 0, 86}, 9.5f, 9, kWhite, B_CHEST, 6));
	// Cabeza: cráneo plano y hocico largo y rectangular, con barba y cejas de fox terrier de pelo duro
	p.push_back(blob({2, 0, 100}, {15, 13.5f, 13}, kTan, B_HEAD, 6));
	p.push_back(limb({10, 0, 97}, {31, 0, 95}, 9.2f, 7.2f, kTan, B_HEAD, 6));
	// La mandíbula es una pieza aparte para que la boca se abra de verdad.
	std::vector<Prim> jaw{limb({15, -3.5f, 91}, {31, -3, 89}, 6, 6, kCream, B_JAW, 4), limb({15, 3.5f, 91}, {31, 3, 89}, 6, 6, kCream, B_JAW, 4), limb({28, 0, 87}, {30, 0, 80}, 5.5f, 2.2f, kCream, B_JAW, 4)};
	for (float s : {-1.f, 1.f}) {
		p.push_back(limb({13.5f, s * 5, 111}, {16, s * 9.5f, 109}, 2.6f, 1.7f, kTan, B_HEAD, 2)); // ceja
		int ear = s < 0 ? B_EARL : B_EARR; // oreja en V, doblada hacia delante
		p.push_back(limb({-1, s * 9.5f, 108}, {-1, s * 13, 117}, 4.2f, 4.6f, kTan, ear, 4));
		p.push_back(limb({0, s * 13, 117}, {9, s * 16.5f, 108}, 4.4f, 1.7f, {.3f, .11f, .03f}, ear, 3));
		int arm = s < 0 ? B_ARML : B_ARMR, leg = s < 0 ? B_LEGL : B_LEGR;
		p.push_back(limb({0, s * 12, 72}, {0, s * 25, 60}, 6, 4.8f, kWhite, arm, 4));
		p.push_back(limb({0, s * 25, 60}, {2, s * 33, 47}, 4.8f, 4.6f, kWhite, arm + 1, 3));
		p.push_back(blob({3, s * 34.5f, 44}, {6.6f, 6, 6.4f}, kWhite, arm + 1, 3));
		p.push_back(limb({0, s * 7, 40}, {0, s * 8, 21}, 8, 6, kWhite, leg, 5));
		p.push_back(limb({0, s * 8, 21}, {-1, s * 8, 7}, 6, 5.2f, kWhite, leg + 1, 3));
		p.push_back(blob({4, s * 8.5f, 5.5f}, {10.5f, 7.2f, 5.6f}, kWhite, leg + 1, 3));
	}
	p.push_back(limb({-11, 0, 47}, {-17, 0, 58}, 4.6f, 3.8f, kWhite, B_TAIL, 4));
	p.push_back(limb({-17, 0, 58}, {-16, 0, 71}, 3.8f, 2, kWhite, B_TAIL, 3));

	auto paint = [](V3 q, V3, Col base) {
		float n = noise(q * .16f), f = noise(q * .9f);
		Col c = base;
		bool head = q.z > 84 && std::fabs(q.y) < 24;
		if (!head) {
			if (q.x < 2 + n * 4 && q.z > 47 + n * 5 && q.z < 80 && std::fabs(q.y) < 15) c = kBlack;          // silla de montar negra
			if (q.x < -11 && q.z < 63 && q.z > 45) c = kBlack;                                               // base de la cola
			if (std::fabs(q.y) > 5 && q.z > 24 && q.z < 36 + n * 6 && q.x < 2 && q.y > 0) c = kTan;           // mancha del muslo
		} else {
			if (q.x > 3 && std::fabs(q.y) < 2.6f + n && q.z > 97) c = kWhite;                                 // lista blanca de la frente
			if (q.x < -7 + n * 3 && q.z < 104) c = kBlack;                                                   // nuca
		}
		return shade(c, 1 + .16f * f + .1f * n);
	};
	bind_ = sculpt(p, 1.35f, paint, .55f);
	bind_.mat = Mat::Fur;

	// Pesos: cada vértice se reparte entre los huesos más cercanos.
	auto weigh = [&](V3 q) {
		float d[B_COUNT]; for (float& x : d) x = 1e9f;
		for (const Prim& e : p) d[e.bone] = std::min(d[e.bone], primDist(e, q));
		float dmin = *std::min_element(d, d + B_COUNT);
		Skin s{}; float sum = 0;
		for (int k = 0; k < 4; k++) {
			int b = int(std::min_element(d, d + B_COUNT) - d);
			s.b[k] = b; s.w[k] = std::exp(-(d[b] - dmin) / 1.6f); sum += s.w[k]; d[b] = 1e9f;
		}
		for (float& w : s.w) w /= sum;
		return s;
	};
	skin_.clear();
	for (const Vtx& q : bind_.v) skin_.push_back(weigh(q.p));
	bind_.add(sculpt(jaw, 1.35f, paint, .55f), Xf{});
	while (skin_.size() < bind_.v.size()) skin_.push_back(Skin{{B_JAW, 0, 0, 0}, {1, 0, 0, 0}});

	// Pelo duro: mechones cortos por toda la superficie.
	size_t base = bind_.v.size();
	Rng r(77);
	for (int i = 0; i < 9000; i++) {
		size_t k = std::min(base - 1, size_t(r.u() * float(base)));
		Vtx q = bind_.v[k];
		if (q.p.x > 9 && q.p.z > 98 && q.p.z < 107 && std::fabs(q.p.y) > 3) continue; // ojos despejados
		const bool inJaw = skin_[k].b[0] == B_JAW;
		if (q.p.x > 14 && (inJaw ? q.p.z > 93.5f && q.n.z > .2f : q.p.z < 91.5f && q.n.z < -.2f)) continue; // interior de la boca
		bool beard = q.p.x > 15 && q.p.z < 93 && q.p.z > 76;
		float L = beard ? r.range(3.5f, 6.5f) : r.range(2.f, 3.8f);
		V3 grow = q.p.z > 84 ? V3(beard ? .35f : -.4f, 0, -.8f) : V3(-.2f, 0, -1);
		V3 dir = norm(q.n * .55f + grow * .8f + V3(r.range(-.3f, .3f), r.range(-.3f, .3f), r.range(-.2f, .2f)));
		V3 side = norm(cross(dir, q.n)) * (L * .24f);
		int o = int(bind_.v.size());
		Col c = shade(q.c, r.range(.8f, 1.18f));
		V3 root = q.p - q.n * .5f;
		bind_.v.push_back({root - side, q.n, c, 0}); bind_.v.push_back({root + side, q.n, c, 0}); bind_.v.push_back({root + dir * L, q.n, shade(c, 1.1f), 0});
		if (dot(cross(side, dir), q.n) > 0) bind_.t.insert(bind_.t.end(), {o, o + 1, o + 2}); // cara hacia fuera
		else bind_.t.insert(bind_.t.end(), {o, o + 2, o + 1});
		for (int j = 0; j < 3; j++) skin_.push_back(skin_[k]);
	}

	auto rigid = [&](const Mesh& m, int bone) {
		bind_.add(m, Xf{});
		while (skin_.size() < bind_.v.size()) skin_.push_back(Skin{{bone, 0, 0, 0}, {1, 0, 0, 0}});
	};
	Mesh face; face.surface = layer::Face;
	face.ball({38, 0, 97}, {3.6f, 4.4f, 3.4f}, 16, {.012f, .011f, .012f}); // trufa
	for (float s : {-1.f, 1.f}) {
		face.ball({13.2f, s * 6.6f, 102.6f}, {3.8f, 4.2f, 5.0f}, 18, {.9f, .9f, .88f});
		face.ball({15.1f, s * 7.1f, 102.6f}, {2.5f, 3.2f, 4.0f}, 16, {.05f, .018f, .008f});
		face.ball({16.6f, s * 7.2f, 102.8f}, {1.3f, 2.1f, 2.8f}, 12, {.004f, .004f, .005f});
		face.ball({17.4f, s * 7.2f - .9f, 104.2f}, {.5f, .8f, .8f}, 8, {1, 1, 1});
	}
	// Con la boca cerrada, los dientes quedan dentro de la mandíbula y la lengua dentro del hocico.
	face.ball({24, 0, 89.3f}, {11, 5.5f, 3.2f}, 14, {.2f, .012f, .015f}); // paladar
	for (float q : {-1.f, 1.f}) { face.cyl({32, q * 4.2f, 90}, {32.5f, q * 4.2f, 81.8f}, 1.9f, .2f, 8, {.95f, .93f, .85f}); for (int i = 0; i < 3; i++) face.cyl({27 - float(i) * 3.5f, q * 5.2f, 90}, {27 - float(i) * 3.5f, q * 5.2f, 84.6f}, 1.5f, .2f, 7, {.95f, .93f, .85f}); }
	rigid(face, B_HEAD);
	Mesh mouth; mouth.surface = layer::Face; mouth.ball({25, 0, 94.2f}, {10, 4.2f, 1.9f}, 14, {.75f, .16f, .2f}); // lengua
	rigid(mouth, B_JAW);
	Mesh scarf; scarf.surface = layer::Scarf; // pañuelo rojo de exploradora
	for (int i = 0; i < 22; i++) {
		auto P = [](int k, float r1, float z) { float a = 2 * kPi * float(k) / 22; return V3(1.5f + std::cos(a) * r1, std::sin(a) * r1, z + std::cos(a) * -1.5f); };
		Col c = shade(kRed, i % 2 ? 1.f : .82f);
		scarf.quad(P(i, 12.8f, 73.5f), P(i + 1, 12.8f, 73.5f), P(i + 1, 12.4f, 77), P(i, 12.4f, 77), c);
		scarf.quad(P(i, 12.4f, 77), P(i + 1, 12.4f, 77), P(i + 1, 10, 80), P(i, 10, 80), c);
		scarf.quad(P(i, 10.5f, 72), P(i + 1, 10.5f, 72), P(i + 1, 12.8f, 73.5f), P(i, 12.8f, 73.5f), c);
	}
	for (float o : {0.f, .5f}) { // pico delantero, por las dos caras
		V3 a(14.6f - o, -9, 75), b(14.6f - o, 9, 75), c(18.4f - o, 0, 58);
		if (o > 0) scarf.tri(a, c, b, kRed); else scarf.tri(a, b, c, kRed), scarf.tri(a, c, b, kRed);
	}
	scarf.ball({-12, 0, 76}, {3, 3.6f, 3}, 10, kRed);
	rigid(scarf, B_CHEST);

	mesh = bind_;
	cur_ = makePose(PoseIn{});
	skinTo(cur_, mesh);
}

Pose Dog::makePose(const PoseIn& in) {
	Pose o;
	float t = in.t, T = in.time;
	auto arms = [&](float swingL, float swingR, float out, float elbow) {
		// out: 0 = brazos en A; positivo los baja pegados al cuerpo; negativo los levanta
		o.q[B_ARML] = rotY(-swingL) * rotX(out); o.q[B_ARMR] = rotY(-swingR) * rotX(-out);
		o.q[B_FOREL] = rotY(-elbow); o.q[B_FORER] = rotY(-elbow);
	};
	auto legs = [&](float l, float r, float kl, float kr) {
		o.q[B_LEGL] = rotY(-l); o.q[B_LEGR] = rotY(-r); o.q[B_SHINL] = rotY(kl); o.q[B_SHINR] = rotY(kr);
	};
	float wag = dogWave(T * 11) * .45f;
	o.q[B_TAIL] = rotX(wag);
	float mouth = in.jaw;
	switch (in.anim) {
	case Anim::Idle: {
		float b = dogWave(T * 2.4f);
		arms(.08f, .08f, .32f + b * .04f, .25f); legs(0, 0, 0, 0);
		o.q[B_CHEST] = rotY(.02f * b);
		o.q[B_HEAD] = rotZ(.35f * dogWave(T * .55f) * smooth(2, 4, t)) * rotX(.12f * dogWave(T * .9f));
		o.root.z = b * .5f - .5f;
		break;
	}
	case Anim::Run: {
		float s = std::sin(in.phase), c = std::cos(in.phase), k = lerpf(.45f, 1.f, in.speed);
		legs(s * .95f * k, -s * .95f * k, (.25f + std::max(0.f, c) * 1.25f) * k, (.25f + std::max(0.f, -c) * 1.25f) * k);
		arms(-s * 1.0f * k, s * 1.0f * k, .3f, .5f + .7f * k);
		o.q[B_HIPS] = rotZ(s * .12f * k) * rotY(.2f * k);
		o.q[B_CHEST] = rotZ(-s * .24f * k) * rotX(in.lean);
		o.q[B_HEAD] = rotZ(s * .12f * k) * rotY(-.16f * k + .05f * std::cos(in.phase * 2));
		o.root.z = std::fabs(c) * 5 * k - 2.5f * k;
		o.q[B_EARL] = o.q[B_EARR] = rotY(.35f * k * std::cos(in.phase * 2 + 1));
		break;
	}
	case Anim::Jump: arms(1.2f, -.5f, -.3f, .5f); legs(.8f, -.3f, 1.1f, .6f); o.q[B_HEAD] = rotY(-.15f); break;
	case Anim::Double: arms(-.3f, -.3f, -.9f, .2f); legs(.5f, .5f, 1.2f, 1.2f); o.q[B_HEAD] = rotY(-.2f); break;
	case Anim::Triple: arms(.4f, .4f, .1f, 1.6f); legs(1.5f, 1.5f, 1.9f, 1.9f); o.rootQ = rotY(smooth(0, .75f, t) * 4 * kPi); break;
	case Anim::Backflip: arms(.5f, .5f, .1f, 1.2f); legs(1.3f, 1.3f, 1.7f, 1.7f); o.rootQ = rotY(-smooth(.02f, .7f, t) * 2 * kPi); break;
	case Anim::LongJump: arms(2.7f, 2.7f, .4f, .1f); legs(-.5f, -.35f, .3f, .4f); o.q[B_HIPS] = rotY(1.05f); o.q[B_HEAD] = rotY(-.8f); o.root.z = 6; break;
	case Anim::Fall: { float w = std::sin(T * 16) * .25f; arms(w, -w, -.75f, .3f); legs(.35f, -.35f, .5f, .7f); o.q[B_HEAD] = rotY(.15f); break; }
	case Anim::Hover: { // orejas-hélice
		arms(.5f + .1f * std::sin(T * 9), .5f - .1f * std::sin(T * 9), -.2f, .9f);
		legs(.25f + .5f * std::sin(T * 14), .25f - .5f * std::sin(T * 14), .7f, .7f);
		o.q[B_EARL] = rotZ(.5f * std::sin(T * 60)) * rotX(-.4f + .9f * std::sin(T * 47)); o.q[B_EARR] = rotZ(.5f * std::sin(T * 60)) * rotX(.4f - .9f * std::sin(T * 47));
		break;
	}
	case Anim::Spin: arms(0, 0, -.75f, 0); legs(.2f, -.2f, .3f, .3f); o.rootQ = rotZ(smooth(0, .42f, t) * 6 * kPi); break;
	case Anim::Pound: arms(.6f, .6f, -.9f, .8f); legs(1.45f, 1.45f, .5f, .5f); o.rootQ = rotY(smooth(0, .22f, t) * 2 * kPi); o.root.z = -4; break;
	case Anim::WallSlide: arms(2.3f, 1.8f, 0, .3f); legs(.9f, .3f, 1.4f, .8f); o.q[B_HEAD] = rotZ(.9f); break;
	case Anim::Swim: {
		float s = std::sin(T * 7);
		arms(1.6f + s * .8f, 1.6f - s * .8f, .2f, .3f); legs(s * .5f, -s * .5f, .5f, .5f);
		o.q[B_HIPS] = rotY(.55f + .4f * in.speed); o.q[B_HEAD] = rotY(-.5f - .35f * in.speed); o.root.z = -14;
		break;
	}
	case Anim::Hurt: arms(-.8f, -.8f, -.8f, .1f); legs(.9f, .7f, .4f, .4f); o.q[B_HIPS] = rotY(-.55f); o.q[B_HEAD] = rotY(.4f); break;
	case Anim::Victory: {
		float j = std::fabs(std::sin(T * 6));
		arms(.2f, 2.7f, .25f, .25f); legs(.15f * j, -.1f, .3f * j, .1f); o.q[B_HEAD] = rotY(-.25f) * rotX(.12f * std::sin(T * 6)); o.root.z = j * 6;
		break;
	}
	case Anim::Crouch: arms(.6f, .6f, .25f, 1.1f); legs(1.15f, 1.15f, 1.9f, 1.9f); o.q[B_HIPS] = rotY(.35f); o.q[B_HEAD] = rotY(-.4f); o.root.z = -13; break;
	case Anim::Sprint: { // galope: el cuerpo se tumba y los brazos hacen de patas delanteras
		auto sw = [&](int foot) { return std::sin(in.phase - kGallopFalls[foot] + kPi * .5f); }; // 1 = pata adelantada, toca suelo
		auto fold = [&](int foot) { return std::max(0.f, std::cos(in.phase - kGallopFalls[foot] + kPi * .5f)); }; // recogida mientras avanza
		float flex = std::sin(in.phase), P = 1.32f + .1f * flex; // el lomo se arquea y se estira
		o.q[B_HIPS] = rotY(P); o.q[B_CHEST] = rotY(-.14f * flex) * rotZ(-in.lean * .8f);
		o.q[B_HEAD] = rotY(-1.2f - .06f * flex);
		legs(P + .15f + sw(0) * .8f, P + .15f + sw(1) * .8f, .35f + fold(0) * 1.2f, .35f + fold(1) * 1.2f);
		o.q[B_ARML] = rotY(-(P + sw(2) * .8f)) * rotX(.6f); o.q[B_ARMR] = rotY(-(P + sw(3) * .8f)) * rotX(-.6f);
		o.q[B_FOREL] = rotY(fold(2) * 1.1f); o.q[B_FORER] = rotY(fold(3) * 1.1f);
		o.q[B_TAIL] = rotY(-1.f) * rotX(wag * .5f);
		o.q[B_EARL] = o.q[B_EARR] = rotY(-.7f + .15f * std::sin(in.phase * 2)); // orejas al viento
		o.root = {-14, 0, -6 + 5 * std::fabs(std::cos(in.phase))};
		mouth = std::max(mouth, .16f);
		break;
	}
	case Anim::Bite: {
		float k = smooth(0, .1f, t) * (1 - smooth(kBiteSnap + .06f, kBiteTime, t));
		arms(-.9f * k, -.9f * k, .1f, .5f); legs(.7f * k, -.6f * k, .5f * k, .4f * k);
		o.q[B_HIPS] = rotY(.6f * k); o.q[B_HEAD] = rotY(t < kBiteSnap ? -.85f * k : -.35f * k); o.root = {6 * k, 0, -5 * k};
		break;
	}
	}
	if (in.anim == Anim::Victory || in.anim == Anim::Hurt || in.anim == Anim::Hover) mouth = std::max(mouth, .3f);
	o.q[B_JAW] = rotY(mouth);
	return o;
}

void Dog::skinTo(const Pose& p, Mesh& out) const {
	Xf w[B_COUNT];
	const V3 mid(0, 0, 58); // los giros completos rotan alrededor del centro del cuerpo
	for (int b = 0; b < B_COUNT; b++) {
		if (kParent[b] < 0) { w[b].q = p.rootQ * p.q[b]; w[b].p = p.root + mid + p.rootQ.rot(kPivot[b] - mid); }
		else { const Xf& a = w[kParent[b]]; w[b].q = a.q * p.q[b]; w[b].p = a.p + a.q.rot((kPivot[b] - kPivot[kParent[b]]) * scaleOf(kParent[b])); }
	}
	V3 rx[B_COUNT], ry[B_COUNT], rz[B_COUNT], tr[B_COUNT];
	for (int b = 0; b < B_COUNT; b++) {
		float k = scaleOf(b);
		rx[b] = w[b].q.rot({k, 0, 0}); ry[b] = w[b].q.rot({0, k, 0}); rz[b] = w[b].q.rot({0, 0, k});
		tr[b] = w[b].p - w[b].q.rot(kPivot[b] * k);
	}
	for (size_t i = 0; i < bind_.v.size(); i++) {
		const Vtx& s = bind_.v[i]; V3 P, N;
		for (int k = 0; k < 4; k++) {
			float wt = skin_[i].w[k]; int b = skin_[i].b[k];
			if (wt < .004f) continue;
			P += (rx[b] * s.p.x + ry[b] * s.p.y + rz[b] * s.p.z + tr[b]) * wt;
			N += (rx[b] * s.n.x + ry[b] * s.n.y + rz[b] * s.n.z) * wt;
		}
		out.v[i].p = P; out.v[i].n = norm(N);
	}
}

void Dog::animate(const PoseIn& in, float dt) {
	Pose target = makePose(in);
	float a = dt > 0 ? 1 - std::exp(-dt * 18) : 1;
	auto nl = [&](Quat x, Quat y) {
		float d = x.x * y.x + x.y * y.y + x.z * y.z + x.w * y.w, s = d < 0 ? -1.f : 1.f;
		Quat r{lerpf(x.x, y.x * s, a), lerpf(x.y, y.y * s, a), lerpf(x.z, y.z * s, a), lerpf(x.w, y.w * s, a)};
		float l = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
		return Quat{r.x / l, r.y / l, r.z / l, r.w / l};
	};
	for (int b = 0; b < B_COUNT; b++) cur_.q[b] = nl(cur_.q[b], target.q[b]);
	cur_.root = lerp(cur_.root, target.root, a);
	cur_.rootQ = target.rootQ; // las volteretas ya son continuas: mezclarlas las frenaría
	skinTo(cur_, mesh);
}

Mesh Dog::bakeStill(const PoseIn& in, float scale, Col tint) const {
	Mesh posed = bind_, out;
	skinTo(makePose(in), posed);
	out.mat = Mat::Fur;
	out.add(posed, Xf{{}, {}, scale}, tint);
	return out;
}

} // namespace hera
