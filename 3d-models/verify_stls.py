#!/usr/bin/env python3
"""verify_stls.py — Automated trimesh QA audit for all AutoRoller STL files.

Checks every STL in 3d-models/stl/ for:
  1. Exact expected file set (all 28 STLs present, no unexpected leftovers)
  2. Closed manifold watertight mesh (`mesh.is_watertight`)
  3. Valid positive volume (`mesh.is_volume` and `mesh.volume > 0`)
  4. Single connected component (`len(mesh.split(only_watertight=False)) == 1`)
  5. Grounded flat on build plate (`abs(mesh.bounds[0][2]) < 0.05`)
  6. Reasonable triangle count and expected bounding box dimensions (mm)

Exits non-zero if ANY check fails on ANY STL.
"""

from __future__ import annotations

import math
import pathlib
import sys
import numpy as np
import trimesh

SCRIPT_DIR = pathlib.Path(__file__).resolve().parent
STL_DIR = SCRIPT_DIR / "stl"

# Expected nominal bounding box ranges: (x_min, x_max, y_min, y_max, z_min, z_max)
def _wheel_box(bead_d: float, pitch: float, teeth: int, double_flat: bool = False):
    pitch_d = pitch / math.sin(math.pi / teeth)
    outer_d = pitch_d + bead_d * 0.72
    wheel_h = bead_d + 0.25 + 2 * 2.2
    collar_h = 5.5 if double_flat else 8.0
    total_h = wheel_h + collar_h
    return (outer_d - 0.8, outer_d + 0.5, outer_d - 0.8, outer_d + 0.5, total_h - 0.3, total_h + 0.3)

EXPECTED_SPECS: dict[str, tuple[float, float, float, float, float, float]] = {
    # 7 Bead wheels
    "bead_wheel_4.5mm_nema17.stl":      _wheel_box(4.5, 6.0, 12),
    "bead_wheel_4.5mm_eu61_nema17.stl": _wheel_box(4.5, 6.1, 12),
    "bead_wheel_6mm_nema17.stl":        _wheel_box(6.0, 9.0, 12),
    "bead_wheel_3mm_nema17.stl":        _wheel_box(3.0, 4.0, 14),
    "bead_wheel_4.5mm_28byj48.stl":     _wheel_box(4.5, 6.0, 10, double_flat=True),
    "bead_wheel_6mm_28byj48.stl":       _wheel_box(6.0, 9.0, 10, double_flat=True),
    "bead_wheel_4.5mm_dc6mm.stl":       _wheel_box(4.5, 6.0, 12),

    # 6 Enclosure bodies
    "body_nema17_34mm_esp32_devkit.stl": (61.5, 62.5, 111.5, 112.5, 39.9, 40.9),
    "body_nema17_40mm_esp32_devkit.stl": (61.5, 62.5, 111.5, 112.5, 46.9, 47.9),
    "body_nema17_34mm_esp32_c3.stl":     (53.5, 54.5,  99.5, 100.5, 39.9, 40.9),
    "body_28byj48_esp32_c3.stl":         (49.5, 50.5, 112.3, 113.3, 28.9, 29.9),
    "body_28byj48_esp32_devkit.stl":     (77.5, 78.5, 109.3, 110.3, 28.9, 29.9),
    "body_dc_jga25_esp32_devkit.stl":    (61.5, 62.5, 102.3, 103.3, 58.9, 59.9),

    # 6 Front covers w/ chain shroud (Z = 3.5 + wheel_h + collar_h)
    "cover_nema17_devkit_chain10.stl":   (61.5, 62.5, 111.5, 112.5, 20.0, 21.3),
    "cover_nema17_devkit_chain6.stl":    (61.5, 62.5, 111.5, 112.5, 21.5, 22.8),
    "cover_nema17_c3_chain10.stl":       (53.5, 54.5,  99.5, 100.5, 20.0, 21.3),
    "cover_28byj48_c3_chain10.stl":      (49.5, 50.5, 112.3, 113.3, 17.5, 18.8),
    "cover_28byj48_devkit_chain10.stl":  (77.5, 78.5, 109.3, 110.3, 17.5, 18.8),
    "cover_dc_jga25_devkit_chain10.stl": (61.5, 62.5, 102.3, 103.3, 20.0, 21.3),

    # 4 Mounting brackets
    "mounting_bracket_vhb.stl":   (55.5, 56.5, 79.5, 80.5,  6.5,  7.5),
    "mounting_bracket_screw.stl": (63.5, 64.5, 79.5, 80.5,  6.9,  7.9),
    "mounting_bracket_clamp.stl": (36.5, 39.5, 47.0, 51.0, 43.5, 44.5),
    "wall_spacer_5mm.stl":        (63.5, 64.5, 79.5, 80.5,  4.8,  5.2),

    # 5 Accessories
    "chain_tensioner.stl":         (33.5, 34.5, 45.5, 46.5, 15.5, 16.5),
    "shaft_adapter_d_to_5mm.stl":  (11.5, 12.5, 11.5, 12.5, 11.7, 12.3),
    "cable_clip.stl":              ( 9.5, 10.6, 23.5, 24.5, 13.7, 14.3),
    "calibration_chain_gauge.stl": (103.5, 104.5, 37.5, 38.5, 4.0, 4.4),
    "led_diffuser.stl":            ( 6.9,  7.5,  6.9,  7.5,  5.0,  5.4),
}


