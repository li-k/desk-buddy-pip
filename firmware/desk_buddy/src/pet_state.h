// Pip's portable model; mirrored by petTick / petMode in display.html.
#pragma once
#include <stdint.h>

namespace pet {
struct State {
  int food = 80, fun = 80, energy = 80;
  uint32_t minutes = 0;
  bool sleeping = false;
  static int clamp(int n) { return n < 0 ? 0 : n > 100 ? 100 : n; }
  void normalize() {
    food = clamp(food); fun = clamp(fun); energy = clamp(energy);
    if (minutes > 5256029) minutes = 5256029;
  }
  void advance(uint32_t n) {
    // Only powered time counts. Saturate age but keep needs moving thereafter.
    uint32_t steps = (uint64_t(minutes % 30) + n) / 30;
    uint64_t total = uint64_t(minutes) + n;
    minutes = total > 5256000 ? 5256000 + total % 30 : total;
    int loss = steps > 20 ? 100 : steps * 5;
    food = clamp(food - loss); fun = clamp(fun - loss);
    int gain = steps > 7 ? 100 : int(steps) * 15;
    energy = clamp(energy + (sleeping ? gain : -loss));
  }
  const char *stage() const { return minutes < 60 ? "Baby" : minutes < 1440 ? "Sprout" : "Buddy"; }
  const char *mood() const {
    return sleeping ? "Dreaming little dreams" : food < 30 ? "A snack would be lovely" :
      energy < 30 ? "Ready for a little nap" : fun < 30 ? "Got a moment to play?" : "Happy to be here with you";
  }
  // 0 feed, 1 play, 2 nap/wake. Return the response displayed by both UIs.
  const char *act(int action) {
    if (action == 2) { sleeping = !sleeping; return nullptr; }
    if (sleeping) return "Let Pip rest, or tap Wake";
    if (action == 0) { food = clamp(food + 20); return "A tasty little snack"; }
    if (energy < 10) return "A little nap first";
    fun = clamp(fun + 20); energy -= 10;
    return "Pip loves playing with you";
  }
};
}  // namespace pet
