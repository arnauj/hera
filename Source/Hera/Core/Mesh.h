// Mallas por código: primitivas y superficies orgánicas a partir de campos de distancia.
#pragma once
#include "Vec.h"
#include <functional>
#include <vector>

namespace hera {

struct Col { float r = 1, g = 1, b = 1; };
inline Col mix(Col a, Col b, float t) { return {lerpf(a.r, b.r, t), lerpf(a.g, b.g, t), lerpf(a.b, b.b, t)}; }
inline Col shade(Col a, float k) { return {a.r * k, a.g * k, a.b * k}; }

// Cada valor corresponde a un material de /Game/Materials (ver HeraPawn.cpp).
enum class Mat : int { Ground, Foliage, Prop, Fur, Gold, Glow, Water, Detail, Trail, COUNT };

// Canal de textura dentro de cada material (ver generar_materiales.py).
namespace layer {
constexpr float Sand = 0, Grass = 1; // Ground: mezcla continua. El alfa añade roca.
constexpr float Wood = 0, Stone = 1, Bark = 2;
constexpr float Leaf = 0, Sail = 1;
constexpr float Hair = 0, Scarf = 1, Face = 2;
constexpr float Shell = 0, Biscuit = 1, Metal = 2, Glass = 3;
constexpr float Energy = 0, Lava = 1, Spark = 2;
}

struct Vtx {
	V3 p, n;
	Col c;
	float a = 0; // viento (Foliage), profundidad (Water), roca (Ground) u opacidad (Trail)
	float surface = 0;
};

struct Mesh {
	std::vector<Vtx> v;
	std::vector<int> t; // cross(b-a, c-a) apunta hacia fuera
	Mat mat = Mat::Prop;
	bool shadow = true;
	float surface = 0; // para las próximas primitivas

	void tri(V3 a, V3 b, V3 c, Col col, float wa = 0, float wb = 0, float wc = 0);
	void quad(V3 a, V3 b, V3 c, V3 d, Col col);
	void add(const Mesh& m, const Xf& x, Col tint = {1, 1, 1});
	void box(V3 c, V3 half, Quat q, Col col, float bevel = 6);
	void cyl(V3 base, V3 top, float r0, float r1, int seg, Col col, bool caps = true);
	void ball(V3 c, V3 r, int seg, Col col, float rough = 0, float seed = 0);
};

// --- Campos de distancia ---
struct Prim { V3 a, b; float ra, rb; Col c; int bone = 0; float blend = 4; V3 scale{1, 1, 1}; };
inline Prim blob(V3 c, V3 r, Col col, int bone = 0, float blend = 4) { return {c, c, 1, 1, col, bone, blend, r}; }
inline Prim limb(V3 a, V3 b, float ra, float rb, Col col, int bone = 0, float blend = 4) { return {a, b, ra, rb, col, bone, blend, {0, 0, 0}}; }
float primDist(const Prim& q, V3 p);
float field(const std::vector<Prim>& ps, V3 p);

using PaintFn = std::function<Col(V3 p, V3 n, Col base)>;
// "Surface nets": convierte las primitivas fusionadas en una malla suave.
Mesh sculpt(const std::vector<Prim>& ps, float cell, PaintFn paint = nullptr, float fuzz = 0);

} // namespace hera
