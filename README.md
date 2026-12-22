# Rulebook (RLC)

Rulebook is a compiled language for interactive systems. Write the steps of a turn in order. At each action statement, the program waits for input. A game client or a training loop can check which moves are legal and submit the next move.

| Goal | Start here | Next step |
| --- | --- | --- |
| Build a game | [Language tour](docs/sphinx_doc/language_tour.md) | [Generate a game interface](docs/pygame_ui.md) |
| Train an agent | [Build a reinforcement learning environment](docs/sphinx_doc/tutorial.md) | [Connect a Python training loop](docs/sphinx_doc/gym_tutorial.md) |

## Run your first program

Install the compiler in an active Python virtual environment. For the bundled training tools, use `rl_language` in place of `rl_language_core`.

```bash
python -m pip install rl_language_core
```

Save this as `hello.rl`.

```rlc
import serialization.print

fun main() -> Int:
    print("Hello, Rulebook!")
    return 0
```

Compile and run it from the same directory on Linux or macOS.

```bash
rlc hello.rl -o hello
./hello
```

## Documentation

[Documentation site](https://rl-language.github.io) · [Language reference](docs/sphinx_doc/language-reference.md) · [Build and test from source](docs/sphinx_doc/building.md) · [Documentation and design notes](docs/README.md)

[Twitter](https://twitter.com/RulebookL3873) · [YouTube](https://www.youtube.com/watch?v=tMnBo3TGIbU) · [Email](mailto:massimo.fioravanti@polimi.it)

![RLC Logo](./imgs/RLC_logo.png)

## License

See [LICENSE.TXT](LICENSE.TXT) for the license terms.
