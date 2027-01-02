# Random numbers.

import collections.vector

# A generator of random numbers. The same seed always gives the same numbers,
# so a game that holds one can be replayed. Call `set_seed` before using it.
cls RNG:
  Int[4] s

  fun _rotl(Int x, Int k) -> Int:
    return (x << k) | (x >> (64 - k))

  # Returns a number from `min` (inclusive) to `max` (exclusive), all with the
  # same probability.
  fun randint(Int min, Int max) -> Int:
    assert(min < max, "min cannot be greater or equal than max")
    let int_max = 0x0fffffffffffffff
    let span = max - min

    let limit = int_max - (int_max % span)
    let r = self.next() & int_max
    while r >= limit:
      r = self.next() & int_max
    return min + (r % span)

  # moves `value` to the next state of the generator of the seeds
  fun _splitmax(Int value) -> Int:
    value = value + 0x9e3779b97f4a7c15
    let z = value
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9
    z = (z ^ (z >> 27)) * 0x94d049bb133111eb
    return z ^ (z >> 31)

  # Starts again from a seed.
  fun set_seed(Int new_seed):
    # a copy, since arguments are references
    let state = new_seed
    let i = 0
    while i != 4:
      self.s[i] = self._splitmax(state)
      i = i + 1
    ref s = self.s
    if (s[0] | s[1] | s[2] | s[3]) == 0:
      s[0] = 1

  # Returns the next 64 random bits, which can be a negative number.
  fun next() -> Int:
    ref s = self.s
    let result = self._rotl(s[1] * 5, 7) * 9
    let t = s[1] << 17
    s[2] = s[2] ^ s[0]
    s[3] = s[3] ^ s[1]
    s[1] = s[1] ^ s[2]
    s[0] = s[0] ^ s[3]
    s[2] = s[2] ^ t
    s[3] = self._rotl(s[3], 45)
    return result

  # Generators are not observed.
  fun size_as_observation_tensor() -> Int:
    return 0

  # Writes nothing: knowing the generator would be knowing the future.
  fun write_in_observation_tensor(Int observer_id, Vector<Float> output, Int counter):
    return

# Returns a generator that starts from a seed.
fun make_rng(Int seed) -> RNG:
  let rng : RNG
  rng.set_seed(seed)
  return rng

# Chooses the seed of a generator with 64 actions, one for each bit, so that
# chance is a part of the actions of the game. `rng` is the generator once it
# is done.
act configure_rng() -> ConfigureRNG:
  frm rng : RNG
  frm seed : Int
  frm i : Int
  frm entry : Int
  while i != 64:
    act set_rng_bit(Bool bit)
    seed = seed << 1
    seed = seed | int(bit)
    i = i + 1
  rng.set_seed(seed)

# It is not observed.
fun size_as_observation_tensor(ConfigureRNG obj) -> Int:
  return 0

# Writes nothing.
fun write_in_observation_tensor(ConfigureRNG obj, Int observer_id, Vector<Float> output, Int counter):
  return
