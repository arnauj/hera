// Música y efectos sintetizados: el proyecto no necesita ningún archivo de audio.
#pragma once
#include "Surf.h"
#include "Vec.h"
#include <vector>

namespace hera {

enum class Sfx { Jump, Double, Triple, Land, Coin, Bone, Hurt, Spin, Pound, Splash, Button, Tick, Kill, Puppy, Pad, Kick, Boss, Heart, Win, Bite, Dash, Flap, Hoop, COUNT };

class Synth {
public:
	static constexpr int kRate = 44100;
	void play(Sfx s, float vol = 1);
	void step(Surf s, int foot, float vol = 1); // una pisada; foot alterna el lado
	void render(int16_t* out, int frames); // estéreo intercalado
	bool hover = false, danger = false;
	bool music = true;
	float wind = 0; // aire al volar, 0..1

private:
	struct Voice { float f0, f1, dur, vol, t, ph; int wave; float pan, delay; float lo = 0, bd = 0; };
	void note(float f0, float f1, float dur, float vol, int wave, float delay = 0, float pan = 0);
	void beat();
	std::vector<Voice> v_;
	float beat_ = 0, hov_ = 0, hovPh_ = 0, lp_ = 0, air_ = 0, airLp_ = 0;
	int stepN_ = 0;
	Rng rng_{99};
};

} // namespace hera
