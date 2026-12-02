# Final technical handoff

This is a concise evidence index for teammates writing the final report. It
is not a report draft.

## Verified revision

- M6 merge on `main`: `1ff3b32d99cf4353f7bbb34ac4105d10929f34ad`
- M6 pull request: <https://github.com/FSChuang/AstroParty-AI/pull/7>
- Verification date: 2026-12-01 (America/New_York)

Use `git rev-parse HEAD` to record any later documentation-only integration
commit. The verified code baseline above contains the complete M6 gameplay,
AI, diagnostics, experiment, and CI implementation.

## Strategies and maps

The formal M6 matrix evaluates `baseline`, `fixed`, `strategic`,
`hysteresis`, `global-no-switch`, and `global`. The selectable
`baseline-shooting` variant corrects the historical defender shooting bug but
is not part of the formal matrix; `baseline` remains available for historical
reproduction.

Procedural families are `open`, `clustered`, and `chokepoint`. M6 uses 20
held-out maps per family with seeds 6000 through 6019. It does not reuse M5
seeds 1000 through 1019.

## Main comparisons and verified results

- Primary comparison: `global` minus `hysteresis`, paired by map and combining
  both side assignments. Win-rate difference +0.3667, 95% map-bootstrap CI
  [+0.2417, +0.4917]; score-differential difference +1.0667, CI
  [+0.6667, +1.4500].
- Family-specific win-rate differences for that comparison: open +0.500,
  clustered +0.275, chokepoint +0.325. These are exploratory.
- Baseline comparison: `global` minus `baseline` win-rate difference +0.6333,
  CI [+0.5083, +0.7500].
- Ablation: `global-no-switch` minus `global` win-rate difference +0.0917,
  CI [-0.0333, +0.2167]. Switching cost reduced mean task changes from 38.14
  to 20.26, but an outcome improvement was not demonstrated.
- Descriptive overall win rates: baseline 0.145, fixed 0.105, strategic
  0.3417, hysteresis 0.3350, global-no-switch 0.5500, global 0.5200.
- Committed mean team-decision time: global 13.83 microseconds, global-no-switch
  13.87, hysteresis 2.07, strategic 1.50. Timing is observational and varies
  by machine; it never affects simulation decisions.

All confidence intervals are percentile bootstrap intervals over maps, not
over individual matches. Only the overall global-versus-hysteresis comparison
was predeclared primary. Other pairings and family slices are exploratory,
with no multiplicity adjustment.

## Evidence locations

- Per-match records: `experiments/m6/results/matches.csv`
- Manifest, seeds, and hashes: `experiments/m6/results/experiment_manifest.json`
- Strategy summaries: `experiments/m6/analysis/summary.csv`
- Paired intervals: `experiments/m6/analysis/pairwise_comparison.csv`
- Figures: `experiments/m6/analysis/*.png`
- Experiment definition: `experiments/configs/m6_global_assignment.json`
- Method and interpretation: `docs/AI_EVALUATION.md`
- Assignment model: `docs/GLOBAL_ASSIGNMENT.md`
- Clean reproduction procedure: `docs/REPRODUCTION.md`

## Termination interpretation

Of 1,800 matches, 1,186 ended in `TimeLimitDecision`, 602 in
`TimeLimitDraw`, and 12 at `ScoreLimit`; none ended in
`ExternalRunnerTimeout`. `TimeLimitDecision` means the internal 3,600-tick
game limit selected the higher current score. It is not an experiment runner
failure. `TimeLimitDraw` means the same internal limit was reached with equal
scores. `ExternalRunnerTimeout` alone denotes exhaustion of an outer runner
budget before the game resolved.

## Reproduction command

```sh
python3 scripts/run_strategy_comparison.py \
  --experiment-config experiments/configs/m6_global_assignment.json \
  --mapgen-executable build/AstroPartyAI-mapgen \
  --headless-executable build/AstroPartyAI-headless \
  --maps-dir /tmp/astroparty_m6_repro/maps \
  --results-dir /tmp/astroparty_m6_repro/results \
  --analysis-dir /tmp/astroparty_m6_repro/analysis
```

## Important limitations

- Every strategy shares reactive steering; there is no path planning,
  predictive interception, braking, or dynamics-aware travel-time model.
- PCG validity proves structural/geometric reachability, not controllability
  under continuous acceleration and clockwise-only turning.
- Euclidean distance is only a utility-model effort proxy.
- 1,788 of 1,800 matches reached the internal tick limit, so conclusions are
  about final score at that horizon more often than early score-limit victory.
- The switching coefficient was not tuned on held-out maps, and its measured
  outcome benefit was not established.
- `shipsDestroyed` counts deaths suffered by a team for compatibility; it is
  not kills credited to that team.
- The corrected `baseline-shooting` variant was not included in the formal M6
  held-out matrix.
- Local Apple ASan runtime remains unverified because doctest discovery can
  hang after linking; Ubuntu and macOS ordinary CI passed for the M6 merge.
