---
fixed: **Quick tour** on a phone: after the waiting bar's Next, **Show me** on the next stop opened the palette over the bar; the bar now stays on top, so Back to the tour is always in reach.
tour: none (a waiting-bar fix; no feature slide changes)
testers:
  - Phone held upright, Help > Quick tour: Show me, then the bar's Next, then Show me on the next stop: the bar stays visible over the palette and Back to the tour works with one tap.
  - A store build (a tester build): step to the last stop; with a trial on offer it reads "Your first 7 days are free", for a person whose trial is used up it reads "SculptForge membership" with no trial wording; either way only Back and Done, no price and no link to buy.
---
Reviewers: QuickTour.cpp storeCloses and slideAt (a store build's last stop reads the store snapshot: the trial text and its days only when the snapshot carries a trial, else a plain membership stop; never a price or a link), tests/ui/store/quick_tour_trial.sfui and quick_tour_trial_used.sfui (SF_STORE_FAKE_ENDED), quick_tour_touch.sfui and the new UiTest state quick_tour_aside_top. The four new strings go through tr().
