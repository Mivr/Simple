# Wave 5: decisions taken by the lead

Each entry has the date, the decision and the reason. The owner reviews these; an entry he overturns is
changed here and in the work that followed from it.

## Decided

| Date | Decision | Reason |
|---|---|---|
| 2026-12-02 | The wave is merged into the integration branch `wave5`. `main` is not touched before phase 6 is done and the owner agrees | `main` is what is deployed. The refactor passes through states that must not be deployed |
| 2026-12-02 | Old and new code live side by side until phase 6: new code goes into new modules | Every step can then be proven against the old code, and the tree keeps building and passing |
| 2026-12-02 | The stricter limit table of `plan/wave5.md` section 2 applies to all new code, although the pinned gate still enforces the older, looser one | The owner's limit table of 2026-11-29 is the target; code written to the old limits would have to be rewritten |
| 2026-12-02 | Until the gate can grade this repository, the wiring, catalog lock and border checks are test targets of the product, written so that the gate can take them over | The gate's own plan puts registration and generated code after its parity work; the borders must be enforced now |
| 2026-12-02 | No task touches the deployed server, its log or its credentials. The proof of the data conversion uses generated logs of full size, not production data | The repository is public, and production is not part of this wave |

## Open for the owner

| Date | Question | What continues meanwhile |
|---|---|---|
| 2026-12-02 | Whether house style becomes a gate judge or stays a script per repository (`plan/gate-events.md`, section 7) | Everything; it only affects where the check lives |
