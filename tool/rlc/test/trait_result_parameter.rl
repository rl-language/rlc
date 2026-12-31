# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext

# A trait whose function returns one of its parameters. A template can find that type by
# trying the members of an alternative, and pass on what the function returns.

cls Cat:
    Int age

cls Dog:
    Int age

cls Meow:
    Int volume

cls Bark:
    Int volume

fun sound(Cat cat, Bool loud) -> Meow:
    let result : Meow
    result.volume = 5
    return result

fun sound(Dog dog, Bool loud) -> Bark:
    let result : Bark
    result.volume = 8
    return result

trait<S, G, K> Makes:
    fun sound(K animal, G loud) -> S

using AnySound = Meow | Bark

fun<S> volume(S sound) -> Int:
    if sound is Meow:
        return sound.volume
    if sound is Bark:
        return sound.volume
    return 0

fun<K, G, A> volume_of(K animal, G loud, A any) -> Int:
    for kind of any:
        using Kind = type(kind)
        if animal is Makes<Kind, G>:
            return volume(sound(animal, loud))
    return 0

fun main() -> Int:
    let cat : Cat
    let dog : Dog
    let any : AnySound
    if volume_of(cat, true, any) == 5 and volume_of(dog, true, any) == 8:
        return 0
    return 1
