// Hera, la foxterrier bípeda: modelo esculpido por código, piel con huesos y animación procedural.
#pragma once
#include "Mesh.h"

namespace hera {

enum Bone { B_HIPS, B_CHEST, B_HEAD, B_EARL, B_EARR, B_ARML, B_FOREL, B_ARMR, B_FORER, B_LEGL, B_SHINL, B_LEGR, B_SHINR, B_TAIL, B_JAW, B_COUNT };

enum class Anim { Idle, Run, Jump, Double, Triple, Backflip, LongJump, Fall, Hover, Spin, Pound, WallSlide, Swim, Hurt, Victory, Crouch, Sprint, Bite };

struct PoseIn { Anim anim = Anim::Idle; float t = 0; /* s en el estado */ float phase = 0; /* fase del paso */ float speed = 0; /* 0..1 */ float time = 0; float lean = 0; float jaw = 0; /* apertura extra de la boca */ };

// Fase del ciclo en la que cada pata toca el suelo (izq., der. / traseras y delanteras al galope).
constexpr float kRunFalls[2] = {kPi * .5f, kPi * 1.5f};
constexpr float kGallopFalls[4] = {kPi * .5f, kPi * .5f + .6f, kPi * 1.5f, kPi * 1.5f + .6f};
constexpr float kBiteTime = .34f, kBiteSnap = .15f; // duración y momento en que cierra la boca

struct Pose { Quat q[B_COUNT]; V3 root; Quat rootQ; };

class Dog {
public:
	void build();
	// Mezcla hacia la pose nueva y recalcula los vértices. dt = 0 la aplica sin mezclar.
	void animate(const PoseIn& in, float dt);
	Mesh mesh; // pose actual, origen en los pies
	Mesh bakeStill(const PoseIn& in, float scale, Col tint) const;
	static Pose makePose(const PoseIn& in);

private:
	struct Skin { int b[4]; float w[4]; };
	void skinTo(const Pose& p, Mesh& out) const;
	Mesh bind_;
	std::vector<Skin> skin_;
	Pose cur_;
};

} // namespace hera
