"""Join the bootloader and the signed app into the file that is flashed over USB:

    install_image.py bootloader.bin signed_app.bin output.bin

The addresses are those of NXP's flash_partitioning.h, which the bootloader uses.
"""
import pathlib
import struct
import sys

FLASH_START = 0x08000000
BOOTLOADER_START = 0x08000400  # the chip reads how to use its flash from here
APP_START = 0x08040000
HEADER_SIZE = 0x400  # imgtool's, in front of the app
SLOT_SIZE = 0x200000


def install_image(bootloader, app):
    """What to write at FLASH_START. ValueError if it could not start."""
    if BOOTLOADER_START + len(bootloader) > APP_START:
        raise ValueError("the bootloader is too big")
    if len(app) != SLOT_SIZE:
        raise ValueError("the app must fill its slot")
    _, entry = struct.unpack_from("<II", app, HEADER_SIZE)
    if not APP_START + HEADER_SIZE <= entry < APP_START + SLOT_SIZE:
        raise ValueError("the app was built for another address")
    before = b"\xff" * (BOOTLOADER_START - FLASH_START)
    return (before + bootloader).ljust(APP_START - FLASH_START, b"\xff") + app


if __name__ == "__main__":
    first, second, output = map(pathlib.Path, sys.argv[1:])
    output.write_bytes(install_image(first.read_bytes(), second.read_bytes()))
