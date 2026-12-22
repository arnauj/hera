// Matemáticas mínimas del núcleo. Sin dependencias de Unreal.
// Unidades: centímetros. Ejes de Unreal: X adelante, Y derecha, Z arriba.
#pragma once
#include <cmath>
#include <cstdint>

namespace hera {

constexpr float kPi = 3.14159265f;

struct V3 {
	float x = 0, y = 0, z = 0;
	V3() = default;
	V3(float X, float Y, float Z) : x(X), y(Y), z(Z) {}
	V3 operator+(V3 o) const { return {x + o.x, y + o.y, z + o.z}; }
	V3 operator-(V3 o) const { return {x - o.x, y - o.y, z - o.z}; }
	V3 operator*(float s) const { return {x * s, y * s, z * s}; }
	V3 operator*(V3 o) const { return {x * o.x, y * o.y, z * o.z}; }
	V3 operator-() const { return {-x, -y, -z}; }
	V3& operator+=(V3 o) { x += o.x; y += o.y; z += o.z; return *this; }
	V3& operator-=(V3 o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
	V3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
};
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
inline float len2D(V3 a) { return std::sqrt(a.x * a.x + a.y * a.y); }
inline V3 norm(V3 a) { float l = len(a); return l > 1e-6f ? a * (1.f / l) : V3(0, 0, 0); }
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline V3 lerp(V3 a, V3 b, float t) { return a + (b - a) * t; }
inline float smooth(float a, float b, float v) { float t = clampf((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
inline float approach(float v, float target, float step) { return v < target ? std::fmin(v + step, target) : std::fmax(v - step, target); }
inline float wrapPi(float a) { while (a > kPi) a -= 2 * kPi; while (a < -kPi) a += 2 * kPi; return a; }

struct Quat {
	float x = 0, y = 0, z = 0, w = 1;
	static Quat axis(V3 a, float ang) { float s = std::sin(ang * .5f); return {a.x * s, a.y * s, a.z * s, std::cos(ang * .5f)}; }
	Quat operator*(Quat b) const {
		return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x,
				w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z};
	}
	V3 rot(V3 v) const { V3 q(x, y, z); V3 t = cross(q, v) * 2.f; return v + t * w + cross(q, t); }
	Quat inv() const { return {-x, -y, -z, w}; }
};
inline Quat rotX(float a) { return Quat::axis({1, 0, 0}, a); } // alabeo
inline Quat rotY(float a) { return Quat::axis({0, 1, 0}, a); } // positivo: inclina hacia delante
inline Quat rotZ(float a) { return Quat::axis({0, 0, 1}, a); } // giro

struct Xf {
	V3 p; Quat q; float s = 1;
	V3 apply(V3 v) const { return p + q.rot(v * s); }
};

// Ruido determinista: la isla es siempre la misma en cualquier máquina.
inline float hash3(int x, int y, int z) {
	uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(z) * 2147483647u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return float((h ^ (h >> 16)) & 0xffffff) / float(0xffffff);
}
inline float noise(V3 p) { // [-1, 1]
	int X = int(std::floor(p.x)), Y = int(std::floor(p.y)), Z = int(std::floor(p.z));
	float f = p.x - float(X), g = p.y - float(Y), h = p.z - float(Z);
	f = f * f * (3 - 2 * f); g = g * g * (3 - 2 * g); h = h * h * (3 - 2 * h);
	auto L = [&](int k) {
		return lerpf(lerpf(hash3(X, Y, Z + k), hash3(X + 1, Y, Z + k), f), lerpf(hash3(X, Y + 1, Z + k), hash3(X + 1, Y + 1, Z + k), f), g);
	};
	return lerpf(L(0), L(1), h) * 2 - 1;
}
inline float fbm(V3 p, int oct) { float a = .5f, s = 0; for (int i = 0; i < oct; i++) { s += a * noise(p); p = p * 2.03f + V3(17, 31, 7); a *= .5f; } return s; }

struct Rng {
	uint32_t s;
	explicit Rng(uint32_t seed) : s(seed ? seed : 1) {}
	float u() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return float(s & 0xffffff) / float(0x1000000); }
	float range(float a, float b) { return a + (b - a) * u(); }
};

} // namespace hera
