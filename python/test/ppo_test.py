import math

import pytest

th = pytest.importorskip("torch")
np = pytest.importorskip("numpy")

from ml.ppo.env import GameSpec
from ml.ppo.model import MASKED_LOGIT, PolicyValueNet
from ml.ppo.train import compute_gae, outcome


def transition(reward, value, next_value, done=False, end=None):
    return {
        "reward": reward,
        "value": value,
        "next_value": next_value,
        "done": float(done),
        "end": float(done if end is None else end),
    }


def test_gae_matches_hand_computation():
    gamma, lam = 0.9, 0.5
    stream = [
        transition(0.0, 0.2, 0.4),
        transition(1.0, 0.4, 0.0, done=True),
    ]
    compute_gae(stream, gamma, lam)
    last = 1.0 - 0.4
    first = (0.0 + gamma * 0.4 - 0.2) + gamma * lam * last
    assert stream[1]["adv"] == pytest.approx(last)
    assert stream[0]["adv"] == pytest.approx(first)
    assert stream[0]["ret"] == pytest.approx(first + 0.2)


def test_gae_does_not_cross_episodes():
    stream = [
        transition(-1.0, 0.0, 0.0, done=True),
        transition(5.0, 0.0, 0.0, done=True),
    ]
    compute_gae(stream, 0.99, 0.95)
    assert stream[0]["adv"] == pytest.approx(-1.0)


def test_truncation_bootstraps_but_ends_the_chain():
    stream = [
        transition(0.0, 1.0, 1.0, done=False, end=True),
        transition(10.0, 0.0, 0.0, done=True),
    ]
    compute_gae(stream, 0.5, 1.0)
    assert stream[0]["adv"] == pytest.approx(0.5 * 1.0 - 1.0)


def test_outcome():
    assert outcome(np.array([1.0, -1.0]), 0) == 1.0
    assert outcome(np.array([1.0, -1.0]), 1) == 0.0
    assert outcome(np.array([0.0, 0.0]), 1) == 0.5
    assert math.isnan(outcome(np.array([3.0]), 0))


@pytest.mark.parametrize("head", ["group", "shared"])
def test_logits_respect_groups_and_masks(head):
    spec = GameSpec(obs_size=4, num_players=2, group_sizes=(3, 1, 2))
    net = PolicyValueNet(spec, hidden=8, layers=2, action_head=head)
    obs = th.randn(3, spec.feature_size)
    group = th.tensor([0, 1, 2])
    mask = th.tensor(
        [[True, False, True], [True, False, False], [False, True, False]]
    )
    dist, value = net(obs, group, mask)
    assert value.shape == (3,)
    probs = dist.probs.detach()
    assert th.allclose(probs.sum(-1), th.ones(3))
    assert th.all(probs[~mask] == 0)
    assert probs[1, 0] == pytest.approx(1.0)
    assert probs[2, 1] == pytest.approx(1.0)


def test_group_heads_are_independent():
    spec = GameSpec(obs_size=2, num_players=1, group_sizes=(2, 2))
    net = PolicyValueNet(spec, hidden=4, layers=1)
    with th.no_grad():
        net.pi_head.weight.zero_()
        net.pi_head.bias.copy_(th.tensor([5.0, 0.0, 0.0, 5.0]))
    obs = th.zeros(2, spec.feature_size)
    mask = th.ones(2, 2, dtype=th.bool)
    logits = net.logits(obs, th.tensor([0, 1]), mask)
    assert logits[0].argmax() == 0
    assert logits[1].argmax() == 1
    assert logits.max() > MASKED_LOGIT


def test_checkpoint_round_trip(tmp_path):
    spec = GameSpec(obs_size=3, num_players=2, group_sizes=(4,))
    net = PolicyValueNet(spec, hidden=16, layers=3, action_head="shared")
    path = tmp_path / "net.pt"
    net.save(path)
    loaded = PolicyValueNet.load(path, spec)
    obs = th.randn(2, spec.feature_size)
    group = th.zeros(2, dtype=th.long)
    mask = th.ones(2, 4, dtype=th.bool)
    assert th.allclose(net.logits(obs, group, mask), loaded.logits(obs, group, mask))
    other = GameSpec(obs_size=3, num_players=2, group_sizes=(5,))
    with pytest.raises(ValueError):
        PolicyValueNet.load(path, other)
