# Unreleased

## Arithmetic compatibility

Multiplication, division and remainder now group from left to right at the
same precedence. For example, `24 / 6 / 2` evaluates to 2. Through 0.5.1
it evaluated to 8. Write `24 / (6 / 2)` to retain that result. Check mixed
chains in random number calculations, board indexing and scoring before
replaying stored games.
