// La isla: terreno, colisiones, decorado y colocación de objetos.
#pragma once
#include "Mesh.h"
#include <string>

namespace hera {

struct Solid {
	enum Kind { Box, Cyl } kind = Box;
	V3 c, h;         // centro y semiejes (cilindro: h.x = radio, h.z = semialtura)
	float yaw = 0;
	bool on = true;
	V3 delta;        // desplazamiento del último paso (plataformas móviles)
	float top() const { return c.z + h.z; }
	float bottom() const { return c.z - h.z; }
};

struct Sign { V3 p; std::string text; float r; };
struct Mover { V3 a, b; float period; V3 half; int solid; }; // plataforma que va y viene

class World {
public:
	static constexpr int N = 320;
	static constexpr float kCell = 75, kHalf = N * kCell * .5f;

	void build();
	float height(float x, float y) const;
	V3 normal(float x, float y) const;
	V3 ground(float x, float y, float up = 0) const { return {x, y, height(x, y) + up}; }

	std::vector<Mesh> meshes; // geometría estática lista para dibujar
	std::vector<Solid> solids;
	std::vector<Sign> signs;
	std::vector<Mover> movers;
	std::vector<int> timed;   // índices de sólidos que solo existen tras pulsar el botón
	std::vector<V3> biscuits, crabs, urchins, pads, puppies, puppyHomes, altar;
	std::vector<V3> path;     // sendero en espiral del volcán
	V3 bones[8], spawn, village, turtle, button, arena, shipDeck;

	static constexpr float kArenaR = 800;

private:
	std::vector<float> hgt_;
	float at(int i, int j) const { return hgt_[size_t(j * (N + 1) + i)]; }
	float shape(float x, float y) const;
	int addBox(V3 c, V3 h, float yaw = 0);
	int addCyl(V3 base, float r, float height);
	void place();
	void meshTerrain();
	void meshWater();
	void scatter();
};

} // namespace hera
