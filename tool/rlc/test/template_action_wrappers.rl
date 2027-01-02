# RUN: split-file %s %t
# RUN: rlc %t/source.rl -o %t/source%exeext -i %stdlib
# RUN: %t/source%exeext
# RUN: rlc %t/source.rl -i %stdlib --interpret
# RUN: rlc %t/source.rl -i %stdlib --format | diff %t/source.rl -
# RUN: rlc %t/source.rl -o %t/lib%sharedext -i %stdlib --shared %pyrlc_lib
# RUN: rlc %t/source.rl -o %t/wrapper.py -i %stdlib --python
# RUN: python %t/to_run.py
# RUN: rlc %t/source.rl -o %t/fuzzer%exeext -i %stdlib --fuzzer --fuzzer-lib=%fuzzer_lib --action=play --fuzz-mode=bytes
# RUN: %t/fuzzer%exeext -runs=200 -seed=1

# The wrappers only see the names of the copies of a template action function.

#--- source.rl
import action
import collections.vector

@classes
act coin() -> Coin:
  frm heads = 0
  act toss(Bool head)
  if head:
    heads = 1

act<T> match(frm Int rounds) -> Match:
  frm won = 0
  frm phase = make<T>()
  frm i = 0
  while i < rounds:
    subaction* phase
    act next()
    phase = make<T>()
    i = i + 1
  act confirm(Bool sure) { sure }

fun<T> make() -> T:
  let x : T
  if x is Coin:
    x = coin()
  return x

act<T> game() -> Game:
  frm phase = make<T>()
  subaction* m = phase
  act give_up(Int why) { why > 0, why < 3 }
  frm reason = why

act unused_phase() -> UnusedPhase:
  act nothing()

act coin_match -> CoinMatch = match<Coin>

@classes
act play -> CoinGame = game<Coin>

act test_game -> TestGame = game<Int>

fun get_current_player(CoinGame g) -> Int:
  if g.is_done():
    return -4
  return 0

fun score(CoinGame g, Int player_id) -> Float:
  return float(g.reason)

fun get_num_players() -> Int:
  return 1

fun main() -> Int:
  let g = play()
  g.toss(true)
  g.give_up(2)
  let t = test_game()
  t.give_up(1)
  let m = coin_match(1)
  m.toss(false)
  m.next()
  m.confirm(true)
  if !g.is_done() or !t.is_done() or !m.is_done():
    return 1
  return 0
#--- to_run.py
import wrapper

game = wrapper.play()
action = wrapper.AnyCoinGameAction()
give_up = wrapper.CoinGameGiveUp()
give_up.why = 2
game.toss(True)
game.give_up(2)
assert game.is_done()
assert wrapper.CoinMatch is not None
names = dir(wrapper)
assert not [name for name in names if name.startswith(("Match", "Game_", "GameT"))], names
