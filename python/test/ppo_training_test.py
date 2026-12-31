"""Small deterministic training problems, independent of the native compiler."""
from dataclasses import replace
from types import SimpleNamespace

import pytest

th = pytest.importorskip("torch")
np = pytest.importorskip("numpy")

from ml.ppo import env, train
from ml.ppo.search import run_search


class TinyGame(env.GameEnv):
    """Reward action 1. Alternate seats and draw a random initial observation."""

    def __init__(self, program, seed=None):
        self.program = program
        self.spec = program.spec
        self.rng = np.random.default_rng(seed)
        self.reset()

    def reset(self):
        self.initial_rng = self.rng.bit_generator.state
        self.start = self.rng.random()
        self.moves = []
        self.length = 0

    def observe(self, player):
        return np.full(self.spec.feature_size, self.start + self.length, np.float32)

    def is_done(self):
        return self.length == self.program.horizon

    def step(self, index):
        assert self.length < 20, "episode limit was ignored"
        self.moves.append(index)
        self.length += 1

    def current_player(self):
        return self.length % self.spec.num_players

    def score(self, player):
        return float(sum(self.moves[player::self.spec.num_players]))

    def scores(self):
        return np.array([self.score(i) for i in range(self.spec.num_players)])

    def group(self):
        return 0

    def mask(self):
        return np.ones(2, dtype=bool)


@pytest.fixture
def game(monkeypatch):
    monkeypatch.setattr(train, "GameEnv", TinyGame)
    monkeypatch.setattr(env, "GameEnv", TinyGame)
    monkeypatch.setattr(env.GameSpec, "from_program", staticmethod(lambda p: p.spec))
    threads = th.get_num_threads()
    th.set_num_threads(1)
    with th.random.fork_rng(devices=[]):
        yield SimpleNamespace(spec=env.GameSpec(1, 2, (2,)), horizon=5)
    th.set_num_threads(threads)


def config(**kwargs):
    return train.Config(device="cpu", hidden=16, layers=1, envs=4, steps_per_env=8,
                        epochs=2, minibatches=2, total_steps=256, **kwargs)


@pytest.mark.parametrize("seed", [0, 7])
def test_learns_rewarding_action(game, seed):
    game.spec = env.GameSpec(1, 1, (2,))
    game.horizon = 1
    trainer = train.Trainer(game, config(output="", seed=seed, lr=0.03, eval_interval=0))
    trainer.train()
    scores = trainer.run_evaluation()
    assert scores["eval/vs_random_learner_score"] >= 0.9
    assert scores["eval/random_policy_score"] < 0.7


def test_opponent_limit_and_bootstrap(game, monkeypatch):
    game.horizon = 100
    trainer = train.Trainer(game, config(output="", max_episode_length=2))
    trainer.assignments = [train.Assignment(0, "random") for _ in trainer.envs]
    start = trainer.envs[0].start
    monkeypatch.setattr(trainer.net, "value", lambda obs, group: obs[:, 0])
    trainer.collect()
    first = trainer.streams[0, 0][0]
    assert first["next_value"] == pytest.approx(start + 2)
    assert first["end"] and not first["done"]
    assert all(ep["length"] == 2 for ep in trainer.episodes)
    assert 0 <= trainer.evaluate(trainer.random_agent, 17)["win_rate"] <= 1


def test_resume_and_evaluation_preserve_training(game, tmp_path):
    cfg = config(output=str(tmp_path / "net"), league_ratio=0.8, snapshot_interval=1,
                 pool_size=1, eval_interval=0, save_interval=0)
    trainer = train.Trainer(game, cfg)
    trainer._snapshot()
    trainer.collect()
    trainer.update(trainer._batch())
    trainer.updates += 1
    trainer._snapshot()
    trainer.save()
    (tmp_path / "net").rename(tmp_path / "saved")
    expected = trainer.train().state_dict()
    resumed = train.Trainer(game, replace(cfg, resume=str(tmp_path / "saved"),
                                          eval_interval=1, eval_games=5))
    actual = resumed.train().state_dict()
    assert trainer.updates == resumed.updates
    for name in expected:
        assert th.equal(actual[name], expected[name]), name


def test_search_rejects_stale_results(game, tmp_path):
    wrapper = tmp_path / "wrapper.py"
    wrapper.write_text("game")
    game.module_path = str(wrapper)
    game.action = "play"
    library = tmp_path / "lib.so"
    library.write_bytes(b"first")

    def search(base=config(), metric="auto"):
        return run_search(game, {}, base, tmp_path, seeds=0, metric=metric)

    assert search() == search() == []
    with pytest.raises(ValueError, match="settings"):
        search(config(lr=0.01))
    with pytest.raises(ValueError, match="settings"):
        search(metric="random")
    library.write_bytes(b"second")
    with pytest.raises(ValueError, match="settings"):
        search()
