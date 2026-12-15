require recipes-bsp/uefi/edk2-firmware.inc

SRC_URI_EDK2 = "gitsm://github.com/qualcomm/edk2.git;protocol=https"
SRC_URI_EDK2_PLATFORMS = "git://github.com/qualcomm/edk2-platforms.git;protocol=https"
SRCBRANCH_edk2 = "master"
SRCBRANCH_edk2_platforms = "master"
SRCREV_edk2 = "b9d8871d3432048a47371e39f5b7413a40e4a774"
SRCREV_edk2-platforms = "171128cac9e561d09f585157a4630e667778af88"

EDK2_PLATFORM = "GlymurOpenBoardPkg"
EDK2_PLATFORM_DSC = "Platform/Qualcomm/GlymurFamily/GlymurOpenBoardPkg/GlymurOpenBoardPkg.dsc"
EDK2_BIN_NAME = "GLYMUR.fd"

COMPATIBLE_MACHINE = "^glymur-crd$"

PACKAGES_PATH:append = ":${S}/edk2-platforms/Platform:${S}/ArmPlatformPkg:${S}/edk2-platforms/Platform/Qualcomm:${S}/edk2-platforms/Silicon/Qualcomm:${S}/edk2-platforms/Platform/Qualcomm/GlymurFamily:${S}/edk2-platforms/Platform/Qualcomm/Common:${S}/edk2-platforms/Silicon/Qualcomm/Common"

DEPENDS += "qtestsign-native"

do_configure:append() {
    ln -s ../../MdePkg/Library/ArmTransferListLib \
        ${S}/ArmPkg/Library/ArmTransferListLib
}

do_compile:prepend() {
    sed -i \
        -e '/UINT64  DDRMemSize;/d' \
        -e '/DDRMemSize    = 0;/d' \
        -e '/DDRMemSize += EntryTable\[EntryIndex\]\.MemSize;/d' \
        ${S}/edk2-platforms/Platform/Qualcomm/QualcommMinPlatformPkg/Library/ArmPlatformLib/PlatformConfiguration.c
}

do_install:append() {
    ${OBJCOPY} -I binary -B aarch64 -O elf64-littleaarch64 \
        ${B}/Build/${EDK2_PLATFORM}/${EDK2_BUILD_MODE}_${EDK_COMPILER}/FV/${EDK2_BIN_NAME} \
        ${B}/edk2-elf.o
    ${LD} ${B}/edk2-elf.o -o ${B}/edk2.elf -EL \
        -T ${S}/edk2-platforms/Silicon/Qualcomm/ElfPayload.lds \
        --defsym=ELFENTRY=0xA7000000 -Ttext=0xA7000000
    qtestsign -v7 aboot -o ${D}/firmware/uefi.elf ${B}/edk2.elf
}

FILES:${PN} += "/firmware/uefi.elf"
