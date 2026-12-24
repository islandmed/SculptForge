---
changed: **Membership screen, signed in:** when the regular check of a stored member code gets no answer, the screen now says
  why in one line (no connection, too many tries, the service couldn't answer, or the service didn't accept this device
  with the code) with **Check again** (one try, then a minute's wait). A refusal that stays points to a new code under
  **Replace code**. In a build that sells the app, a membership that doesn't include it says so plainly, and while the
  answer is missing the screen speaks to yearly members and everyone else alike instead of asking all to wait.
testers:
  - iPad or Android, signed in with a member code: turn on flight mode, leave the app and come back after an hour; the
    membership screen says the service couldn't be reached and shows Check again with a count; turn the connection back on
    and press it when the count ends.
---
Service: the weekly report also counts unreadable yearly answers (yearly_unread), apart from yearly_denied. Not deployed by this branch.
