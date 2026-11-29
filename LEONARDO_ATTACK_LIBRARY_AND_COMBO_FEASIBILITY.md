# Leonardo Attack Library and Combo Feasibility Report (US)

Phase One of Custom Combo Architect. Source: Enhanced Graphics v1.1.5 core (`b2063df`, branch
`claude/cool-lighting-v1-0-0-us`, local bundle in `Mod-Packages\TMNT2_Enhanced_Graphics_v1.1.5.zip`).
Motion data: read from the retail US `TMNT.DAT` (SHA-256 `cadae3ce…`, the T2 Mod Manager vanilla backup)
→ `player/leonardo/leonardo.lpac` → `leonardo.chr` (motion parameters) and the `.anm` files
(durations). `leonardo_EXa` / `leonardo_EXb` (costumes) carry byte-identical motion data.
Dump tool: `tools/CustomComboArchitect/dump_chr_params.py` (a port of the game's own reader,
`CCharacterParameterContainer::CPackage::Initialize`). No retail data is in the repository.

Labels: **[S]** = verified in source or data. **[T]** = needs a gameplay test.

## 1. Leonardo's complete motion set

`leonardo.lpac` holds 47 motions. Offensive: `A AA AAB AAC AABB AABC AABBB AABBC B RunAttack
JAttack Shuriken JShuriken Nage1 Nage2 Nage3 NageBack Dash1 Dash2`. The rest are movement, guard,
damage and throw-victim motions. There are no unused or hidden attack motions. [S]

## 2. Verified attack inventory

Times are in motion seconds. "Hits" = hit spheres (bone, active window, base power, reaction).
Power is before crystal, power-up and Enhance multipliers (`CPlayerCharacter::CalcAttackPower`).

| Motion | Status | Length | Hits (window → power, reaction) | Chain block (connect → next) | Other timings | Source |
|---|---|---|---|---|---|---|
| `A` | `STATUS_ATTACK_A` | 0.533 | 0.100-0.200 → 5 knock | 0.233 → AA | – | `PlayerStatusAttack.cpp` CAttackA |
| `AA` | `STATUS_ATTACK_AA` | 0.600 | 0.100-0.200 → 5 knock | 0.200 → AAB / AAC | – | CAttackAA |
| `AAB` | `STATUS_ATTACK_AAB` | 0.733 | 0.233-0.300 → 5; 0.333-0.433 → 5 (slice) | 0.433 → AABB / AABC | 2 slash trails | CAttackAAB |
| `AAC` | `STATUS_ATTACK_AAC` | 1.000 | 0.167-0.500 → 5 knock + 10 **flyaway** | none (finisher) | trails 0.167-0.400 | CAttackAAC (needs Attack crystal 1) |
| `AABB` | `STATUS_ATTACK_AABB` | 0.733 | 0.267-0.400 → 15 knock | 0.467 → AABBB / AABBC | – | CAttackAABB (Attack 2) |
| `AABC` | `STATUS_ATTACK_AABC` | 0.667 | 0.267-0.433 → 10 **stun 4 s** | none | trail | CAttackAABC (Defence 2) |
| `AABBB` | `STATUS_ATTACK_AABBB` | 0.733 | 0.233-0.400 → 3; 0.300-0.433 → 3; 0.433-0.600 → 3; 0.467-0.667 → 6 | none | flash + voice on attach | CAttackAABBB (Aerial 3) |
| `AABBC` | `STATUS_ATTACK_AABBC` | 0.733 | 0.200-0.433 → 5 knock | none | ATTACK timing 0.333 → charge wave (step 3) | Leonardo::CAttackAABBC (Charge 3) |
| `B` | `STATUS_ATTACK_B_CHARGE` → `STATUS_ATTACK_B` | 0.900 | 0.300-0.400 → 10 **flyaway** (x2 at charge phase 3) | none | ATTACK 0.300 → wave by charge phase | CAttackBCharge / Leonardo::CAttackB |
| `RunAttack` | `STATUS_ATTACK_RUN` | 0.833 | 0.267-0.400 → 4 knock; 0.333-0.433 → 6 **flyaway** | none | – | CAttackRun (RUN ≥ 1.0 s, `RequestStatusMorphing`) |
| `JAttack` | `STATUS_ATTACK_JUMP` | 0.200 | 0.033-0.200 → 7 knock, **guard break** | none | velocity (0, -7.5, 12.5) | Leonardo::CAttackJump |
| `Shuriken` / `JShuriken` | `STATUS_ATTACK_KNIFE(_JUMP)` | 0.333 / 0.367 | projectile at 0.100 / 0.133 | none | ammo, knife flags | CAttackKnife(Jump) |
| `Nage1` | `STATUS_LIFT_CHALLENGE` | 0.567 | 0.080-0.200 → grab (THROW) | none | – | PlayerStatusThrow.cpp |
| `NageBack` | `STATUS_THROW_BACK` | 0.933 | 0.367-0.433 → 20 flyaway | none | – | needs a held enemy |
| `Dash1` / `Dash2` | dash statuses | 0.067 | dash contact → 5 flyaway | none | – | PlayerStatusBasic.cpp |

