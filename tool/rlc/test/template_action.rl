# RUN: split-file %s %t
# RUN: rlc %t/round.rl -o %t/round%exeext -i %stdlib
# RUN: %t/round%exeext
# RUN: rlc %t/round.rl -i %stdlib --interpret
# RUN: rlc %t/round.rl -i %stdlib --format | diff %t/round.rl -
# RUN: rlc %t/nested.rl -o %t/nested%exeext -i %stdlib
# RUN: %t/nested%exeext
# RUN: rlc %t/nested.rl -i %stdlib --interpret
# RUN: rlc %t/nested.rl -i %stdlib --format | diff %t/nested.rl -
# RUN: rlc %t/main.rl -o %t/main%exeext -i %stdlib
# RUN: %t/main%exeext
# RUN: rlc %t/main.rl -i %stdlib --interpret
# RUN: rlc %t/main.rl -i %stdlib --format | diff %t/main.rl -

# A template action function is copied by the lines act NAME -> TYPE = template<T>.
# subaction on a T that is not an action only evaluates it.

#--- round.rl
import none

act pick(frm Int options) -> Pick:
  act choose(Int card) { card >= 0, card < options }
  frm chosen = card

act<T> round(frm T phase, frm Int players) -> Round:
  frm turn = 0
  subaction* phase
  while turn < players:
    act skip()
    turn = turn + 1

@classes
act pick_round -> PickRound = round<Pick>

act test_round -> TestRound = round<Nothing>

fun<T> start(T phase, Int players) -> Round<T>:
  return round<T>(phase, players)

fun<T> pass_all(Round<T> r):
  while !r.is_done():
    r.skip()

fun main() -> Int:
  let nothing : Nothing
  let t = test_round(nothing, 2)
  pass_all(t)
  if !t.is_done():
    return 1
  let p = start(pick(3), 1)
  if can p.choose(5):
    return 2
  if can p.skip():
    return 3
  p.choose(2)
  let same : Round<Pick>
  same = p
  same.skip()
  if p.is_done() or !same.is_done():
    return 4
  if same.phase.chosen != 2:
    return 5
  let other = round<Pick>(pick(1), 1)
  let choice : PickRoundChoose
  choice.card = 0
  apply(choice, other)
  let any : AnyPickRoundAction
  let last : PickRoundSkip
  any = last
  apply(any, other)
  if !other.is_done():
    return 6
  return 0
#--- nested.rl
import none
import action
import collections.vector
import serialization.to_byte_vector
import serialization.print
import machine_learning

trait<T> Scored:
  fun score(T x) -> Int

@classes
act draft(frm Int cards) -> Draft:
  while cards > 0:
    act take(Int i) { i >= 0, i < 3 }
    cards = cards - 1

fun score(Draft d) -> Int:
  return 10 - d.cards

fun score(Nothing d) -> Int:
  return 0

act fight(ctx Int life) -> Fight:
  act hit(Int damage) { damage > 0, damage < 4 }
  life = life - damage

# named results, conditions, and templates inside of templates
act<Scored T> timed(frm T phase, frm Int limit) -> Timed:
  frm time = 0
  while time < limit and !done(phase):
    actions:
      act wait()
        time = time + 1
      act play()
        subaction phase
  frm total = phase.score()

fun<T> done(T x) -> Bool:
  if x is Draft:
    return x.is_done()
  return false

act<A, B> both(frm A first, frm B second) -> Both:
  subaction* first, second
  frm finished = true

act<T> twice(frm T content) -> Twice:
  frm count = 0
  subaction* inner = clone(content)
  count = count + 1
  act again()
  subaction* content
  count = count + 1

fun<T> clone(T x) -> T:
  return x

act<T> with_context(ctx Int life, frm T body) -> WithContext:
  subaction*(life) body
  act stop()

act timed_draft -> TimedDraft = timed<Draft>

act timed_nothing -> TimedNothing = timed<Nothing>

@classes
act game_both -> GameBoth = both<Draft, Timed<Nothing>>

act draft_nothing -> DraftNothing = both<Draft, Nothing>

act twice_draft -> TwiceDraft = twice<Draft>

act twice_twice -> TwiceTwice = twice<Nothing>

act battle -> Battle = with_context<Fight>

using Alias = Both<Draft, Nothing>

cls Holder:
  Twice<Draft> content
  Alias other

@classes
act play() -> Game:
  subaction* p = draft_nothing(draft(2), none())
  frm n : Nothing
  subaction* q = timed_draft(draft(2), 3)
  frm result = q.total

fun get_num_players() -> Int:
  return 1

fun get_current_player(Game g) -> Int:
  if g.is_done():
    return -4
  return 0

fun score(Game g, Int player) -> Float:
  return 1.0

fun run(Game g) -> Int:
  let count = 0
  let any : AnyGameAction
  while !g.is_done():
    let moves = enumerate(any)
    let i = 0
    while i < moves.size():
      if can apply(moves.get(i), g):
        apply(moves.get(i), g)
        count = count + 1
        break
      i = i + 1
  return count

fun main() -> Int:
  let a = timed_draft(draft(2), 2)
  a.play()
  a.take(1)
  a.wait()
  if a.is_done():
    return 1
  a.play()
  a.take(1)
  if !a.is_done() or a.total != 10:
    return 2
  let b = game_both(draft(1), timed_nothing(none(), 1))
  let m : AnyGameBothAction
  if enumerate(m).size() == 0:
    return 3
  if can b.take(7):
    return 4
  b.wait()
  if b.is_done():
    return 5
  b.take(0)
  if !b.is_done():
    return 6
  let h : Holder
  h.content = twice_draft(draft(1))
  h.content.take(2)
  h.content.again()
  h.content.take(2)
  if !h.content.is_done() or h.content.count != 2:
    return 7
  let life = 10
  let w = with_context<Fight>(life, fight(life))
  w.hit(life, 3)
  if life != 7:
    return 8
  w.stop(life)
  if !w.is_done():
    return 9
  let g = play()
  if run(g) != 5 or g.result != 8:
    return 10
  let bytes = as_byte_vector(g)
  let other = play()
  if !from_byte_vector(other, bytes) or !other.is_done():
    return 11
  print(to_string(h))
  return 0
#--- lib.rl
fun<T> _secret(T x) -> Int:
  return 7

act<T> round(frm T phase) -> Round:
  subaction* phase
  act skip()
  frm code = _secret(phase)

act library_round -> LibraryRound = round<Int>
#--- main.rl
import lib
import none

act pick() -> Pick:
  act choose(Int card)

act draft_round -> DraftRound = round<Pick>

fun main() -> Int:
  let r = draft_round(pick())
  r.choose(1)
  r.skip()
  let l = library_round(3)
  l.skip()
  return r.code + l.code - 14
