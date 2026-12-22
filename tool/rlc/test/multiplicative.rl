# RUN: rlc %s -i %stdlib -o %t
# RUN: %t%exeext

fun main() -> Int:
    assert(29 * 6 * 4 == (29 * 6) * 4, "* then *")
    assert(29 * 6 / 4 == (29 * 6) / 4, "* then /")
    assert(29 * 6 % 4 == (29 * 6) % 4, "* then %")
    assert(29 / 6 * 4 == (29 / 6) * 4, "/ then *")
    assert(29 / 6 / 4 == (29 / 6) / 4, "/ then /")
    assert(29 / 6 % 4 == (29 / 6) % 4, "/ then %")
    assert(29 % 6 * 4 == (29 % 6) * 4, "% then *")
    assert(29 % 6 / 4 == (29 % 6) / 4, "% then /")
    assert(29 % 6 % 4 == (29 % 6) % 4, "% then %")
    assert(24 / (6 / 2) == 8, "explicit grouping")
    return 0
