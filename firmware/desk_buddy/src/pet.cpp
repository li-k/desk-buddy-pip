// Pip, the relaxed desk companion (petMode in display.html).
#include "pet.h"
#include "pet_state.h"
#include "pet_art.h"
#include "sounds.h"
#include "store.h"
#include "theme.h"

namespace pet {
namespace {
State state;
bool adopted = false;
uint32_t lastMinute = 0;
void save() {
  // One record keeps the needs and age together across power cycles.
  store::setStr("pet", String(state.food) + "," + state.fun + "," + state.energy + "," + state.minutes + "," + int(state.sleeping));
}
void text(lv_obj_t *o, const String &s) {
  if (strcmp(lv_label_get_text(o), s.c_str())) lv_label_set_text(o, s.c_str());
}
struct PetScreen : Screen {
  lv_obj_t *art = nullptr, *age = nullptr, *mood = nullptr, *sleepLabel = nullptr;
  lv_obj_t *labels[3]{}, *fills[3]{}, *chips[3]{};
  int selected = 0;
  int lastFood = -1, lastFun = -1, lastEnergy = -1;
  uint32_t shownMinutes = UINT32_MAX;
  bool shownSleep = false, blink = false, happy = false;
  PetPose pose{0, 0, 0};
  int motion = 0;  // 0 idle/rest, 1 play, 2 feed
  uint32_t motionAt = 0;

