#include <errno.h>
#include <stdio.h>
#include <sys/io.h>
#include "pci_compat.h"
#include <string.h>


int enableIoPrivileges(void);

void scanPCIexpressBus(void);

unsigned int pciReadConfigDword(unsigned char bus, unsigned char device, unsigned char func, unsigned char reg);

const char *findVendorName(unsigned short ven);

const char *findDeviceName(unsigned short ven, unsigned short dev);

int isPCIexpressBridge(unsigned short headerType);

void printDeviceAndVendor(unsigned char bus, unsigned char dev, unsigned char func, unsigned int isData,
                          unsigned int vendor);

void printAdditionalInformation(unsigned char bus, unsigned char dev, unsigned char func);

void printInfoAboutDevice(unsigned char bus, unsigned char dev, unsigned char func);

void printInfoAboutBridge(unsigned char bus, unsigned char dev, unsigned char func);


int main() {
    enableIoPrivileges();
    scanPCIexpressBus();
    return 0;
}

/*--------------------------------------------------------------------------------------------------------------
 * ----------------------------------------------FUNCTION-------------------------------------------------------
 ---------------------------------------------------------------------------------------------------------------*/

int enableIoPrivileges(void) {
    if (iopl(3)) {
        printf("Port access error: %s\n", strerror(errno));
        printf("Run the program with root privileges: sudo ./program\n");
        return 1;
    }
    return -1;
}

void scanPCIexpressBus(void) {
    printf("Scanning PCI devices...\n");
    printf(
        "| \033[97mBUS  DEV  FUNC | Vendor  Device |\033[0m                  \033[1;35mDevice Name\033[0m                  |        \033[1;34mVendor Name\033[0m        |\n");
    printf(
        "|--------------------------------------------------------------------------------------------------------------\n");

    int device_count = 0;

    for (int bus = 0; bus < 256; bus++) {
        for (int dev = 0; dev < 32; dev++) {
            unsigned int idData = pciReadConfigDword(bus, dev, 0, 0);
            unsigned short vendor = idData & 0xFFFF;

            if (vendor == 0xFFFF) continue;

            const unsigned int headerType = pciReadConfigDword(bus, dev, 0, 0x0C) >> 16;
            const int max_func = (headerType & 0x80) ? 8 : 1;

            for (int func = 0; func < max_func; func++) {
                if (func > 0) {
                    idData = pciReadConfigDword(bus, dev, func, 0);
                    vendor = idData & 0xFFFF;
                    if (vendor == 0xFFFF) continue;
                }

                printDeviceAndVendor(bus, dev, func, idData, vendor);

                printAdditionalInformation(bus, dev, func);

                printf(
                    "|--------------------------------------------------------------------------------------------------------------\n");
                device_count++;
            }
        }
    }

    printf("\033[92mTotal PCI devices found:\033[0m \033[97m%d\033[0m\n", device_count);
}

unsigned int pciReadConfigDword(const unsigned char bus, const unsigned char device, const unsigned char func,
                                const unsigned char reg) {
    const unsigned int address = (1U << 31) | (bus << 16) | (device << 11) | (func << 8) | (reg & 0xFC);
    outl(address, 0xCF8);
    return inl(0xCFC);
}

const char *findVendorName(const unsigned short ven) {
    for (int i = 0; i < PCI_VENTABLE_LEN; i++)
        if (PciVenTable[i].VenId == ven)
            return PciVenTable[i].VenShort;
    return "Unknown Vendor";
}

const char *findDeviceName(const unsigned short ven, const unsigned short dev) {
    for (int i = 0; i < PCI_DEVTABLE_LEN; i++) {
        if (PciDevTable[i].VenId == ven && PciDevTable[i].DevId == dev) {
            if (PciDevTable[i].ChipDesc && *PciDevTable[i].ChipDesc)
                return PciDevTable[i].ChipDesc;
            else if (PciDevTable[i].Chip && *PciDevTable[i].Chip)
                return PciDevTable[i].Chip;
            else
                return "Unnamed device";
        }
    }
    return "Unknown device";
}

int isPCIexpressBridge(const unsigned short headerType) {
    return (headerType & 0x7F) == 1 ? 1 : 0;
}

void printDeviceAndVendor(const unsigned char bus, const unsigned char dev, const unsigned char func,
                          const unsigned int isData, const unsigned int vendor) {
    const unsigned short device_id = (isData >> 16) & 0xFFFF;
    const char *vendorName = findVendorName(vendor);
    const char *deviceName = findDeviceName(vendor, device_id);

    printf("|%3d  %3d   %3d  | 0x%04X  0x%04X | \033[35m%-25s\033[0m | \033[34m%s\033[0m\n",
           bus, dev, func, vendor, device_id, deviceName, vendorName);
}

void printAdditionalInformation(const unsigned char bus, const unsigned char dev, const unsigned char func) {
    const unsigned int hdrData = pciReadConfigDword(bus, dev, func, 0x0C);
    const unsigned char headerType = (hdrData >> 16) & 0xFF;

    if (!isPCIexpressBridge(headerType)) {
        printInfoAboutDevice(bus, dev, func);
    } else {
        printInfoAboutBridge(bus, dev, func);
    }
}

void printInfoAboutDevice(const unsigned char bus, const unsigned char dev, const unsigned char func) {
    const unsigned int irqData = pciReadConfigDword(bus, dev, func, 0x3C);
    const unsigned char interruptLine = irqData & 0xFF;
    const unsigned char interruptPin = (irqData >> 8) & 0xFF;

    const char *pinName;
    switch (interruptPin) {
        case 0: pinName = "\033[31m(not used)\033[0m";
            break;
        case 1: pinName = "INTA#";
            break;
        case 2: pinName = "INTB#";
            break;
        case 3: pinName = "INTC#";
            break;
        case 4: pinName = "INTD#";
            break;
        case 5: pinName = "FFh";
            break;
        default: pinName = "UNKNOWN";
            break;
    }

    printf("|                |                | Interrupt Line: ");
    if (interruptLine == 255U) {
        printf("\033[31m(unknown input or not used)\033[0m");
    } else {
        printf("IRQ%d", interruptLine);
    }

    printf(" | Interrupt Pin: %s\n", pinName);
}

void printInfoAboutBridge(const unsigned char bus, const unsigned char dev, const unsigned char func) {
    const unsigned int busData = pciReadConfigDword(bus, dev, func, 0x18);
    const unsigned char primaryBus = busData & 0xFF;
    const unsigned char secondaryBus = (busData >> 8) & 0xFF;
    const unsigned char subordinateBus = (busData >> 16) & 0xFF;

    printf(
        "|                |                | \033[33mBridge buses:\033[0m Primary = %u, Secondary = %u, Subordinate = %u\n",
        primaryBus, secondaryBus, subordinateBus);
}
