# Qualcomm EDK2 Firmware Integration

> **Draft for internal review.** This describes the Glymur and Nord EDK2
> recipe integrations; it is not a release note.

## Scope

This integration builds Qualcomm UEFI firmware as part of the `meta-qcom`
Yocto workflow, reusing the shared build tasks in meta-arm's
`edk2-firmware.inc`. It provides target-specific recipes for Glymur CRD and
Nord IQ10-RRD. Nord uses upstream's `NordMinPlatformPkg`, a MinPlatform
development target documented to boot to the UEFI Shell/UiApp, and is enabled
only for `nord-rrd-open-fw`. This is not the RB3Gen2 platform integration.

The Glymur recipe builds and deploys EDK2 outputs, but does not replace the
UEFI ELF inside Qualcomm's SPI-NOR `bootfw1.bin` container. That distinction
is detailed below and should be considered in review. Nord's EDK2 output is
also standalone: the recipe does not add it to the U-Boot SPL FIT or flash
layout.

## Layer and recipe integration

The build flow is:

1. `ci/glymur-crd.yml` includes `ci/base.yml` and `ci/meta-arm.yml`, enabling
   the `meta-arm` and `meta-arm-toolchain` layers.
2. The `meta-qcom` dynamic-layer metadata exposes its `meta-arm` recipe only
   when that layer collection is enabled.
3. `edk2-firmware-qcom-glymur_202608.bb` requires the generic Qualcomm
   `edk2-firmware-qcom.inc`, which in turn requires meta-arm's shared
   `edk2-firmware.inc`. The Glymur recipe supplies its platform-specific
   settings, including the firmware-volume name and ELF entry address.
4. `conf/machine/glymur-crd.conf` adds `edk2-firmware-qcom-glymur` to
   `EXTRA_IMAGEDEPENDS`, making the recipe a build dependency for Glymur
   images.
5. `edk2-firmware-qcom-nord_202608.bb` selects Nord's MinPlatform DSC and
   enables Qualcomm's device-tree framework build option. The
   `nord-rrd-open-fw` machine adds the Nord recipe to its image dependencies.
6. Each recipe deploys `uefi.elf` and `uefi.bin` beneath its machine-specific
   directory in `tmp/deploy/images/`.

Implementation files:

- `edk2-firmware-qcom-glymur_202608.bb` — defines the Glymur platform and
  ELF entry address.
- `edk2-firmware-qcom-nord_202608.bb` — defines the Nord MinPlatform target,
  ELF entry address, and device-tree framework option.
- `edk2-firmware-qcom.inc` — provides shared Qualcomm source, build-path,
  compile workaround, dependencies, and signing configuration on top of
  meta-arm's common recipe.
- `conf/machine/glymur-crd.conf` — machine-level image dependency.
- `conf/machine/nord-rrd-open-fw.conf` — Nord open-firmware image dependency.
- `ci/glymur-crd.yml` — enables the meta-arm layers for the build.
- `ci/base.lock.yml` — pins the layer revisions used for validation.

## Source and platform

The recipes fetch Qualcomm's EDK2, EDK2-Platforms, and Qualcomm extra
repositories at pinned revisions:

| Repository | Fetcher / branch | Revision |
|---|---|---|
| `https://github.com/qualcomm/edk2.git` | `gitsm`, `master` | `b9d8871d3432048a47371e39f5b7413a40e4a774` |
| `https://github.com/qualcomm/edk2-platforms.git` | `git`, `master` | `6d464976b8eb2e1a58944b8c70db4d740a54f0c5` |
| `https://github.com/qualcomm/edk2-qualcomm-extra.git` | `gitsm`, `main` | `dc47a55a6f84f6c3b94356c5a44bc248ff9c0174` |

The Glymur platform is `GlymurOpenBoardPkg`, using
`Platform/Qualcomm/GlymurFamily/GlymurOpenBoardPkg/GlymurOpenBoardPkg.dsc`.
The firmware volume is `GLYMUR.fd`; `COMPATIBLE_MACHINE` restricts the
settings to `glymur-crd`.

The Nord recipe builds
`Platform/Qualcomm/NordFamily/NordMinPlatformPkg/NordMinPlatformPkg.dsc`.
It produces `NORDMINPLATFORMPKG.fd`, uses entry address `0xD8D00000`, and
passes `-D QUALCOMM_DEVICETREE_FRAMEWORK_ENABLE=TRUE`, matching
`BuildNordMinPlatformPkg.sh` in the pinned source.

## Build behavior

The generic build tasks are reused from meta-arm's `edk2-firmware.inc`, with
Qualcomm-wide source and signing behavior in `edk2-firmware-qcom.inc` and
target-specific settings in `edk2-firmware-qcom-glymur_202608.bb` and
`edk2-firmware-qcom-nord_202608.bb`:

