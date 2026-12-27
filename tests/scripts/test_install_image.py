"""The file that is flashed over USB: the bootloader, then the signed app."""
import pathlib
import struct
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "scripts"))
from install_image import APP_START, HEADER_SIZE, SLOT_SIZE, install_image  # noqa: E402

BOOTLOADER = b"B" * 1000


def signed_app(entry=APP_START + HEADER_SIZE + 0x281, size=SLOT_SIZE):
    """An app as imgtool leaves it: a header, the stack and entry addresses, and padding."""
    return (b"H" * HEADER_SIZE + struct.pack("<II", 0x20123000, entry)).ljust(size, b"A")


class InstallImageTest(unittest.TestCase):
    def test_each_part_is_where_the_chip_looks_for_it(self):
        image = install_image(BOOTLOADER, signed_app())
        self.assertEqual(b"\xff" * 0x400, image[:0x400])
        self.assertEqual(BOOTLOADER, image[0x400:0x400 + len(BOOTLOADER)])
        self.assertEqual({0xFF}, set(image[0x400 + len(BOOTLOADER):0x40000]))
        self.assertEqual(signed_app(), image[0x40000:])

    def test_the_largest_bootloader_fits(self):
        largest = b"B" * (0x40000 - 0x400)
        self.assertEqual(signed_app(), install_image(largest, signed_app())[0x40000:])
        with self.assertRaisesRegex(ValueError, "bootloader"):
            install_image(largest + b"B", signed_app())

    def test_an_app_without_its_whole_slot_is_refused(self):
        for size in (SLOT_SIZE - 1, SLOT_SIZE + 1):
            with self.assertRaisesRegex(ValueError, "slot"):
                install_image(BOOTLOADER, signed_app(size=size))

    def test_an_app_built_for_another_address_is_refused(self):
        first, end = APP_START + HEADER_SIZE, APP_START + SLOT_SIZE
        for entry in (first, end - 1):
            install_image(BOOTLOADER, signed_app(entry))
        for entry in (0x08001281, first - 1, end):
            with self.assertRaisesRegex(ValueError, "address"):
                install_image(BOOTLOADER, signed_app(entry))


if __name__ == "__main__":
    unittest.main()
