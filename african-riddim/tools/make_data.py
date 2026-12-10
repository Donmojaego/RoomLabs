#!/usr/bin/env python3
"""Écrit ui/assets/data.js : pays, villes, instruments, banques, ancres sur chaque carte (depuis map.json)."""
import json, os, re, sys
import numpy as np
sys.path.insert(0, os.path.dirname(__file__)); from countries import C; from catalog import CITIES, GENERAL, FUSION, FAMILY
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
meta = json.load(open(os.path.join(ROOT, "ui", "assets", "map.json"), encoding="utf-8"))
src = open(os.path.join(ROOT, "source", "engine", "Instruments.h"), encoding="utf-8").read()
rows = re.findall(r'^ \{ "([^"]+)", "([^"]+)", "([^"]+)", Cat::(\w+), Model::(\w+)', src, re.M)
idx = {r[0]: k for k, r in enumerate(rows)}
CATN = {"Cordes": "Cordes", "Percussions": "Percussions", "Lamellophones": "Lamellophones", "Vents": "Vents", "Claviers": "Claviers"}
# illustrations 54..86 : les 33 familles fournies le 03/12 (assets_src/03_Instruments_33_Familles, même ordre)
FAMIMG = {f: 54 + i for i, f in enumerate(['vuvu', 'qraqeb', 'sitar', 'nyanga', 'gtr_el', 'logdrum', 'piano_cd', 'orgue', 'lead', 'brass_syn', 'bass_syn', 'bass_el', 'djembe_syn', 'trumpet_syn', 'kal_ke', 'nyunga', 'slit', 'darbuka_s', 'bendir_s', 'conga_s', 'sax_s', 'marimba_s', 'shaker_s', 'gtr_ac_t', 'uke_t', 'udu_t', 'flute_t', 'tabla_t', 'b808_t', 'synth_t', 'steel_t', 'percu_t', 'keys_t'])}
insts = []
for k, (iid, origin, name, cat, model) in enumerate(rows):
    fam = FAMILY.get(iid, iid)
    img = k if k < 54 else (idx[fam] if fam in idx and idx[fam] < 54 else FAMIMG.get(fam, -1))
    bank = None if model != "Sample" else ("test" if iid.endswith(("_t", "_arab")) else "cc0")
    insts.append({"i": k, "id": iid, "name": name, "origin": origin, "cat": CATN[cat], "smp": bank, "img": img, "fam": fam})
data = {"mapPlace": meta["mapPlace"], "countries": [], "anchors": {k: v["anchors"] for k, v in meta["maps"].items()}, "insts": insts,
        "fusion": [idx[k] for k in FUSION], "cityPos": {}}
# lon/lat -> carte : transformation affine retrouvée à partir des ancres des pays (même calcul que prepare_assets)
for lay, m in meta["maps"].items():
    A = np.array([[c[7], c[8], 1] for c in C]); P = np.array([m["anchors"][c[0]][:2] for c in C])
    cx = np.linalg.lstsq(A, P[:, 0], rcond=None)[0]; cy = np.linalg.lstsq(A, P[:, 1], rcond=None)[0]
    data["cityPos"][lay] = {c[0]: [[round(float(np.dot([lon, lat, 1], cx)), 1), round(float(np.dot([lon, lat, 1], cy)), 1)] for (_, lat, lon, _) in CITIES[c[0]]] for c in C}
for i, c in enumerate(C):
    cities = [{"name": n, "inst": [idx[k] for k in ks]} for (n, lat, lon, ks) in CITIES[c[0]]]
    allk = []
    for (_, _, _, ks) in CITIES[c[0]]: allk += ks
    allk += GENERAL.get(c[0], [])
    seen = []; [seen.append(idx[k]) for k in allk if idx[k] not in seen]
    data["countries"].append({"i": i, "id": c[0], "name": c[1], "short": c[2], "inst": c[3], "cat": c[6], "cities": cities, "bank": seen})
open(os.path.join(ROOT, "ui", "assets", "data.js"), "w", encoding="utf-8").write("window.AFR_DATA = " + json.dumps(data, ensure_ascii=False, separators=(",", ":")) + ";\n")
print("data.js :", len(C), "pays,", sum(len(CITIES[c[0]]) for c in C), "villes,", len(insts), "instruments")
