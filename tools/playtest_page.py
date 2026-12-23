#!/usr/bin/env python3
"""Write the playtest dashboard page, docs/playtest/, from a Monte Carlo batch.

Usage (from the repository root, after tools/mc_run.sh):
    python3 tools/playtest_page.py build/mc

Needs matplotlib. Writes docs/playtest/README.md (the dashboard: key numbers
and charts), docs/playtest/report.md (the full tables, copied from
build/mc/report.md) and the charts beside them.
"""
import json
import os
import shutil
import subprocess
import sys
from datetime import date

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "mc")
OUT = os.path.join(ROOT, "docs", "playtest")
BOTS = ["novice", "average", "expert"]
BUILD_LABEL = {"even": "even (all four)", "str": "Strength only", "dex": "Dexterity only",
               "vit": "Vitality only", "grd": "Guard only", "tank": "Vitality + Guard",
               "bruiser": "Strength + Vitality", "nodex": "all but Dexterity", "random": "random"}
COLORS = {"novice": "#8fb3d9", "average": "#2f6db5", "expert": "#2d8a4e"}
sys.path.insert(0, os.path.join(ROOT, "tools"))
from mc_dashboard import CAUSE_LABEL, VARIANT_LABEL  # noqa: E402


def d(v):
    """A depth, with runs that reached the bots' cap (dungeon 40) shown as 40+."""
    return "40+" if isinstance(v, (int, float)) and v > 40 else v


