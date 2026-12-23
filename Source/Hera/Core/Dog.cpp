#include "Dog.h"
#include <algorithm>

namespace hera {

namespace {
const Col kWhite{.86f, .82f, .74f}, kBlack{.022f, .02f, .02f}, kTan{.46f, .19f, .055f}, kRed{.72f, .03f, .025f}, kCream{.8f, .68f, .52f};

// Superficie de revolución: anillos (ángulo desde el eje, color). Repetir un ángulo marca un borde nítido.
struct Ring { float ang; Col c; };
void dome(Mesh& m, V3 c, V3 rad, Quat q, const std::vector<Ring>& rings, int seg) {
	int k = int(m.v.size());
	for (const Ring& g : rings) for (int i = 0; i <= seg; i++) {
		float a = 2 * kPi * float(i) / float(seg); V3 d(std::sin(g.ang) * std::cos(a), std::sin(g.ang) * std::sin(a), std::cos(g.ang));
		m.v.push_back({c + q.rot(d * rad), q.rot(norm({d.x / rad.x, d.y / rad.y, d.z / rad.z})), g.c, 0, m.surface});
	}
	for (int j = 0; j + 1 < int(rings.size()); j++) if (rings[size_t(j + 1)].ang - rings[size_t(j)].ang > 1e-4f) for (int i = 0; i < seg; i++) {
		int a = k + j * (seg + 1) + i, b = a + seg + 1; m.t.insert(m.t.end(), {a, b, a + 1, a + 1, b, b + 1});
	}
}
// Reparte las normales entre caras vecinas: la tela no debe verse facetada.
void soften(Mesh& m) {
	std::vector<V3> n(m.v.size()); std::vector<Col> c(m.v.size());
	for (size_t i = 0; i < m.v.size(); i++) {
		float same = 0; Col sum{0, 0, 0};
		for (size_t j = 0; j < m.v.size(); j++) if (dot(m.v[i].n, m.v[j].n) > .35f && len(m.v[i].p - m.v[j].p) < .02f) {
			n[i] += m.v[j].n; if (std::fabs(m.v[i].c.g - m.v[j].c.g) < .2f) { Col q = m.v[j].c; sum = {sum.r + q.r, sum.g + q.g, sum.b + q.b}; same++; } // el ribete conserva su borde
		}
		c[i] = shade(sum, 1 / same);
	}
	for (size_t i = 0; i < m.v.size(); i++) { m.v[i].n = norm(n[i]); m.v[i].c = c[i]; }
}
std::vector<Ring> shell(float to, int n, Col a, Col b) { std::vector<Ring> v; for (int i = 0; i <= n; i++) { float k = float(i) / float(n); v.push_back({to * k, mix(a, b, k)}); } return v; }
}

// Armazón dorado con tres capas de plumas. En reposo están abiertas en el plano YZ, con las plumas hacia abajo.
void Dog::buildWings() {
	Mesh& m = wingBind_; m.mat = Mat::Fur; m.surface = layer::Hair;
	auto put = [&](const Skin& s) { while (wingSkin_.size() < m.v.size()) wingSkin_.push_back(s); };
	const Col ivory{.9f, .86f, .76f}, honey{.86f, .5f, .13f}, gold{.95f, .55f, .1f}, leather{.2f, .085f, .03f};
	for (int e = 0; e < 2; e++) {
		const float s = e ? 1.f : -1.f; const V3 joint[4] = {{-13, s * 5, 70}, {-14, s * 48, 84}, {-14, s * 88, 79}, {-14, s * 114, 64}};
		auto arm = [&](float k) { float x = clampf(k, 0, .9999f) * 3; int i = int(x); return lerp(joint[i], joint[i + 1], x - float(i)); };
		auto weight = [&](float k) { float a = smooth(.25f, .42f, k), b = smooth(.58f, .75f, k); return Skin{{B_WINGL + e, B_WRISTL + e, B_WTIPL + e, 0}, {1 - a, a * (1 - b), a * b, 0}}; };
		auto feather = [&](float k, float L, float W, float x, Col root, Col tip) {
			float fan = 1.35f * std::pow(k, 1.6f) - .08f; V3 d(0, s * std::sin(fan), -std::cos(fan)), w(0, s * std::cos(fan), std::sin(fan)), o = arm(k) + V3(x, 0, 0); const int R = 7;
			auto at = [&](int r, float u) { float t = float(r) / R, wide = W * std::sin(std::min(1.f, .18f + t * 1.1f) * kPi * .5f) * std::sqrt(std::max(0.f, 1 - std::pow(t, 5.f))); return o + d * (L * t) + w * (u * wide) + V3(-1.1f * (1 - std::fabs(u)) - 4 * t * t, 0, 0); };
			for (float side : {-1.f, 1.f}) for (int r = 0; r < R; r++) for (float u : {-1.f, 0.f}) {
				float t = float(r) / R; Col c = shade(mix(root, tip, smooth(.45f, 1, t)), (r % 2 ? .94f : 1.03f) * (side > 0 ? .86f : 1.f));
				V3 off(side * .15f, 0, 0), a = at(r, u) + off, b = at(r, u + 1) + off, g = at(r + 1, u + 1) + off, h = at(r + 1, u) + off;
				if ((dot(cross(b - a, h - a), V3(1, 0, 0)) > 0) == (side > 0)) m.quad(a, b, g, h, c); else m.quad(a, h, g, b, c);
			}
			put(weight(k));
		};
		for (int i = 0; i < 17; i++) { float k = (float(i) + .4f) / 17; feather(k, lerpf(36, 66, smooth(.15f, .85f, k)), 4.9f, 0, ivory, honey); }
		for (int i = 0; i < 15; i++) { float k = (float(i) + .3f) / 15; feather(k, lerpf(24, 38, k), 4.6f, -2, shade(ivory, 1.05f), {.93f, .7f, .35f}); }
		for (int i = 0; i < 15; i++) { float k = float(i) / 15; feather(k, lerpf(13, 19, k), 4.4f, -4, {.95f, .74f, .4f}, ivory); }
		m.surface = layer::Face;
		for (int i = 0; i < 18; i++) { float a = float(i) / 18, b = float(i + 1) / 18; m.cyl(arm(a) - V3(1.5f, 0, 0), arm(b) - V3(1.5f, 0, 0), lerpf(3.4f, 1.3f, a), lerpf(3.4f, 1.3f, b), 10, gold); put(weight((a + b) * .5f)); }
		for (int i = 0; i < 3; i++) { m.ball(joint[i] - V3(1.5f, 0, 0), V3(1, 1, 1) * (5.2f - float(i)), 14, shade(gold, .85f)); put(weight(float(i) / 3)); }
		for (int i = 0; i < 5; i++) { float k = .12f + .17f * float(i); m.ball(arm(k) + V3(-2, 0, -3.6f), {1.2f, 1.3f, 2.4f}, 10, {.95f, .78f, .42f}); put(weight(k)); } // cera
		m.surface = layer::Hair;
	}
	m.surface = layer::Scarf; // arnés de cuero con hebilla
	for (int i = 0; i < 32; i++) { auto P = [](int k, float r, float z) { float a = 2 * kPi * float(k % 32) / 32; return V3(1.5f + std::cos(a) * r, std::sin(a) * r, z - 2 * std::cos(a)); }; m.quad(P(i, 17.2f, 59), P(i + 1, 17.2f, 59), P(i + 1, 17.2f, 64), P(i, 17.2f, 64), leather); }
	m.surface = layer::Face; m.box({19, 0, 59.5f}, {1.2f, 4.2f, 3.6f}, Quat(), gold, 1); m.box({20, 0, 59.5f}, {.7f, 2.4f, 1.9f}, Quat(), leather, .4f);
	put(Skin{{B_CHEST, 0, 0, 0}, {1, 0, 0, 0}});
	wings = m;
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
		p.push_back(limb({12, s * 4.6f, 111.6f}, {13.6f, s * 9.6f, 110.4f}, 2.4f, 1.6f, kTan, B_HEAD, 2)); // ceja
		p.back().bone = s < 0 ? B_BROWL : B_BROWR;
		p.push_back(limb({14, s * 6, 111.8f}, {17.4f, s * 8, 110}, 1.5f, .7f, {.62f, .33f, .14f}, s < 0 ? B_BROWL : B_BROWR, 1.6f)); // mechón que cae sobre el ojo
		p.push_back(blob({17, s * 5.5f, 96.5f}, {6, 3.6f, 4.4f}, kTan, B_HEAD, 3)); // pómulo
		int ear = s < 0 ? B_EARL : B_EARR; // oreja en V, doblada hacia delante
		p.push_back(limb({-1, s * 9.5f, 108}, {-1, s * 13, 117}, 4.2f, 4.6f, kTan, ear, 4));
		p.push_back(limb({0, s * 13, 117}, {9, s * 16.5f, 108}, 4.4f, 1.7f, {.3f, .11f, .03f}, s < 0 ? B_TIPL : B_TIPR, 3));
		int arm = s < 0 ? B_ARML : B_ARMR, leg = s < 0 ? B_LEGL : B_LEGR;
		p.push_back(limb({0, s * 12, 72}, {0, s * 25, 60}, 6, 4.8f, kWhite, arm, 4));
		p.push_back(limb({0, s * 25, 60}, {2, s * 33, 47}, 4.8f, 4.6f, kWhite, arm + 1, 3));
		const int hand = s < 0 ? B_HANDL : B_HANDR, foot = s < 0 ? B_FOOTL : B_FOOTR;
		p.push_back(blob({3, s * 34, 44.5f}, {5.6f, 5.4f, 5.4f}, kWhite, hand, 3));
		for (int i = -1; i <= 1; i++) p.push_back(limb({5.5f, s * 34.5f + float(i) * 3.3f, 43}, {8.2f, s * 35 + float(i) * 3.8f, 39.6f}, 2.3f, 2.1f, kWhite, hand, 1.1f)); // dedos
		p.push_back(limb({4, s * 30.5f, 46}, {7, s * 28.2f, 43.5f}, 2, 1.7f, kWhite, hand, 1.2f)); // pulgar
		p.push_back(limb({0, s * 7, 40}, {0, s * 8, 21}, 8, 6, kWhite, leg, 5));
		p.push_back(limb({0, s * 8, 21}, {-1, s * 8, 7}, 6, 5.2f, kWhite, leg + 1, 3));
		p.push_back(blob({1.5f, s * 8.3f, 5.8f}, {8, 6.2f, 5.8f}, kWhite, foot, 3));
		for (int i = -1; i <= 1; i++) p.push_back(limb({6, s * 8.5f + float(i) * 3.8f, 4.6f}, {11.4f - std::fabs(float(i)) * 1.2f, s * 8.7f + float(i) * 4.5f, 3.3f}, 3.4f, 3.1f, kWhite, foot, 1.2f)); // dedos
	}
	p.push_back(limb({-11, 0, 47}, {-17, 0, 58}, 4.6f, 3.8f, kWhite, B_TAIL, 4));
	p.push_back(limb({-17, 0, 58}, {-16, 0, 71}, 3.8f, 2, kWhite, B_TAIL2, 3));

