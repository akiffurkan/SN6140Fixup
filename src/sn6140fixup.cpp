#include <Headers/plugin_start.hpp>
#include <Headers/kern_api.hpp>
#include <Headers/kern_util.hpp>
#include <IOKit/IOService.h>
#include <libkern/c++/OSNumber.h>

static const char *kIOHDAFamilyPath[] {
    "/System/Library/Extensions/AppleHDA.kext/Contents/PlugIns/IOHDAFamily.kext/Contents/MacOS/IOHDAFamily"
};

static KernelPatcher::KextInfo kextIOHDAFamily {
    "com.apple.iokit.IOHDAFamily",
    kIOHDAFamilyPath,
    arrsize(kIOHDAFamilyPath),
    {true},
    {},
    KernelPatcher::KextInfo::Unloaded
};

static mach_vm_address_t orgHdaExecuteVerb {0};

// XE-HPFIX: Synaptics/Conexant SN6140 (14F1:1F87) reports its headphone pin (node 0x16)
// as vendor-defined (wcaps 0x00F00000) instead of a pin complex (0x00400581), causing
// AppleHDA to reject the entire layout and expose no audio devices.
static IOReturn wrapHdaExecuteVerb(void *dev, uint16_t nid, uint16_t verb, uint16_t param, unsigned int *out, bool wait) {
    IOReturn ret = FunctionCast(wrapHdaExecuteVerb, orgHdaExecuteVerb)(dev, nid, verb, param, out, wait);

    static void *sn6140 = nullptr;
    if (dev != sn6140) {
        auto *entry = OSDynamicCast(IORegistryEntry, reinterpret_cast<OSObject *>(dev));
        auto *vendor = entry ? OSDynamicCast(OSNumber, entry->getProperty("IOHDACodecVendorID")) : nullptr;
        if (!vendor || vendor->unsigned32BitValue() != 0x14F11F87) return ret;
        sn6140 = dev;
    }

    if (ret == kIOReturnSuccess && out && nid == 0x16 && verb == 0xF00 && param == 0x09 && *out == 0x00F00000) {
        static bool logged = false;
        if (!logged) {
            SYSLOG("sn6140", "XE-HPFIX: SN6140 node 0x16 wcaps 0x%x -> 0x00400581", *out);
            logged = true;
        }
        *out = 0x00400581;
    }

    return ret;
}

static void processPatcher(void *, KernelPatcher &patcher, size_t index, mach_vm_address_t address, size_t size) {
    if (kextIOHDAFamily.loadIndex != index) return;
    KernelPatcher::RouteRequest request {
        "__ZN16IOHDACodecDevice11executeVerbEtttPjb",
        wrapHdaExecuteVerb,
        orgHdaExecuteVerb
    };
    if (!patcher.routeMultipleLong(index, &request, 1, address, size)) {
        SYSLOG("sn6140", "XE-HPFIX: failed to route executeVerb");
    } else {
        SYSLOG("sn6140", "XE-HPFIX: routed IOHDACodecDevice::executeVerb");
    }
    patcher.clearError();
}

static const char *bootargOff[] { "-sn6140off" };
static const char *bootargDebug[] { "-sn6140dbg" };
static const char *bootargBeta[] { "-sn6140beta" };

PluginConfiguration ADDPR(config) {
    xStringify(PRODUCT_NAME),
    parseModuleVersion(xStringify(MODULE_VERSION)),
    LiluAPI::AllowNormal | LiluAPI::AllowSafeMode | LiluAPI::AllowInstallerRecovery,
    bootargOff,
    arrsize(bootargOff),
    bootargDebug,
    arrsize(bootargDebug),
    bootargBeta,
    arrsize(bootargBeta),
    KernelVersion::BigSur,
    KernelVersion::Tahoe,
    []() {
        lilu.onKextLoadForce(&kextIOHDAFamily, 1, processPatcher);
    }
};
