"""Tests for reading modules and section contributions from the PDB."""

from struct import pack
from types import SimpleNamespace
from unittest.mock import Mock, patch
import pytest
from reccmp.cvdump.parser import SizeRefEntry
from reccmp.cvdump.pdb_modules import SectionContributionVersion, read_sizerefs

# Section, offset, size, characteristics, module (0-based), padding.
FIELDS = pack("<H2x3IH2x", 1, 0x20, 0x10, 0x60501020, 4)


@pytest.mark.parametrize(
    "data, data_crc",
    [
        (
            pack("<I", SectionContributionVersion.V60) + FIELDS + pack("<II", 123, 9),
            123,
        ),
        (
            pack("<I", SectionContributionVersion.V2)
            + FIELDS
            + pack("<III", 123, 9, 7),
            123,
        ),
        # The oldest format has no version number and no checksum.
        (FIELDS, 0),
    ],
)
def test_read_sizerefs(data: bytes, data_crc: int):
    header = SimpleNamespace(
        header_size=0, module_info_size=0, section_contribution_size=len(data)
    )
    with patch("reccmp.cvdump.pdb_modules.read_dbi", return_value=(header, data)):
        assert read_sizerefs(Mock()) == [
            SizeRefEntry(
                module=5,
                section=1,
                offset=0x20,
                size=0x10,
                characteristics=0x60501020,
                data_crc=data_crc,
            )
        ]
