# Glymur EDK2 Firmware Integration

> **Draft for internal review.** This describes the current `glymur-crd`
> integration and its validation status; it is not a release note.

## Scope

This integration builds Qualcomm Glymur UEFI firmware as part of the
`meta-qcom` Yocto workflow for the `glymur-crd` machine. It adds a
Glymur-specific recipe that reuses the shared build tasks in meta-arm's
`edk2-firmware.inc`. The work is Glymur-specific; it is not the RB3Gen2
platform integration.

The current integration builds and deploys the EDK2 outputs, but does not
replace the UEFI ELF inside Qualcomm's SPI-NOR `bootfw1.bin` container. That
distinction is detailed below and should be considered in review.

## Layer and recipe integration

The build flow is:

1. `ci/glymur-crd.yml` includes `ci/base.yml` and `ci/meta-arm.yml`, enabling
   the `meta-arm` and `meta-arm-toolchain` layers.
2. The `meta-qcom` dynamic-layer metadata exposes its `meta-arm` recipe only
   when that layer collection is enabled.
3. `edk2-firmware-qcom-glymur_202608.bb` requires
   `edk2-firmware-qcom-glymur.inc`, which in turn requires meta-arm's shared
   `edk2-firmware.inc` and configures it for Glymur.
4. `conf/machine/glymur-crd.conf` adds `edk2-firmware-qcom-glymur` to
   `EXTRA_IMAGEDEPENDS`, making the recipe a build dependency for Glymur
   images.
5. The recipe deploys `uefi.elf` and `uefi.bin` beneath
   `tmp/deploy/images/glymur-crd/`.

Implementation files:

- `edk2-firmware-qcom-glymur_202608.bb` — defines the Qualcomm Glymur recipe.
- `edk2-firmware-qcom-glymur.inc` — reuses meta-arm's common recipe and adds
  Qualcomm source, platform, build workaround, and signing configuration.
- `conf/machine/glymur-crd.conf` — machine-level image dependency.
- `ci/glymur-crd.yml` — enables the meta-arm layers for the build.
- `ci/base.lock.yml` — pins the layer revisions used for validation.

## Source and platform

The recipe fetches Qualcomm's EDK2 and EDK2-Platforms `master` sources at
pinned revisions:

| Repository | Fetcher / branch | Revision |
|---|---|---|
| `https://github.com/qualcomm/edk2.git` | `gitsm`, `master` | `b9d8871d3432048a47371e39f5b7413a40e4a774` |
| `https://github.com/qualcomm/edk2-platforms.git` | `git`, `master` | `171128cac9e561d09f585157a4630e667778af88` |

The selected platform is `GlymurOpenBoardPkg`, using
`Platform/Qualcomm/GlymurFamily/GlymurOpenBoardPkg/GlymurOpenBoardPkg.dsc`.
The firmware volume is `GLYMUR.fd`; `COMPATIBLE_MACHINE` restricts the
settings to `glymur-crd`.

## Build behavior

The generic build tasks are reused from meta-arm's `edk2-firmware.inc`. The
Glymur recipe adds the platform-specific behavior:

- BitBake fetches and unpacks the pinned repositories. EDK2 uses the
  `gitsm://` fetcher to include submodules.
- During configure, the recipe creates the expected
  `ArmPkg/Library/ArmTransferListLib` path as a symlink to the library's
  location under `MdePkg` in the fetched EDK2 tree.
- Before compile, a task prepend removes the unused `DDRMemSize`
  declaration, initialization, and accumulation from Qualcomm's
  `PlatformConfiguration.c`. This avoids the build failure from
  `-Werror=unused-but-set-variable` without globally weakening warnings.
- The inherited meta-arm task builds host BaseTools and invokes EDK2's build
  frontend for AArch64, the Glymur DSC, `RELEASE`, and the `GCC` toolchain
  using Yocto's task environment.
- The install append stages the firmware volume as `uefi.bin`, converts it
  into an AArch64 ELF payload, links it with
  `Silicon/Qualcomm/ElfPayload.lds` at `0xA7000000`, and signs it with
  `qtestsign -v7 aboot` to produce `uefi.elf`. The signing tool is provided
  through the `qtestsign-native` BitBake dependency.
