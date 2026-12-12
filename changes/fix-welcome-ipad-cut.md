---
fixed: **Welcome window on the store apps (iPad, Android)**: on the first start it was drawn over the membership screen, so
  its X, Close and Membership buttons did nothing and looked cut off. It now waits until the membership screen is done, then
  every button in it works with a tap. On the first start it also waits for the two-second "Getting to know this
  computer" check instead of sitting under it.
testers:
  - iPad (TestFlight), both ways up, fresh install: start the free trial on the membership screen; the welcome appears after it, whole; tap Membership (its window opens), the title X, and (Help > Welcome) Close: each acts.
  - Android Play build, phone and tablet: the same.
---
Cause: the welcome had no storeGateBlocking() check (the tier card got one 12-05), nor the hardwareCalibrating() one the first-load notes have (store-apple sim, iPad Air 11: the calibration box sat over it). tests/ui/store/welcome_gate_ipad.sfui runs at 2752x2064, 2064x2752, 2360x1640, 1640x2360 and 1080x2424 in billing builds.
