require edk2-firmware-qcom.inc

EDK2_PLATFORM = "NordMinPlatformPkg"
EDK2_PLATFORM_DSC = "Platform/Qualcomm/NordFamily/NordMinPlatformPkg/NordMinPlatformPkg.dsc"
EDK2_BIN_NAME = "NORDMINPLATFORMPKG.fd"
EDK2_ELF_ENTRY = "0xD8D00000"
EDK2_EXTRA_BUILD = "-D QUALCOMM_DEVICETREE_FRAMEWORK_ENABLE=TRUE"

COMPATIBLE_MACHINE = "^nord-rrd-open-fw$"

PACKAGES_PATH:append = ":${S}/edk2-platforms/Platform/Qualcomm/NordFamily"