def count_components(mesh: trimesh.Trimesh) -> int:
    """Count edge-connected mesh components via trimesh.split, with DSU fallback."""
    try:
        return int(len(mesh.split(only_watertight=False)))
    except ImportError:
        n_faces = len(mesh.faces)
        if n_faces == 0:
            return 0
        parent = list(range(n_faces))

        def find(x: int) -> int:
            while parent[x] != x:
                parent[x] = parent[parent[x]]
                x = parent[x]
            return x

        for a, b in mesh.face_adjacency:
            ra, rb = find(int(a)), find(int(b))
            if ra != rb:
                parent[rb] = ra

        return len({find(i) for i in range(n_faces)})


def audit_mesh(path: pathlib.Path, spec: tuple[float, float, float, float, float, float] | None) -> tuple[bool, list[str], dict]:
    errors: list[str] = []
    mesh = trimesh.load_mesh(str(path), file_type="stl")

    if not isinstance(mesh, trimesh.Trimesh):
        return False, ["Loaded object is not a Trimesh"], {}

    extents = mesh.extents
    z_min = float(mesh.bounds[0][2])
    tris = int(len(mesh.faces))
    watertight = bool(mesh.is_watertight)
    is_vol = bool(mesh.is_volume)
    vol_cm3 = float(mesh.volume) / 1000.0 if is_vol else 0.0
    n_comp = count_components(mesh)

    if not watertight:
        errors.append("NOT watertight")
    if not is_vol or vol_cm3 <= 0.0:
        errors.append(f"invalid volume ({vol_cm3:.3f} cm^3, is_volume={is_vol})")
    if n_comp != 1:
        errors.append(f"expected 1 component, got {n_comp}")
    if abs(z_min) >= 0.05:
        errors.append(f"z_min={z_min:.4f} mm (must be within ±0.05 of 0)")
    if tris < 100 or tris > 250000:
        errors.append(f"unexpected triangle count ({tris})")
    if not np.all(np.isfinite(extents)):
        errors.append("non-finite extents")

    if spec is not None:
        xmin, xmax, ymin, ymax, zmin_e, zmax_e = spec
        if not (xmin <= extents[0] <= xmax):
            errors.append(f"X={extents[0]:.2f} out of [{xmin:.1f}, {xmax:.1f}]")
        if not (ymin <= extents[1] <= ymax):
            errors.append(f"Y={extents[1]:.2f} out of [{ymin:.1f}, {ymax:.1f}]")
        if not (zmin_e <= extents[2] <= zmax_e):
            errors.append(f"Z={extents[2]:.2f} out of [{zmin_e:.1f}, {zmax_e:.1f}]")

    info = {
        "extents": extents,
        "z_min": z_min,
        "tris": tris,
        "vol_cm3": vol_cm3,
        "watertight": watertight,
        "is_vol": is_vol,
        "n_comp": n_comp,
    }
    return len(errors) == 0, errors, info


def main() -> int:
    if not STL_DIR.is_dir():
        print(f"ERROR: STL directory does not exist: {STL_DIR}")
        return 1

    found = sorted(p.name for p in STL_DIR.glob("*.stl"))
    expected = sorted(EXPECTED_SPECS.keys())

    missing = sorted(set(expected) - set(found))
    extra = sorted(set(found) - set(expected))

    failed = False
    if missing:
        print(f"ERROR: Missing STLs ({len(missing)}): {missing}")
        failed = True
    if extra:
        print(f"WARNING: Unexpected extra STLs ({len(extra)}): {extra}")
        failed = True

    header = f"{'STL Filename':<35} {'Size (X x Y x Z mm)':<22} {'Vol cm3':>7} {'Tris':>7} {'Zmin':>7} {'C':>2} {'Status'}"
    print(header)
    print("-" * len(header))

    passed = 0
    for name in found:
        path = STL_DIR / name
        ok, errs, info = audit_mesh(path, EXPECTED_SPECS.get(name))
        ext = info.get("extents", [0, 0, 0])
        box = f"{ext[0]:5.1f} x {ext[1]:5.1f} x {ext[2]:4.1f}"
        status = "PASS" if ok else "FAIL: " + "; ".join(errs)
        print(
            f"{name:<35} {box:<22} {info.get('vol_cm3', 0):7.2f} "
            f"{info.get('tris', 0):7d} {info.get('z_min', 0):7.3f} "
            f"{info.get('n_comp', 0):2d} {status}"
        )
        if ok:
            passed += 1
        else:
            failed = True

    print("-" * len(header))
    print(f"Summary: {passed}/{len(expected)} expected STLs passed all trimesh QA checks.")

    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
