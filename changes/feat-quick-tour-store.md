---
changed: **Quick tour** in the iPad and Google Play apps: the last stop is now "Your first 7 days are free" (what the trial is and where to manage it in your store account) instead of ending without a closing stop. The desktop tour is unchanged.
fixed: **Quick tour** on a phone: after the waiting bar's Next, **Show me** on the next stop opened the palette over the bar; the bar now stays on top, so Back to the tour is always in reach.
tour: none (the store builds' closing stop and a waiting-bar fix; no feature slide changes)
testers:
  - Phone held upright, Help > Quick tour: Show me, then the bar's Next, then Show me on the next stop: the bar stays visible over the palette and Back to the tour works with one tap.
  - iPad or Google Play build (a tester build with the trial): step to the last stop; it reads "Your first 7 days are free", has only Back and Done, and shows no price and no link to buy.
---
Reviewers: QuickTour.cpp closesOnTrial (storebilling::enabled and no website membership), tests/ui/store/quick_tour_trial.sfui, quick_tour_touch.sfui and the new UiTest state quick_tour_aside_top. The three new strings go through tr().
