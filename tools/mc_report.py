#!/usr/bin/env python3
"""Summarise the Monte Carlo playtest CSVs (tools/mc_run.sh) into
build/mc/report.md and build/mc/report.json.

Usage: mc_report.py build/mc
"""
import collections
import csv
import glob
import json
import os
import statistics
import sys

OUT = sys.argv[1] if len(sys.argv) > 1 else "build/mc"
MAX_N = 30   # dungeons shown in the survival curves


def pct(xs, p):
    xs = sorted(xs)
    return xs[min(len(xs) - 1, int(len(xs) * p))] if xs else 0


def load(prefix):
    runs = list(csv.DictReader(open(prefix + ".runs.csv")))
    dungeons = list(csv.DictReader(open(prefix + ".dungeons.csv")))
    return runs, dungeons


def summarise(runs, dungeons):
    depth = [int(r["depth"]) for r in runs]
    n = len(runs)
    # Survival: the share of runs that reached dungeon k (started it).
    survival = [sum(d >= k for d in depth) / n for k in range(1, MAX_N + 1)]
    attempts = collections.Counter(int(d["dungeon"]) for d in dungeons)
    deaths = collections.Counter(int(d["dungeon"]) for d in dungeons if d["end"] == "dead")
    stuck = sum(d["end"] == "stuck" for d in dungeons)
    dead = [d for d in dungeons if d["end"] == "dead"]
    causes = collections.Counter(d["cause"] for d in dead)
    boss_deaths = sum(c.startswith("warden") for c in (d["cause"] for d in dead))
    done = [d for d in dungeons if d["end"] == "next"]
    minutes = {}
    hits = {}
    for k in sorted(set(int(d["dungeon"]) for d in done)):
        rows = [d for d in done if int(d["dungeon"]) == k]
        if len(rows) >= 20:
            minutes[k] = round(statistics.median(int(d["frames"]) for d in rows) / 3600, 2)
            hits[k] = round(statistics.mean(int(d["hits"]) for d in rows), 1)
    return {
        "runs": n,
        "depth_p10": pct(depth, 0.1), "depth_median": pct(depth, 0.5), "depth_p90": pct(depth, 0.9),
        "depth_mean": round(statistics.mean(depth), 2),
        "survival": [round(s, 4) for s in survival],
        "death_rate": {k: round(deaths[k] / attempts[k], 3) for k in sorted(attempts) if attempts[k] >= 20},
        "stuck_per_dungeon": round(stuck / max(1, len(dungeons)), 4),
        "unsticks_per_dungeon": round(sum(int(d["unsticks"]) for d in dungeons) / max(1, len(dungeons)), 2),
        "causes": dict(causes.most_common()),
        "boss_death_share": round(boss_deaths / max(1, len(dead)), 3),
        "minutes_median": minutes,
        "hits_per_dungeon": hits,
        "full_clear_rate": round(sum(d["full"] == "1" for d in done) / max(1, len(done)), 3),
        "kills_per_dungeon": round(statistics.mean(int(d["kills"]) for d in dungeons), 1) if dungeons else 0,
        "rooms_mean": round(statistics.mean(int(d["rooms"]) for d in dungeons), 1) if dungeons else 0,
    }


def main():
    results = {}
    for f in sorted(glob.glob(os.path.join(OUT, "*.runs.csv"))):
        prefix = f[: -len(".runs.csv")]
        name = os.path.basename(prefix)
        exp, variant, bot, build, policy = name.split("__")
        runs, dungeons = load(prefix)
        if not runs:
            continue
        s = summarise(runs, dungeons)
        s.update(experiment=exp, variant=variant, bot=bot, build=build, policy=policy)
        results[name] = s
    json.dump(results, open(os.path.join(OUT, "report.json"), "w"), indent=1)

    lines = ["# Emberdeep Monte Carlo playtest", ""]
    lines.append("Bots play seeded runs through the real game code (test/montecarlo.cpp).")
    lines.append("Depth = the dungeon a run ended in. Stuck = dungeons the bot could not finish in 12 minutes.")
    lines.append("")
    titles = {
        "A": "A. Difficulty curve per bot (even build, clearing rooms)",
        "B": "B. 1-2 hit enemies made dangerous again (average bot)",
        "C": "C. Stat builds (average bot, game as shipped)",
        "D": "D. Rushing to the boss (average bot)",
        "E": "E. The Warden (average bot)",
        "F": "F. Maps and pacing (an unkillable expert)",
    }
    for exp, title in titles.items():
        rows = [r for r in results.values() if r["experiment"] == exp]
        if not rows:
            continue
        lines += ["## " + title, ""]
        if exp == "F":
            r = rows[0]
            lines.append("| Dungeon | Minutes (median) | Hits taken |")
            lines.append("|---|---|---|")
            for k, m in r["minutes_median"].items():
                lines.append(f"| {k} | {m} | {r['hits_per_dungeon'][k]} |")
            lines.append("")
            lines.append(f"Stuck per dungeon: {r['stuck_per_dungeon']:.2%}; bot unsticks per dungeon: "
                         f"{r['unsticks_per_dungeon']}; rooms per dungeon: {r['rooms_mean']}.")
            lines.append("")
            continue
        lines.append("| Variant | Bot | Build | Policy | Depth p10 / median / p90 | Mean | Warden share of deaths | "
                     "Top causes | Min per dungeon (D1, D3, D5) | Stuck |")
        lines.append("|---|---|---|---|---|---|---|---|---|---|")
        for r in sorted(rows, key=lambda r: (r["variant"], r["bot"], r["build"])):
            top = ", ".join(f"{c} {v}" for c, v in list(r["causes"].items())[:3])
            mins = ", ".join(str(r["minutes_median"].get(k, "-")) for k in (1, 3, 5))
            lines.append(f"| {r['variant']} | {r['bot']} | {r['build']} | {r['policy']} | "
                         f"{r['depth_p10']} / {r['depth_median']} / {r['depth_p90']} | {r['depth_mean']} | "
                         f"{r['boss_death_share']:.0%} | {top} | {mins} | {r['stuck_per_dungeon']:.1%} |")
        lines.append("")
    open(os.path.join(OUT, "report.md"), "w").write("\n".join(lines) + "\n")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
