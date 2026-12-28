# Phase 1.38 — follow-ups

Items for a later task of this phase are tagged with it. Only the reviewer ticks an item.

- [ ] **[bench] An advert asked of a repeater two hops out** through a pair that has not
  risen: the tries in the job's log, and one way back.
- [ ] **[later] `time` sent twice cannot say what it did** (pile 1.36's item, still open).

## Review of 105 (24 December, from the report; the code was not read)

Landed as #136 in 92 minutes on `claude-fable-5-2`; `VERSION` 0.7.20; every box ticked.
Static RAM **+0 bytes on all three boards**; every rail green.

- [x] Three tries of a login, of a request and of a line that may be repeated, in every
  job; the way back once a job before a login; the firmware level kept with a session and
  not written to the result of a job that only reused it; the log says `try N of 3`.
- **A `set` differs between the two kinds of job, and the report says so plainly.** The
  task said a `set` is still sent once; pile 1.36's table lets a `set` be repeated, and a
  job with no login has sent one three times since 0.7.18. Built: a job that logs in sends
  `set …`, `time …` and `setperm …` once; a job on the entry is unchanged. One line in
  `JobRunner::mayBeSentAgain` makes them the same, either way.
- **The rotation probe goes once**, after the first silence: *try, probe, try, try*, four
  transactions where it was three.

- [ ] **[his to decide] A `set` once or three times**, the same in both kinds of job.
- [ ] **[next, meshmaster.dk] The server prices a transaction at two tries**
  (`JobDefaults.TriesPerTransaction`), and its spec says two: a job that needs every try of
  its login and its line spends six slots of a lease sized for four and can end `timeout`
  where it would have ended `unreachable`. **Mine: this pile's README named the server's
  half as its task 312 and forgot the lease.** In meshmaster.dk's pile 4.71 follow-ups too.
- [ ] **[bench] Walk item 30 of `docs/console.md`**: an advert asked of a repeater two hops
  out through a pair that has not risen; a `set` sent once; the level kept with a session.
