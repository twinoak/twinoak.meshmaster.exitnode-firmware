# Reports

One per sync task, written by the session that did the bump and committed on
the branch the weekly workflow opened: `NN.md`, in the shape
[`tasks/RUNBOOK.md`](../../RUNBOOK.md) section 3 gives. It is the pull
request's description and what the reviewer reads.

`tasks/run-all.ps1` considers a task done when `reports/NN.md` is on
`origin/master` and nothing else counts, so an unfinished report belongs in
`tasks/sync/logs/` (git-ignored) until it is one.

A sync report has one job the others do not: say which of MeshCore's commits
between the two pins this firmware had to answer, so that the next bump starts
from a reading and not from the diff.
