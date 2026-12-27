# Madire OS QEMU tests, part unit (1.6a R4-4, the owner's decision on R4-3c's
# runs, 27 Dec 2026: a twelfth job, restoring part static's headroom).
# Sourced by tests/qemu-tests.sh (a full run, or --shard unit). It holds no
# check: its job runs the unit tests, which make test-shard SHARD=unit has
# as a prerequisite (make unit), taken out of part static's job;
# tests/combine-shards.sh counts the unit suites in this job's log only. A
# full run (make test) sources it too, after make unit, and it adds nothing.
section "Part unit: the unit tests ran in this job's make step (make unit); no QEMU check here"
