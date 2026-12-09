"""Run Pip's firmware model against browser logic, without a board or JS packages.
Usage: python3 firmware/desk_buddy/tools/test_pet.py
"""
import json
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[3]
html = (root / 'display.html').read_text()
helpers = html.split('    const pet = () => {', 1)[1].split('    // PET_ART begin', 1)[0]
art = html.split('    // PET_ART begin', 1)[1].split('    // PET_ART end', 1)[0]
mode = html.split('    const petMode = () => {', 1)[1].split('    const coinMode', 1)[0]

cases = []
for minute in [0, 29, 30, 59, 60, 1439, 1440, 3000, 5256000, 5256029]:
    for sleeping in [False, True]:
        for elapsed in [0, 1, 29, 30, 60, 1440, 100000]:
            cases.append([25, 35, 15, minute, sleeping, elapsed])
cases += [[100, 100, e, 29, s, 1] for e in [0, 9, 10, 100] for s in [False, True]]
# Actions exercise feeding/play bounds, sleep restrictions, waking and exhaustion.
actions = [0, 1, 1, 2, 0, 1, 2, 1, 0, 1, 1, 1]
js = '''let db, stamp = 0;
const performance = { now: () => stamp };
const clamp = (n, lo, hi) => Math.max(lo, Math.min(hi, n));
const save = () => {}, toast = () => {};
const pet = () => {''' + helpers + art + '\nconst petMode = () => {' + mode + '''
const cases = JSON.parse(process.argv[1]);
let out = [];
for (const [food, fun, energy, minutes, sleeping, elapsed] of cases) {
  db = {pet: {food, fun, energy, minutes, sleeping}};
  stamp = 0; petAt = 0;
  stamp += elapsed * 60000; petTick();
  const m = petMode();
  const take = () => { const p = pet(); return [p.food, p.fun, p.energy, p.minutes, Number(p.sleeping), petStage(p), petMood(p)]; };
  out.push(take());
  for (const a of ACTIONS) { m.sel = a; m.press(); out.push(take()); }
}
// Exercise action playback without a browser or timers.
const check = (ok, why) => { if (!ok) throw new Error(why); };
db = {pet:{food:80, fun:80, energy:80, minutes:0, sleeping:false}};
stamp = 2000; petAt = stamp;
const animated = petMode();
animated.sprite = {setAttribute: (key, value) => { animated.transform = value; }, innerHTML:''};
animated.sel = 0; animated.press(); animated.paint(stamp);
const start = animated.transform;
animated.paint(stamp + 240);
check(animated.motion === 'feed' && animated.transform !== start, 'feeding must move');
check(animated.sprite.innerHTML.includes('height="3"'), 'feeding must chew');
animated.paint(stamp + 960);
check(animated.motion === '', 'feeding must end');
animated.sel = 1; animated.press(); animated.paint(stamp);
const playStart = animated.transform;
animated.paint(stamp + 320);
check(animated.motion === 'play' && animated.transform !== playStart, 'playing must hop');
check((animated.sprite.innerHTML.match(/data-happy-eye/g) || []).length === 2, 'playing must show two happy eyes');
animated.paint(stamp + 1280);
check(animated.motion === '', 'playing must end');
check(!animated.sprite.innerHTML.includes('data-happy-eye'), 'happy eyes must end with play');
for (const [age, leaves] of [[0, false], [60, true], [1440, true]]) {
  db.pet.minutes = age; animated.lastFrame = -1; animated.paint(stamp + 1500);
  check(animated.sprite.innerHTML.includes('#54ba76') === leaves, 'foliage must match age');
}
check(JSON.stringify(PET_ART[1]) !== JSON.stringify(PET_ART[2]), 'sprout and buddy must have distinct foliage');
animated.sel = 0; animated.press();
animated.sel = 2; animated.press();
check(animated.motion === '' && db.pet.sleeping, 'nap must cancel action');
animated.paint(stamp + 320);
check((animated.sprite.innerHTML.match(/data-sleep-eye/g) || []).length === 2, 'nap must show two sleeping eyes');
check(!animated.sprite.innerHTML.includes('data-happy-eye'), 'nap must replace happy eyes');
check(JSON.stringify(PET_HAPPY_EYE) === JSON.stringify(['.##.', '#..#']) && PET_HAPPY_CELL === 6, 'play must use option B');
check(JSON.stringify(PET_SLEEP_EYE) === JSON.stringify(['##']) && PET_SLEEP_CELL === 8, 'sleep must use option C');
animated.sel = 0; animated.press();
check(animated.motion === '', 'sleeping pet must not eat');
animated.sel = 2; animated.press();
animated.paint(stamp + 320);
check(!animated.sprite.innerHTML.includes('data-sleep-eye'), 'wake must restore awake eyes');
db.pet.energy = 0;
animated.sel = 1; animated.press();
check(animated.motion === '', 'exhausted pet must not play');
console.log(JSON.stringify(out));
'''.replace('ACTIONS', json.dumps(actions))
cpp = '''#include <iostream>
#include "pet_state.h"
#include "pet_art.h"
int main() {
  int f, h, e, sleeping; unsigned long m, n;
  while (std::cin >> f >> h >> e >> m >> sleeping >> n) {
    pet::State p; p.food=f; p.fun=h; p.energy=e; p.minutes=m; p.sleeping=sleeping;
    p.normalize(); p.advance(n);
    auto take = [&]() { std::cout << p.food << "|" << p.fun << "|" << p.energy << "|" << p.minutes << "|" << p.sleeping << "|" << p.stage() << "|" << p.mood() << "\\n"; };
    take();
    for (int a : {ACTIONS}) { p.act(a); take(); }
  }
}
'''.replace('ACTIONS', ','.join(map(str, actions)))
with tempfile.TemporaryDirectory() as d:
    path = Path(d)
    (path / 'test.cpp').write_text(cpp)
    subprocess.run(['c++', '-std=c++11', '-Wall', '-Wextra', '-Werror', '-I', str(root / 'firmware/desk_buddy/src'), str(path / 'test.cpp'), '-o', str(path / 'test')], check=True)
    data = '\n'.join(' '.join(str(int(x)) for x in case) for case in cases)
    native = subprocess.check_output([str(path / 'test')], input=data, text=True).splitlines()
    browser = json.loads(subprocess.check_output(['node', '-e', js, json.dumps(cases)], text=True))
    expected = ['|'.join(map(str, row)) for row in browser]
    assert native == expected, next(((a,b) for a,b in zip(native,expected) if a != b), 'length mismatch')
    # Explicit expectations ensure matching code cannot pass by sharing a broken rule.
    assert browser[0] == [25,35,15,0,0,'Baby','A snack would be lovely']
    assert browser[1][:3] == [45,35,15]
    assert browser[2][:3] == [45,55,5]
    assert browser[3][:3] == [45,55,5]  # too tired to play again
    assert browser[4][4] == 1
    assert browser[5] == browser[4]  # cannot feed while sleeping
    assert browser[6] == browser[4]  # cannot play while sleeping
    assert browser[7][4] == 0
    stages = {row[5] for row in browser}
    assert stages == {'Baby','Sprout','Buddy'}
    source = (root / 'display.html').read_text().split('<script>')[1].split('</script>')[0]
    (path / 'display.js').write_text(source)
    subprocess.run(['node', '--check', str(path / 'display.js')], check=True)
print(f'Passed: {len(cases)} scenarios, {len(browser)} matching browser/firmware states; browser syntax and action playback valid.')
