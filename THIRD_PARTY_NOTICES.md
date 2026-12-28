# Third-party notices: pp-cpp-media

pp-cpp-media carries no third-party code that can reach a consumer's binary or package. What it fetches from outside pp
is used only to check its build. The pp repositories it pins carry their own notices: pp-cpp-third-party's has Opus, the
audio codec, and googletest; pp-cpp-sdl's has SDL3.

A product that pins this repository joins this file to its own notices, as for every repository it pins (pp-specs
cpp-source-layout CS023). `UPSTREAM.json` lists the components below, and `scripts/check_third_party_notices.py`
(pp-cpp-common's, copied unchanged) keeps this file in step with it and with what is vendored and fetched.

## Build and test only

### GoogleTest

- **Version:** 1.14.0 (tag `v1.14.0`)
- **Source:** https://github.com/google/googletest
- **Licence:** `BSD-3-Clause`
- **In this repository:** `cmake/consumers/basic/CMakeLists.txt`: the CI consumer check's own, as a project outside pp brings its own
- **Changed by pp:** no
