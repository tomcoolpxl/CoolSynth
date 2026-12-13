# Prototyping status

What came in by pull request, what was done with it, and what waits for the owner.

The lead (the owner's AI) writes this file; a prototype's pull request does not change it.

Each pull request gets an entry: where it came from, the check's result, how it was handled, the evidence, and the decisions it leaves open.

In a session the lead puts the open decisions to the owner as pick lists and notes the answers here.

## Pull request 1: how a pull request is handled (2026-12-13)

- From the lead, branch `docs/pull-requests-only`.
- Content: "What happens then" in this folder's README.md, the Prototyping block in GEMINI.md, D559 in DECISIONS_LOG.md, and this file.
- Check: text only, nothing to run.
- Handled: merged by the lead on 2026-12-13.
- Evidence: the owner's words, quoted in D559.
- Open decisions for the owner
  - None.

## Built before this file existed (D557, D558)

- From the lead and its workers, pushed to `main` without a pull request: the facts (bbe273e), the kit and the template (ece5972), the entry file, the hand-over note and the check (2a69d50), the kit as a release download and the doc lines (e308e01).
- Evidence: the check refused 57 bad test folders and passed a filled-in template; the kit's panel page was looked at in both lid states. Not run on GitHub yet: the check on a pull request, and the zip step of a release.
- Open decisions for the owner
  - Whether a prototype's pull request must carry a filled-in HANDOVER.md and a picture of each page. Today the check refuses a folder without them.
  - Whether each release carries the prototyping kit as a zip on its release page. Today `release.yml` attaches it in two steps that cannot fail the release.
- Decided
  - The guard on version tags stays: only the owner's account creates, moves or deletes tags that start with v (the owner, 2026-12-13).
- Decided by the lead, small points
  - Everything lives in `docs/design/prototyping/`; a prototype is one folder `prototypes/<yyyy-mm-dd>-<short-name>/`.
  - The check reads text only; its list of refusals is in README.md under "What a page must not do".
