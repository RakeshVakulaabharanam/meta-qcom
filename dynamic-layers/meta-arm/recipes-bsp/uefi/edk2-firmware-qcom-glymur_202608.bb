require edk2-firmware-qcom.inc

EDK2_PLATFORM = "GlymurOpenBoardPkg"
EDK2_PLATFORM_DSC = "Platform/Qualcomm/GlymurFamily/GlymurOpenBoardPkg/GlymurOpenBoardPkg.dsc"
EDK2_BIN_NAME = "GLYMUR.fd"
EDK2_ELF_ENTRY = "0xA7000000"

COMPATIBLE_MACHINE = "^glymur-crd$"

PACKAGES_PATH:append = ":${S}/edk2-platforms/Platform/Qualcomm/GlymurFamily"
