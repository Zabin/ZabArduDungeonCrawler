#!/usr/bin/env python3
"""Turn build/mc/report.json (tools/mc_report.py) into the data files of the
Monte Carlo playtest dashboard: {rows, meta} JSON in build/mc/dash/.

Usage: mc_dashboard.py build/mc
"""
import json
import os
import sys

OUT = sys.argv[1] if len(sys.argv) > 1 else "build/mc"
DASH = os.path.join(OUT, "dash")
CODE = open(__file__).read()
SRC = "build/mc/report.json from tools/mc_run.sh (test/montecarlo.cpp, tools/mc_report.py)"

VARIANT_LABEL = {
    "base": "As shipped",
    "hp50": "Enemies 1-2 hits",
    "hp50_boss50": "Enemies 1-2 hits, Warden half HP",
    "hp50_more2": "Enemies 1-2 hits, +2 per room",
    "hp50_dmg150": "Enemies 1-2 hits, 1.5x damage",
    "boss50": "Warden half HP",
    "stagger150": "Warden dazed 2.5 s (was 1.5 s)",
}
CAUSE_LABEL = {
    "warden_charge": "Warden charge", "warden_touch": "Warden touch", "warden_fan": "Warden sparks",
    "warden_slam": "Warden slam", "spark": "Enemy spark", "clinker": "Clinker", "cinderling": "Cinderling",
    "emberwing": "Emberwing", "flicker": "Flicker", "ashmaw": "Ashmaw", "own_bomb": "Own bomb",
    "unknown": "Unclear",
}


def write(name, rows):
    meta = [{"label": "mc_dashboard.py", "value": CODE, "type": "code", "lang": "python"},
            {"label": "Input", "value": SRC}]
    json.dump({"rows": rows, "meta": meta}, open(os.path.join(DASH, name + ".json"), "w"))


def main():
    rep = json.load(open(os.path.join(OUT, "report.json")))
    os.makedirs(DASH, exist_ok=True)
    summary, survival, causes, pacing = [], [], [], []
    for key, r in sorted(rep.items()):
        if r["policy"] == "immortal":
            for d, m in r["minutes_median"].items():
                pacing.append({"dungeon": int(d), "minutes": m, "hits": r["hits_per_dungeon"][d]})
            continue
        label = VARIANT_LABEL.get(r["variant"], r["variant"])
        summary.append({
            "config": key, "experiment": r["experiment"], "variant": label, "bot": r["bot"],
            "build": r["build"], "policy": r["policy"], "runs": r["runs"],
            "depth_p10": r["depth_p10"], "depth_median": r["depth_median"], "depth_p90": r["depth_p90"],
            "depth_mean": r["depth_mean"], "warden_pct": round(100 * r["boss_death_share"]),
            "stuck_pct": round(100 * r["stuck_per_dungeon"], 1), "minutes_d3": r["minutes_median"].get("3"),
        })
        if r["experiment"] == "A":
            for k, s in enumerate(r["survival"][:20]):
                survival.append({"variant": label, "bot": r["bot"], "dungeon": k + 1, "pct": round(100 * s, 1)})
            dead = sum(r["causes"].values())
            for c, v in r["causes"].items():
                causes.append({"variant": label, "bot": r["bot"], "cause": CAUSE_LABEL.get(c, c),
                               "pct": round(100 * v / dead, 1)})
    write("summary", summary)
    write("survival", survival)
    write("causes", causes)
    write("pacing", sorted(pacing, key=lambda p: p["dungeon"]))
    print("wrote", DASH)


if __name__ == "__main__":
    main()
