#!/usr/bin/env python3
"""
train_model.py  -  Trains the small AI model and exports it for the ESP32-S3.

WHAT THIS SCRIPT DOES (in simple words)
  1. Makes a SYNTHETIC (computer-generated) data set of parked-car situations:
     empty car / sleeping child / moving child / pet / adult, at different
     outside temperatures, sun strength and minutes since the car was locked.
     (You should later replace/extend it with real data logged on the SD card.)
  2. Trains a tiny neural network:  10 inputs -> 16 -> 8 -> 4 outputs
     (outputs = SAFE, CAUTION, WARNING, HAZARD).
  3. Converts the network to 8-bit integers (INT8 quantization).
  4. Writes two C++ header files:
       lib/cabin_core/src/model_data.h     (the model, used by the ESP32 firmware)
       test/host/golden_vectors.h          (test inputs + expected outputs, used by the PC tests)

USAGE
    pip install -r requirements.txt
    python train_model.py                  # uses default settings
    python train_model.py --samples 80000 --seed 7

IMPORTANT: the feature formulas in extract_features() below MUST match
lib/cabin_core/src/feature_extract.cpp exactly.
"""
import argparse
import os
import sys

import numpy as np
from sklearn.model_selection import train_test_split
from sklearn.neural_network import MLPClassifier

NUM_FEATURES = 10
NUM_CLASSES = 4
CLASS_NAMES = ["SAFE", "CAUTION", "WARNING", "HAZARD"]
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
MODEL_HEADER = os.path.join(ROOT, "lib", "cabin_core", "src", "model_data.h")
GOLDEN_HEADER = os.path.join(ROOT, "test", "host", "golden_vectors.h")


# ----------------------------------------------------------------------------
# Part 1: synthetic data
# ----------------------------------------------------------------------------
def make_dataset(n, rng):
    """Creates n random parked-car situations and the 'true' risk label of each."""
    # Who is in the car?  0 none, 1 sleeping child, 2 moving child, 3 pet, 4 adult
    occ = rng.choice(5, size=n, p=[0.30, 0.20, 0.20, 0.15, 0.15])
    present = occ != 0
    still = occ == 1
    t_min = rng.uniform(0, 90, n)                      # minutes since locked

    # Cabin temperature: outside temperature + heating from the sun over time.
    ambient = rng.uniform(12, 48, n)
    sun_gain = rng.uniform(8, 32, n)
    temp = ambient + sun_gain * (1 - np.exp(-t_min / 20.0)) + rng.normal(0, 0.4, n)
    hum = rng.uniform(15, 85, n)

    # CO2: people/pets breathe, the closed cabin slowly fills with CO2.
    rate = np.zeros(n)
    rate[(occ == 1) | (occ == 2)] = rng.uniform(12, 30, np.sum((occ == 1) | (occ == 2)))
    rate[occ == 3] = rng.uniform(8, 20, np.sum(occ == 3))
    rate[occ == 4] = rng.uniform(25, 60, np.sum(occ == 4))
    leak = rng.uniform(0.6, 1.0, n)
    co2 = 420 + rng.uniform(0, 150, n) * (~present) + rate * leak * t_min + rng.normal(0, 30, n)
    co2 = np.clip(co2, 380, 8000)
    slope = rate * leak + rng.normal(0, 10, n)
    slope = np.where(t_min < 1.0, 0.0, slope)          # monitor needs 30 s history
    co2_valid = rng.random(n) < 0.97
    temp_valid = rng.random(n) < 0.99

    # Presence sensors (imperfect, on purpose).
    p_pir = np.select([occ == 0, still, occ == 3], [0.03, 0.08, 0.6], 0.75)
    p_rad = np.select([occ == 0, still, occ == 3], [0.03, 0.70, 0.90], 0.95)
    pir = rng.random(n) < p_pir
    radar = rng.random(n) < p_rad
    dist = np.where(radar, rng.uniform(0.3, 2.5, n), 0.0)

    # Camera: only used when something seems to be inside.
    any_flag = pir | radar | (co2 > 1000)
    vis_valid = any_flag & (rng.random(n) < 0.8)
    moving = (occ == 2) | (occ == 4) | (occ == 3)
    motion = np.where(moving, rng.uniform(5, 30, n), np.where(still, rng.uniform(0, 4, n), rng.uniform(0, 2.5, n)))
    motion = np.clip(motion + rng.normal(0, 0.5, n), 0, 255)
    night = rng.random(n) < 0.35
    bright = np.where(night, rng.uniform(30, 90, n), rng.uniform(80, 200, n))

    # 'True' danger (what the AI should learn). Different from the simple rules:
    # it also depends on how LONG the occupant has been exposed.
    vuln = np.select([occ == 1, occ == 2, occ == 3, occ == 4], [1.5, 1.3, 1.2, 0.8], 0.0)
    danger = vuln * np.maximum(0, temp - 27.0) * (1 + t_min / 10.0)
    label = np.zeros(n, dtype=np.int64)
    label[danger >= 20] = 1
    label[danger >= 50] = 2
    label[danger >= 100] = 3
    label[~present] = 0

    raw = dict(temp=temp, hum=hum, co2=co2, slope=slope, pir=pir, radar=radar, dist=dist,
               vis_valid=vis_valid, motion=motion, bright=bright, t_min=t_min,
               co2_valid=co2_valid, temp_valid=temp_valid)
    return raw, label


