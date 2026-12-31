# entry.show

`rlc GAME.rl --interpret=show` prints the first screen of the interface of a game as
text, with what each click does.

```rlc
import entry.show
```

It also imports [`collections.vector`](../collections/vector.md), [`string`](../string.md), [`ui.interface`](../ui/interface.md), [`ui.play`](../ui/play.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/entry/show.rl)

## Functions

```rlc
fun<G, A, Groups, Any> show(G game, A any, Groups groups, Any validators) -> String
```

Returns the first screen, as somebody sees it who only knows what everyone knows.
