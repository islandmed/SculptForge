---
fixed: **iPad after minimising**: coming back to the app in landscape no longer draws it in the portrait shape (top-left, black band to the right, the 3D view cut off). The check that puts the view back to the window's size never ran (it looked for the window as the view's parent).
testers:
  - iPad, landscape: minimise (swipe up or open another app), come back. The whole screen is the app. Repeat twice, and once with the keyboard open.
---
The root view's parent is a UIDropShadowView, not the UIWindow; iosFitViewToWindow required the window and so never ran. SDL's UIKit_ComputeViewFrame swaps width/height when UIApplication.statusBarOrientation disagrees with the window's shape, and that property is a no-op (Unknown) from iOS 27: upstream SDL bug to report. iOS-only, IosDocumentPicker.mm.
no test: UIKit view glue that only exists on an iPad or in the iOS simulator; verified with the simulator resume harness on four iPads (drawn area after the return equals before, landscape and portrait) (drawn area after equals before).
