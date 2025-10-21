#include <errno.h>
#include <stdio.h>
#include <sys/io.h>
#include "pci_compat.h"
#include <string.h>


unsigned int pciReadConfigDword(unsigned char bus, unsigned char device, unsigned char func, unsigned char reg)
{
    unsigned int address = (1U << 31) | (bus << 16) | (device << 11) | (func << 8) | (reg & 0xFC);
    outl(address, 0xCF8);
    return inl(0xCFC);
}

const char* findVendorName(unsigned short ven)
{
        for (int i = 0; i < PCI_VENTABLE_LEN; i++)
        if (PciVenTable[i].VenId == ven)
            return PciVenTable[i].VenShort;
    return "Unknown Vendor";
}

const char* findDeviceName(unsigned short ven, unsigned short dev)
{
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

int main()
{
    if (iopl(3)) {
        printf("Ошибка доступа к портам: %s\n", strerror(errno));
        printf("Запустите программу с правами root: sudo ./program\n");
        return 1;
    }

    printf("Scanning PCI devices...\n");
    printf(" BUS  DEV  FUNC | Vendor  Device | Device Name               | Vendor Name\n");
    printf("-------------------------------------------------------------------------------------------------------------\n");

    int device_count = 0;

    for (int bus = 0; bus < 256; bus++) {
        for (int dev = 0; dev < 32; dev++) {

            unsigned int idData = pciReadConfigDword(bus, dev, 0, 0);
            unsigned short vendor = idData & 0xFFFF;

            if (vendor == 0xFFFF) continue;

            unsigned int headerType = pciReadConfigDword(bus, dev, 0, 0x0C) >> 16;
            int max_func = (headerType & 0x80) ? 8 : 1; // Бит 7 = multi-function

            for (int func = 0; func < max_func; func++) {
                if (func > 0) {
                    idData = pciReadConfigDword(bus, dev, func, 0);
                    vendor = idData & 0xFFFF;
                    if (vendor == 0xFFFF) continue;
                }

                unsigned short device_id = (idData >> 16) & 0xFFFF;
                const char *vendorName = findVendorName(vendor);
                const char* deviceName = findDeviceName(vendor, device_id);

                printf("%3d  %3d   %3d  | 0x%04X  0x%04X | %-25s | \033[34m%s\033[0m\n",
                       bus, dev, func, vendor, device_id, deviceName, vendorName);

                device_count++;




            }
        }
    }

    printf("-------------------------------------------------------------------------------------------------------------\n");
    printf("Total PCI devices found: %d\n", device_count);

    return 0;
}