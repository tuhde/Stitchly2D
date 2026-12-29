# Releasing

`.github/workflows/release.yml` builds these packages, each with `stitchly2d`, `guider` and `yarnbox`:

| Package | For | Script |
|---|---|---|
| `.deb` | Debian 13 (amd64, and arm64 for Raspberry Pi OS), Ubuntu 26.04 (amd64) | `packaging/deb/build-deb.sh` |
| AppImage | x86_64 Linux. `Stitchly2D.AppImage guider` or `yarnbox` starts the other programs | `packaging/appimage/build-appimage.sh` |
| Flatpak bundle | x86_64 and aarch64 | `packaging/flatpak/io.github.tuhde.Stitchly2D.yml` |
| `.dmg` | macOS, universal | `packaging/macos/build-dmg.sh` |
| zip and installer | Windows x64 | `packaging/windows/build.ps1` |

## Making a release

```sh
git tag v0.1.0
git push origin v0.1.0
```

The workflow runs the tests, builds everything and creates the GitHub release with the packages and `SHA256SUMS`.
If one package fails, nothing is published. To try the packaging without releasing, open a pull request that touches
it, or start the workflow by hand (possible once it is on `main`). The packages are then artifacts of the run.

## Limits

- The macOS and Windows programs are not signed with a developer certificate (macOS: ad hoc only, not notarized), so
  both systems warn when they are first opened.
- The GPIO row counter needs the `.deb`: the Flatpak has no GPIO access and the other builds lack libgpiod 2.
- The Claude shell panel needs QTermWidget and is only in the `.deb`.
- linuxdeploy is taken from its rolling `continuous` release, so it is not pinned.
