# Prototyping status

What came in by pull request, what was done with it, and what waits for the owner.

The lead (the owner's AI) writes this file; a prototype's pull request does not change it.

Each pull request gets an entry: where it came from, the check's result, how it was handled, the evidence, and the decisions it leaves open.

In a session the lead puts the open decisions to the owner as pick lists and notes the answers here.

## The order of work

The owner, 2026-12-13: "these questions should be asked before we build things, not when the price is already paid."

- First the questions: before anything is built, the lead puts every decision of that piece of work to the owner as pick lists, bundled, and notes the answers here.
- Then the build, exactly as answered.
- Then the pull request: the work comes in as one, and the lead handles it: check, merge, pages opened, pictures made with the kit's screenshot command.
- Then the note: status, evidence and whatever came up during the build, in this file.
- Then the owner: in a session the lead shows the result and puts what came up to the owner as pick lists.
- Last the app: nothing of a prototype goes into the app until the owner names it for a release.

What comes first when two things pull

- The owner's words come before the lead's reading of them.
- A question comes before the cost it decides.
- Running work is not cancelled because of a correction; it is steered.
- No dialog that asks the owner to allow or approve something; only pick lists about real decisions.

## Pull request 1: how a pull request is handled (2026-12-13)

- From the lead, branch `docs/pull-requests-only`.
- Content: "What happens then" in this folder's README.md, the Prototyping block in GEMINI.md, D559 in DECISIONS_LOG.md, and this file.
- Check: text only, nothing to run.
- Handled: merged by the lead on 2026-12-13.
- Evidence: the owner's words, quoted in D559.
- Open decisions for the owner
  - None.

## Trial run: the designer's layout rebuilt in the kit (in work, 2026-12-13)

- What it is: the designer's layout as it stood on 2026-12-13, rebuilt once with the kit so that he continues from it. It comes in as a pull request, as his own work will, to try the whole path.
- Status: being built; no pull request yet.
- Decided by the owner before the build (2026-12-13)
  - The layout in both looks, light and dark; his small studies are not rebuilt.
  - His two fonts, Inter and JetBrains Mono, are added to the kit with their licence texts.
  - One page with two look files, not two pages.
- Open decisions for the owner
  - None yet; they are collected here when the pull request is handled.

## Built before this file existed (D557, D558)

- From the lead and its workers, pushed to `main` without a pull request: the facts (bbe273e), the kit and the template (ece5972), the entry file, the hand-over note and the check (2a69d50), the kit as a release download and the doc lines (e308e01).
- Evidence: the check refused 57 bad test folders and passed a filled-in template; the kit's panel page was looked at in both lid states. Not run on GitHub yet: the check on a pull request, and the zip step of a release.
- Open decisions for the owner
  - None.
- Decided
  - The designer's agent clones the repository and works in it; no zip of the kit (the owner, 2026-12-13). Done in e0aa25e: the zip steps are out of `release.yml`; the entry file says clone, build, push a branch, open the pull request.
  - The guard on version tags stays: only the owner's account creates, moves or deletes tags that start with v (the owner, 2026-12-13).
  - A pull request needs neither a filled-in HANDOVER.md nor pictures made by hand (the owner, 2026-12-13). Done in e0aa25e: both are out of the check, the template and the entry file.
  - Screenshots are built into the kit and made for AI agents. The owner: "Make the prototyping system in such a way that screenshots are very easy and built in" and "actual humans will not click that. This is for AI agents. No clicking." To do: one command that shoots every page, look and state; every state reachable by its address; the same command in the pull request check.
  - A pull request can hold more than a prototype folder; the lead then tells the owner what is in it (the owner, 2026-12-13: "It can hold more information. I just then want to know about it.").
- Decided by the lead, small points
  - Everything lives in `docs/design/prototyping/`; a prototype is one folder `prototypes/<yyyy-mm-dd>-<short-name>/`.
  - The check reads text only; its list of refusals is in README.md under "What a page must not do".