def extract_features(r):
    """MUST match lib/cabin_core/src/feature_extract.cpp. Output shape (n, 10), values -1..1."""
    clip = np.clip
    f = np.zeros((len(r["temp"]), NUM_FEATURES), dtype=np.float32)
    f[:, 0] = np.where(r["temp_valid"], clip((r["temp"] - 10.0) / 50.0, 0, 1), 0)
    f[:, 1] = np.where(r["temp_valid"], clip(r["hum"] / 100.0, 0, 1), 0)
    f[:, 2] = np.where(r["co2_valid"], clip((r["co2"] - 400.0) / 4600.0, 0, 1), 0)
    f[:, 3] = clip(r["slope"] / 200.0, -1, 1)
    f[:, 4] = r["pir"].astype(np.float32)
    f[:, 5] = r["radar"].astype(np.float32)
    f[:, 6] = np.where(r["radar"], clip(r["dist"] / 6.0, 0, 1), 0)
    f[:, 7] = np.where(r["vis_valid"], clip(r["motion"] / 64.0, 0, 1), 0)
    f[:, 8] = np.where(r["vis_valid"], clip(r["bright"] / 255.0, 0, 1), 0)
    f[:, 9] = clip(r["t_min"] / 60.0, 0, 1)
    return f


def quantize_features(f):
    """float (-1..1) -> int8, same rounding as feature_extract.cpp (round half up)."""
    x = np.floor(f.astype(np.float32) * np.float32(127.0) + np.float32(0.5))
    return np.clip(x, -127, 127).astype(np.int8)


# ----------------------------------------------------------------------------
# Part 2: INT8 quantization of the trained network
# ----------------------------------------------------------------------------
def quantize_network(mlp, calib_q):
    """Returns a dict with INT8 weights, INT32 biases and the scale factors."""
    Ws = [w.astype(np.float64) for w in mlp.coefs_]       # shape (in, out)
    bs = [b.astype(np.float64) for b in mlp.intercepts_]
    assert len(Ws) == 3, "this exporter expects exactly 2 hidden layers"

    s_in = 1.0 / 127.0
    a = calib_q.astype(np.float64) * s_in                  # what the firmware really feeds in
    layers = []
    s_x = s_in
    for li, (W, b) in enumerate(zip(Ws, bs)):
        sw = max(np.max(np.abs(W)), 1e-8) / 127.0
        Wq = np.clip(np.floor(W / sw + 0.5), -127, 127).astype(np.int8)
        bq = np.floor(b / (s_x * sw) + 0.5).astype(np.int32)
        z = a @ W + b
        last = li == len(Ws) - 1
        if not last:
            a = np.maximum(z, 0)
            s_out = max(np.percentile(a, 99.9), 1e-6) / 127.0
            M = np.float32(s_x * sw / s_out)
            layers.append(dict(Wq=Wq, bq=bq, M=M))
            s_x = s_out
        else:
            layers.append(dict(Wq=Wq, bq=bq, out_scale=np.float32(s_x * sw)))
    return layers


def int_forward(layers, xq):
    """Bit-exact Python copy of lib/cabin_core/src/nn_int8.cpp. xq: (n,10) int8."""
    a = xq.astype(np.int32)
    for i, L in enumerate(layers):
        acc = a @ L["Wq"].astype(np.int32) + L["bq"].astype(np.int32)
        if i < len(layers) - 1:
            v = np.floor(acc.astype(np.float32) * L["M"] + np.float32(0.5))
            a = np.clip(v, 0, 127).astype(np.int32)
        else:
            return acc.astype(np.float32) * L["out_scale"]


# ----------------------------------------------------------------------------
# Part 3: write C++ headers
# ----------------------------------------------------------------------------
def c_array(name, arr, ctype, per_line=12):
    flat = arr.flatten()
    items = [str(int(v)) for v in flat]
    lines = []
    for i in range(0, len(items), per_line):
        lines.append("    " + ", ".join(items[i:i + per_line]))
    return "static const %s %s[%d] = {\n%s\n};\n" % (ctype, name, len(flat), ",\n".join(lines))


