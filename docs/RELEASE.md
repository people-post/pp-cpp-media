# Releasing pp-cpp-media

A library: it releases tags, nothing else. Every PR lands on `main` (merge commits; the `required` check of
[build CI](../.github/workflows/build.yml) and one approving review).

A release is the last commit of the feature PR it releases, `release: vX.Y.Z`: it moves `project(pp-cpp-media VERSION
…)` in `CMakeLists.txt` (both lines), so the tag's tree says its own version. No separate bump PR. Once every check of
that PR has passed, its merge commit is tagged (annotated), without waiting for main's build:

```sh
git tag -a vX.Y.Z <merge commit> -m "pp-cpp-media X.Y.Z"
git push origin vX.Y.Z
```

**Semver on the public surface:** `src/media/types/`, `src/media/testing/` and what `src/media/interface.txt` names, by
path, name and meaning, with the targets and options of [BUILD.md](BUILD.md). A change that breaks a consumer's build is
a major; additions are minors; fixes that change no surface are patches. `testing/` and the `[testing]` section are held
to the same, but for a consumer's tests and test tools alone: its product code that includes them has no promise.
Another library's public headers may carry media's types: a major here is then a major there. The first is `v1.0.0`.

**Pins:** this repository moves its own pins (`cmake/PpPins.cmake`) for its own changes and then tags; consumers pin a
tag and move it after. To work on this repository and a consumer at once, build the consumer against a checkout.

**Maintenance:** a major that a supported app release still pins keeps a `release/vX` branch here for fixes; none
exists yet.