	auto paint = [](V3 q, V3, Col base) {
		float n = noise(q * .16f) + .35f * noise(q * V3(.7f, .7f, .25f)), f = noise(q * .9f); // bordes deshilachados, como el pelo
		Col c = base;
		bool head = q.z > 84 && std::fabs(q.y) < 24;
		if (!head) {
			if (q.x < 2 + n * 4 && q.z > 47 + n * 5 && q.z < 80 && std::fabs(q.y) < 15) c = kBlack;          // silla de montar negra
			if (q.x < -11 && q.z < 63 && q.z > 45) c = kBlack;                                               // base de la cola
			if (std::fabs(q.y) > 5 && q.z > 24 && q.z < 36 + n * 6 && q.x < 2 && q.y > 0) c = kTan;           // mancha del muslo
		} else {
			if (q.x > 3 && std::fabs(q.y) < 2.6f + n && q.z > 97) c = kWhite;                                 // lista blanca de la frente
			if (q.x > 24 && c.g > .1f) c = mix(c, {.2f, .085f, .035f}, .55f * smooth(27, 35, q.x + n * 2));                  // hocico tostado
			c = shade(c, 1 - .35f * smooth(6.5f, 4.6f, len(V3(q.x, std::fabs(q.y), q.z) - kEye - V3(1.5f, 0, 0)) - 1)); // contorno de los ojos
			if (q.x < -7 + n * 3 && q.z < 104) c = kBlack;                                                   // nuca
		}
		if (!head && c.r > .8f && q.z < 34 && noise(q * .55f + V3(9, 0, 0)) > .62f) c = mix(c, kTan, .55f);      // motas en las patas
		return shade(c, 1 + .16f * f + .1f * n);
	};
	bind_ = sculpt(p, 1.12f, paint, .4f);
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
	bind_.add(sculpt(jaw, 1.12f, paint, .4f), Xf{});
	while (skin_.size() < bind_.v.size()) skin_.push_back(Skin{{B_JAW, 0, 0, 0}, {1, 0, 0, 0}});

