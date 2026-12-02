# Global Multi-Agent Task Allocation (Milestone 6)

## Scope

`GlobalAssignmentTeamStrategy` adds an exact team-level assignment method
without changing ship physics, `ShipAction`, steering, combat, observations,
or game rules. It optimizes one explicitly defined utility model for the
current tick. It does **not** claim to solve the full sequential game or to
estimate dynamically feasible travel time.

Selectable names:

| Name | Meaning |
|---|---|
| `global` | Exact assignment with a 0.35 concrete-task switching penalty |
| `global-no-switch` | Identical candidates, utilities, constraints, and solver with switching penalty zero |

The existing `strategic` name remains `UtilityTeamStrategy`: a priority-rule
allocator with greedy nearest-ship choices. It is not global utility
optimization.

## Concrete task model

Every candidate carries a stable `TaskIdentity {type, primaryTargetId,
secondaryTargetId}`. This distinguishes, for example, collecting resource 2
from collecting resource 4 even though both produce the `Collector` role.

| Task | Identity | Goal executed by existing controller | Capacity |
|---|---|---|---:|
| Collect | resource ID | move to that resource spawn | 1 |
| Return home | resource ID + carrier ship ID | carrier moves to own home | 1, carrier-only |
| Defend | team ID | move to own home | unlimited |
| Intercept | enemy carrier ID + resource ID | pursue/attack that carrier | 1 |
| Escort | friendly carrier ID + current threat ID | pursue/attack that threat | 1 |

Tasks may remain unassigned. Dead ships receive an `Inactive` identity and
are omitted from optimization. A carrier is feasible only for its own
return-home task, making delivery a hard constraint rather than a large but
overridable score. At most eight available resource tasks are retained,
ranked by nearest active teammate and then resource ID; current maps contain
fewer, but the bound prevents unbounded candidate growth.

## Utility model

For ship `i` and feasible task `t`:

```text
d(i,t) = EuclideanDistance(ship_i, target_t) / arenaDiagonal
q(t)   = 1 - clamp(relevantThreatDistance / arenaDiagonal, 0, 1)
s(i,t) = 1 when i's previous concrete task still exists and differs from t

U(i,t) = base(t) + urgencyWeight(t) * q(t)
         - 0.85 * d(i,t) - switchingPenalty * s(i,t)
```

Default values:

| Task | Base | Urgency weight |
|---|---:|---:|
| Collect resource | 1.25 | 0 |
| Return home | 3.00 | 0 |
| Defend home | 0.45 | 0 |
| Intercept enemy carrier | 1.45 | 1.25 |
| Escort friendly carrier | 1.00 | 0.80 |

Intercept urgency is based on enemy-carrier distance to the defending home.
Escort urgency is based on nearest-enemy distance to the friendly carrier.
All coefficients live in `GlobalAssignmentConfig`; they are not scattered
through the solver. Normalizing distance by arena diagonal keeps coefficient
meaning comparable across arena sizes. Euclidean distance is intentionally
described as an effort proxy, not travel time: current motion has continuous
acceleration, clockwise-only turning, and reactive obstacle avoidance.

The 0.35 switching cost applies to the complete identity. Switching between
two resources is charged even though the role stays `Collector`. No cost is
charged when the old task disappeared, a ship died, or a new match reset the
world. `global-no-switch` sets only this coefficient to zero.

## Exact solver and constraints

`ExactAssignmentSolver` receives a ship-by-task matrix of optional utilities
and a capacity per task. `nullopt` denotes an infeasible edge. A deterministic
depth-first enumeration considers tasks in stable candidate order and keeps
the first maximum within a small floating-point tie tolerance.

The solved problem is:

```text
maximize  sum_i U(i, assigned(i))

subject to
  each active ship receives exactly one feasible task
  each task's number of assigned ships does not exceed its capacity
  dead ships are outside the problem
  carrier ships can only return their carried resource home
  tasks need not all be assigned
```

For `n` active ships and `m` candidates, worst-case time is `O(m^n)` and
working state is `O(n+m)`, excluding the utility matrix. Here `n <= 3` and
resource candidates are bounded, so exhaustive search is smaller and easier
to verify than adding a general optimization dependency. The diagnostics
record candidate count, complete assignments evaluated, and measured
decision time.

## State, caching, and determinism

The strategy stores only the prior task identity per ship plus its current
same-tick cache. The first `assignGoals()` call for `(team, elapsedTick,
shipIds)` computes and commits one assignment; the other controllers on the
team receive the cached result. Death clears that ship's prior task, respawn
starts fresh, missing resources invalidate their task, and a decreasing tick
counter (world reset) clears all prior-match state. Candidate order and exact
solver tie-breaking are deterministic.

Wall-clock timing is observational only and never participates in utility or
tie-breaking. Consequently gameplay is deterministic while timing fields are
machine-dependent.

## Validation

`tests/test_global_assignment.cpp` covers:

- a known utility matrix whose global optimum differs from row-wise greedy;
- comparison to an independent brute-force oracle;
- exclusive assignment of specific resource tasks;
- mandatory return-home behavior;
- enemy-carrier interception;
- switching-cost resistance and zero-cost ablation;
- deterministic same-tick caching;
- resource disappearance; and
- death followed by fresh assignment on respawn.

All strategies retain the original `moveToward`/`pursueAndAttack` layer, so
strategy comparisons isolate team allocation rather than motion changes.

## Evaluation configuration

`experiments/configs/m6_global_assignment.json` predeclares `global` versus
`hysteresis` as the primary held-out comparison. It uses 20 new seeds per
open/clustered/chokepoint family (6000-6019) and evaluates all pairs of:

```text
baseline, fixed, strategic, hysteresis, global-no-switch, global
```

Every pair is side-swapped on every map. The two side-swapped matches are
grouped into one map-level observation; map-paired bootstrap intervals are
reported per family and overall. Other pairs and family-specific results are
secondary/exploratory, and the intervals are not multiplicity-adjusted.
