#!/usr/bin/env python3
"""Desktop-only QA bridge: authorized AoE II DE data -> portable D2G1 terrain mask."""
import argparse
import math
from pathlib import Path
import struct
from unittest.mock import patch
import zipfile
import zlib

DAT_MEMBER = "resources/_common/dat/empires2_x2_p1.dat"
MAX_DAT = 128 << 20
MAX_CLEAR = 256 << 20
MAX_SCENARIO = 32 << 20


def raw_deflate(data, limit):
    d = zlib.decompressobj(-zlib.MAX_WBITS)
    decoded = d.decompress(data, limit + 1)
    if len(decoded) > limit or not d.eof or d.unused_data or d.unconsumed_tail:
        raise ValueError("Invalid, oversized, or trailing DE compression data")
    return decoded


def validate_file(path, limit):
    if path.is_symlink() or not path.is_file() or not 0 < path.stat().st_size <= limit:
        raise ValueError(f"Invalid local input: {path.name}")


def read_dat(path):
    if path.suffix.lower() == ".zip":
        validate_file(path, 128 << 30)
        with zipfile.ZipFile(path) as z:
            candidates = [e for e in z.infolist() if e.filename == DAT_MEMBER]
            if len(candidates) != 1 or not 0 < candidates[0].file_size <= MAX_DAT:
                raise ValueError("Expected one valid DE DAT in ZIP")
            with z.open(candidates[0]) as stream:
                raw = stream.read(MAX_DAT + 1)
            if len(raw) != candidates[0].file_size:
                raise ValueError("DAT ZIP entry size mismatch")
    else:
        validate_file(path, MAX_DAT)
        with path.open("rb") as f:
            raw = f.read(MAX_DAT + 1)
        if len(raw) > MAX_DAT:
            raise ValueError("DAT grew while reading")
    return raw_deflate(raw, MAX_CLEAR)


def get_costs(dat, civ_name, unit_id):
    civs = [c for c in dat.civs if c.name.casefold() == civ_name.casefold()]
    if len(civs) != 1 or not 0 <= unit_id < len(civs[0].units):
        raise ValueError("Civilization or unit not present")
    unit = civs[0].units[unit_id]
    if unit is None or unit.id != unit_id:
        raise ValueError("DAT unit slot does not match the requested unit")
    t = unit.terrain_restriction
    if not 0 <= t < len(dat.terrain_restrictions):
        raise ValueError("Unit has no terrain restriction table")
    return dat.terrain_restrictions[t].passable_buildable_dmg_multiplier, t


def build_mask(map_data, costs):
    w, h = map_data.map_width, map_data.map_height
    if not (1 <= w <= 512 and 1 <= h <= 512 and len(map_data.terrain) == w * h):
        raise ValueError("Map dimensions outside prototype bounds")
    mask = bytearray()
    for y in range(h):
        for x in range(w):
            tile = map_data.get_tile(x=x, y=y)
            if (tile.x, tile.y) != (x, y):
                raise ValueError("Map library returned transposed/misaligned coordinates")
            tid = int(tile.terrain_id)
            if not 0 <= tid < len(costs) or not math.isfinite(costs[tid]):
                raise ValueError(f"Unknown terrain weight for id {tid}")
            mask.append(costs[tid] > 0)
    return struct.pack("<4sHH", b"D2G1", w, h) + mask


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("dat", type=Path, help="Installed DE DAT or a local ZIP containing it")
    p.add_argument("scenario", type=Path, help="Eligible DE scenario from your own files")
    p.add_argument("output", type=Path, help="New terrain.d2g file; will not overwrite")
    p.add_argument("--civ", required=True)
    p.add_argument("--unit", required=True, type=int)
    a = p.parse_args()
    from importlib.metadata import version
    if version("genieutils-py") != "0.1.2" or version("AoE2ScenarioParser") != "0.9.9":
        p.error("QA readers must match the pinned versions listed in README")
    from AoE2ScenarioParser.scenarios.aoe2_de_scenario import AoE2DEScenario
    from AoE2ScenarioParser.scenarios import aoe2_scenario
    from genieutils.common import ByteHandler
    from genieutils.datfile import DatFile

    decoded = read_dat(a.dat)
    check = ByteHandler(memoryview(decoded))
    dat = DatFile.from_bytes(check)
    if check.offset != len(decoded):
        raise ValueError("DAT reader did not consume the exact payload")
    costs, table = get_costs(dat, a.civ, a.unit)
    validate_file(a.scenario, MAX_SCENARIO)
    if not hasattr(aoe2_scenario, "_decompress_bytes"):
        raise ValueError("Scenario library is missing the bounded decompression entry point")
    with patch.object(aoe2_scenario, "_decompress_bytes", lambda data: raw_deflate(data, MAX_CLEAR)):
        scenario = AoE2DEScenario.from_file(str(a.scenario))
    terrain = build_mask(scenario.map_manager, costs)
    with a.output.open("xb") as f:
        f.write(terrain)
    print(f"Wrote {len(terrain)-8} terrain cells using DAT table {table}")


if __name__ == "__main__":
    main()
