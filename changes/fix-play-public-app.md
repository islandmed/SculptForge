---
changed: Build checks: the Google Play upload works for an app that is already public. Nothing changes in the app.
---
Play refuses the hold (changesNotSentForReview) for our public app too, and the second guard refused while Production held any release, so 0.16.27 had to be uploaded by hand. play.yml's new input live_code: a person types the version code that is live; Production may hold exactly that one completed, older release. Everything else still stops the run with nothing sent.
