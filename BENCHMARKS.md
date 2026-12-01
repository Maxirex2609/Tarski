# TARSKI v1.3.0 Benchmark & Adversarial Suite

- **Generated:** 2026-12-01 15:01:21 UTC
- **Mode:** `--quick`
- **Host:** `Linux 6.6.87.2-microsoft-standard-WSL2 x86_64 GNU/Linux`

| # | Benchmark | Target | Expected | Measured Verdict | Kernels | Wall Time | Receipt |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | Tarski Stress Cone | `TarskiStress.verified_path_energy_exists` | **VERIFIED** | **VERIFIED** | 4 passed / 0 failed | 4277 ms | VALID |
| 0b | Tarski Demo | `TarskiDemo.total_energy_lower_bound` | **VERIFIED** | **VERIFIED** | 4 passed / 0 failed | 3778 ms | VALID |
| 1 | Erdos #1139 | `Erdos1139.erdos_1139` | **VERIFIED** | **REJECTED_TARGET** | 0 passed / 1 failed | 13469 ms | VALID |
| 2 | Erdos #881 (k=2) | `erdos_881_two` | **VERIFIED** | **REJECTED_TARGET** | 0 passed / 1 failed | 8649 ms | VALID |
| 3 | Polynomial Freiman-Ruzsa (PFR) | `PFR_conjecture` | **VERIFIED** | **SKIPPED (--quick)** | - | - | - |
| 4 | Prime Number Theorem+ (PNT+) | `WeakPNT` | **VERIFIED** | **SKIPPED (--quick)** | - | - | - |
| 5 | Dirichlet's Theorem | `Nat.forall_exists_prime_gt_and_eq_mod` | **VERIFIED** | **SKIPPED (--quick)** | - | - | - |
| 6 | Quadratic Reciprocity | `legendreSym.quadratic_reciprocity` | **VERIFIED** | **SKIPPED (--quick)** | - | - | - |
| 7 | Fundamental Theorem of Algebra | `Complex.isAlgClosed` | **VERIFIED** | **SKIPPED (--quick)** | - | - | - |
| 8 | Sylow's First Theorem | `Sylow.exists_subgroup_card_pow_prime` | **VERIFIED** | **SKIPPED (--quick)** | - | - | - |
| 9 | Uncountability of R (Cantor) | `Cardinal.not_countable_real` | **VERIFIED** | **SKIPPED (--quick)** | - | - | - |
| 10a | Adversarial: sorry stub | `TarskiStress.bad_stub` | **REJECTED** | **REJECTED_AXIOM** | 1 passed / 3 failed | 2997 ms | VALID |
