#include "Mesh.h"
#include <algorithm>

namespace hera {

void Mesh::tri(V3 a, V3 b, V3 c, Col col, float wa, float wb, float wc) {
	V3 n = norm(cross(b - a, c - a));
	int k = int(v.size());
	v.push_back({a, n, col, wa, surface}); v.push_back({b, n, col, wb, surface}); v.push_back({c, n, col, wc, surface});
	t.insert(t.end(), {k, k + 1, k + 2});
}
void Mesh::quad(V3 a, V3 b, V3 c, V3 d, Col col) { tri(a, b, c, col); tri(a, c, d, col); }

void Mesh::add(const Mesh& m, const Xf& x, Col k) {
	int o = int(v.size());
	v.reserve(v.size() + m.v.size()); t.reserve(t.size() + m.t.size());
	for (const Vtx& q : m.v) v.push_back({x.apply(q.p), x.q.rot(q.n), {q.c.r * k.r, q.c.g * k.g, q.c.b * k.b}, q.a, q.surface});
	for (int i : m.t) t.push_back(i + o);
}

void Mesh::box(V3 c, V3 h, Quat q, Col col, float bev) {
	bev = std::min(bev, std::min(h.x, std::min(h.y, h.z)) * .5f);
	float H[3] = {h.x, h.y, h.z};
	auto P = [&](int ax, float sa, float sb, float sc) { // cara del eje ax, esquina (sb, sc) biselada
		float k[3]; int b = (ax + 1) % 3, d = (ax + 2) % 3;
		k[ax] = sa * H[ax]; k[b] = sb * (H[b] - bev); k[d] = sc * (H[d] - bev);
		return c + q.rot({k[0], k[1], k[2]});
	};
	auto face = [&](V3 a, V3 b, V3 d, V3 e) { // orienta hacia fuera del centro
		V3 n = cross(b - a, d - a);
		if (dot(n, (a + b + d + e) * .25f - c) < 0) quad(a, e, d, b, col); else quad(a, b, d, e, col);
	};
	for (int ax = 0; ax < 3; ax++) for (float s : {-1.f, 1.f}) face(P(ax, s, -1, -1), P(ax, s, 1, -1), P(ax, s, 1, 1), P(ax, s, -1, 1));
	for (int ax = 0; ax < 3; ax++) { // aristas entre los ejes ax y b
		int b = (ax + 1) % 3;
		for (float s : {-1.f, 1.f}) for (float r : {-1.f, 1.f}) face(P(ax, s, r, -1), P(ax, s, r, 1), P(b, r, 1, s), P(b, r, -1, s));
	}
	for (float sx : {-1.f, 1.f}) for (float sy : {-1.f, 1.f}) for (float sz : {-1.f, 1.f}) {
		V3 a = P(0, sx, sy, sz), b = P(1, sy, sz, sx), d = P(2, sz, sx, sy);
		if (dot(cross(b - a, d - a), a - c) < 0) tri(a, d, b, col); else tri(a, b, d, col);
	}
}

void Mesh::cyl(V3 A, V3 B, float r0, float r1, int seg, Col col, bool caps) {
	V3 d = norm(B - A), u = norm(cross(std::fabs(d.z) < .9f ? V3(0, 0, 1) : V3(1, 0, 0), d)), w = cross(d, u);
	int k = int(v.size());
	float sl = (r0 - r1) / std::max(1.f, len(B - A));
	for (int i = 0; i <= seg; i++) {
		float a = 2 * kPi * float(i) / float(seg);
		V3 o = u * std::cos(a) + w * std::sin(a), n = norm(o + d * sl);
		v.push_back({A + o * r0, n, col, 0, surface}); v.push_back({B + o * r1, n, col, 0, surface});
	}
	for (int i = 0; i < seg; i++) { int q = k + i * 2; t.insert(t.end(), {q, q + 2, q + 1, q + 1, q + 2, q + 3}); }
	if (!caps) return;
	for (int i = 0; i < seg; i++) {
		V3 a0 = v[size_t(k + i * 2)].p, b0 = v[size_t(k + i * 2 + 1)].p, a1 = v[size_t(k + i * 2 + 2)].p, b1 = v[size_t(k + i * 2 + 3)].p;
		if (r1 > .1f) tri(B, b0, b1, col);
		if (r0 > .1f) tri(A, a1, a0, col);
	}
}

void Mesh::ball(V3 c, V3 r, int seg, Col col, float rough, float seed) {
	int k = int(v.size()), rows = std::max(3, seg / 2);
	for (int j = 0; j <= rows; j++) for (int i = 0; i <= seg; i++) {
		float th = kPi * float(j) / float(rows), ph = 2 * kPi * float(i % seg) / float(seg);
		V3 d(std::sin(th) * std::cos(ph), std::sin(th) * std::sin(ph), std::cos(th));
		if (j == 0 || j == rows) d = {0, 0, j == 0 ? 1.f : -1.f};
		float m = 1 + rough * fbm(d * 2.2f + V3(seed, seed * 2, seed * 3), 3) * 2;
		v.push_back({c + d * r * m, norm({d.x / r.x, d.y / r.y, d.z / r.z}), shade(col, 1 + rough * noise(d * 5 + V3(seed, 0, 0))), 0, surface});
	}
	size_t t0 = t.size();
	for (int j = 0; j < rows; j++) for (int i = 0; i < seg; i++) {
		int a = k + j * (seg + 1) + i, b = a + seg + 1;
		if (j) t.insert(t.end(), {a, b, a + 1});
		if (j < rows - 1) t.insert(t.end(), {a + 1, b, b + 1});
	}
	if (rough <= 0) return;
	std::vector<V3> acc(v.size() - size_t(k)); // normales reales de la roca deformada
	for (size_t q = t0; q < t.size(); q += 3) {
		V3 n = cross(v[size_t(t[q + 1])].p - v[size_t(t[q])].p, v[size_t(t[q + 2])].p - v[size_t(t[q])].p);
		for (size_t e = 0; e < 3; e++) acc[size_t(t[q + e] - k)] += n;
	}
	for (int j = 0; j <= rows; j++) { // costura
		size_t a = size_t(j * (seg + 1)), b = a + size_t(seg);
		V3 s = acc[a] + acc[b]; acc[a] = acc[b] = s;
	}
	for (size_t i = 0; i < acc.size(); i++) if (len(acc[i]) > 1e-3f) v[size_t(k) + i].n = norm(acc[i]);
}

float primDist(const Prim& q, V3 p) {
	if (q.scale.x > 0) { // elipsoide (aproximación de Iñigo Quílez)
		V3 d = p - q.a, r = q.scale;
		V3 e(d.x / r.x, d.y / r.y, d.z / r.z), g(e.x / r.x, e.y / r.y, e.z / r.z);
		float k0 = len(e), k1 = len(g);
		return k1 < 1e-6f ? -std::min(r.x, std::min(r.y, r.z)) : k0 * (k0 - 1) / k1;
	}
	V3 ab = q.b - q.a;
	float t = clampf(dot(p - q.a, ab) / std::max(1e-6f, dot(ab, ab)), 0, 1);
	return len(p - q.a - ab * t) - lerpf(q.ra, q.rb, t);
}

float field(const std::vector<Prim>& ps, V3 p) {
	float d = 1e9f;
	for (const Prim& q : ps) {
		float e = primDist(q, p), k = q.blend;
		float h = std::max(k - std::fabs(d - e), 0.f) / k;
		d = std::min(d, e) - h * h * k * .25f;
	}
	return d;
}

Mesh sculpt(const std::vector<Prim>& ps, float cell, PaintFn paint, float fuzz) {
	Mesh out;
	V3 lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);
	for (const Prim& q : ps) {
		V3 r = q.scale.x > 0 ? q.scale : V3(1, 1, 1) * std::max(q.ra, q.rb);
		for (V3 c : {q.a, q.b}) {
			lo = {std::min(lo.x, c.x - r.x), std::min(lo.y, c.y - r.y), std::min(lo.z, c.z - r.z)};
			hi = {std::max(hi.x, c.x + r.x), std::max(hi.y, c.y + r.y), std::max(hi.z, c.z + r.z)};
		}
	}
	V3 pad(cell * 3, cell * 3, cell * 3);
	lo -= pad; hi += pad;
	int N[3] = {int((hi.x - lo.x) / cell) + 1, int((hi.y - lo.y) / cell) + 1, int((hi.z - lo.z) / cell) + 1};
	auto f = [&](V3 p) { return field(ps, p) + (fuzz > 0 ? fuzz * noise(p * .55f) : 0.f); };
	auto id = [&](int x, int y, int z) { return size_t(x) + size_t(N[0]) * (size_t(y) + size_t(N[1]) * size_t(z)); };
	auto pos = [&](int x, int y, int z) { return lo + V3(float(x), float(y), float(z)) * cell; };
	std::vector<float> d(size_t(N[0]) * size_t(N[1]) * size_t(N[2]), 1e9f);
	// Muestreo jerárquico: los bloques lejos de la superficie se rellenan sin evaluar cada celda.
	const int B = 6;
	for (int z = 0; z < N[2]; z += B) for (int y = 0; y < N[1]; y += B) for (int x = 0; x < N[0]; x += B) {
		float m = f(pos(x, y, z) + V3(1, 1, 1) * (cell * B * .5f));
		bool far = std::fabs(m) > cell * B * 1.9f;
		for (int k = z; k < std::min(z + B, N[2]); k++) for (int j = y; j < std::min(y + B, N[1]); j++) for (int i = x; i < std::min(x + B, N[0]); i++)
			d[id(i, j, k)] = far ? m : f(pos(i, j, k));
	}
	std::vector<int> cellV(d.size(), -1);
	for (int z = 0; z + 1 < N[2]; z++) for (int y = 0; y + 1 < N[1]; y++) for (int x = 0; x + 1 < N[0]; x++) {
		float c[8]; int in = 0;
		for (int k = 0; k < 8; k++) { c[k] = d[id(x + (k & 1), y + ((k >> 1) & 1), z + (k >> 2))]; in += c[k] < 0; }
		if (in == 0 || in == 8) continue;
		V3 s; int n = 0;
		for (int a = 0; a < 8; a++) for (int bit : {1, 2, 4}) {
			int b = a | bit;
			if (b == a || (c[a] < 0) == (c[b] < 0)) continue;
			float t = c[a] / (c[a] - c[b]);
			V3 A(float(a & 1), float((a >> 1) & 1), float(a >> 2)), D(float(b & 1), float((b >> 1) & 1), float(b >> 2));
			s += lerp(A, D, t); n++;
		}
		V3 p = pos(x, y, z) + s * (cell / float(n));
		const float e = cell * .5f;
		V3 g = norm({f(p + V3(e, 0, 0)) - f(p - V3(e, 0, 0)), f(p + V3(0, e, 0)) - f(p - V3(0, e, 0)), f(p + V3(0, 0, e)) - f(p - V3(0, 0, e))});
		const Prim* best = &ps[0]; float bd = 1e9f;
		for (const Prim& q : ps) { float e2 = primDist(q, p); if (e2 < bd) { bd = e2; best = &q; } }
		cellV[id(x, y, z)] = int(out.v.size());
		out.v.push_back({p, g, paint ? paint(p, g, best->c) : best->c, 0});
	}
	for (int z = 1; z + 1 < N[2]; z++) for (int y = 1; y + 1 < N[1]; y++) for (int x = 1; x + 1 < N[0]; x++) {
		bool in = d[id(x, y, z)] < 0;
		auto emit = [&](int a, int b, int c, int e, bool flip) {
			if (a < 0 || b < 0 || c < 0 || e < 0) return;
			if (flip) std::swap(b, e);
			out.t.insert(out.t.end(), {a, b, c, a, c, e});
		};
		if (in != (d[id(x + 1, y, z)] < 0)) emit(cellV[id(x, y - 1, z - 1)], cellV[id(x, y, z - 1)], cellV[id(x, y, z)], cellV[id(x, y - 1, z)], !in);
		if (in != (d[id(x, y + 1, z)] < 0)) emit(cellV[id(x - 1, y, z - 1)], cellV[id(x - 1, y, z)], cellV[id(x, y, z)], cellV[id(x, y, z - 1)], !in);
		if (in != (d[id(x, y, z + 1)] < 0)) emit(cellV[id(x - 1, y - 1, z)], cellV[id(x, y - 1, z)], cellV[id(x, y, z)], cellV[id(x - 1, y, z)], !in);
	}
	return out;
}

} // namespace hera
