---
changed: **Membership screen, first sign-in:** a device the membership service refuses is now told to sign in again in a
  minute, and with a new code to sign in right there; the line no longer names Check again or Replace code, which that
  screen doesn't have. In every language.
testers:
  - Store build, a device the service refuses at its first sign-in (desktop stand-in: SF_SIGNIN_FAKE=refused): the line
    names only Sign in and the code field.
---