	// Pelo duro: mechones cortos por toda la superficie.
	size_t base = bind_.v.size();
	Rng r(77);
	for (int i = 0; i < 11500; i++) {
		size_t k = std::min(base - 1, size_t(r.u() * float(base)));
		const Vtx q = bind_.v[k]; const int bone = skin_[k].b[0];
		if (q.p.x > 9 && q.p.z > 97.5f && q.p.z < 108 && std::fabs(q.p.y) > 2.6f && bone != B_BROWL && bone != B_BROWR) continue; // ojos despejados
		const bool inJaw = bone == B_JAW, brow = bone == B_BROWL || bone == B_BROWR, paw = bone == B_FOOTL || bone == B_FOOTR || bone == B_HANDL || bone == B_HANDR;
		if (q.p.x > 14 && (inJaw ? q.p.z > 93.5f && q.n.z > .2f : q.p.z < 91.5f && q.n.z < -.2f)) continue; // interior de la boca
		if (paw && (q.p.x > 6 || q.n.z < -.5f)) continue; // dedos y plantas a la vista
		if (q.p.x > 33 && !inJaw) continue;               // alrededor de la trufa
		bool beard = q.p.x > 15 && q.p.z < 93 && q.p.z > 76, limbs = bone >= B_ARML && bone <= B_SHINR, saddle = q.c.r < .1f;
		float L = beard ? r.range(3.5f, 7.f) : brow ? r.range(1.6f, 3.f) : limbs ? r.range(2.6f, 4.6f) : saddle ? r.range(1.8f, 3.f) : r.range(2.f, 3.8f);
		V3 grow = q.p.z > 84 ? V3(beard ? .35f : brow ? .8f : -.4f, 0, brow ? -.15f : -.8f) : V3(-.2f, 0, -1);
		V3 swirl(noise(q.p * .13f), noise(q.p * .13f + V3(40, 0, 0)), 0); // los mechones vecinos se peinan a la vez
		V3 dir = norm(q.n * .55f + grow * .8f + swirl * .55f + V3(r.range(-.2f, .2f), r.range(-.2f, .2f), r.range(-.15f, .15f)));
		V3 side = norm(cross(dir, q.n)) * (L * .17f), tip = norm(dir + grow * .45f); // la punta cae: mechón curvo
		int o = int(bind_.v.size());
		Col c = shade(q.c, r.range(.82f, 1.15f));
		V3 root = q.p - q.n * .5f, mid = root + dir * (L * .55f);
		bind_.v.push_back({root - side, q.n, shade(c, .72f), 0}); bind_.v.push_back({root + side, q.n, shade(c, .72f), 0});
		bind_.v.push_back({mid - side * .75f, q.n, c, 0}); bind_.v.push_back({mid + side * .75f, q.n, c, 0}); bind_.v.push_back({mid + tip * (L * .5f), q.n, shade(c, 1.16f), 0});
		bool flip = dot(cross(side, dir), q.n) <= 0; // cara hacia fuera
		for (int e : {0, 1, 2, 1, 3, 2, 2, 3, 4}) bind_.t.push_back(o + e);
		if (flip) for (size_t e = bind_.t.size() - 9; e < bind_.t.size(); e += 3) std::swap(bind_.t[e + 1], bind_.t[e + 2]);
		for (int e = 0; e < 5; e++) skin_.push_back(skin_[k]);
	}

