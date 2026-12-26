# Safety mode

This PR is labelled `safety`: it can affect assist, walk, limits or how a lost
peer is detected. Besides the review guide:

- Trace each input the change touches (a frame, a timeout, a restart, a lost,
  repeated or late frame) to what the ESC and the display do with it. State the
  worst case in your notes.
- Missing, stale, repeated or invalid input must lead to less assist, never
  more, and must never keep walk or assist on. Anything else is `blocking`.
- A ride command must never be applied twice, or reported as applied when it
  wasn't.
- Check the PR explains every behaviour change and has a test for each edge.
  An unexplained behaviour change is a `should-fix`.
- If the spec leaves the behaviour open, name the decision Dawid has to make in
  the summary.
