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


def test_value_normalization_tracks_targets():
    spec = GameSpec(obs_size=3, num_players=1, group_sizes=(2,))
    net = PolicyValueNet(spec, hidden=8, layers=1)
    a = th.tensor([10.0, 12.0, 14.0])
    b = th.tensor([20.0, 22.0])
    net.update_value_stats(a)
    net.update_value_stats(b)
    both = th.cat([a, b]).double()
    assert float(net.value_mean) == pytest.approx(both.mean().item())
    assert float(net.value_var) == pytest.approx(both.var(unbiased=False).item())
    x = th.tensor([13.0, 21.0])
    assert th.allclose(net.denormalize(net.normalize(x)), x)
    obs = th.zeros(1, spec.feature_size)
    group = th.zeros(1, dtype=th.long)
    assert net.value(obs, group).item() == pytest.approx(
        net.normalized_value(obs, group).item() * float(net.value_std())
        + float(net.value_mean),
        rel=1e-5,
    )


def test_checkpoints_without_value_statistics_still_load(tmp_path):
    spec = GameSpec(obs_size=3, num_players=2, group_sizes=(4,))
    net = PolicyValueNet(spec, hidden=8, layers=1)
    data = net.checkpoint()
    for key in ("value_mean", "value_var", "value_count"):
        del data["state_dict"][key]
    path = tmp_path / "old.pt"
    th.save(data, path)
    loaded = PolicyValueNet.load(path, spec)
    assert float(loaded.value_mean) == 0.0 and float(loaded.value_var) == 1.0


def test_temperature_zero_is_greedy():
    spec = GameSpec(obs_size=2, num_players=1, group_sizes=(3,))
    net = PolicyValueNet(spec, hidden=4, layers=1)
    with th.no_grad():
        net.pi_head.weight.zero_()
        net.pi_head.bias.copy_(th.tensor([0.0, 1.0, 0.5]))
    obs = th.zeros(64, spec.feature_size)
    group = th.zeros(64, dtype=th.long)
    mask = th.ones(64, 3, dtype=th.bool)
    action, _, _ = net.act(obs, group, mask, temperature=0)
    assert th.all(action == 1)
    sharp, _, _ = net.act(obs, group, mask, temperature=0.05)
    assert th.all(sharp == 1)


def test_pfsp_prefers_opponents_the_learner_loses_to():
    from ml.ppo.train import pfsp_weights

    weights = pfsp_weights([0.9, 0.5, 0.1])
    assert weights.sum() == pytest.approx(1.0)
    assert weights[2] > weights[1] > weights[0]
    assert np.allclose(pfsp_weights([1.0, 1.0]), [0.5, 0.5])