	auto rigid = [&](const Mesh& m, int bone) {
		bind_.add(m, Xf{});
		while (skin_.size() < bind_.v.size()) skin_.push_back(Skin{{bone, 0, 0, 0}, {1, 0, 0, 0}});
	};
	Mesh face; face.surface = layer::Face;
	const Col ink{.012f, .011f, .012f}, claw{.09f, .07f, .06f}, pad{.05f, .028f, .03f}, lid{.33f, .13f, .04f};
	face.ball({37.6f, 0, 97.2f}, {3.8f, 4.7f, 3.5f}, 24, {.02f, .017f, .018f}); // trufa, con aletas, orificios y surco
	for (float s : {-1.f, 1.f}) { face.ball({38.4f, s * 2.7f, 96.6f}, {2.5f, 2.2f, 2.4f}, 16, {.024f, .02f, .021f}); face.ball({40.4f, s * 2.1f, 96.6f}, {.75f, 1.05f, .85f}, 10, {.001f, .001f, .001f}); }
	face.cyl({37.5f, 0, 95}, {35.5f, 0, 89.5f}, .7f, .5f, 8, ink);
	for (float s : {-1.f, 1.f}) {
		const V3 e(kEye.x, s * kEye.y, kEye.z);
		dome(face, e, {4.68f, 4.68f, 4.68f}, rotZ(s * .3f - .16f) * rotY(kPi * .5f - .3f), {{0, {1, 1, 1}}, {.15f, {1, 1, 1}}}, 14); dome(face, e, {4.68f, 4.68f, 4.68f}, rotZ(s * .3f + .22f) * rotY(kPi * .5f + .26f), {{0, {.8f, .85f, .95f}}, {.07f, {.8f, .85f, .95f}}}, 10); // brillos, pegados al ojo
		dome(face, e, {4.95f, 4.95f, 4.95f}, rotY(kPi * .5f + 1.35f), shell(.78f, 5, lid, shade(lid, .35f)), 26); // párpado inferior
		const float R = 4.6f; const Col iris{.23f, .085f, .018f}, amber{.52f, .24f, .05f}, white{.88f, .87f, .84f};
		Mesh eye; eye.surface = layer::Face; // pupila, iris con vetas claras, anillo oscuro y esclerótica
		dome(eye, e, {R, R, R}, rotZ(s * .3f) * rotY(kPi * .5f), {{0, {.002f, .002f, .003f}}, {.4f, {.002f, .002f, .003f}}, {.4f, amber}, {.52f, mix(amber, iris, .6f)}, {.72f, iris}, {.76f, ink}, {.84f, ink}, {.84f, shade(white, .75f)}, {.95f, white}, {1.2f, white}, {1.45f, shade(white, .8f)}, {1.8f, shade(white, .5f)}}, 36);
		rigid(eye, s < 0 ? B_EYEL : B_EYER);
		Mesh top; top.surface = layer::Face; // párpado superior, con el borde de las pestañas marcado
		dome(top, e, {5.1f, 5.1f, 5.1f}, rotY(-1.02f), {{0, lid}, {.4f, lid}, {.8f, lid}, {1.2f, lid}, {1.45f, shade(lid, .7f)}, {1.45f, ink}, {1.6f, ink}}, 30);
		rigid(top, s < 0 ? B_LIDL : B_LIDR);
		Mesh inner; inner.surface = layer::Face; // interior rosado de la oreja
		inner.ball({2.6f, s * 11.6f, 113}, {1.5f, 2.6f, 4.6f}, 14, {.62f, .3f, .24f}); rigid(inner, s < 0 ? B_EARL : B_EARR);
		Mesh feet; feet.surface = layer::Face; // uñas y almohadillas: se ven al galopar
		for (int i = -1; i <= 1; i++) { V3 a(13.6f - std::fabs(float(i)) * 1.2f, s * 8.7f + float(i) * 4.6f, 3.2f); feet.cyl(a, a + V3(3, float(i) * .3f, -1.9f), 1.05f, .2f, 9, claw); feet.ball(a + V3(-3, 0, -2.5f), {2, 1.7f, .8f}, 10, pad); }
		feet.ball({1.5f, s * 8.3f, .7f}, {4.4f, 4, 1}, 14, pad); rigid(feet, s < 0 ? B_FOOTL : B_FOOTR);
		Mesh palm; palm.surface = layer::Face;
		for (int i = -1; i <= 1; i++) { V3 a(9.3f, s * 35 + float(i) * 3.9f, 38.6f); palm.cyl(a, a + V3(1.4f, float(i) * .2f, -2), .85f, .15f, 9, claw); }
		palm.ball({1.4f, s * 34.6f, 39.8f}, {3, 3, 1}, 12, pad); rigid(palm, s < 0 ? B_HANDL : B_HANDR);
	}
	// Con la boca cerrada, los dientes quedan dentro de la mandíbula y la lengua dentro del hocico.
	face.ball({24, 0, 89.3f}, {11, 5.5f, 3.2f}, 14, {.2f, .012f, .015f}); // paladar
	for (float q : {-1.f, 1.f}) { face.cyl({32, q * 4.2f, 90}, {32.5f, q * 4.2f, 81.8f}, 1.9f, .2f, 8, {.95f, .93f, .85f}); for (int i = 0; i < 3; i++) face.cyl({27 - float(i) * 3.5f, q * 5.2f, 90}, {27 - float(i) * 3.5f, q * 5.2f, 84.6f}, 1.5f, .2f, 7, {.95f, .93f, .85f}); }
	rigid(face, B_HEAD);
	Mesh mouth; mouth.surface = layer::Face; mouth.ball({25, 0, 94.2f}, {10, 4.2f, 1.9f}, 14, {.75f, .16f, .2f}); // lengua
	rigid(mouth, B_JAW);
	Mesh scarf; scarf.surface = layer::Scarf; // pañuelo rojo de exploradora
	const Col hem{.88f, .78f, .6f}; const int N = 44;
	const float prof[6][2] = {{10.4f, 71.6f}, {13, 72.6f}, {13.7f, 74.6f}, {13.1f, 76.8f}, {11.6f, 79}, {9.6f, 80.2f}}; // radio y altura
	for (int j = 0; j < 5; j++) for (int i = 0; i < N; i++) {
		auto P = [&](int e, int k) { float a = 2 * kPi * float(k % N) / float(N), z = prof[e][1], f = .55f * std::sin(a * 9 + z * .9f) + .3f * std::sin(a * 17 - z * 1.4f); // arrugas
			float R = prof[e][0] + (e > 0 && e < 5 ? f : 0.f); return V3(1.5f + std::cos(a) * R, std::sin(a) * R, z - 1.5f * std::cos(a)); };
		float a = 2 * kPi * float(i) / float(N); Col c = shade(kRed, .88f + .16f * std::sin(a * 9 + float(j) * 1.9f));
		scarf.quad(P(j, i), P(j, i + 1), P(j + 1, i + 1), P(j + 1, i), j == 0 ? hem : c);
	}
	soften(scarf); rigid(scarf, B_CHEST);
	// Tela con grosor y ribete: s va de lado a lado (-1..1) y t, de arriba abajo.
	auto cloth = [&](Mesh& m, const std::function<V3(float, float)>& at, int nu, int nv, float border) {
		for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
			float u0 = lerpf(-1, 1, float(i) / float(nu)), u1 = lerpf(-1, 1, float(i + 1) / float(nu)), t0 = float(j) / float(nv), t1 = float(j + 1) / float(nv);
			V3 a = at(u0, t0), b = at(u1, t0), c = at(u1, t1), d = at(u0, t1), n = norm(cross(b - a, d - a)) * .35f;
			Col k = std::max(std::fabs(u0), std::fabs(u1)) > 1 - border || t1 > 1.001f - border * .4f ? hem : shade(kRed, .92f + .1f * std::sin(u0 * 5 + t0 * 7));
			m.quad(a + n, b + n, c + n, d + n, k); m.quad(d - n, c - n, b - n, a - n, shade(k, .8f));
		}
	};
	Mesh bib; bib.surface = layer::Scarf; // pico delantero, con pliegues
	cloth(bib, [](float u, float t) { float w = 9.8f * (1 - t) + .5f; return V3(15.4f + 3.6f * std::sin(t * 2.2f) - u * u * 2.6f * (1 - t) + .45f * std::sin(u * 7) * (1 - t), u * w, 75.5f - 18 * t); }, 12, 10, .17f);
	soften(bib); bib.surface = layer::Face; // chapa dorada con forma de hueso
	const Col gold{.95f, .55f, .1f}; bib.cyl({18.6f, 0, 71.5f}, {19.6f, 0, 69.5f}, .5f, .5f, 8, gold); bib.cyl({20, -2.4f, 67.6f}, {20, 2.4f, 67.6f}, 1.15f, 1.15f, 12, gold);
	for (float u : {-1.f, 1.f}) for (float w : {-1.f, 1.f}) bib.ball({20, u * 2.9f, 67.6f + w * 1.05f}, {1.05f, 1.35f, 1.35f}, 12, gold);
	rigid(bib, B_BIB);
	Mesh knot; knot.surface = layer::Scarf; // nudo y dos puntas que ondean detrás
	knot.ball({-12.6f, 0, 76}, {3, 3.8f, 3.1f}, 16, shade(kRed, .92f));
	for (float e : {-1.f, 1.f}) cloth(knot, [e](float u, float t) { return V3(-14 - 8 * t + .7f * std::sin(t * 6 + e), e * (1.6f + 4.6f * t) + u * (1.3f + 2.6f * t) * (1 - .5f * smooth(.75f, 1, t)), 75.5f - 14 * t + u * .6f); }, 5, 9, .3f);
	soften(knot); rigid(knot, B_KNOT);

	buildWings();
	mesh = bind_;
	cur_ = base_ = makePose(PoseIn{});
	skinTo(cur_, mesh);
}

} // namespace hera
