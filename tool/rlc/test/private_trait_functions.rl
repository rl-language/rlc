# RUN: split-file %s %t
# RUN: rlc %t/main.rl -i %t -i %stdlib -o %t/main%exeext
# RUN: %t/main%exeext
# RUN: rlc %t/main.rl -i %t -i %stdlib --interpret
# RUN: not rlc %t/member.rl -i %t -i %stdlib -o %t/bad 2>&1 | FileCheck %s --check-prefix=MEMBER
# RUN: not rlc %t/free.rl -i %t -i %stdlib -o %t/bad 2>&1 | FileCheck %s --check-prefix=FREE

#--- requirement.rl
trait<T> Scored:
    fun _score(T item) -> Int

#--- items.rl
cls Card:
    fun _score() -> Int:
        return 2

cls Token:
    Bool unused

fun _score(Token item) -> Int:
    return 3

#--- main.rl
import requirement
import items

fun<Scored T> score(T item) -> Int:
    return item._score()

fun<T> optional_score(T item) -> Int:
    if item is Scored:
        return _score(item)
    return 0

fun main() -> Int:
    let card : Card
    let token : Token
    if score(card) != 2 or score(token) != 3:
        return 1
    if optional_score(card) != 2 or optional_score(token) != 3:
        return 2
    return 0

#--- member.rl
import requirement
import items

fun main() -> Int:
    let card : Card
    # MEMBER: Could not find matching function _score
    return card._score()

#--- free.rl
import requirement
import items

fun main() -> Int:
    let token : Token
    # FREE: Could not find matching function _score
    return _score(token)