- BitBake fetches and unpacks the pinned repositories. EDK2 uses the
  `gitsm://` fetcher to include submodules.
- During configure, the recipe creates the expected
  `ArmPkg/Library/ArmTransferListLib` path as a symlink to the library's
  location under `MdePkg` in the fetched EDK2 tree. It also links the source
  tree at `${B}/edk2`, which satisfies workspace-relative Qualcomm include
  paths while BitBake stages sources under `${S}`.
- The configure task selects GNU C17 for the AArch64 GCC tool definitions.
  This avoids a C23 `bool` keyword conflict with Qualcomm DTFramework's
  `typedef BOOLEAN bool` compatibility declaration under GCC 16.
- Before compile, the shared Qualcomm task prepend removes the unused `DDRMemSize`
  declaration, initialization, and accumulation from Qualcomm's
  `PlatformConfiguration.c`. This avoids the build failure from
  `-Werror=unused-but-set-variable` without globally weakening warnings.
- The inherited meta-arm task builds host BaseTools and invokes EDK2's build
  frontend for AArch64, the selected target DSC, `RELEASE`, and the `GCC`
  toolchain using Yocto's task environment. Nord additionally enables the
  Qualcomm device-tree framework, using the pinned `edk2-qualcomm-extra`
  source and its DTFramework submodule.
- The install append stages the firmware volume as `uefi.bin`, converts it
  into an AArch64 ELF payload, links it with
  `Silicon/Qualcomm/ElfPayload.lds` at the target's configured ELF entry
  address, and signs it with `qtestsign -v7 aboot` to produce `uefi.elf`.
  The signing tool is provided through the `qtestsign-native` dependency.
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

Build only the Nord firmware recipe:

```sh
kas-container shell --skip repos_check_signatures ci/nord-rrd-open-fw.yml \
  --command 'bitbake edk2-firmware-qcom-nord'
```

Build the configured Nord open-firmware image, including its firmware
dependency:

```sh
kas-container build ci/nord-rrd-open-fw.yml
```

The validated build used `MACHINE = "glymur-crd"` and
`DISTRO = "nodistro"`, with Blacksail-compatible OE-Core, BitBake, and
meta-arm revisions pinned in `ci/base.lock.yml`. The full configured
`core-image-base` build completed all 6,696 tasks successfully; BitBake
reported 15 warnings. This does not validate a qcom-distro image build.

The validated Glymur deploy outputs are:

| Artifact | Deploy path | Size |
|---|---|---:|
| Signed AArch64 ELF | `tmp/deploy/images/glymur-crd/uefi.elf` | 3,211,264 bytes |
| Firmware volume | `tmp/deploy/images/glymur-crd/uefi.bin` | 3,145,728 bytes |

The Nord recipe-only command above completed successfully, including compile,
install, packaging, and deploy. It deploys:

| Artifact | Deploy path | Size |
|---|---|---:|
| Signed AArch64 ELF | `tmp/deploy/images/nord-rrd-open-fw/uefi.elf` | 3,211,264 bytes |
| Firmware volume | `tmp/deploy/images/nord-rrd-open-fw/uefi.bin` | 3,145,728 bytes |

The full Nord `core-image-base` build using
`ci/nord-rrd-open-fw.yml` also completed successfully: all 6,972 BitBake tasks
succeeded. It deployed an 822,083,584-byte ext4 root filesystem and a
428,373,049-byte qcomflash archive beneath
`tmp/deploy/images/nord-rrd-open-fw/`.

The qcomflash archive contains a separate `uefi.elf` (3,068,632 bytes) whose
SHA-256 differs from the standalone EDK2 recipe's `uefi.elf`. The successful
image build therefore does not mean the standalone EDK2 artifact was inserted
into the qcomflash bundle.

The Nord EDK2 dependency builds and deploys these artifacts; it does not
insert them into the U-Boot SPL FIT or automatically change the Nord boot flow.

In the validated workspace, these paths resolve beneath
`/local/mnt/workspace/yocto-uefi/meta-qcom/build/tmp/deploy/images/glymur-crd/`.
The build also produced a `core-image-base` ext4 root filesystem and
qcomflash archive in that directory.

## Build from your fork

Clone your fork's `master` branch, or update an existing checkout, then run
the desired Glymur or Nord build from the repository root.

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

For Nord, `kas-container build ci/nord-rrd-open-fw.yml` builds the configured
open-firmware image and the `edk2-firmware-qcom-nord` machine dependency. To
build only that recipe, use:

```sh
kas-container shell ci/nord-rrd-open-fw.yml \
  --command 'bitbake edk2-firmware-qcom-nord'
```

The Nord outputs are under `tmp/deploy/images/nord-rrd-open-fw/` in the kas
build directory. They are standalone artifacts and are not currently packed
into the SPL FIT or flashed by the Nord open-firmware image flow.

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