Startup = first hit start; recovery = length − last hit end. All grounded attacks: no velocity set
in code (`ResetVelocity` on attach); travel is in the animation and is kept by
`CCharacter::ChangeMotion`'s position-check-bone compensation. Blend time 0 on every attack
motion (cut, as in the retail chain). [S]

## 3. Input → animation path (as it runs today)

1. `CManipulator::AnalyzeInputDevice`: A press → `ATTACK_A`, B → `ATTACK_B`, A+B on the same frame
   (or within 85 ms with Combo Assist, `IsChordWithHeldButton`) → `ATTACK_C`; B held → `m_attackCharge`. [S]
2. `CManipulator::Run` → Combat Overhaul `RunCombatOverhaul` (dash/guard rules, lock-on) → `BranchForStatus`. [S]
3. From Idle/Walk/Run, `RunGrounding` changes to `STATUS_ATTACK_A` or `STATUS_ATTACK_B`;
   `CPlayerCharacter::RequestStatusMorphing` turns B into `STATUS_ATTACK_B_CHARGE` and a press after
   1 s of running into `STATUS_ATTACK_RUN`. C from idle does nothing. [S]
4. During A … AABBB, `RunAttackCommon` latches the press as a player flag (`RequestAttackA/B/C`:
   first press kept, B replaces A, C replaces both) and steers (retail 90°/s or Overhaul 11/14/15). AABBC,
   B and RunAttack have no manipulator input at all. [S]
5. Each chain status' `OnRun` calls `CheckAttackConnect(mask)`. It fires once the status time passes the
   motion's chain `end` (from the chain block; finishers fall back to the motion end). Retail decides at
   that instant and clears `FLAG_ENABLE_ATTACK_CONNECT`, which drops late presses. Combo Assist and
   Overhaul 17 keep it open 0.30 s. The status then picks the next status from a **hard-coded tree**
   plus crystal checks, and `ChangeStatus` only accepts it if the target's `DEFINE_ENABLED_STATUS_FOR`
   lists the current status. [S]
6. The new status' `OnAttach` → `ChangeMotion(name)` → the motion parameters switch → hit spheres
   become active per frame (`UpdateCollisionParameterForAttack`, motion-time windows), power is
   computed, effects and voice play. `CAttackCommon::OnAttach` also runs Overhaul aim and the attack SE. [S]
7. `CAttackCommon::OnRun`: motion end → `STATUS_IDLE`. A hit taken → knock/flyaway statuses (enabled
   from every attack status) and the string is gone. [S]

The combo position is never stored. It *is* the current status (A=1, AA=2, AAB/AAC=3 …).

## 4. Can arbitrary existing attacks be chained without returning to Idle?

**Yes, with four small changes.** Moves, hits, damage and effects live entirely in the motion data
and the statuses' own attach/run code. Only the routing is hard-coded. Blockers found and the fix used:

