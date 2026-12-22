---------------------------- MODULE NvRampLock ----------------------------
\* Bounded TLA+ model of two nvspeed mechanisms:
\*
\*   1. the fan-speed ramp (nv_step, nvspeed.c) followed by the hardware
\*      clamp, and
\*   2. the single-instance lock (nv_mode_setup/nv_mode_cleanup, nvspeed.c).
\*
\* This is a model of the state machine, not the C code: it establishes
\* invariants over the model and, with BuggyUnlink = TRUE, a counterexample
\* for the unlink-before-close lock race (NEW-01). Constants are kept small
\* so TLC exhausts the state space in seconds.
EXTENDS Naturals, TLC

CONSTANTS Instances, TempMax, StepMax, SpeedMin, SpeedMax, BuggyUnlink

ASSUME TempMax >= 1
ASSUME StepMax >= 0
ASSUME SpeedMin <= SpeedMax
ASSUME SpeedMax <= TempMax

Inode == 1..2

VARIABLES target, last, held, pathInode

vars == <<target, last, held, pathInode>>

\* --- the ramp (mirrors nv_step + the clamp in nv_mainloop) ----------------
Low(l) == IF l > StepMax THEN l - StepMax ELSE 0
Ramp(t, l) == IF t > Low(l) THEN t ELSE Low(l)
Clamp(s) == IF s < SpeedMin THEN SpeedMin
           ELSE IF s > SpeedMax THEN SpeedMax
           ELSE s
Apply(t, l) == Clamp(Ramp(t, l))

\* --- lock inode bookkeeping ----------------------------------------------
\* held[i] is the inode instance i holds (0 = none); pathInode is the inode
\* currently reachable through the lock file path.

Init ==
  /\ target = [i \in Instances |-> 0]
  /\ last = [i \in Instances |-> SpeedMin]
  /\ held = [i \in Instances |-> 0]
  /\ pathInode = 1

\* Read the curve entry for a new temperature and apply the ramp atomically,
\* as one nv_mainloop iteration does.
Step(i, t) ==
  /\ t \in 0..TempMax
  /\ target' = [target EXCEPT ![i] = t]
  /\ last' = [last EXCEPT ![i] = Apply(t, last[i])]
  /\ UNCHANGED <<held, pathInode>>

Acquire(i) ==
  /\ \A j \in Instances: held[j] # pathInode
  /\ held' = [held EXCEPT ![i] = pathInode]
  /\ UNCHANGED <<target, last, pathInode>>

Release(i) ==
  /\ held[i] # 0
  /\ held' = [held EXCEPT ![i] = 0]
  /\ UNCHANGED <<target, last, pathInode>>

\* The old cleanup unlinked the lock file while still holding it: a second
\* instance then opens a fresh inode at the same path and locks it too.
Unlink ==
  /\ BuggyUnlink
  /\ \E i \in Instances: held[i] = pathInode
  /\ pathInode' = IF pathInode = 1 THEN 2 ELSE 1
  /\ UNCHANGED <<target, last, held>>

Next ==
  \/ \E i \in Instances: \E t \in 0..TempMax: Step(i, t)
  \/ \E i \in Instances: Acquire(i)
  \/ \E i \in Instances: Release(i)
  \/ Unlink

Spec == Init /\ [][Next]_vars

\* --- invariants -----------------------------------------------------------
TypeOK ==
  /\ target \in [Instances -> 0..TempMax]
  /\ last \in [Instances -> 0..TempMax]
  /\ held \in [Instances -> {0} \union Inode]
  /\ pathInode \in Inode

\* The ramp result, after the hardware clamp, is always a commandable speed.
RampInRange == \A i \in Instances: last[i] \in SpeedMin..SpeedMax

\* The ramp never commands below the requested speed unless the request is
\* above the hardware maximum (then it is pinned at the maximum).
NeverBelowTargetOrMax ==
  \A i \in Instances: last[i] >= target[i] \/ last[i] = SpeedMax

\* At most one instance holds a lock on the path's inode. This is the
\* single-instance guarantee; it fails when Unlink is enabled.
MutualExclusion ==
  \A i \in Instances: \A j \in Instances: i # j => ~(held[i] # 0 /\ held[j] # 0)

\* Keeps the state space small enough for an exhaustive run.
StateConstraint ==
  /\ \A i \in Instances: last[i] <= TempMax
  /\ pathInode \in Inode
=============================================================================