- The inherited recipe packages and deploys the outputs.

## Build commands and validation

Build only the firmware recipe:

```sh
kas-container shell --skip repos_check_signatures ci/glymur-crd.yml \
  --command 'bitbake edk2-firmware-qcom-glymur'
```

Build the configured Glymur base image, including its firmware dependency:

```sh
kas-container shell --skip repos_check_signatures ci/glymur-crd.yml \
  --command 'bitbake core-image-base'
```

The validated build used `MACHINE = "glymur-crd"` and
`DISTRO = "nodistro"`, with Blacksail-compatible OE-Core, BitBake, and
meta-arm revisions pinned in `ci/base.lock.yml`. The full configured
`core-image-base` build completed all 6,696 tasks successfully; BitBake
reported 15 warnings. This does not validate a qcom-distro image build.

The deploy outputs are:

| Artifact | Deploy path | Size |
|---|---|---:|
| Signed AArch64 ELF | `tmp/deploy/images/glymur-crd/uefi.elf` | 3,211,264 bytes |
| Firmware volume | `tmp/deploy/images/glymur-crd/uefi.bin` | 3,145,728 bytes |

In the validated workspace, these paths resolve beneath
`/local/mnt/workspace/yocto-uefi/meta-qcom/build/tmp/deploy/images/glymur-crd/`.
The build also produced a `core-image-base` ext4 root filesystem and
qcomflash archive in that directory.

## Build from your fork

Clone your fork's `master` branch, or update an existing checkout, then run
the Glymur build from the repository root.

For a fresh checkout:

```sh
git clone --branch master https://github.com/RakeshVakulaabharanam/meta-qcom.git
cd meta-qcom
```

For an existing checkout of the fork:

```sh
git switch master
git pull --ff-only origin master
```

With `kas-container` and its container runtime available, build the configured
Glymur image:

```sh
kas-container build ci/glymur-crd.yml
```

The configuration selects `MACHINE = "glymur-crd"` and targets
`core-image-base`. The Glymur machine configuration makes
`edk2-firmware-qcom-glymur` an image build dependency, so this command builds
the EDK2 firmware recipe along with the image. To build only the firmware
recipe instead:

```sh
kas-container shell ci/glymur-crd.yml \
  --command 'bitbake edk2-firmware-qcom-glymur'
```

After a successful build, find `uefi.elf` and `uefi.bin` under
`tmp/deploy/images/glymur-crd/` in the kas build directory (normally
`build/tmp/deploy/images/glymur-crd/` unless `KAS_WORK_DIR` points elsewhere).
These are the standalone EDK2 recipe outputs; they do not replace the vendor
UEFI payload embedded in `bootfw1.bin`.

## SPI-NOR boot container caveat

The deployed Qualcomm `bootfw1.bin` is an 8 MiB FAT12 image containing
`image/uefi.elf` (4,202,296 bytes). That embedded ELF is supplied in the
Qualcomm Glymur boot-binaries package. Its size and SHA-256 differ from the
EDK2 recipe's separately deployed `uefi.elf`.

As a result, `EXTRA_IMAGEDEPENDS += "edk2-firmware-qcom-glymur"` builds and
deploys the new EDK2 artifacts but does **not** insert that ELF into or replace
the UEFI file in `bootfw1.bin`. The current qcomflash output still uses the
vendor `bootfw1.bin` and `bootfw2.bin`. If the product requirement is to flash
and boot the EDK2 recipe output from this container, construction and
validation of an updated FAT image—including signing and partition-layout
requirements—
is a separate implementation task.

## Release-series compatibility

The validated build uses the Blacksail-compatible layer set with
`DISTRO = "nodistro"`. The separate `ci/qcom-distro.yml` selects
`DISTRO = "qcom-distro"`, whose fetched `meta-qcom-distro` layer declares
Wrynose compatibility. The current OE-Core/meta-qcom stack declares
Blacksail, so that combination requires a coordinated compatible layer set
before it can be validated. Changing only `LAYERSERIES_COMPAT` would not port
the layers.
