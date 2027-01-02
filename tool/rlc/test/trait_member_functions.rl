# RUN: split-file %s %t
# RUN: rlc %t/main.rl -o %t/main%exeext -i %stdlib
# RUN: %t/main%exeext
# RUN: rlc %t/main.rl -i %stdlib --interpret
# RUN: rlc %t/main.rl -i %stdlib --format | diff %t/main.rl -
# RUN: not rlc %t/result.rl -i %stdlib -o %t/result%exeext 2>&1 | FileCheck %t/result.rl

# The functions a trait asks for can be members of the type.

#--- main.rl
trait<T> Deck:
  fun draw(T deck) -> Int
  fun put(T deck, Int card)

cls Ring:
  Int next

  fun draw() -> Int:
    self.next = self.next + 1
    return self.next

  fun put(Int card):
    self.next = card

# not members
cls Pile:
  Int top

fun draw(Pile pile) -> Int:
  pile.top = pile.top - 1
  return pile.top

fun put(Pile pile, Int card):
  pile.top = card

# a member of a template class, and a function that is not
cls<T> Box:
  T content

  fun draw() -> Int:
    return 70

fun<T> put(Box<T> box, Int card):
  return

fun<Deck T> put_and_draw(T deck, Int card) -> Int:
  deck.put(card)
  put(deck, card + 1)
  return draw(deck) * 100 + deck.draw()

fun<Deck T> nested(T deck) -> Int:
  return put_and_draw(deck, 10)

fun<T> draw_if_deck(T value) -> Int:
  if value is Deck:
    return value.draw() + draw(value)
  return -1

trait<Value, T> Holder:
  fun held(T holder) -> Value

cls Hand:
  Bool full

  fun held() -> Bool:
    return self.full

act<Deck T> draft(frm T deck, frm Int missing) -> Draft:
  frm total = 0
  while missing != 0:
    act pick()
    total = total + draw(deck) + deck.draw()
    missing = missing - 1

act draft_ring -> DraftRing = draft<Ring>

act draft_pile -> DraftPile = draft<Pile>

cls<Deck T> Shoe:
  T deck

  fun twice() -> Int:
    return self.deck.draw() + draw(self.deck)

fun is_deck(type T) -> Bool:
  return T is Deck

fun main() -> Int:
  let ring : Ring
  if nested(ring) != 1213:
    return 1
  let pile : Pile
  if nested(pile) != 1009:
    return 2
  let box : Box<Float>
  if nested(box) != 7070:
    return 3
  ring.put(0)
  if draw_if_deck(ring) != 3 or draw_if_deck(4) != -1:
    return 5
  if ring is Deck:
    if draw(ring) + ring.draw() != 7:
      return 6
  else:
    return 7
  let hand : Hand
  if !(hand is Holder<Bool>) or hand is Holder<Int>:
    return 8
  ring.put(0)
  let rings = draft_ring(ring, 2)
  rings.pick()
  rings.pick()
  if !rings.is_done() or rings.total != 10:
    return 9
  pile.top = 10
  let piles = draft_pile(pile, 1)
  piles.pick()
  if piles.total != 17:
    return 10
  let shoe : Shoe<Ring>
  if shoe.twice() != 3:
    return 11
  if !is_deck(Ring) or is_deck(Int):
    return 12
  return 0
#--- result.rl
trait<T> Deck:
  fun draw(T deck) -> Int

cls Ring:
  fun draw() -> Bool:
    return true

fun<Deck T> take(T deck) -> Int:
  return draw(deck)

fun main() -> Int:
  let ring : Ring
  # CHECK: Could not find matching function take(Ring)
  # CHECK: Candidate: (T:Deck
  return take(ring)
