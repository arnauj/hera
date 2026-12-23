// Reglas del juego completas. Unreal solo aporta entrada, dibujo y altavoces.
#pragma once
#include "Dog.h"
#include "Synth.h"
#include "World.h"
#include <string>

namespace hera {

struct Input {
	float mx = 0, my = 0;             // movimiento relativo a la cámara (my: adelante)
	float camYaw = 0, camPitch = 0;   // radianes a girar en este fotograma
	bool jump = false, crouch = false, spin = false, sprint = false, bite = false, start = false, center = false; // botones mantenidos
};

struct Instance { int mesh = 0; V3 p; Quat q; V3 s{1, 1, 1}; bool visible = true; };

struct Mark { enum Kind { Bone, Puppy, Hoop, Village } kind = Bone; float ang = 0, dist = 0; }; // ang: respecto a la cámara (rad, derecha positiva)

struct Hud {
	int hp = 4, biscuits = 0, bones = 0, puppies = 0, bossHp = 0;
	float timer = 0;                  // contrarreloj; 0 = oculto
	std::string message, banner;      // cartel de abajo y rótulo grande
	bool title = true, paused = false;
	bool flying = false; float speed = 0, altitude = 0, wax = 1; // vuelo: m/s, m y cera sin derretir
	std::vector<Mark> marks;          // brújula
};

enum class Mode { Title, Play, Ending };
enum LibMesh { LM_Biscuit, LM_Bone, LM_Crab, LM_Boss, LM_Urchin, LM_Heart, LM_Puppy0, LM_Turtle = LM_Puppy0 + 5, LM_Plat, LM_Timed, LM_Button, LM_Pad, LM_Ring, LM_Shadow, LM_Wings, LM_Hoop, LM_Thermal, LM_COUNT };

struct Player {
	V3 p, v; float yaw = 0;
	int hp = 4;
	bool grounded = false, swimming = false, hovering = false, pounding = false, longJump = false, sprinting = false;
	int ground = -1;                  // sólido bajo los pies; -1 = terreno
	V3 wallN; float wallT = 0;        // último contacto con pared
	float coyote = 0, buffer = 0, hover = 0, spinT = 0, spinCd = 0, invuln = 0, chainT = 0, poundStun = 0, poundBoost = 0, biteT = 0, biteCd = 0, noCtrl = 0, celebrate = 0;
	int chain = 0;
	Anim anim = Anim::Idle; float animT = 0, phase = 0, lean = 0;
	float dip = 0, dipV = 0, look = 0; // muelle del aterrizaje y dirección de la mirada
	bool jumpHeld = false;            // el salto actual se puede acortar al soltar
	bool flying = false, diving = false, flapQueued = false, melted = false;
	float flapT = 9, flapCd = 0, dive = 0, bank = 0, swoop = 0, diveT = 0, heat = 0, wingOpen = 0;
	V3 safe;
};

class Game {
public:
	static constexpr float kR = 32, kH = 112;
	static constexpr int kBones = 8, kPuppies = 5, kGoalBiscuits = 50, kMaxParts = 260, kTrail = 40, kPrints = 18, kStars = 56, kWingBones = 3, kBossBones = 4;

	void init(const std::string& save = "");
	void step(float dt, const Input& in); // dt cualquiera: se subdivide internamente
	std::string save() const;

	World world; Dog dog; Synth synth; Player pl; Hud hud;
	Mode mode = Mode::Title;
	std::vector<Mesh> library;        // una malla por LibMesh
	std::vector<Instance> instances;
	Mesh partSolid, partGlow, trail;  // partículas y estela del esprint (topología constante)
	float fov = 74;                   // grados; se abre al esprintar
	int steps = 0; Surf stepSurf = Surf::Sand; // última pisada, para las pruebas
	Surf footing() const;             // qué hay bajo las patas
	V3 camPos, camLook; float camYaw = 0, camPitch = .28f;
	bool boneGot[kBones] = {}, boneOut[kBones] = {}, puppyGot[kPuppies] = {};
	bool wings = false;               // tiene las alas de Ícaro
	bool wingsOut() const { return !wings && bonesCount() >= kWingBones; } // esperan en la plaza
	int hoopNext = 0; float lapT = -1, bestLap = 0; // circuito de aros; lapT < 0 = sin empezar
	bool headless = false;            // pruebas: no deforma la malla de Hera
	bool wantsSave = false;           // la capa de Unreal guarda y lo pone a false

	enum class BossS { Sleep, Intro, Chase, Tell, Charge, Dizzy, Slam, Dead };
	struct Boss { BossS s = BossS::Sleep; V3 p, dir; float yaw = 0, t = 0, ring = -1; int hp = 3; } boss;
	struct Crab { V3 home, p; float yaw = 0, t = 0, dead = 0; };
	std::vector<Crab> crabs;
	float timedLeft = 0;
	int bonesCount() const; int puppyCount() const; int biscuitCount() const;

private:
	struct Part { V3 p, v; float life = 0, max = 1, size = 5, grav = 0; Col c; };
	struct Heart { V3 p; float vz; float life; };
	void tick(float dt, const Input& in, bool jumpEdge, bool spinEdge, bool crouchEdge, bool biteEdge);
	void movePlayer(float dt, const Input& in, bool jumpEdge, bool spinEdge, bool crouchEdge, bool biteEdge);
	bool biting(V3 enemy, float reach) const;
	void bite();
	void flap(V3 wish);
	void fly(float dt, const Input& in, V3 wish, float mag);
	void sky(float dt);
	void compass();
	void footstep(int foot, float vol);
	void updateTrail(float dt);
	void buildTrail();
	void star(V3 p, V3 v, float size, float life, Col c);
	void collide(bool wasGrounded);
	void land(float impact);
	void hurt(V3 from);
	void things(float dt);
	void bossTick(float dt);
	void bossHit();
	void giveBone(int i);
	void camera(float dt, const Input& in);
	void animatePlayer(float dt, const Input& in);
	void burst(V3 p, int n, Col c, float speed, float size, bool glow, float grav = 900);
	void updateParts(float dt);
	void buildLibrary();
	void sync();
	void say(const std::string& s, float t) { msg_ = s; msgT_ = t; }
	void banner(const std::string& s, float t) { ban_ = s; banT_ = t; }
	void setAnim(Anim a) { if (pl.anim != a) { pl.anim = a; pl.animT = 0; } }

	std::vector<bool> got_;           // galletas
	std::vector<float> urchinDead_;
	std::vector<Heart> hearts_;
	std::vector<Part> parts_[2];
	struct Trace { V3 p, side; float age, s; }; // s: distancia recorrida
	std::vector<Trace> marks_, tips_[2];         // del más reciente al más antiguo
	struct Print { V3 p, x, y; float life = 0; }; Print prints_[kPrints]; // huellas de luz
	struct Star { V3 p, v; float life = 0, max = 1, size = 0, rot = 0; Col c; }; Star stars_[kStars];
	V3 flashP_, flashX_; float flash_ = 9, run_ = 0, starDebt_ = 0; size_t printN_ = 0, starN_ = 0; float hoopCd_ = 0, draftDebt_ = 0;
	size_t partN_[2] = {0, 0};
	std::string msg_, ban_; float msgT_ = 0, banT_ = 0;
	float time_ = 0, endT_ = 0, camIdle_ = 0, tickT_ = 0, camZ_ = 0;
	bool prevJump_ = false, prevSpin_ = false, prevCrouch_ = false, prevStart_ = false, prevBite_ = false, stomped_ = false;
	Rng rng_{2024};
};

} // namespace hera
