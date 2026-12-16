require recipes-bsp/uefi/edk2-firmware.inc

PROVIDES:remove = "virtual/bootloader"

SRC_URI_EDK2 = "gitsm://github.com/qualcomm/edk2.git;protocol=https"
SRC_URI_EDK2_PLATFORMS = "git://github.com/qualcomm/edk2-platforms.git;protocol=https"
SRCREV_edk2 = "b9d8871d3432048a47371e39f5b7413a40e4a774"
SRCREV_edk2-platforms = "6d464976b8eb2e1a58944b8c70db4d740a54f0c5"

SRC_URI += "gitsm://github.com/qualcomm/edk2-qualcomm-extra.git;protocol=https;name=qualcomm-extra;branch=main;destsuffix=edk2/edk2-qualcomm-extra"
SRCREV_qualcomm-extra = "dc47a55a6f84f6c3b94356c5a44bc248ff9c0174"
SRCREV_FORMAT .= "_qualcomm-extra"

LIC_FILES_CHKSUM += "file://edk2-qualcomm-extra/LICENSE.txt;md5=6c41be741e6f87a8a9ea496eb644076d"

PACKAGES_PATH:append = ":${S}/edk2-platforms/Platform:${S}/ArmPlatformPkg:${S}/edk2-platforms/Platform/Qualcomm:${S}/edk2-platforms/Silicon/Qualcomm:${S}/edk2-platforms/Platform/Qualcomm/Common:${S}/edk2-platforms/Silicon/Qualcomm/Common:${S}/edk2-qualcomm-extra"

DEPENDS += "qtestsign-native"

python () {
    if not d.getVar('EDK2_ELF_ENTRY'):
        bb.fatal('EDK2_ELF_ENTRY must be set by the device recipe')
}

do_configure:append() {
    sed -i '/^DEFINE GCC_AARCH64_CC_COMMON/ { s/\r//g; /-std=gnu17/! s/$/ -std=gnu17/; }' \
        ${S}/BaseTools/Conf/tools_def.template
    ln -sfn ${S} ${B}/edk2
    ln -sfn ../../MdePkg/Library/ArmTransferListLib \
        ${S}/ArmPkg/Library/ArmTransferListLib
}

do_compile:prepend() {
    sed -i \
        -e '/UINT64  DDRMemSize;/d' \
        -e '/DDRMemSize[[:space:]]*=[[:space:]]*0;/d' \
        -e '/DDRMemSize += EntryTable\[EntryIndex\]\.MemSize;/d' \
        ${S}/edk2-platforms/Platform/Qualcomm/QualcommMinPlatformPkg/Library/ArmPlatformLib/PlatformConfiguration.c
}

do_install:append() {
    ${OBJCOPY} -I binary -B aarch64 -O elf64-littleaarch64 \
        ${B}/Build/${EDK2_PLATFORM}/${EDK2_BUILD_MODE}_${EDK_COMPILER}/FV/${EDK2_BIN_NAME} \
        ${B}/edk2-elf.o
    ${LD} ${B}/edk2-elf.o -o ${B}/edk2.elf -EL \
        -T ${S}/edk2-platforms/Silicon/Qualcomm/ElfPayload.lds \
        --defsym=ELFENTRY=${EDK2_ELF_ENTRY} -Ttext=${EDK2_ELF_ENTRY}
    qtestsign -v7 aboot -o ${D}/firmware/uefi.elf ${B}/edk2.elf
}

FILES:${PN} += "/firmware/uefi.elf"
