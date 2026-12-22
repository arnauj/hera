// Música y efectos sintetizados: el proyecto no necesita ningún archivo de audio.
#pragma once
#include "Vec.h"
#include <vector>

namespace hera {

enum class Sfx { Jump, Double, Triple, Land, Coin, Bone, Hurt, Spin, Pound, Splash, Button, Tick, Kill, Puppy, Pad, Kick, Boss, Heart, Win, COUNT };

class Synth {
public:
	static constexpr int kRate = 44100;
	void play(Sfx s, float vol = 1);
	void render(int16_t* out, int frames); // estéreo intercalado
	bool hover = false, danger = false;
	bool music = true;

private:
	struct Voice { float f0, f1, dur, vol, t, ph; int wave; float pan, delay; };
	void note(float f0, float f1, float dur, float vol, int wave, float delay = 0, float pan = 0);
	void step();
	std::vector<Voice> v_;
	float beat_ = 0, hov_ = 0, hovPh_ = 0, lp_ = 0;
	int stepN_ = 0;
	Rng rng_{99};
};

} // namespace hera
