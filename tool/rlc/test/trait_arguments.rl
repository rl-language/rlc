# RUN: split-file %s %t
# RUN: rlc %t/good.rl -o %t/good%exeext -i %stdlib && %t/good%exeext
# RUN: rlc %t/good.rl -i %stdlib --interpret
# RUN: rlc %t/good.rl -i %stdlib --format -o - | FileCheck %s --check-prefix=FORMAT
# RUN: rlc %t/good.rl -i %stdlib --format -o %t/again.rl && rlc %t/again.rl -o %t/again%exeext -i %stdlib && %t/again%exeext
# RUN: not rlc %t/other.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %t/other.rl
# RUN: not rlc %t/copy.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %t/copy.rl
# RUN: not rlc %t/missing.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %t/missing.rl
# RUN: not rlc %t/missing_act.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %t/missing_act.rl
# RUN: not rlc %t/count.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %t/count.rl
# RUN: not rlc %t/none.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %t/none.rl
# RUN: not rlc %t/parameter.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %t/parameter.rl
# RUN: not rlc %t/class.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %t/class.rl
# RUN: not rlc %t/class_arguments.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %t/class_arguments.rl
# RUN: not rlc %t/not_trait.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %t/not_trait.rl
# RUN: not rlc %t/result.rl -i %stdlib -o %t/bad 2>&1 | FileCheck %t/result.rl

# A template parameter can ask for a trait with arguments, as in Deck<Int> T.

# FORMAT: fun<Deck<Int> T> take(T deck) -> Int:
# FORMAT: fun<Deck<Number> T> take_alias(T deck) -> Int:
# FORMAT: fun<Deck<Bool> T> take(T deck) -> Int:
# FORMAT: fun<Written<Language::english> T> in_english(T value) -> Int:
# FORMAT: fun<Int N, Deck<Int>... Ts> with(Decks<Ts...> decks) -> Int:
# FORMAT: act<Deck<Int> T> draft(ctx T deck) -> Draft:

#--- good.rl
trait<Value, T> Deck:
    fun draw(T deck) -> Value

enum Language:
    english
    italian

cls<Language L> Text:
    Bool unused

trait<Language L, T> Written:
    fun write(Text<L> text, T value) -> Int

using Number = Int

cls<T...> Decks:
    Int unused

cls Ring:
    Int next

    fun draw() -> Int:
        self.next = self.next + 1
        return self.next

cls Coin:
    Bool side

cls<T> Box:
    T content

fun<T> draw(Box<T> box) -> T:
    return box.content

fun draw(Coin coin) -> Bool:
    return coin.side

fun write(Text<Language::english> text, Ring value) -> Int:
    return 7

fun<Deck<Int> T> take(T deck) -> Int:
    let first = deck.draw()
    return first + draw(deck)

fun<Deck<Number> T> take_alias(T deck) -> Int:
    return take(deck)

fun<Deck<Bool> T> take(T deck) -> Int:
    if deck.draw():
        return 100
    return 200

fun<Written<Language::english> T> in_english(T value) -> Int:
    let text : Text<Language::english>
    return write(text, value)

fun<Int N, Deck<Int>... Ts> with(Decks<Ts...> decks) -> Int:
    return N

act<Deck<Int> T> draft(ctx T deck) -> Draft:
    frm last = 0
    while last < 3:
        act pick(Int added) { added > 0 }
        last = deck.draw() + added - 1

act draft_ring -> DraftRing = draft<Ring>

fun main() -> Int:
    let ring : Ring
    if take(ring) != 3:
        return 1
    if take_alias(ring) != 7:
        return 2
    let coin : Coin
    if take(coin) != 200:
        return 3
    if in_english(ring) != 7:
        return 4
    let rings : Decks<Ring, Ring>
    if with<10>(rings) != 10:
        return 5
    let box : Box<Int>
    box.content = 4
    if take(box) != 8:
        return 8
    let other : Ring
    let state = draft_ring(other)
    state.pick(other, 1)
    state.pick(other, 1)
    if state.is_done():
        return 6
    state.pick(other, 1)
    if !state.is_done():
        return 7
    return 0

#--- other.rl
trait<Value, T> Deck:
    fun draw(T deck) -> Value

cls Coin:
    Bool side

    fun draw() -> Bool:
        return self.side

fun<Deck<Int> T> take(T deck) -> Int:
    return deck.draw()

fun main() -> Int:
    let coin : Coin
    # CHECK: Candidate: (T:Deck<Int>) -> Int
    return take(coin)

#--- copy.rl
trait<Value, T> Deck:
    fun draw(T deck) -> Value

cls Coin:
    Bool side

    fun draw() -> Bool:
        return self.side

act<Deck<Int> T> draft(frm T deck) -> Draft:
    act pick()

# CHECK: copy.rl:[[# @LINE + 1]]:{{.*}}error: {{.*}}Coin does not implement the trait Deck<Int>
act draft_coin -> DraftCoin = draft<Coin>

#--- missing.rl
trait<Value, T> Deck:
    fun draw(T deck) -> Value

# CHECK: missing.rl:[[# @LINE + 1]]:1: error: the trait Deck needs 1 argument, write it as Deck<Value> T
fun<Deck T> take(T deck) -> Int:
    return 0

#--- missing_act.rl
trait<Key, Value, T> Map:
    fun find(T map, Key key) -> Value

# CHECK: missing_act.rl:[[# @LINE + 1]]:1: error: the trait Map needs 2 arguments, write it as Map<Key, Value> T
act<Map T> search(frm T map) -> Search:
    act pick()

#--- count.rl
trait<Value, T> Deck:
    fun draw(T deck) -> Value

# CHECK: count.rl:[[# @LINE + 1]]:1: error: Trait explicit instantiation needed 1 arguments, but 2 where provided
fun<Deck<Int, Bool> T> take(T deck) -> Int:
    return 0

#--- none.rl
trait<T> Deck:
    fun draw(T deck) -> Int

# CHECK: none.rl:[[# @LINE + 1]]:1: error: Trait explicit instantiation needed 0 arguments, but 1 where provided
fun<Deck<Int> T> take(T deck) -> Int:
    return 0

#--- parameter.rl
trait<Value, T> Deck:
    fun draw(T deck) -> Value

# CHECK: parameter.rl:[[# @LINE + 1]]:1: error: the arguments of the trait Deck<V> of T cannot be template parameters
fun<V, Deck<V> T> take(T deck) -> Int:
    return 0

#--- class.rl
trait<Value, T> Deck:
    fun draw(T deck) -> Value

# CHECK: class.rl:[[# @LINE + 1]]:1: error: the trait Deck of T has parameters, only traits without parameters can be used in a class
cls<Deck T> Table:
    T deck

#--- class_arguments.rl
trait<Value, T> Deck:
    fun draw(T deck) -> Value

# CHECK: class_arguments.rl:[[# @LINE + 1]]:1: error: the trait Deck of T has parameters, only traits without parameters can be used in a class
cls<Deck<Int> T> Table:
    T deck

#--- not_trait.rl
cls<T> Box:
    T content

# CHECK: not_trait.rl:[[# @LINE + 1]]:1: error: Box is not a trait, it cannot constrain template parameter T
fun<Box<Int> T> take(T deck) -> Int:
    return 0

#--- result.rl
trait<Value, T> Deck:
    fun draw(T deck) -> Value

fun<Deck<Int> T> take(T deck) -> Bool:
    # CHECK: result.rl:[[# @LINE + 1]]:{{.*}}error
    return deck.draw()

fun main() -> Int:
    return 0
