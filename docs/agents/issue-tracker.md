# Issue tracker: Local Markdown

Tickets and specs for this repo live as markdown files in `docs/tickets/`.

## Conventions

- One feature per directory: `docs/tickets/<feature-slug>/`
- The spec, if there is one, is `docs/tickets/<feature-slug>/spec.md`
- Tickets are one file each at `docs/tickets/<feature-slug>/<NN>-<slug>.md`, numbered from `01`. Never put several tickets in one combined file
- Triage state is a `Status:` line near the top of each ticket file (see `triage-labels.md` for the label strings). A finished ticket gets `Status: done`
- Comments and conversation history are appended at the bottom of the file, under a `## Comments` heading

## When a skill says "publish to the issue tracker"

Create a new file under `docs/tickets/<feature-slug>/`, creating the directory if needed.

## When a skill says "fetch the relevant ticket"

Read the file at the referenced path. The user will normally pass the path or the ticket number directly.
