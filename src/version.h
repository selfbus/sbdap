/*
 * Firmware version, the only place to change it for a release.
 *
 * It is reported as bcdDevice in the USB device descriptor (0xJJMN for
 * version JJ.M.N, readable e.g. with WebUSB as deviceVersionMajor/Minor/
 * Subminor and shown by dfu-util as "ver=") and as the product firmware
 * version in DAP_Info (ID 0x09). Releases are tagged v<major>.<minor>.<patch>.
 * The Windows driver file drivers/DAP42CDC.inf lists each bcdDevice as
 * "Rev_JJMN" and has to be extended for a new version.
 */

#ifndef VERSION_H_INCLUDED
#define VERSION_H_INCLUDED

/*
 * A build can set the version from outside: "make FW_VERSION=2.2.0" defines
 * all three parts (the release workflow does this from the tag v2.2.0).
 */
#ifndef FW_VERSION_MAJOR
#define FW_VERSION_MAJOR 2
#define FW_VERSION_MINOR 2
#define FW_VERSION_PATCH 0
#endif

#if (FW_VERSION_MAJOR > 99) || (FW_VERSION_MINOR > 9) || (FW_VERSION_PATCH > 9)
#error "The version does not fit into bcdDevice (0xJJMN)"
#endif

/* bcdDevice: major as two BCD digits, minor and patch as one each */
#define FW_VERSION_BCD (((FW_VERSION_MAJOR / 10) << 12) | ((FW_VERSION_MAJOR % 10) << 8) | \
                        (FW_VERSION_MINOR << 4) | FW_VERSION_PATCH)

#define FW_VERSION_STR_(x) #x
#define FW_VERSION_STR(x)  FW_VERSION_STR_(x)
#define FW_VERSION_STRING  FW_VERSION_STR(FW_VERSION_MAJOR) "." \
                           FW_VERSION_STR(FW_VERSION_MINOR) "." \
                           FW_VERSION_STR(FW_VERSION_PATCH)

#endif
