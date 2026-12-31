"""
Policy and value networks for Rulebook games.

Each decision belongs to a resumption group, and each group has its own
policy table: index 3 in one group and index 3 in another are unrelated
actions. The network therefore receives the group as an input, through a
learned embedding added to the first hidden layer, and by default scores
actions with a separate output head per group. The "shared" head instead
reuses one set of output slots for all groups, which costs less memory when
the game has very many actions.
"""

import math

import numpy as np
import torch as th
from torch import nn
from torch.distributions import Categorical

from .env import GameSpec

MASKED_LOGIT = -1e9


def _layer(in_size, out_size, gain=math.sqrt(2)):
    layer = nn.Linear(in_size, out_size)
    nn.init.orthogonal_(layer.weight, gain)
    nn.init.zeros_(layer.bias)
    return layer


class Trunk(nn.Module):
    """MLP over the observation, conditioned on the resumption group."""

    def __init__(self, in_size, num_groups, hidden, layers):
        super().__init__()
        self.input = _layer(in_size, hidden)
        self.group_embedding = nn.Embedding(max(num_groups, 1), hidden)
        nn.init.normal_(self.group_embedding.weight, std=0.1)
        self.norm = nn.LayerNorm(hidden)
        self.hidden = nn.ModuleList(
            [_layer(hidden, hidden) for _ in range(max(layers - 1, 0))]
        )

    def forward(self, obs, group):
        x = self.input(obs) + self.group_embedding(group)
        x = th.relu(self.norm(x))
        for layer in self.hidden:
            x = th.relu(layer(x))
        return x


class GroupHeads(nn.Module):
    """One linear output head per resumption group, stored as one matrix."""

    def __init__(self, hidden, group_sizes):
        super().__init__()
        sizes = list(group_sizes) or [0]
        self.register_buffer("sizes", th.tensor(sizes, dtype=th.long))
        offsets = np.concatenate([[0], np.cumsum(sizes)[:-1]])
        self.register_buffer("offsets", th.tensor(offsets, dtype=th.long))
        self.max_actions = max(sizes)
        total = int(sum(sizes))
        self.weight = nn.Parameter(th.empty(max(total, 1), hidden))
        nn.init.orthogonal_(self.weight, 0.01)
        self.bias = nn.Parameter(th.zeros(max(total, 1)))

    def forward(self, x, group):
        out = x.new_full((x.shape[0], self.max_actions), MASKED_LOGIT)
        for g in th.unique(group).tolist():
            rows = (group == g).nonzero(as_tuple=True)[0]
            start = int(self.offsets[g])
            size = int(self.sizes[g])
            if size == 0:
                continue
            out[rows, :size] = (
                x[rows] @ self.weight[start : start + size].T
                + self.bias[start : start + size]
            )
        return out


class PolicyValueNet(nn.Module):
    def __init__(self, spec: GameSpec, hidden=0, layers=3, action_head="group"):
        super().__init__()
        assert action_head in ("group", "shared"), action_head
        hidden = hidden or spec.default_hidden
        self.spec = spec
        self.config = {
            "hidden": hidden,
            "layers": layers,
            "action_head": action_head,
        }
        in_size = spec.feature_size
        self.pi_trunk = Trunk(in_size, spec.num_groups, hidden, layers)
        self.v_trunk = Trunk(in_size, spec.num_groups, hidden, layers)
        if action_head == "group":
            self.pi_head = GroupHeads(hidden, spec.group_sizes)
        else:
            self.pi_head = _layer(hidden, max(spec.max_actions, 1), gain=0.01)
        self.v_head = _layer(hidden, 1, gain=1.0)
        # Running statistics of the value targets. The value head predicts
        # normalized values, so its scale does not depend on the game's scores.
        # Mean 0 and variance 1 leave values unchanged.
        self.register_buffer("value_mean", th.zeros((), dtype=th.float64))
        self.register_buffer("value_var", th.ones((), dtype=th.float64))
        self.register_buffer("value_count", th.zeros((), dtype=th.float64))

    def logits(self, obs, group, mask):
        x = self.pi_trunk(obs, group)
        if isinstance(self.pi_head, GroupHeads):
            logits = self.pi_head(x, group)
        else:
            logits = self.pi_head(x)
        return logits.masked_fill(~mask, MASKED_LOGIT)

    def normalized_value(self, obs, group):
        return self.v_head(self.v_trunk(obs, group)).squeeze(-1)

    def value_std(self):
        return self.value_var.clamp(min=1e-4).sqrt()

    def denormalize(self, value):
        return (value * self.value_std() + self.value_mean).to(value.dtype)

    def normalize(self, value):
        return ((value - self.value_mean) / self.value_std()).to(value.dtype)

    @th.no_grad()
    def update_value_stats(self, targets):
        """Merge a batch of value targets into the running statistics."""
        targets = targets.detach().to(th.float64)
        n = targets.numel()
        if n == 0:
            return
        mean = targets.mean()
        var = targets.var(unbiased=False)
        total = self.value_count + n
        delta = mean - self.value_mean
        m2 = self.value_var * self.value_count + var * n
        m2 = m2 + delta**2 * self.value_count * n / total
        self.value_mean.add_(delta * n / total)
        self.value_var.copy_(m2 / total)
        self.value_count.copy_(total)

    def value(self, obs, group):
        return self.denormalize(self.normalized_value(obs, group))

    def forward(self, obs, group, mask):
        return Categorical(logits=self.logits(obs, group, mask)), self.value(obs, group)

    @th.no_grad()
    def act(self, obs, group, mask, greedy=False, temperature=1.0):
        """Sample an action. Temperature below 1 sharpens the policy and 0
        always picks the most likely action."""
        logits = self.logits(obs, group, mask)
        value = self.value(obs, group)
        if greedy or temperature == 0:
            action = logits.argmax(-1)
            dist = Categorical(logits=logits)
        else:
            dist = Categorical(logits=logits / temperature)
            action = dist.sample()
        return action, dist.log_prob(action), value

    # ---- checkpoints -------------------------------------------------------

    def checkpoint(self) -> dict:
        return {
            "format": "rlc-ppo-1",
            "spec": self.spec.to_dict(),
            "config": dict(self.config),
            "state_dict": self.state_dict(),
        }

    def save(self, path):
        th.save(self.checkpoint(), path)

    @staticmethod
    def load(path, spec: GameSpec = None, device="cpu") -> "PolicyValueNet":
        data = th.load(path, map_location="cpu", weights_only=False)
        return PolicyValueNet.from_checkpoint(data, path, spec, device)

    @staticmethod
    def from_checkpoint(data, path, spec, device):
        if not isinstance(data, dict) or data.get("format") != "rlc-ppo-1":
            raise ValueError(
                f"{path} is not a checkpoint written by this version of rlc-learn"
            )
        saved_spec = GameSpec.from_dict(data["spec"])
        if spec is not None and spec != saved_spec:
            raise ValueError(
                f"{path} was trained on a game with a different observation or "
                f"action layout: {saved_spec} != {spec}"
            )
        net = PolicyValueNet(saved_spec, **data["config"])
        missing, unexpected = net.load_state_dict(data["state_dict"], strict=False)
        # Checkpoints from before value normalization lack its statistics.
        # The defaults leave the value unchanged, so they load as they were.
        stats = {"value_mean", "value_var", "value_count"}
        if unexpected or set(missing) - stats:
            raise ValueError(
                f"{path} does not match the network: missing {missing}, "
                f"unexpected {unexpected}"
            )
        return net.to(device)