def write_model_header(layers):
    n_in = layers[0]["Wq"].shape[0]
    h1 = layers[0]["Wq"].shape[1]
    h2 = layers[1]["Wq"].shape[1]
    n_out = layers[2]["Wq"].shape[1]
    out = []
    out.append("// =============================================================================\n"
               "// model_data.h  -  AUTO-GENERATED by ml/train_model.py.  DO NOT EDIT BY HAND.\n"
               "// INT8 neural network: %d inputs -> %d -> %d -> %d outputs.\n"
               "// Weights are stored row by row: row = one neuron, columns = its input weights.\n"
               "// =============================================================================\n"
               "#pragma once\n#include <stdint.h>\n\nnamespace cabin {\nnamespace model {\n\n" % (n_in, h1, h2, n_out))
    out.append("static const int kIn = %d;\nstatic const int kH1 = %d;\nstatic const int kH2 = %d;\nstatic const int kOut = %d;\n\n"
               % (n_in, h1, h2, n_out))
    for i, L in enumerate(layers):
        out.append(c_array("kW%d" % i, L["Wq"].T.copy(), "int8_t"))   # transpose -> [out][in]
        out.append(c_array("kB%d" % i, L["bq"], "int32_t"))
        if "M" in L:
            out.append("static const float kM%d = %.9gf;   // hidden-layer re-scale factor\n\n" % (i, float(L["M"])))
        else:
            out.append("static const float kOutScale = %.9gf;   // output score scale\n\n" % float(L["out_scale"]))
    out.append("}  // namespace model\n}  // namespace cabin\n")
    with open(MODEL_HEADER, "w") as f:
        f.write("".join(out))


def write_golden_header(xq, logits):
    n = len(xq)
    out = ["// AUTO-GENERATED by ml/train_model.py: test inputs and the outputs Python computed for them.\n"
           "#pragma once\n#include <stdint.h>\n\nstatic const int kGoldenCount = %d;\n" % n]
    out.append("static const int8_t kGoldenInputs[%d][%d] = {\n" % (n, NUM_FEATURES))
    out.append(",\n".join("  {" + ", ".join(str(int(v)) for v in row) + "}" for row in xq))
    out.append("\n};\n")
    out.append("static const float kGoldenLogits[%d][%d] = {\n" % (n, NUM_CLASSES))
    out.append(",\n".join("  {" + ", ".join("%.9gf" % float(v) for v in row) + "}" for row in logits))
    out.append("\n};\n")
    with open(GOLDEN_HEADER, "w") as f:
        f.write("".join(out))


# ----------------------------------------------------------------------------
def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--samples", type=int, default=60000)
    ap.add_argument("--seed", type=int, default=42)
    args = ap.parse_args()
    rng = np.random.default_rng(args.seed)

    print("1/4  Making %d synthetic situations ..." % args.samples)
    raw, y = make_dataset(args.samples, rng)
    X = extract_features(raw)
    Xq = quantize_features(X)
    print("     class counts:", {CLASS_NAMES[i]: int(np.sum(y == i)) for i in range(4)})

    Xtr, Xte, ytr, yte = train_test_split(Xq, y, test_size=0.2, random_state=args.seed, stratify=y)

    print("2/4  Training the neural network ...")
    # The network is trained on the same quantized inputs the firmware will see.
    mlp = MLPClassifier(hidden_layer_sizes=(16, 8), activation="relu", solver="adam",
                        max_iter=400, random_state=args.seed, early_stopping=True,
                        n_iter_no_change=15)
    mlp.fit(Xtr.astype(np.float64) / 127.0, ytr)
    acc_f = mlp.score(Xte.astype(np.float64) / 127.0, yte)
    print("     float accuracy on unseen data: %.3f" % acc_f)

    print("3/4  Converting to INT8 ...")
    layers = quantize_network(mlp, Xtr)
    logits = int_forward(layers, Xte)
    pred = np.argmax(logits, axis=1)
    acc_q = float(np.mean(pred == yte))
    print("     INT8  accuracy on unseen data: %.3f" % acc_q)
    for c in range(NUM_CLASSES):
        m = yte == c
        print("       recall %-8s: %.3f  (%d samples)" % (CLASS_NAMES[c], float(np.mean(pred[m] == c)), int(m.sum())))
    if acc_q < 0.80:
        print("ERROR: INT8 accuracy too low, refusing to export.")
        sys.exit(1)

    print("4/4  Writing headers ...")
    write_model_header(layers)
    gi = rng.choice(len(Xte), size=200, replace=False)
    write_golden_header(Xte[gi], int_forward(layers, Xte[gi]))
    nbytes = sum(L["Wq"].size + 4 * L["bq"].size for L in layers)
    print("     model size: %d bytes of weights" % nbytes)
    print("     wrote", MODEL_HEADER)
    print("     wrote", GOLDEN_HEADER)
    print("Done.")


if __name__ == "__main__":
    main()
