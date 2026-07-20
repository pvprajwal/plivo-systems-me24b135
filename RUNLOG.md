# RUNLOG

## Baseline
- Original design: immediate 2x duplication (skip 1/32) + NACK/ARQ over feedback path.
- Profile B, delay_ms=85: INVALID — overhead 2.03x (cap 2.00x). NACK retransmits (uncounted in the original bandwidth budget) pushed bytes over cap.

## Removing ARQ
- Hypothesis: NACK round-trip (gap detect + feedback + retransmit, each crossing the hostile relay) cannot complete inside an 85ms deadline, so it costs bandwidth without recovering misses.
- Removed NACK/feedback path entirely. Profile B, delay_ms=85, SKIP_DENOM=32: overhead 1.99x (fixed), but misses 26/1500 (1.73%, cap 1%) — INVALID.

## Chasing a burst-loss theory (dead end)
- Tried decorrelating duplicate sends with a 5ms delayed second copy, suspecting burst loss. Profile B, delay_ms=85: misses got WORSE (60/1500, 4.00%).
- Root cause found in relay.py: loss is a flat per-packet draw (Impair.drop() only enters burst logic if profile sets "burst_loss", which neither A.json nor B.json does). No burst to decorrelate from — the added 5ms send delay just ate into an already-thin deadline margin (B's delay_max_ms=80, so delay_ms=85 left only 5ms of slack).
- Reverted to immediate (non-delayed) duplication.

## Finding the real constraint: deadline margin, not loss
- Profile B, delay_ms=100, SKIP_DENOM=24: misses 15/1500 (1.00%) — right at the cap edge. delay_ms=110: identical 15/1500 — proves these particular losses are full double-drops, not late arrivals; more delay_ms can't rescue a packet that was never delivered.

## Tuning redundancy within the bandwidth budget
- Overhead formula (incl. 2-byte header tax): (162/160) * (2 - 1/SKIP_DENOM). Cap allows up to SKIP_DENOM ~ 40 before crossing 2.00x.
- SKIP_DENOM=16 (more skipping = LESS redundancy): 5-seed sweep on profile B, delay_ms=100 -> misses [12,8,14,6,7]/1500 (0.40%-0.93%). Worst case too close to the 1% cap for comfort on an unseen seed/profile.
- SKIP_DENOM=28 (less skipping = more redundancy, overhead 1.989x): 5-seed sweep on profile B, delay_ms=100 -> misses [10,5,11,2,8]/1500 (0.13%-0.73%). Clear improvement in both average and worst-case margin, bandwidth still 0.011 below cap deterministically (up_bytes identical across seeds; overhead does not depend on loss draws, only on SKIP_DENOM and frame count).

## Final config
- SKIP_DENOM=28, immediate (non-staggered) duplication, no ARQ/feedback path.
- delay_ms=100 chosen as a single value that must cover both tested profiles (A's ceiling is far below this; B needs ~100 for deadline margin above its 60ms jitter range) since grading uses one delay_ms across unseen profiles.
- 5-seed confirmation on profile A at delay_ms=100: misses [2,0,1,1,0]/1500 (0.00%-0.13%). Valid across all seeds with massive margins on loss.