def main():
    rep = json.load(open(os.path.join(MC, "report.json")))
    os.makedirs(OUT, exist_ok=True)
    shutil.copy(os.path.join(MC, "report.md"), os.path.join(OUT, "report.md"))
    commit = subprocess.run(["git", "-C", ROOT, "rev-parse", "--short", "HEAD"],
                            capture_output=True, text=True).stdout.strip()
    plt.rcParams.update({"font.size": 10, "axes.spines.top": False, "axes.spines.right": False})

    def get(exp, variant, bot, build="even", policy="clear"):
        return rep.get(f"{exp}__{variant}__{bot}__{build}__{policy}")

    # 1. Survival per bot, as shipped (solid) and the previous build (dotted).
    fig, ax = plt.subplots(figsize=(7.5, 3.6))
    for bot in BOTS:
        for variant, style in (("base", "-"), ("old", ":")):
            r = get("A", variant, bot)
            if not r:
                continue
            ys = [100 * s for s in r["survival"][:40]]
            label = f"{bot} (median dungeon {d(r['depth_median'])})" if variant == "base" else None
            ax.step(range(1, len(ys) + 1), ys, where="post", ls=style, color=COLORS[bot], lw=2, label=label)
    ax.plot([], [], ls=":", color="grey", label="dotted: previous build")
    ax.set_xlabel("Dungeon")
    ax.set_ylabel("Runs still going (%)")
    ax.set_ylim(0, 102)
    ax.set_xlim(1, None)
    ax.set_title("How deep runs get, per bot")
    ax.legend(frameon=False, fontsize=9)
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, "survival.png"), dpi=110)
    plt.close(fig)

    # 2. What ends runs, average bot as shipped.
    r = get("A", "base", "average")
    dead = sum(r["causes"].values()) or 1
    causes = sorted(r["causes"].items(), key=lambda kv: kv[1])
    fig, ax = plt.subplots(figsize=(7.5, 3.2))
    ax.barh([CAUSE_LABEL.get(c, c) for c, _ in causes], [100 * v / dead for _, v in causes], color="#c0392b")
    ax.set_xlabel("Share of deaths (%)")
    ax.set_title("What ends runs (average bot)")
    fig.tight_layout()
    fig.savefig(os.path.join(OUT, "causes.png"), dpi=110)
    plt.close(fig)

    # 3. Stat builds and tuning variants, average bot: mean dungeon reached.
    builds = sorted([v for v in rep.values() if v["experiment"] == "C"], key=lambda v: -v["depth_mean"])
    if builds:
        even = next((b["depth_mean"] for b in builds if b["build"] == "even"), None)
        fig, ax = plt.subplots(figsize=(7.5, 3.4))
        ax.barh([BUILD_LABEL.get(b["build"], b["build"]) for b in builds], [b["depth_mean"] for b in builds], zorder=2,
                color=["#2f6db5" if b["build"] == "even" else "#8fb3d9" for b in builds])
        if even:
            ax.axvline(even, color="#2f6db5", ls=":", zorder=3)
        ax.invert_yaxis()
        ax.set_xlabel("Dungeon reached, on average")
        ax.set_title("Stat builds (average bot)")
        fig.tight_layout()
        fig.savefig(os.path.join(OUT, "builds.png"), dpi=110)
        plt.close(fig)

    # 4. Pacing: minutes per dungeon for an unkillable expert.
    pace = next((v for v in rep.values() if v["policy"] == "immortal"), None)
    if pace:
        ds = sorted(int(d) for d in pace["minutes_median"])
        fig, ax = plt.subplots(figsize=(7.5, 2.8))
        ax.bar(ds, [pace["minutes_median"][str(d)] for d in ds], color="#e08a2c")
        ax.set_xticks(ds)
        ax.set_xlabel("Dungeon")
        ax.set_ylabel("Minutes (median)")
        ax.set_title("How long a dungeon takes (an unkillable expert bot)")
        fig.tight_layout()
        fig.savefig(os.path.join(OUT, "pacing.png"), dpi=110)
        plt.close(fig)

    L = ["# Emberdeep: playtest dashboard", ""]
    L.append(f"Monte Carlo bots on commit `{commit}`, {date.today().isoformat()}, "
             f"{r['runs']:,} runs per row. Made by `tools/mc_run.sh` then `tools/playtest_page.py build/mc`. "
             "Every table is in [report.md](report.md); what the numbers mean and what changed because of them "
             "is in [../PLAYTEST.md](../PLAYTEST.md). The bots see the whole map and never use the spin attack, "
             "so use the numbers to compare versions of the game, not to predict how a person will do.")
    L.append("")
    L.append("## At a glance")
    L.append("")
    L.append("| Bot | Dungeon reached: p10 / median / p90 | Warden's share of deaths | Minutes in dungeon 1 | Stuck dungeons |")
    L.append("|---|---|---|---|---|")
    for bot in BOTS:
        b = get("A", "base", bot)
        if b:
            L.append(f"| {bot} | {d(b['depth_p10'])} / **{d(b['depth_median'])}** / {d(b['depth_p90'])} | "
                     f"{b['boss_death_share']:.0%} | {b['minutes_median'].get('1', '-')} | "
                     f"{b['stuck_per_dungeon']:.1%} |")
    L.append("")
    L.append("The bots stop at dungeon 40, so 40+ means the run was still going there. The mean counts "
             "those runs as 41, so it understates them.")
    L.append("")
    L.append("## How deep runs get")
    L.append("")
    L.append("![Share of runs still going at each dungeon, per bot](survival.png)")
    L.append("")
    L.append("## What ends runs")
    L.append("")
    L.append("![Causes of death for the average bot](causes.png)")
    L.append("")
    if builds:
        L.append("## Stat builds")
        L.append("")
        L.append("![Dungeon reached by stat build](builds.png)")
        L.append("")
    tuning = sorted([v for v in rep.values() if v["experiment"] in ("B", "D", "E")],
                    key=lambda v: (v["experiment"], v["variant"]))
    if tuning:
        L.append("## Tuning experiments (average bot)")
        L.append("")
        L.append("| Change | Median dungeon | Mean | Warden's share of deaths |")
        L.append("|---|---|---|---|")
        L.append(f"| As shipped | {d(r['depth_median'])} | {r['depth_mean']} | {r['boss_death_share']:.0%} |")
        for v in tuning:
            name = "Rush to the boss" if v["policy"] == "rush" else VARIANT_LABEL.get(v["variant"], v["variant"])
            L.append(f"| {name} | {d(v['depth_median'])} | {v['depth_mean']} | {v['boss_death_share']:.0%} |")
        L.append("")
    if pace:
        L.append("## Pacing")
        L.append("")
        L.append("![Minutes per dungeon](pacing.png)")
        L.append("")
    open(os.path.join(OUT, "README.md"), "w").write("\n".join(L))
    print("wrote", os.path.relpath(OUT, ROOT))


if __name__ == "__main__":
    main()
