// Scene: 8 fotografie di pattern, suono e cavi, suonate in catena. Volume e tempo restano generali.
#pragma once
#include "engine.hpp"

namespace p8 {
constexpr int NUM_SCENES = 8;
constexpr int SC_PITCH = NUM_PARAMS, SC_VEL = SC_PITCH + 8, SC_PATCH = SC_VEL + 8, SC_SIZE = SC_PATCH + NUM_IN;
inline bool inScene(int param) { return param != VOLUME && param != TEMPO; }

struct Scene { bool used = false; int reps = 1; float v[SC_SIZE] = {}; };

struct Chain {
  Scene s[NUM_SCENES];
  bool on = false;
  int cur = -1, pass = 0;
  bool wait = false;
  // running: se il sequencer gira gia', la catena entra al prossimo step 1
  void start(bool running) { cur = -1; pass = 0; wait = running; }
  // chiamata prima di suonare 'step': restituisce la scena da caricare, o -1
  int next(int step) {
    if (step != 0 && (cur >= 0 || wait)) return -1;
    if (cur >= 0 && s[cur].used && ++pass < s[cur].reps) return -1;
    for (int k = 1; k <= NUM_SCENES; ++k) {
      const int j = (cur + k) % NUM_SCENES;
      if (s[j].used) {
        // se tocca di nuovo alla stessa scena non la ricarica: le modifiche dal vivo restano
        const bool same = j == cur;
        cur = j; pass = 0; wait = false; return same ? -1 : j;
      }
    }
    return -1;
  }
};

inline void apply(Engine& e, const Scene& sc) {
  for (int i = 0; i < NUM_PARAMS; ++i) if (inScene(i)) e.set(i, sc.v[i]);
  for (int i = 0; i < 8; ++i) e.setStep(i, sc.v[SC_PITCH + i], sc.v[SC_VEL + i]);
  for (int i = 0; i < NUM_IN; ++i) e.patch(i, (int)sc.v[SC_PATCH + i]);
}
}
