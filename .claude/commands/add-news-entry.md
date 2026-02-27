Add a NEWS.md entry for the current branch's changes.

## Instructions

1. Read `.github/NEWS.md` to understand the current sections and entry format.

2. Determine what changed on this branch by running:
   - `git log main..HEAD --oneline` to see commits
   - `git diff main..HEAD` to see the actual changes

3. Determine the issue number. Check in order:
   - If `$ARGUMENTS` is provided, use it as the issue number
   - Otherwise, extract from the branch name (e.g., `fix-500` won't have one, but `issue-10071` would)
   - Otherwise, look at commit messages for `#NNNN` references
   - If no issue number can be found, ask the user

4. Determine the correct section. Bug fixes go under `### Fixed`. New features go under `### New`. If the change doesn't clearly fit, ask the user.

   Heuristic: standalone bug fixes (no parent epic/issue) almost always go under `### Fixed`. If the branch or issue is part of a larger feature epic, it likely goes under `### New`.

5. Write a terse one-line entry matching this format:
   ```
   - (rstudio-pro#ISSUE) Description of the change from the user's perspective
   ```
   - Start with a past-tense verb: "Fixed", "Added", "Moved", "Updated"
   - Keep it short and non-technical. Describe the symptom that was fixed or the capability that was added, not implementation details
   - Don't over-explain — stop at the problem, don't describe the solution. e.g. "Fixed HTTP 500 when public key files were missing" NOT "Fixed HTTP 500 when public key files were missing instead of returning verified = false"
   - Use backticks sparingly, only for API names or config values users would recognize

6. Add the entry to the appropriate section in `.github/NEWS.md`. Insert new entries at the top of their section (after the `###` heading line).

7. Show the user the final entry you added.
