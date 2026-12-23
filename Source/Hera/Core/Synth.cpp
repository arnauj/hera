#include "Synth.h"
#include <algorithm>

namespace hera {

namespace { float midi(int n) { return 440 * std::pow(2.f, float(n - 69) / 12); } }

void Synth::note(float f0, float f1, float dur, float vol, int wave, float delay, float pan) {
	if (v_.size() < 64) v_.push_back({f0, f1, dur, vol, 0, 0, wave, pan, delay, 0, 0});
}

// Ondas: 0 seno, 1 marimba, 2 ruido, 3 cuadrada suave, 4 bajo, 5 ruido grave, 6 ruido en banda (la frecuencia es la del filtro)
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
	case Sfx::Bite: note(150, 260, .13f, .22f * k, 3); note(2400, 1500, .035f, .9f * k, 6, .13f); note(330, 140, .06f, .4f * k, 0, .13f); break; // gruñido y chasquido
	case Sfx::Dash: note(400, 2600, .32f, .5f * k, 6); note(220, 660, .22f, .12f * k, 3); break;
	case Sfx::Flap: { float r = rng_.range(.9f, 1.12f); note(260 * r, 900 * r, .13f, 1.3f * k, 5); note(1500 * r, 500 * r, .2f, .34f * k, 6, .05f); note(95, 60, .12f, .3f * k, 0, .03f); break; } // aletazo
	case Sfx::Hoop: note(784, 784, .12f, .22f * k, 1); note(1175, 1175, .14f, .22f * k, 1, .06f); note(1568, 1568, .3f, .22f * k, 1, .12f); note(500, 3200, .35f, .35f * k, 6); break;
	case Sfx::COUNT: break;
	}
}

void Synth::step(Surf s, int foot, float k) {
	// Cada pisada varía un poco de tono y volumen: repetir la misma cansa enseguida.
	float r = rng_.range(.88f, 1.14f), v = k * rng_.range(.85f, 1.1f), p = foot % 2 ? .25f : -.25f;
	auto n = [&](float f0, float f1, float dur, float vol, int wave, float delay = 0) { note(f0 * r, f1 * r, dur, vol * v, wave, delay, p); };
	switch (s) {
	case Surf::Sand: n(900, 420, .13f, 1.f, 5); n(2600, 1500, .09f, .2f, 6, .015f); break;                       // «fush» apagado
	case Surf::Grass: n(3400, 2300, .06f, .42f, 6); n(4700, 3300, .08f, .3f, 6, .03f); n(110, 70, .05f, .16f, 0); break; // roce de briznas
	case Surf::Dirt: n(420, 200, .08f, 1.1f, 5); n(105, 62, .07f, .36f, 0); break;                               // golpe seco
	case Surf::Rock: n(1700, 1300, .035f, .6f, 6); n(250, 190, .05f, .3f, 0); break;
	case Surf::Gravel: for (int i = 0; i < 4; i++) n(rng_.range(1200, 2900), 900, .03f, .5f, 6, float(i) * rng_.range(.012f, .02f)); n(90, 60, .05f, .22f, 0); break; // crujido
	case Surf::Wood: n(196, 158, .11f, .42f, 0); n(437, 390, .06f, .2f, 0); n(1100, 700, .02f, .3f, 6); break;    // tabla hueca
	case Surf::Stone: n(2700, 2200, .025f, .6f, 6); n(560, 500, .04f, .22f, 0); break;                          // baldosa
	case Surf::Metal: n(910, 905, .24f, .13f, 0); n(2390, 2380, .17f, .08f, 0); n(3000, 2500, .02f, .4f, 6); break; // campanilleo
	case Surf::Energy: n(660, 990, .13f, .16f, 0); n(1320, 1980, .1f, .07f, 0, .02f); break;
	case Surf::Water: n(650, 1900, .16f, .5f, 6); n(280, 560, .09f, .18f, 0, .02f); break;                       // chapoteo
	case Surf::COUNT: break;
	}
}

void Synth::beat() { // semicorchea de un calipso; en el jefe pasa a menor y se acelera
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
		if (beat_ <= 0) { beat_ += danger ? .105f : .134f; if (music) beat(); }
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
			case 5: case 6: { // filtro de estado variable
				float g = 2 * std::sin(kPi * std::min(f, 7000.f) * dt);
				q.lo += g * q.bd; q.bd += g * (rng_.u() * 2 - 1 - q.lo - q.bd * .7f); w = q.wave == 5 ? q.lo : q.bd; break;
			}
			default: w = std::sin(a) + .3f * std::sin(2 * a); break;
			}
			w *= env * q.vol; l += w * (1 - q.pan * .6f); r += w * (1 + q.pan * .6f); q.t += dt;
		}
		if ((i & 63) == 0) v_.erase(std::remove_if(v_.begin(), v_.end(), [](const Voice& q) { return q.t >= q.dur; }), v_.end());
		else for (Voice& q : v_) if (q.t >= q.dur) q.vol = 0;
		hov_ = approach(hov_, hover ? 1.f : 0.f, dt * 12);
		if (hov_ > 0) { hovPh_ += dt * 27; lp_ += .12f * ((rng_.u() * 2 - 1) - lp_); float w = lp_ * hov_ * (.35f + .3f * std::sin(2 * kPi * hovPh_)); l += w; r += w; }
		air_ += (clampf(wind, 0, 1) - air_) * dt * 5; // silbido del viento, más agudo cuanto más rápido
		if (air_ > .01f) { airLp_ += (.03f + .16f * air_) * ((rng_.u() * 2 - 1) - airLp_); l += airLp_ * air_ * .55f; r += airLp_ * air_ * .55f; }
		out[i * 2] = int16_t(std::tanh(l) * 30000); out[i * 2 + 1] = int16_t(std::tanh(r) * 30000);
	}
}

} // namespace hera
