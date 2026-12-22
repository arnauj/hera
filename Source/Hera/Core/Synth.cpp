#include "Synth.h"
#include <algorithm>

namespace hera {

namespace { float midi(int n) { return 440 * std::pow(2.f, float(n - 69) / 12); } }

void Synth::note(float f0, float f1, float dur, float vol, int wave, float delay, float pan) {
	if (v_.size() < 64) v_.push_back({f0, f1, dur, vol, 0, 0, wave, pan, delay});
}

// Ondas: 0 seno, 1 marimba, 2 ruido, 3 cuadrada suave, 4 bajo
void Synth::play(Sfx s, float k) {
	switch (s) {
	case Sfx::Jump: note(330, 620, .16f, .22f * k, 3); break;
	case Sfx::Double: note(400, 800, .18f, .22f * k, 3); break;
	case Sfx::Triple: note(480, 1100, .3f, .24f * k, 3); note(720, 1500, .3f, .12f * k, 0, .05f); break;
	case Sfx::Kick: note(500, 760, .12f, .22f * k, 3); note(200, 80, .08f, .3f * k, 2); break;
	case Sfx::Land: note(140, 60, .09f, .3f * k, 0); note(1, 1, .05f, .06f * k, 2); break;
	case Sfx::Coin: note(988, 988, .09f, .16f * k, 1); note(1319, 1319, .3f, .18f * k, 1, .06f); break;
	case Sfx::Heart: for (int i = 0; i < 3; i++) note(midi(72 + i * 4), midi(72 + i * 4), .2f, .2f * k, 0, float(i) * .07f); break;
	case Sfx::Bone: { const int m[] = {67, 72, 76, 79, 84, 88}; for (int i = 0; i < 6; i++) { note(midi(m[i]), midi(m[i]), i == 5 ? 1.f : .2f, .26f * k, 1, float(i) * .1f); note(midi(m[i] - 12), midi(m[i] - 12), .3f, .14f * k, 3, float(i) * .1f); } break; }
	case Sfx::Win: { const int m[] = {60, 64, 67, 72, 71, 72, 76, 79, 84}; for (int i = 0; i < 9; i++) { note(midi(m[i]), midi(m[i]), .7f, .24f * k, 1, float(i) * .16f); note(midi(m[i] - 12), midi(m[i] - 12), .4f, .16f * k, 3, float(i) * .16f); } break; }
	case Sfx::Hurt: note(500, 180, .3f, .3f * k, 3); break;
	case Sfx::Spin: note(1, 1, .3f, .2f * k, 2); note(300, 700, .28f, .12f * k, 0); break;
	case Sfx::Pound: note(110, 35, .35f, .6f * k, 0); note(1, 1, .18f, .3f * k, 2); break;
	case Sfx::Splash: note(1, 1, .4f, .24f * k, 2); note(500, 200, .2f, .1f * k, 0); break;
	case Sfx::Button: note(523, 523, .1f, .25f * k, 3); note(784, 784, .25f, .25f * k, 3, .1f); break;
	case Sfx::Tick: note(1400, 1400, .03f, .12f * k, 0); break;
	case Sfx::Kill: note(700, 90, .22f, .3f * k, 3); note(1, 1, .1f, .2f * k, 2); break;
	case Sfx::Puppy: for (int i = 0; i < 2; i++) note(620, 1150, .1f, .3f * k, 3, float(i) * .17f); break; // ¡guau, guau!
	case Sfx::Pad: note(180, 1100, .4f, .3f * k, 0); break;
	case Sfx::Boss: note(95, 45, .8f, .5f * k, 3); note(1, 1, .4f, .2f * k, 2); break;
	case Sfx::COUNT: break;
	}
}

void Synth::step() { // semicorchea de un calipso; en el jefe pasa a menor y se acelera
	const int chords[2][4] = {{60, 65, 67, 60}, {57, 53, 55, 52}};
	const int lead[2][32] = {
		{76, 0, 79, 0, 0, 76, 0, 72, 74, 0, 0, 77, 0, 81, 0, 0, 79, 0, 0, 83, 0, 79, 0, 74, 76, 0, 72, 0, 67, 0, 0, 0},
		{69, 69, 0, 72, 0, 69, 0, 76, 0, 75, 0, 74, 72, 0, 69, 0, 67, 67, 0, 71, 0, 74, 0, 71, 68, 0, 71, 0, 76, 0, 0, 0}};
	int m = danger ? 1 : 0, s = stepN_ % 16, bar = (stepN_ / 16) % 4, root = chords[m][bar];
	bool verse = (stepN_ / 128) % 2 == 1 || danger;
	if (s == 0 || s == 6 || s == 10) note(midi(root - 24), midi(root - 24), .3f, .34f, 4);
	const bool comp[16] = {false, false, true, false, false, true, false, false, true, false, false, true, false, false, true, false};
	if (comp[s]) for (int iv : {0, m ? 3 : 4, 7}) note(midi(root + iv), midi(root + iv), .22f, .07f, 1, 0, -.4f);
	int L = lead[m][((stepN_ / 16) % 2) * 16 + s];
	if (L && verse) note(midi(L), midi(L), .35f, .15f, 1, 0, .3f);
	if (!verse && s % 8 == 0) note(midi(root + 12 + (s ? 7 : 4)), midi(root + 12 + (s ? 7 : 4)), .5f, .09f, 1, 0, .4f);
	note(1, 1, s % 4 == 2 ? .06f : .025f, .035f, 2, 0, .5f);
	if (s == 0 || s == 8) note(120, 45, .14f, .3f, 0);
	stepN_++;
}

void Synth::render(int16_t* out, int n) {
	const float dt = 1.f / kRate;
	for (int i = 0; i < n; i++) {
		beat_ -= dt;
		if (beat_ <= 0) { beat_ += danger ? .105f : .134f; if (music) step(); }
		float l = 0, r = 0;
		for (Voice& q : v_) {
			if (q.delay > 0) { q.delay -= dt; continue; }
			float u = q.t / q.dur, f = lerpf(q.f0, q.f1, u), env = (1 - u) * (1 - u) * std::min(1.f, q.t * 400), w = 0;
			q.ph += f * dt; if (q.ph > 1) q.ph -= 1;
			float a = 2 * kPi * q.ph;
			switch (q.wave) {
			case 0: w = std::sin(a); break;
			case 1: w = std::sin(a) + .35f * std::sin(a * 4) * (1 - u) * (1 - u) * (1 - u); break;
			case 2: w = rng_.u() * 2 - 1; break;
			case 3: w = std::tanh(2.5f * std::sin(a)) * .7f; break;
			default: w = std::sin(a) + .3f * std::sin(2 * a); break;
			}
			w *= env * q.vol; l += w * (1 - q.pan * .6f); r += w * (1 + q.pan * .6f); q.t += dt;
		}
		if ((i & 63) == 0) v_.erase(std::remove_if(v_.begin(), v_.end(), [](const Voice& q) { return q.t >= q.dur; }), v_.end());
		else for (Voice& q : v_) if (q.t >= q.dur) q.vol = 0;
		hov_ = approach(hov_, hover ? 1.f : 0.f, dt * 12);
		if (hov_ > 0) { hovPh_ += dt * 27; lp_ += .12f * ((rng_.u() * 2 - 1) - lp_); float w = lp_ * hov_ * (.35f + .3f * std::sin(2 * kPi * hovPh_)); l += w; r += w; }
		out[i * 2] = int16_t(std::tanh(l) * 30000); out[i * 2 + 1] = int16_t(std::tanh(r) * 30000);
	}
}

} // namespace hera
