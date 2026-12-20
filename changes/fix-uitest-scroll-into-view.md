---
changed: Nothing a user sees: UI test steps that click, double-click, drag or hover an item scroll it into view first (the nearest scrolling panel is wheeled, as a person would), and say where the item is and why it stayed hidden when it still is. A test no longer needs a wheel_item before a click when an earlier step left a long palette section open.
---
Test harness only (src/app/UiTest.cpp reachItem, tests/ui/click_scrolls_into_view.sfui). Also deflakes shelf_chips_slim.
