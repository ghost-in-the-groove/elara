# SPDX-License-Identifier: AGPL-3.0-or-later
"""Writes .nam files of each standard Neural Amp Modeler architecture with
random weights, for nam_bench. Processor and memory cost depend on the
architecture, not on what the weights learnt, so these cost what a real
capture of the same size costs; they do not sound like an amp.

Architectures, as the trainer (neural-amp-modeler) defines them:
- nano, feather, lite, standard: the WaveNet presets of trainer v0.12.3
  (nam/train/core.py, get_wavenet_config), the "A1" models;
- a2-lite, a2-full: the two submodels of trainer v0.13.0's packed model
  (nam/train/_resources/config_model_packed.json), written in the fields of
  NeuralAmpModelerCore's example_models/A2.nam;
- a2: both in one SlimmableContainer, as trainer v0.13.0 exports an A2
  capture (Lite up to size 0.5, Full above).

Usage: py make_models.py OUTPUT_FOLDER
"""

import json
import random
import struct
import sys
from pathlib import Path

A1_DILATIONS = [1, 2, 4, 8, 16, 32, 64, 128, 256, 512]
SHORT_FIRST = [1, 2, 4, 8, 16, 32, 64]
LONG_SECOND = [128, 256, 512, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512]

# name: (first array channels, head size, dilations), (second ..., dilations)
A1 = {
    "standard": ((16, 8, A1_DILATIONS), (8, A1_DILATIONS)),
    "lite": ((12, 6, SHORT_FIRST), (6, LONG_SECOND)),
    "feather": ((8, 4, SHORT_FIRST), (4, LONG_SECOND)),
    "nano": ((4, 2, SHORT_FIRST), (2, LONG_SECOND)),
}

A2_KERNELS = [6] * 14 + [15, 15] + [6] * 7
A2_DILATIONS = [1, 3, 7, 17, 41, 101, 239] * 2 + [1, 13] + [1, 3, 7, 17, 41, 101, 239]
A2_HEAD_KERNEL = 16


def weights(count: int, rng: random.Random) -> list[float]:
    # Float32 values written as Python floats, as the trainer writes them,
    # so the files are as large as real captures.
    return [struct.unpack("f", struct.pack("f", rng.uniform(-0.2, 0.2)))[0] for _ in range(count)]


def a1_layer_array(input_size, channels, head_size, dilations, head_bias):
    count = input_size * channels  # rechannel, no bias
    for _ in dilations:
        count += 3 * channels * channels + channels  # dilated convolution
        count += channels  # input mixin, no bias
        count += channels * channels + channels  # 1x1
    count += channels * head_size + (head_size if head_bias else 0)
    config = {
        "input_size": input_size, "condition_size": 1, "head_size": head_size,
        "channels": channels, "kernel_size": 3, "dilations": dilations,
        "activation": "Tanh", "gated": False, "head_bias": head_bias,
    }
    return config, count


def a1_model(name: str, rng: random.Random) -> dict:
    (c1, h1, d1), (c2, d2) = A1[name]
    first, n1 = a1_layer_array(1, c1, h1, d1, False)
    second, n2 = a1_layer_array(c1, c2, 1, d2, True)
    return {
        "version": "0.5.0", "architecture": "WaveNet", "metadata": {},
        "config": {"layers": [first, second], "head": None, "head_scale": 0.02},
        "weights": weights(n1 + n2 + 1, rng), "sample_rate": 48000,
    }


def a2_model(channels: int, rng: random.Random) -> dict:
    count = channels  # rechannel
    for kernel in A2_KERNELS:
        count += kernel * channels * channels + channels  # dilated convolution
        count += channels  # input mixin
        count += channels * channels + channels  # layer 1x1
    count += A2_HEAD_KERNEL * channels + 1  # head
    count += 1  # head scale
    film = {"active": False, "shift": True, "groups": 1}
    layer = {
        "input_size": 1, "condition_size": 1,
        "head": {"out_channels": 1, "kernel_size": A2_HEAD_KERNEL, "bias": True},
        "channels": channels, "kernel_sizes": A2_KERNELS, "dilations": A2_DILATIONS,
        "activation": [{"type": "LeakyReLU", "negative_slope": 0.01}] * len(A2_KERNELS),
        "bottleneck": channels,
        "head1x1": {"active": False, "out_channels": 1, "groups": 1},
        "layer1x1": {"active": True, "groups": 1},
        "groups_input": 1, "groups_input_mixin": 1,
        **{key: film for key in (
            "conv_pre_film", "conv_post_film", "input_mixin_pre_film", "input_mixin_post_film",
            "activation_pre_film", "activation_post_film", "layer1x1_post_film", "head1x1_post_film")},
        "gating_mode": ["none"] * len(A2_KERNELS),
        "secondary_activation": [None] * len(A2_KERNELS),
        "slimmable": None,
    }
    return {
        "version": "0.7.0", "architecture": "WaveNet", "metadata": {},
        "config": {"layers": [layer], "head": None, "head_scale": 0.01},
        "weights": weights(count, rng), "sample_rate": 48000,
    }


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    rng = random.Random(2026)
    models = {name: a1_model(name, rng) for name in ("nano", "feather", "lite", "standard")}
    models["a2-lite"] = a2_model(3, rng)
    models["a2-full"] = a2_model(8, rng)
    models["a2"] = {
        "version": "0.7.0", "architecture": "SlimmableContainer", "metadata": {},
        "config": {"submodels": [
            {"max_value": 0.5, "model": models["a2-lite"]},
            {"max_value": 1.0, "model": models["a2-full"]},
        ]},
        "weights": [], "sample_rate": 48000,
    }
    for name, model in models.items():
        path = out / f"{name}.nam"
        path.write_text(json.dumps(model), encoding="utf-8")
        count = len(model["weights"]) or sum(len(s["model"]["weights"]) for s in model["config"]["submodels"])
        print(f"{path.name}: {count} weights, {path.stat().st_size} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
