---
whats_new: **Readable buttons on the orange**: the label on an orange button (Got it, Unwrap, Become a member, the active tool and mode buttons) is dark, so it reads clearly in every look and colour scheme.
fixed: **Labels on the accent colour**: white text on the light orange of the Classic look was about 2.5:1; the label on the accent fill and its hover now reads at least 4.5:1 (WCAG AA) in every look, colour scheme and light or dark theme, and the window's Close button when hovered.
testers:
  - Any OS, Classic look (Preferences > Interface > Look): open the Unwrap button (UV panel), the Got it card and the active tool in the shelf; the labels are dark on the orange, also when hovered.
---
Theme tokens: textOnAccent is picked per look against both the accent and its hover (Theme.cpp inkOnFills); tests/ui/text_on_accent_contrast.sfui asserts the pair in every look.