| Blocker | Where | Smallest fix (implemented) |
|---|---|---|
| Entry rules (`AAB` only from `AA` …) | `DEFINE_ENABLED_STATUS_FOR` | `CPlayerStateMachine::ForceChangeStatus`: same detach/attach, no entry rule |
| Hard-coded tree in each `OnRun` | `CheckAttackConnect` | returns "no request" while the router owns the character |
| Finishers have no chain block and no input | AAC, AABC, AABBB, AABBC, B, Run | router latches presses itself; connect = 90% of the motion (or last hit + 1 frame), never before the last hit |
| Same motion again does not restart | `CMotionController::SetCurrentMotion` | `ChangeMotion(name, true)` on a repeat |
| `CAttackB` never starts its motion (the charge does) | Leonardo::CAttackB | the router starts `B` itself, charge phase zero, charge gauge hidden |

No engine rewrite, no new status, no animation retargeting.

## 5. Compatibility

### Source-verified for every pair of {A, AA, AAB, AAC, AABB, AABC, AABBB, AABBC} [S]

- **No missing or double hits.** The transition happens at or after the current move's last hit end.
  Every move's first hit starts ≥ 0.100 s in. Hit records (`CHitRecordContainer`) only bridge
  consecutive frames of the *same* motion + attack number. So A → A hits again after the 0.133 s gap,
  and no move can hit twice from an overlap.
- **No invalid status / softlock.** Every target is a registered Leonardo status with a one-shot motion.
  Motion end → Idle as retail. Hits, dash cancel and guard leave the string as retail.
- **No infinite strings.** At most 6 slots. The same move is limited to 2 in a row by default.
- **Orientation / targeting.** Each move enters through `CAttackCommon::OnAttach`, so Overhaul aim,
  lock-on and smart targeting run per hit exactly as in retail strings.
- **Knockback** is the move's own (data). It does not depend on the previous move.

### Retail-authored pairs (also visually authored)

A→AA, AA→AAB, AA→AAC, AAB→AABB, AAB→AABC, AABB→AABBB, AABB→AABBC.

### Needs gameplay testing [T]

| Risk | Pairs | Why |
|---|---|---|
| Pose pop at the cut | every non-retail pair | blend time is 0; the end pose of one motion may not match the start of the next |
| Follow-up whiffs | after AAC, B, RunAttack (flyaway); after AABC (stun) the target stays | spacing, by design; not a bug |
| Forward drift | AABBB / RunAttack in the middle | animation travel adds up; position compensation prevents teleporting |
| B from a string | B anywhere but slot 1 | starts the motion at frame 0 at full speed (retail plays the wind-up slowed during the charge) |
| RunAttack from a standstill | RunAttack anywhere but a long run | normally entered at running speed |

B and RunAttack are therefore **experimental** and hidden by default.

### Excluded from strings

`JAttack` (airborne, sets a downward velocity; landing is owned by the jump statuses),
`Shuriken`/`JShuriken` (projectile, ammo and knife flags), `Nage*` / `NageBack` (need a caught enemy),
`Dash1`/`Dash2` (movement statuses), charging B after slot 1 (needs the button held).

## 6. Input conflicts

- **A+B chord (`ATTACK_C`).** In a custom string it counts as Strong. The retail latch rule is kept
  (Strong replaces a kept Weak), so A then B within the chord window is one Strong press. From idle,
  C does nothing, as in retail.
- **Karai tap/hold Strong, Slashuur, Splinter, Casey and the other turtles** have their own manipulators
  or statuses. The router is limited to `PLAYERID::ID_LEO` and never touches them. A per-character
  adapter is the next milestone.
- **Turtle Companions.** AI-driven slots (`InputPort() < 0`) and recorded demos keep the retail tree.

## 7. Recommended approach (implemented in v0.1.0)

Route between the character's **own retail statuses**. Don't re-implement moves. Keep the slot table
(slot × Weak/Strong → move) separate from a per-character move library. That library holds the
verified motion, status, chain time, last hit and length, plus opener/follow-up/experimental flags.
Add only the four engine hooks above, all inside `TMNT2_DEBUG_TOOLS` and behind their own feature flag.
