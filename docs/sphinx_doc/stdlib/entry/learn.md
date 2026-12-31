# entry.learn

What Python and JavaScript need of a game, to train on it and to show it.
`rlc-learn`, `rlc-play` and the other tools ask for it by themselves. When a
program is compiled by hand, `--entry=learn` adds it.

```rlc
import entry.learn
```

It also imports [`action`](../action.md), [`algorithms.equal`](../algorithms/equal.md), [`observation`](../observation.md), [`random_action`](../random_action.md), [`serialization.print`](../serialization/print.md), [`serialization.to_byte_vector`](../serialization/to_byte_vector.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/learn.rl)

## Functions

```rlc
fun<G, A, Groups, Any> learn(G game, A variant, Groups groups, Any validators)
```

Uses every function that Python and JavaScript need, so that they are part
of the program and can be called. It is not meant to run.

```rlc
fun<Groups, Any> policy_action_tables(Groups groups, Any variant) -> Vector<Vector<Any>>
```

Returns the candidate actions of each resumption group, which are the
choices that a network has when the game waits there. The actions are those
that `enumerate` returns for `AnyGameAction`, without the ones that cannot be
listed, for which there is `actions_made_of_bytes`.
