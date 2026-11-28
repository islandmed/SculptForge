---
fixed: Android APKs missing from a release when Maven Central answered the build machine with errors: the build now starts from the last saved Gradle downloads, fetches dependencies in a separate step that asks again after a pause, and saves them even when the build fails.
---
CI only (android.yml, android/resolve-all.init.gradle, android/gradle.properties).
