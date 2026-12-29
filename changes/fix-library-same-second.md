---
fixed: The Library no longer misses a file added within a second of another one; it could stay hidden until the folder changed again.
---
The Library's folder check compared time stamps in whole seconds. Now it compares the file system's own.
Test: library_scanner_same_second. It also ends ui_library's chance failure at line 113 ("Stable study").