  static void draw(lv_event_t *e) {
    auto *self = (PetScreen *)lv_event_get_user_data(e);
    lv_area_t a;
    lv_obj_get_coords(self->art, &a);
    const int stage = state.minutes < 60 ? 0 : state.minutes < 1440 ? 1 : 2;
    const int scale = stage + 8;
    int ox = a.x1 + 20 + (160 - 16 * scale) / 2 + self->pose.x;
    int oy = a.y1 + 160 - 14 * scale + self->pose.y;
    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.bg_opa = LV_OPA_COVER;
    for (int y = 0; y < 14; y++) for (int x = 0; x < 16; x++) {
      char c = PET_ART[stage][y][x];
      if (c == '.') continue;
      bool closed = c == 'e' && (self->blink || self->happy);
      bool chewing = c == 'm' && self->pose.chew;
      r.bg_color = lv_color_hex(closed || chewing ? 0x92E4B1 : c == 'e' || c == 'm' ? 0x142B26 : c == 'c' ? 0xF7A9A8 : c == 'l' ? 0x54BA76 : c == 'h' ? 0xC5ED87 : 0x92E4B1);
      lv_area_t px = {ox + x * scale, oy + y * scale, ox + (x + 1) * scale - 1,
                     oy + (y + 1) * scale - 1};
      lv_draw_rect(lv_event_get_layer(e), &r, &px);
      if ((closed && !self->happy && !state.sleeping && y == 7) || chewing) {
        r.bg_color = lv_color_hex(0x142B26);
        px.y2 = px.y1 + 2;
        lv_draw_rect(lv_event_get_layer(e), &r, &px);
      }
    }
    if (self->happy || state.sleeping) {
      const char *const *mask = state.sleeping ? PET_SLEEP_EYE : PET_HAPPY_EYE;
      const int rows = state.sleeping ? sizeof(PET_SLEEP_EYE) / sizeof(PET_SLEEP_EYE[0]) :
                                       sizeof(PET_HAPPY_EYE) / sizeof(PET_HAPPY_EYE[0]);
      const int cols = strlen(mask[0]);
      const float cell = (state.sleeping ? PET_SLEEP_CELL : PET_HAPPY_CELL) / 10.0f;
      r.bg_color = lv_color_hex(0x142B26);
      for (int eye : {5, 10}) {
        for (int y = 0; y < rows; y++) for (int x = 0; x < cols; x++) {
          if (mask[y][x] != '#') continue;
          const float left = eye + 0.5f - cols * cell / 2 + x * cell;
          const float top = 7.2f + y * cell;
          lv_area_t pixel = {int(ox + left * scale), int(oy + top * scale),
                            int(ox + (left + cell) * scale) - 1,
                            int(oy + (top + cell) * scale) - 1};
          lv_draw_rect(lv_event_get_layer(e), &r, &pixel);
        }
      }
    }
  }
  void build(lv_obj_t *root) override {
    if (!adopted) { adopted = true; lastMinute = millis(); save(); }
    // Lift the whole layout 32px so the action chips clear the round screen edge.
    lv_obj_align(ui::top(root, "Pip"), LV_ALIGN_TOP_MID, 0, 55);
    age = ui::label(root, "", &lv_font_montserrat_16, theme::inkDim());
    lv_obj_align(age, LV_ALIGN_TOP_MID, 0, 98);
    art = lv_obj_create(root);
    lv_obj_remove_style_all(art);
    lv_obj_set_size(art, 200, 168);
    lv_obj_set_pos(art, 140, 102);
    lv_obj_remove_flag(art, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(art, draw, LV_EVENT_DRAW_MAIN, this);
    mood = ui::label(root, "", &lv_font_montserrat_18, lv_color_hex(0x92E4B1));
    lv_obj_align(mood, LV_ALIGN_TOP_MID, 0, 270);
    const char *names[] = {"Food", "Fun", "Energy"};
    for (int i = 0; i < 3; i++) {
      labels[i] = ui::label(root, names[i], &lv_font_montserrat_14, theme::inkDim());
      lv_obj_set_pos(labels[i], 85 + i * 108, 302);
      lv_obj_t *track = lv_obj_create(root);
      lv_obj_remove_style_all(track);
      lv_obj_set_size(track, 92, 6);
      lv_obj_set_pos(track, 85 + i * 108, 326);
      lv_obj_set_style_bg_color(track, lv_color_hex(0x24312D), 0);
      lv_obj_set_style_bg_opa(track, LV_OPA_COVER, 0);
      lv_obj_remove_flag(track, LV_OBJ_FLAG_CLICKABLE);
      fills[i] = lv_obj_create(track);
      lv_obj_remove_style_all(fills[i]);
      lv_obj_set_height(fills[i], 6);
      lv_obj_set_style_bg_color(fills[i], lv_color_hex(0x92E4B1), 0);
      lv_obj_set_style_bg_opa(fills[i], LV_OPA_COVER, 0);
      lv_obj_remove_flag(fills[i], LV_OBJ_FLAG_CLICKABLE);
    }
    lv_obj_t *row = ui::row(root, 12);
    lv_obj_align(row, LV_ALIGN_TOP_MID, 0, 348);
    for (int i = 0; i < 3; i++) {
      chips[i] = ui::chip(row, i == 0 ? "Feed" : i == 1 ? "Play" : state.sleeping ? "Wake" : "Nap", ui::Tone::Normal,
        [](lv_event_t *e) {
          auto *self = (PetScreen *)lv_event_get_user_data(e);
          auto *target = (lv_obj_t *)lv_event_get_current_target(e);
          for (int k = 0; k < 3; k++) if (self->chips[k] == target) { self->select(k); self->press(); break; }
        }, this);
      ui::select(chips[i], i == selected);
    }
    sleepLabel = lv_obj_get_child(chips[2], 0);
    lastFood = lastFun = lastEnergy = -1;
    shownMinutes = UINT32_MAX;
    shownSleep = state.sleeping;
    update();
  }
  void select(int n) {
    if (n == selected) return;
    ui::select(chips[selected], false); selected = n; ui::select(chips[selected], true);
  }
  void rotate(int dir) override { select(constrain(selected + dir, 0, 2)); }
  void press() override {
    pet::tick();
    // Failed care actions leave the current motion alone; nap/wake cancels it.
    if (selected == 2) motion = 0;
    else if (!state.sleeping && (selected == 0 || state.energy >= 10)) {
      motion = selected == 0 ? 2 : 1;
      motionAt = millis();
    }
    // A sound only when Pip actually does it (not "Let Pip rest" or "A little nap first").
    if (selected == 2) sounds::play(state.sleeping ? sounds::PET_WAKE : sounds::PET_SLEEP);
    else if (!state.sleeping && selected == 0) sounds::play(sounds::PET_EAT);
    else if (!state.sleeping && state.energy >= 10) sounds::play(sounds::PET_PLAY);
    const char *response = state.act(selected);
    save();
    if (response) ui::toast(response);
    update();
  }
  void update() {
    int values[] = {state.food, state.fun, state.energy};
    int previous[] = {lastFood, lastFun, lastEnergy};
    const char *names[] = {"Food", "Fun", "Energy"};
    for (int i = 0; i < 3; i++) if (values[i] != previous[i]) {
      text(labels[i], String(names[i]) + " " + values[i]);
      lv_obj_set_width(fills[i], (92 * values[i] + 50) / 100);
    }
    lastFood = state.food; lastFun = state.fun; lastEnergy = state.energy;
    if (shownMinutes != state.minutes) {
      text(age, String(state.stage()) + " \xE2\x80\xA2 " + state.minutes / 60 + "h together");
      shownMinutes = state.minutes;
      lv_obj_invalidate(art);
    }
    text(mood, state.mood());
    if (shownSleep != state.sleeping) {
      text(sleepLabel, state.sleeping ? "Wake" : "Nap");
      shownSleep = state.sleeping;
      lv_obj_invalidate(art);  // refresh the expression even during an idle blink
    }
    const uint32_t at = millis();
    const uint32_t elapsed = at - motionAt;  // rollover-safe action duration
    const size_t playN = sizeof(PET_PLAY) / sizeof(PET_PLAY[0]);
    const size_t feedN = sizeof(PET_FEED) / sizeof(PET_FEED[0]);
    if (motion && elapsed >= (motion == 1 ? playN : feedN) * 80) motion = 0;
    PetPose next;
    if (motion == 1) next = PET_PLAY[elapsed / 80];
    else if (motion == 2) next = PET_FEED[elapsed / 80];
    else if (state.sleeping) next = PET_REST[(at / 240) % (sizeof(PET_REST) / sizeof(PET_REST[0]))];
    else next = PET_IDLE[(at / 240) % (sizeof(PET_IDLE) / sizeof(PET_IDLE[0]))];
    bool smiling = motion == 1;
    bool closed = state.sleeping || (!smiling && at % 5000 < 160);
    if (next.x != pose.x || next.y != pose.y || next.chew != pose.chew || closed != blink || smiling != happy) {
      pose = next; blink = closed; happy = smiling;
      lv_obj_invalidate(art);  // only Pip's small bounding box, never the screen
    }
  }
  void tick() override { update(); }
};
}  // namespace

void begin() {
  String record = store::getStr("pet");
  unsigned long minutes;
  int food, fun, energy, sleeping;
  if (sscanf(record.c_str(), "%d,%d,%d,%lu,%d", &food, &fun, &energy, &minutes, &sleeping) == 5) {
    state.food = food; state.fun = fun; state.energy = energy;
    state.minutes = minutes; state.sleeping = sleeping == 1;
    state.normalize();
    adopted = true;
  }
  lastMinute = millis();
}
void tick() {
  if (!adopted) return;
  uint32_t n = (millis() - lastMinute) / 60000;
  if (!n) return;
  lastMinute += n * 60000;
  bool checkpoint = uint64_t(state.minutes % 30) + n >= 30;
  state.advance(n);
  if (checkpoint) save();
}
}  // namespace pet
Screen *makePetScreen() { return new pet::PetScreen(); }
