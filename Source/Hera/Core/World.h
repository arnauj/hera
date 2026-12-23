// La isla: terreno, colisiones, decorado y colocación de objetos.
#pragma once
#include "Mesh.h"
#include "Surf.h"
#include <string>

namespace hera {

struct Solid {
	enum Kind { Box, Cyl } kind = Box;
	V3 c, h;         // centro y semiejes (cilindro: h.x = radio, h.z = semialtura)
	float yaw = 0;
	bool on = true;
	Surf surf = Surf::Stone;
	V3 delta;        // desplazamiento del último paso (plataformas móviles)
	float top() const { return c.z + h.z; }
	float bottom() const { return c.z - h.z; }
};

struct Sign { V3 p; std::string text; float r; };
struct Hoop { V3 p; float yaw; };           // aro del circuito aéreo
struct Thermal { V3 p; float top; };        // columna de aire caliente
struct Mover { V3 a, b; float period; V3 half; int solid; }; // plataforma que va y viene

class World {
public:
	static constexpr int N = 320;
	static constexpr float kCell = 75, kHalf = N * kCell * .5f;

	void build();
	float height(float x, float y) const;
	V3 normal(float x, float y) const;
	Surf surface(float x, float y) const; // terreno, sin contar los sólidos
	V3 ground(float x, float y, float up = 0) const { return {x, y, height(x, y) + up}; }

	std::vector<Mesh> meshes; // geometría estática lista para dibujar
	std::vector<Solid> solids;
	std::vector<Sign> signs;
	std::vector<Mover> movers;
	std::vector<int> timed;   // índices de sólidos que solo existen tras pulsar el botón
	std::vector<V3> biscuits, crabs, urchins, pads, puppies, puppyHomes, altar;
	std::vector<V3> path;     // sendero en espiral del volcán
	std::vector<Hoop> hoops; std::vector<Thermal> thermals; // solo con las alas de Ícaro
	V3 bones[8], wings, spawn, village, turtle, button, arena, shipDeck;

	static constexpr float kArenaR = 800, kThermalR = 270;

private:
	std::vector<float> hgt_;
	float at(int i, int j) const { return hgt_[size_t(j * (N + 1) + i)]; }
	// Pesos (0..1) con los que se mezclan color, textura y sonido del suelo.
	struct Cover { float var, fine, lava, dry, flat, trail, plaza; };
	Cover cover(V3 p, V3 n) const;
	float shape(float x, float y) const;
	int addBox(V3 c, V3 h, float yaw = 0, Surf surf = Surf::Stone);
	int addCyl(V3 base, float r, float height, Surf surf = Surf::Stone);
	void place();
	void placeSky();
	void meshTerrain();
	void meshWater();
	void scatter();
};

} // namespace hera
