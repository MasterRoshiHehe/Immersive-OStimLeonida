#!/usr/bin/env python3
"""Sims 4 WickedWhims (.package) -> OStimGTA (.oanim v2 + OStim JSON) Converter.

Clean-room Python converter reading standard Sims 4 DBPF 2.0/2.1 packages:
  - Parses DBPF index tables (Uncompressed, ZLIB 0x5A42, RefPack 0xFFFF).
  - Decodes `ClipResource` (0x6B20C4F3) + `S3CLIP` (`_pilC3S_`) binary animation tracks
    across all S3CLIP channel formats (palette-indexed F1..F4, 8-bit normalized,
    10-bit HighPrecisionNormalized pos/quat, 12-bit SuperHighPrecision_Quaternion,
    and constant Zero/One/Identity channels).
  - Resolves all 56 canonical OStimGTA humanoid slots (body, fingers, breasts, butt)
    via FNV-1 32-bit bone hashes, evaluates full FK in Sims 4 space, transforms via
    pure SO(3) `C_s4_to_ostim`, and retargets directly onto OStimGTA's canonical
    Skyrim standing anatomical bind pose (`M_SKY_BIND`).
  - Uses the exact anatomical hip-joint midpoint `0.5 * (L_Thigh + R_Thigh)` as
    pelvis root position so feet align cleanly on Z = 0 with zero floating.
  - Parses WickedWhims XML tuning (`0x7DF2169C`) & STBL (`0x220557DA`) to generate
    full OStimGTA scene JSONs (multi-actor roles, actions, furniture mapping,
    playback speed variants, tags, and pack hub links).

Usage:
    python tools/convert_sims4_ww.py path/to/Pack.package --out-dir dist/OStimGTA
    python tools/convert_sims4_ww.py path/to/folder_of_packages --out-dir dist/OStimGTA --pack-name MyWWPack --bake-contacts
"""

from __future__ import annotations

import argparse
import glob
import json
import math
import os
import re
import struct
import sys
import xml.etree.ElementTree as ET
import zlib
from dataclasses import dataclass, field
from typing import Any, Callable, Dict, Iterable, List, Optional, Sequence, Tuple

import numpy as np

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

import oanim_writer as ow  # noqa: E402
import ostim_retarget as rt  # noqa: E402

# ---------------------------------------------------------------------------
# Sims 4 Resource Type Constants & Coordinate Basis
# ---------------------------------------------------------------------------

TYPE_CLIP = 0x6B20C4F3
TYPE_CLIP_HEADER = 0xBC4A5044
TYPE_SNIPPET_XML = 0x7DF2169C
TYPE_STBL = 0x220557DA

# Pure SO(3) basis change: Sims 4 (+X Left, +Y Up, +Z Forward) -> OStimGTA (+X Right, +Y Forward, +Z Up)
C_S4_TO_OSTIM = np.array(
    [
        [-1.0, 0.0, 0.0],
        [ 0.0, 0.0, 1.0],
        [ 0.0, 1.0, 0.0],
    ],
    dtype=np.float64,
)

# Sims 4 canonical standing hip-joint midpoint height (meters; matches Skyrim 0.982m closely)
SIMS4_STANDING_HIP_HEIGHT_M = 0.992


def fnv32(name: str) -> int:
    """Sims 4 FNV-1 32-bit hash (lowercase ASCII, multiply then XOR)."""
    h = 0x811C9DC5
    for b in name.lower().encode("ascii"):
        h = ((h * 0x01000193) ^ b) & 0xFFFFFFFF
    return h


# ---------------------------------------------------------------------------
# Sims 4 Adult Humanoid Skeleton Tree & Canonical 56-Slot Mapping
# ---------------------------------------------------------------------------

S4_BONE_PARENTS: Dict[str, Optional[str]] = {
    "b__ROOT__": None,
    "b__ROOT_bind__": "b__ROOT__",
    "b__Pelvis__": "b__ROOT_bind__",
    "b__Spine0__": "b__ROOT_bind__",
    "b__Spine1__": "b__Spine0__",
    "b__Spine2__": "b__Spine1__",
    "b__Neck__": "b__Spine2__",
    "b__Head__": "b__Neck__",
    "b__L_Clavicle__": "b__Spine2__",
    "b__L_UpperArm__": "b__L_Clavicle__",
    "b__L_Forearm__": "b__L_UpperArm__",
    "b__L_Hand__": "b__L_Forearm__",
    "b__R_Clavicle__": "b__Spine2__",
    "b__R_UpperArm__": "b__R_Clavicle__",
    "b__R_Forearm__": "b__R_UpperArm__",
    "b__R_Hand__": "b__R_Forearm__",
    "b__L_Thigh__": "b__Pelvis__",
    "b__L_Calf__": "b__L_Thigh__",
    "b__L_Foot__": "b__L_Calf__",
    "b__L_Toe__": "b__L_Foot__",
    "b__R_Thigh__": "b__Pelvis__",
    "b__R_Calf__": "b__R_Thigh__",
    "b__R_Foot__": "b__R_Calf__",
    "b__R_Toe__": "b__R_Foot__",
    # Breasts & Butt (slots 52..55)
    "b__CAS_L_Breast__": "b__Spine2__",
    "b__CAS_R_Breast__": "b__Spine2__",
    "b__L_Butt__": "b__Pelvis__",
    "b__R_Butt__": "b__Pelvis__",
}

for _side in ("L", "R"):
    for _fg in ("Thumb", "Index", "Mid", "Ring", "Pinky"):
        S4_BONE_PARENTS[f"b__{_side}_{_fg}0__"] = f"b__{_side}_Hand__"
        S4_BONE_PARENTS[f"b__{_side}_{_fg}1__"] = f"b__{_side}_{_fg}0__"
        S4_BONE_PARENTS[f"b__{_side}_{_fg}2__"] = f"b__{_side}_{_fg}1__"

# Canonical 56-slot mapping: (slot_id, s4_bone_name)
S4_SLOT_BONES: List[Tuple[int, str]] = [
    (0, "b__Pelvis__"),
    (1, "b__Spine0__"),
    (2, "b__Spine1__"),
    (3, "b__Spine2__"),
    (4, "b__Neck__"),
    (5, "b__Head__"),
    (6, "b__L_Clavicle__"),
    (7, "b__L_UpperArm__"),
    (8, "b__L_Forearm__"),
    (9, "b__L_Hand__"),
    (10, "b__R_Clavicle__"),
    (11, "b__R_UpperArm__"),
    (12, "b__R_Forearm__"),
    (13, "b__R_Hand__"),
    (14, "b__L_Thigh__"),
    (15, "b__L_Calf__"),
    (16, "b__L_Foot__"),
    (17, "b__L_Toe__"),
    (18, "b__R_Thigh__"),
    (19, "b__R_Calf__"),
    (20, "b__R_Foot__"),
    (21, "b__R_Toe__"),
]
# 22..36 Left fingers, 37..51 Right fingers
_slot_cursor = 22
for _side in ("L", "R"):
    for _fg in ("Thumb", "Index", "Mid", "Ring", "Pinky"):
        for _ji in range(3):
            S4_SLOT_BONES.append((_slot_cursor, f"b__{_side}_{_fg}{_ji}__"))
            _slot_cursor += 1
# 52..55 XPMSSE extras
S4_SLOT_BONES.extend([
    (52, "b__CAS_L_Breast__"),
    (53, "b__CAS_R_Breast__"),
    (54, "b__L_Butt__"),
    (55, "b__R_Butt__"),
])

S4_HASH_TO_BONE: Dict[int, str] = {fnv32(b): b for b in S4_BONE_PARENTS}


def _build_s4_topo_order() -> List[str]:
    order: List[str] = []
    visited: set[str] = set()

    def visit(b: str) -> None:
        if b in visited:
            return
        par = S4_BONE_PARENTS[b]
        if par is not None:
            visit(par)
        visited.add(b)
        order.append(b)

    for b in S4_BONE_PARENTS:
        visit(b)
    return order


S4_TOPO_ORDER: List[str] = _build_s4_topo_order()


# ---------------------------------------------------------------------------
# DBPF 2.0 / 2.1 Package Reader (Uncompressed, ZLIB 0x5A42, RefPack 0xFFFF)
# ---------------------------------------------------------------------------

def decompress_refpack(data: bytes) -> bytes:
    """Decompress EA Maxis RefPack / QFS payload (0x10FB)."""
    if len(data) < 5:
        return data
    pos = 0
    b0, b1 = data[0], data[1]
    if (b1 != 0xFB) or ((b0 & 0x3E) != 0x10):
        # Some DBPF records prepend a 4-byte uncompressed size before 0x10FB
        if len(data) >= 9 and data[5] == 0xFB and (data[4] & 0x3E) == 0x10:
            pos = 4
            b0, b1 = data[4], data[5]
        else:
            return data
    pos += 2
    size_bytes = 4 if (b0 & 0x80) else 3
    if b0 & 0x01:
        pos += size_bytes  # skip optional compressed size field
    uncomp_size = int.from_bytes(data[pos:pos + size_bytes], "big")
    pos += size_bytes

    out = bytearray()
    n = len(data)
    while pos < n:
        ctrl = data[pos]
        pos += 1
        if ctrl < 0x80:
            if pos >= n:
                break
            b2 = data[pos]; pos += 1
            plain = ctrl & 0x03
            copy_len = ((ctrl & 0x1C) >> 2) + 3
            copy_off = ((ctrl & 0x60) << 3) + b2 + 1
        elif ctrl < 0xC0:
            if pos + 1 >= n:
                break
            b2, b3 = data[pos], data[pos + 1]; pos += 2
            plain = (b2 & 0xC0) >> 6
            copy_len = (ctrl & 0x3F) + 4
            copy_off = ((b2 & 0x3F) << 8) + b3 + 1
        elif ctrl < 0xE0:
            if pos + 2 >= n:
                break
            b2, b3, b4 = data[pos], data[pos + 1], data[pos + 2]; pos += 3
            plain = ctrl & 0x03
            copy_len = ((ctrl & 0x0C) << 6) + b4 + 5
            copy_off = ((ctrl & 0x10) << 12) + (b2 << 8) + b3 + 1
        elif ctrl < 0xFC:
            plain = ((ctrl & 0x1F) + 1) * 4
            copy_len = 0
            copy_off = 0
        else:
            plain = ctrl & 0x03
            if plain:
                out.extend(data[pos:pos + plain])
            break

        if plain:
            out.extend(data[pos:pos + plain])
            pos += plain
        if copy_len:
            start = len(out) - copy_off
            if start < 0:
                break
            for _ in range(copy_len):
                out.append(out[start])
                start += 1
    return bytes(out[:uncomp_size]) if uncomp_size else bytes(out)


@dataclass
class DBPFResource:
    res_type: int
    res_group: int
    instance: int
    comp_type: int
    data: bytes


def read_dbpf_package(path: str) -> List[DBPFResource]:
    """Read all resources from a Sims 4 DBPF 2.0/2.1 `.package` file."""
    with open(path, "rb") as f:
        buf = f.read()
    if len(buf) < 96 or buf[:4] != b"DBPF":
        raise ValueError(f"Not a valid DBPF package: {path}")

    idx_count = struct.unpack_from("<I", buf, 0x24)[0]
    idx_pos_32 = struct.unpack_from("<I", buf, 0x28)[0]
    idx_pos_64 = struct.unpack_from("<Q", buf, 0x40)[0]
    idx_pos = idx_pos_64 if idx_pos_64 else idx_pos_32
    if idx_pos <= 0 or idx_pos >= len(buf):
        raise ValueError(f"Invalid DBPF index position {idx_pos} in {path}")

    pos = idx_pos
    idx_flags = struct.unpack_from("<I", buf, pos)[0]; pos += 4
    const_type = struct.unpack_from("<I", buf, pos)[0] if (idx_flags & 1) else None
    if idx_flags & 1:
        pos += 4
    const_group = struct.unpack_from("<I", buf, pos)[0] if (idx_flags & 2) else None
    if idx_flags & 2:
        pos += 4
    const_inst_hi = struct.unpack_from("<I", buf, pos)[0] if (idx_flags & 4) else None
    if idx_flags & 4:
        pos += 4

    out: List[DBPFResource] = []
    for _ in range(idx_count):
        if const_type is None:
            rt = struct.unpack_from("<I", buf, pos)[0]; pos += 4
        else:
            rt = const_type
        if const_group is None:
            rg = struct.unpack_from("<I", buf, pos)[0]; pos += 4
        else:
            rg = const_group
        if const_inst_hi is None:
            ih = struct.unpack_from("<I", buf, pos)[0]; pos += 4
        else:
            ih = const_inst_hi
        il = struct.unpack_from("<I", buf, pos)[0]; pos += 4
        inst = (ih << 32) | il

        offset, msize, _usize = struct.unpack_from("<III", buf, pos); pos += 12
        extended = bool(msize & 0x80000000)
        csize = msize & 0x7FFFFFFF
        comp_type = 0
        if extended:
            comp_type, _unk = struct.unpack_from("<HH", buf, pos); pos += 4

        raw = buf[offset:offset + csize]
        if comp_type == 0x5A42:
            payload = zlib.decompress(raw)
        elif comp_type == 0xFFFF:
            payload = decompress_refpack(raw)
        else:
            payload = raw
        out.append(DBPFResource(rt, rg, inst, comp_type, payload))
    return out


def parse_stbl(data: bytes) -> Dict[int, str]:
    """Parse Sims 4 STBL (0x220557DA) string table into {fnv32_hash: string}."""
    if len(data) < 21 or data[:4] != b"STBL":
        return {}
    ver = struct.unpack_from("<H", data, 4)[0]
    if ver != 5:
        return {}
    entry_count = struct.unpack_from("<Q", data, 7)[0]
    pos = 21
    table: Dict[int, str] = {}
    for _ in range(entry_count):
        if pos + 7 > len(data):
            break
        key, _flags, slen = struct.unpack_from("<IBH", data, pos); pos += 7
        s = data[pos:pos + slen].decode("utf-8", "replace"); pos += slen
        table[key] = s
    return table


# ---------------------------------------------------------------------------
# Sims 4 ClipResource (0x6B20C4F3) + S3CLIP (`_pilC3S_`) Decoder
# ---------------------------------------------------------------------------

@dataclass
class S4Clip:
    instance: int
    clip_name: str
    source_asset: str
    duration: float
    tick_length: float
    num_ticks: int
    initial_offset_q: np.ndarray  # (4,) xyzw
    initial_offset_t: np.ndarray  # (3,)
    # bone_name -> (times (K,), values (K, 3) or (K, 4))
    pos_tracks: Dict[str, Tuple[np.ndarray, np.ndarray]] = field(default_factory=dict)
    rot_tracks: Dict[str, Tuple[np.ndarray, np.ndarray]] = field(default_factory=dict)


def _decode_s3clip_channel(
    buf: bytes,
    s3_off: int,
    data_off: int,
    offset_v: float,
    scale_v: float,
    num_frames: int,
    ctype: int,
    palette: np.ndarray,
    tick_length: float,
) -> Optional[Tuple[np.ndarray, np.ndarray]]:
    """Decode one S3CLIP channel into (times_sec, values_array)."""
    # Constant channel types (width = 0)
    if ctype in (9, 10, 11, 12):  # F1..F4_Zero
        n = ctype - 8
        return np.array([0.0], dtype=np.float64), np.zeros((1, n), dtype=np.float64)
    if ctype in (13, 14, 15, 16):  # F1..F4_One
        n = ctype - 12
        return np.array([0.0], dtype=np.float64), np.ones((1, n), dtype=np.float64)
    if ctype == 17:  # F4_QuaternionIdentity
        return np.array([0.0], dtype=np.float64), np.array([[0.0, 0.0, 0.0, 1.0]], dtype=np.float64)

    if num_frames <= 0:
        return None

    pos = s3_off + data_off
    times = np.empty(num_frames, dtype=np.float64)

    # Palette-indexed F1..F4 (width=2)
    if ctype in (1, 2, 3, 4):
        cnt = ctype
        pad = 2 if (cnt % 2 != 0) else 0
        stride = 4 + cnt * 2 + pad
        vals = np.empty((num_frames, cnt), dtype=np.float64)
        for fi in range(num_frames):
            st, fl = struct.unpack_from("<HH", buf, pos)
            idxs = struct.unpack_from(f"<{cnt}H", buf, pos + 4)
            pos += stride
            times[fi] = st * tick_length
            for k in range(cnt):
                u = float(palette[idxs[k]]) if idxs[k] < len(palette) else 0.0
                if fl & (1 << k):
                    u = -u
                vals[fi, k] = u * scale_v + offset_v
        return times, vals

    # 8-bit normalized F1..F4_Normalized (width=1)
    if ctype in (5, 6, 7, 8):
        cnt = ctype - 4
        stride = 8  # 4-byte header + 4 bytes padded
        vals = np.empty((num_frames, cnt), dtype=np.float64)
        for fi in range(num_frames):
            st, fl = struct.unpack_from("<HH", buf, pos)
            bs = buf[pos + 4:pos + 4 + cnt]
            pos += stride
            times[fi] = st * tick_length
            for k in range(cnt):
                u = bs[k] / 255.0
                if fl & (1 << k):
                    u = -u
                vals[fi, k] = u * scale_v + offset_v
        return times, vals

    # 10-bit packed F3_HighPrecisionNormalized (ctype=18)
    if ctype == 18:
        raw_arr = np.frombuffer(buf, dtype=np.dtype([("t", "<u2"), ("f", "<u2"), ("p", "<u4")]), count=num_frames, offset=pos)
        times = raw_arr["t"].astype(np.float64) * tick_length
        fl = raw_arr["f"]
        pk = raw_arr["p"]
        u0 = (pk & 0x3FF).astype(np.float64) / 1023.0
        u1 = ((pk >> 10) & 0x3FF).astype(np.float64) / 1023.0
        u2 = ((pk >> 20) & 0x3FF).astype(np.float64) / 1023.0
        u0 = np.where((fl & 1) != 0, -u0, u0) * scale_v + offset_v
        u1 = np.where((fl & 2) != 0, -u1, u1) * scale_v + offset_v
        u2 = np.where((fl & 4) != 0, -u2, u2) * scale_v + offset_v
        return times, np.stack([u0, u1, u2], axis=-1)

    # 10-bit packed quaternions: ctype=19 (F4_HighPrecisionNormalized_Quaternion) & ctype=21 (F3_HighPrecisionNormalized_Quaternion)
    if ctype in (19, 21):
        raw_arr = np.frombuffer(buf, dtype=np.dtype([("t", "<u2"), ("f", "<u2"), ("p", "<u4")]), count=num_frames, offset=pos)
        times = raw_arr["t"].astype(np.float64) * tick_length
        fl = raw_arr["f"]
        pk = raw_arr["p"]
        u0 = (pk & 0x3FF).astype(np.float64) / 1023.0
        u1 = ((pk >> 10) & 0x3FF).astype(np.float64) / 1023.0
        u2 = ((pk >> 20) & 0x3FF).astype(np.float64) / 1023.0
        if ctype == 19:
            u0 = np.where((fl & 1) != 0, -u0, u0) * scale_v + offset_v
            u1 = np.where((fl & 2) != 0, -u1, u1) * scale_v + offset_v
            u2 = np.where((fl & 4) != 0, -u2, u2) * scale_v + offset_v
        else:
            u0 = np.where((fl & 1) != 0, -u0, u0)
            u1 = np.where((fl & 2) != 0, -u1, u1)
            u2 = np.where((fl & 4) != 0, -u2, u2)
        w = np.sqrt(np.maximum(0.0, 1.0 - (u0 * u0 + u1 * u1 + u2 * u2)))
        w = np.where((fl & 8) != 0, -w, w)
        return times, ow.normalize_quats(np.stack([u0, u1, u2, w], axis=-1))

    # 12-bit stored in 4x u16: ctype=20 (F4_SuperHighPrecision_Quaternion)
    if ctype == 20:
        raw_arr = np.frombuffer(
            buf,
            dtype=np.dtype([("t", "<u2"), ("f", "<u2"), ("u", "<u2", (4,))]),
            count=num_frames,
            offset=pos,
        )
        times = raw_arr["t"].astype(np.float64) * tick_length
        fl = raw_arr["f"][:, None]
        u = raw_arr["u"].astype(np.float64) / 4095.0
        signs = np.array([1, 2, 4, 8], dtype=np.uint16)[None, :]
        u = np.where((fl & signs) != 0, -u, u) * scale_v + offset_v
        return times, ow.normalize_quats(u)

    return None


def parse_s4_clip_resource(instance: int, payload: bytes) -> Optional[S4Clip]:
    """Parse a Sims 4 ClipResource (0x6B20C4F3) payload."""
    if len(payload) < 48:
        return None
    s3_off = payload.find(b"_pilC3S_")
    if s3_off < 0:
        return None

    _ver, _flags, dur = struct.unpack_from("<IIf", payload, 0)
    iq = np.array(struct.unpack_from("<ffff", payload, 12), dtype=np.float64)
    it = np.array(struct.unpack_from("<fff", payload, 28), dtype=np.float64)
    if np.linalg.norm(iq) < 1e-6:
        iq = np.array([0.0, 0.0, 0.0, 1.0], dtype=np.float64)
    else:
        iq /= np.linalg.norm(iq)

    (
        _tok, _s3ver, _s3flg, tick_len, num_ticks, _pad,
        ch_count, pal_size, ch_off, pal_off, nm_off, src_off,
    ) = struct.unpack_from("<8sIIfHHIIIIII", payload, s3_off)

    if tick_len <= 0.0 or not math.isfinite(tick_len):
        tick_len = 1.0 / 30.0
    if dur <= 0.0 or not math.isfinite(dur):
        dur = max(0.0, (num_ticks - 1) * tick_len)

    nm_end = payload.find(b"\x00", s3_off + nm_off)
    src_end = payload.find(b"\x00", s3_off + src_off)
    clip_name = payload[s3_off + nm_off:nm_end].decode("utf-8", "replace") if nm_end >= 0 else ""
    src_asset = payload[s3_off + src_off:src_end].decode("utf-8", "replace") if src_end >= 0 else ""

    if pal_size > 0:
        palette = np.frombuffer(payload, dtype="<f4", count=pal_size, offset=s3_off + pal_off)
    else:
        palette = np.empty(0, dtype=np.float32)

    clip = S4Clip(
        instance=instance,
        clip_name=clip_name,
        source_asset=src_asset,
        duration=float(dur),
        tick_length=float(tick_len),
        num_ticks=int(num_ticks),
        initial_offset_q=iq,
        initial_offset_t=it,
    )

    for ci in range(ch_count):
        doff, target, off_v, scl_v, nfr, ctype, sub = struct.unpack_from(
            "<IIffHBB", payload, s3_off + ch_off + ci * 20
        )
        bname = S4_HASH_TO_BONE.get(target)
        if bname is None:
            continue
        if sub not in (1, 2):  # 1 = Translation, 2 = Orientation
            continue
        decoded = _decode_s3clip_channel(payload, s3_off, doff, off_v, scl_v, nfr, ctype, palette, tick_len)
        if decoded is None:
            continue
        t_arr, v_arr = decoded
        if sub == 1 and v_arr.shape[-1] == 3:
            clip.pos_tracks[bname] = (t_arr, v_arr)
        elif sub == 2 and v_arr.shape[-1] == 4:
            clip.rot_tracks[bname] = (t_arr, v_arr)

    return clip


# ---------------------------------------------------------------------------
# Sims 4 FK -> OStimGTA 56-Slot Retargeting
# ---------------------------------------------------------------------------

def evaluate_s4_clip_to_ostim(
    clip: S4Clip,
    sample_times: np.ndarray,
) -> Dict[str, Any]:
    """Evaluate a Sims 4 S4Clip at uniform `sample_times` into OStimGTA character space.

    Returns dict with:
      pelvis_pos:     (F, 3) anatomical hip midpoint in OStim meters (+X Right, +Y Fwd, +Z Up)
      support_pts:    (F, 6, 3) feet/toes/knees in OStim meters (for group floor alignment)
      q_deltas:       (F, num_bones, 4) canonical Skyrim bind-relative world deltas
      slot_ids:       List[int] (52 or 56 slots)
    """
    F = len(sample_times)

    # 1. Resample all available bone local tracks onto uniform sample_times
    lpos: Dict[str, np.ndarray] = {}
    lrot: Dict[str, np.ndarray] = {}
    for b in S4_TOPO_ORDER:
        if b in clip.pos_tracks:
            kt, kv = clip.pos_tracks[b]
            lpos[b] = rt.resample_vec3_track(kt, kv, sample_times)
        else:
            lpos[b] = np.zeros((F, 3), dtype=np.float64)
        if b in clip.rot_tracks:
            kt, kq = clip.rot_tracks[b]
            lrot[b] = rt.resample_quat_track(kt, kq, sample_times)
        else:
            q_id = np.zeros((F, 4), dtype=np.float64)
            q_id[:, 3] = 1.0
            lrot[b] = q_id

    # Apply ClipResource initial offset to b__ROOT__ if present
    if np.linalg.norm(clip.initial_offset_t) > 1e-6:
        lpos["b__ROOT__"] = lpos["b__ROOT__"] + clip.initial_offset_t[None, :]
    if abs(float(clip.initial_offset_q[3])) < 0.999999:
        lrot["b__ROOT__"] = rt.qmul(
            np.broadcast_to(clip.initial_offset_q, (F, 4)),
            lrot["b__ROOT__"],
        )

    # 2. Vectorized FK in Sims 4 space
    wpos_s4: Dict[str, np.ndarray] = {}
    wrot_s4: Dict[str, np.ndarray] = {}
    for b in S4_TOPO_ORDER:
        par = S4_BONE_PARENTS[b]
        if par is None:
            wpos_s4[b] = lpos[b]
            wrot_s4[b] = lrot[b]
        else:
            wpos_s4[b] = wpos_s4[par] + rt.qrot(wrot_s4[par], lpos[b])
            wrot_s4[b] = ow.normalize_quats(rt.qmul(wrot_s4[par], lrot[b]))

    # 3. Convert positions & orientations to OStimGTA space (+X Right, +Y Forward, +Z Up)
    wpos_o = {b: p @ C_S4_TO_OSTIM.T for b, p in wpos_s4.items()}

    # Use anatomical hip-joint midpoint as pelvis rootPos (matches Skyrim PELVIS within ~1 cm!)
    if "b__L_Thigh__" in clip.pos_tracks and "b__R_Thigh__" in clip.pos_tracks:
        pelvis_pos = 0.5 * (wpos_o["b__L_Thigh__"] + wpos_o["b__R_Thigh__"])
    else:
        pelvis_pos = wpos_o["b__Pelvis__"].copy()

    # Lowest anatomical support points for floor alignment
    support_bones = [
        b for b in ("b__L_Toe__", "b__R_Toe__", "b__L_Foot__", "b__R_Foot__", "b__L_Calf__", "b__R_Calf__", "b__Pelvis__")
        if b in wpos_o
    ]
    support_pts = np.stack([wpos_o[b] for b in support_bones], axis=1)  # (F, K, 3)

    # Include slots 52..55 only when breast & butt bones are actually animated in the clip
    has_extras = all(
        b in clip.rot_tracks for b in ("b__CAS_L_Breast__", "b__CAS_R_Breast__", "b__L_Butt__", "b__R_Butt__")
    )
    active_slots = S4_SLOT_BONES if has_extras else S4_SLOT_BONES[:52]
    slot_ids = [sid for sid, _ in active_slots]

    # 4. Exact canonical Skyrim bind-pose delta per slot:
    #    R_pose_ostim = C_S4_TO_OSTIM @ R_world_s4(t)   (columns = +X, +Y, +Z in OStim world)
    #    R_delta      = R_pose_ostim @ M_SKY_BIND[slot]^T
    q_deltas = np.empty((F, len(active_slots), 4), dtype=np.float64)
    for bi, (sid, bname) in enumerate(active_slots):
        R_s4 = rt.quats_to_rotmats(wrot_s4[bname])  # (F, 3, 3)
        R_ostim = np.einsum("ij,fjk->fik", C_S4_TO_OSTIM, R_s4)
        R_delta = np.einsum("fij,jk->fik", R_ostim, rt.M_SKY_BIND_T[sid])
        q_deltas[:, bi, :] = ow.enforce_hemisphere_continuity(rt.rotmats_to_quats(R_delta))

    return {
        "pelvis_pos": pelvis_pos,
        "support_pts": support_pts,
        "q_deltas": q_deltas,
        "slot_ids": slot_ids,
        "wpos_o": wpos_o,
    }


# ---------------------------------------------------------------------------
# WickedWhims XML Metadata Parser & OStim Scene Mapping
# ---------------------------------------------------------------------------

WW_FURNITURE_MAP: Dict[str, str] = {
    "FLOOR": "",
    "BEACH_TOWEL": "",
    "RUG": "",
    "GROUND": "",
    "POOL": "",
    "DOUBLE_BED": "bed",
    "SINGLE_BED": "bed",
    "BED": "bed",
    "MATTRESS": "bed",
    "SOFA": "bench",
    "LOVESEAT": "bench",
    "BENCH": "bench",
    "BENCH_OUTDOOR": "bench",
    "OTTOMAN": "bench",
    "CHAIR_DINING": "chair",
    "CHAIR_LIVING": "chair",
    "CHAIR_LOUNGE": "chair",
    "CHAIR_DESK": "chair",
    "STOOL": "chair",
    "TOILET": "chair",
    "BATHTUB": "bed",
    "TABLE_DINING": "table",
    "COUNTER": "table",
    "DESK": "table",
    "BAR": "table",
    "WALL": "wall",
    "SHOWER": "wall",
    "MIRROR": "wall",
    "WINDOW": "wall",
}


@dataclass
class WWActorDef:
    actor_id: int
    clip_name: str
    anim_type: str
    genders: str
    naked_type: str
    interactions: List[Tuple[int, str, str, bool]]  # (target_id, category, cum_layers, cum_inside)


@dataclass
class WWAnimDef:
    display_name: str
    author: str
    category: str
    locations: List[str]
    tags: List[str]
    loops: int
    actors: List[WWActorDef]


def _xml_text(el: ET.Element, name: str) -> str:
    node = el.find(f"T[@n='{name}']")
    return node.text.strip() if (node is not None and node.text) else ""


def parse_ww_xml(xml_bytes: bytes, stbl: Dict[int, str]) -> List[WWAnimDef]:
    """Parse a WickedWhimsAnimationPackage XML snippet resource (0x7DF2169C)."""
    try:
        root = ET.fromstring(xml_bytes.decode("utf-8", "replace"))
    except ET.ParseError:
        return []
    if root.attrib.get("c") != "WickedWhimsAnimationPackage":
        return []

    out: List[WWAnimDef] = []
    for u in root.findall(".//L[@n='animations_list']/U"):
        raw_name = _xml_text(u, "animation_raw_display_name")
        if not raw_name:
            name_hash_str = _xml_text(u, "animation_display_name")
            if name_hash_str:
                try:
                    raw_name = stbl.get(int(name_hash_str, 0), "")
                except ValueError:
                    pass
        author = _xml_text(u, "animation_author")
        cat = _xml_text(u, "animation_category").upper()
        locs = [x.strip().upper() for x in _xml_text(u, "animation_locations").split(",") if x.strip()]
        tags = [x.strip().lower() for x in _xml_text(u, "animation_tags").split(",") if x.strip()]
        try:
            loops = int(_xml_text(u, "animation_loops") or "1")
        except ValueError:
            loops = 1

        actors: List[WWActorDef] = []
        for ac in u.findall("L[@n='animation_actors_list']/U"):
            try:
                aid = int(_xml_text(ac, "actor_id") or str(len(actors)))
            except ValueError:
                aid = len(actors)
            cname = _xml_text(ac, "animation_clip_name")
            atype = _xml_text(ac, "animation_type").upper()
            genders = _xml_text(ac, "animation_genders").upper()
            naked = _xml_text(ac, "animation_naked_type").upper()
            inter: List[Tuple[int, str, str, bool]] = []
            for iu in ac.findall("L[@n='actor_interactions']/U"):
                try:
                    tid = int(_xml_text(iu, "receiving_actor_id") or "-1")
                except ValueError:
                    tid = -1
                icat = _xml_text(iu, "receiving_actor_category").upper()
                clayers = _xml_text(iu, "receiving_actor_cum_layers").upper()
                cinside = _xml_text(iu, "receiving_actor_cum_inside") == "1"
                if tid >= 0:
                    inter.append((tid, icat, clayers, cinside))
            if cname:
                actors.append(WWActorDef(aid, cname, atype, genders, naked, inter))

        if actors:
            actors.sort(key=lambda a: a.actor_id)
            if not raw_name:
                raw_name = actors[0].clip_name.split(":")[-1]
            out.append(WWAnimDef(raw_name, author, cat, locs, tags, loops, actors))
    return out


def _ww_gender_to_ostim(g: str) -> Optional[str]:
    u = g.upper()
    if "BOTH" in u:
        return None
    if "FEMALE" in u:
        return "female"
    if "MALE" in u:
        return "male"
    return None


def _ww_location_to_ostim_furniture(locs: Sequence[str]) -> str:
    if not locs:
        return ""
    # Prefer ground if FLOOR / BEACH_TOWEL / RUG is among allowed locations
    for loc in locs:
        if WW_FURNITURE_MAP.get(loc) == "":
            return ""
    for loc in locs:
        if loc in WW_FURNITURE_MAP:
            return WW_FURNITURE_MAP[loc]
    return ""


def _ww_to_ostim_actions(
    anim: WWAnimDef,
    actor_sexes: List[Optional[str]],
    valid_actions: set[str],
) -> List[Dict[str, Any]]:
    """Map WW animation_category + actor_interactions to valid OStimGTA action dicts."""
    actions: List[Dict[str, Any]] = []
    seen: set[Tuple[str, int, int]] = set()
    id_to_slot = {a.actor_id: idx for idx, a in enumerate(anim.actors)}
    n = len(anim.actors)

    def add_act(atype: str, a: int, t: int) -> None:
        if valid_actions and atype not in valid_actions:
            return
        if not (0 <= a < n and 0 <= t < n):
            return
        k = (atype, a, t)
        if k not in seen:
            seen.add(k)
            actions.append({"type": atype, "actor": a, "target": t})

    if n == 1:
        sex0 = actor_sexes[0]
        if anim.category in ("HANDJOB", "VAGINAL", "CLIMAX"):
            add_act("malemasturbation" if sex0 == "male" else "femalemasturbation", 0, 0)
        return actions

    # Determine dominant male/female indices for standard 2P+ action direction
    male_slots = [i for i, sx in enumerate(actor_sexes) if sx == "male"]
    fem_slots = [i for i, sx in enumerate(actor_sexes) if sx == "female"]
    p_a = male_slots[0] if male_slots else 0
    p_t = fem_slots[0] if fem_slots else (1 if p_a == 0 else 0)

    cat = anim.category
    if cat == "VAGINAL":
        add_act("vaginalsex", p_a, p_t)
    elif cat == "ANAL":
        add_act("analsex", p_a, p_t)
    elif cat == "ORALJOB":
        # In OStim, blowjob: actor=giver (female), target=receiver (male)
        if male_slots and fem_slots:
            add_act("blowjob", fem_slots[0], male_slots[0])
        elif len(fem_slots) == 2:
            add_act("vulvaleating", 0, 1)
        else:
            add_act("blowjob", p_t, p_a)
    elif cat == "HANDJOB":
        add_act("handjob", p_t, p_a)
    elif cat == "FOOTJOB":
        add_act("footjob", p_t, p_a)
    elif cat == "TEASING":
        add_act("cuddling", p_a, p_t)
    elif cat == "CLIMAX":
        # Check cum layers in interactions or display name
        nm_low = anim.display_name.lower()
        cum_added = False
        for idx, ac in enumerate(anim.actors):
            for tid, _icat, clayers, cinside in ac.interactions:
                tslot = id_to_slot.get(tid, p_t)
                if cinside:
                    add_act("internalclimax", idx, tslot)
                    cum_added = True
                elif "FACE" in clayers or "MOUTH" in clayers:
                    add_act("ejaculation_on_face", idx, tslot)
                    cum_added = True
                elif "CHEST" in clayers or "BREAST" in clayers:
                    add_act("ejaculation_on_chest", idx, tslot)
                    cum_added = True
                elif "BUTT" in clayers or "BACK" in clayers:
                    add_act("ejaculation_on_butt", idx, tslot)
                    cum_added = True
                elif "VAGINA" in clayers or "VULVA" in clayers:
                    add_act("ejaculation_on_vulva", idx, tslot)
                    cum_added = True
        if not cum_added:
            if "face" in nm_low or "facial" in nm_low:
                add_act("ejaculation_on_face", p_a, p_t)
            elif "chest" in nm_low or "tits" in nm_low or "breast" in nm_low:
                add_act("ejaculation_on_chest", p_a, p_t)
            elif "butt" in nm_low or "ass" in nm_low:
                add_act("ejaculation_on_butt", p_a, p_t)
            else:
                add_act("internalclimax", p_a, p_t)

    return actions


# ---------------------------------------------------------------------------
# Package / Folder Conversion Entry Point
# ---------------------------------------------------------------------------

def convert_ww_packages(
    input_paths: Sequence[str],
    out_dir: str,
    *,
    pack_name: Optional[str] = None,
    fps: float = ow.OANIM_TARGET_FPS,
    max_scenes: Optional[int] = None,
    link_to_hubs: bool = True,
    bake_contacts_after: bool = False,
    log_cb: Optional[Callable[[str], None]] = None,
) -> Dict[str, Any]:
    """Convert one or more Sims 4 WickedWhims `.package` files into an OStimGTA dist directory."""
    def log(msg: str) -> None:
        if log_cb:
            log_cb(msg)
        else:
            print(msg, flush=True)

    pkg_files: List[str] = []
    for inp in input_paths:
        if os.path.isdir(inp):
            pkg_files.extend(sorted(glob.glob(os.path.join(inp, "**", "*.package"), recursive=True)))
        elif os.path.isfile(inp) and inp.lower().endswith(".package"):
            pkg_files.append(os.path.abspath(inp))

    if not pkg_files:
        raise FileNotFoundError(f"No Sims 4 .package files found in {input_paths}")

    if not pack_name:
        stem = os.path.splitext(os.path.basename(pkg_files[0]))[0]
        pack_name = "WW_" + rt.sanitize_id(re.sub(r"(?i)^ww[_-]*", "", stem), "Pack")

    out_dir_abs = os.path.abspath(out_dir)
    anim_dir = os.path.join(out_dir_abs, "animations")
    os.makedirs(anim_dir, exist_ok=True)
    valid_actions = rt.load_valid_ostim_actions(os.path.join(out_dir_abs, "data"))

    # 1. Load all clips, XML definitions, and STBL strings across all input packages
    clips_by_name: Dict[str, S4Clip] = {}
    clips_by_short: Dict[str, S4Clip] = {}
    stbl_all: Dict[int, str] = {}
    raw_xmls: List[bytes] = []

    for pf in pkg_files:
        resources = read_dbpf_package(pf)
        for res in resources:
            if res.res_type == TYPE_STBL:
                stbl_all.update(parse_stbl(res.data))
            elif res.res_type == TYPE_SNIPPET_XML:
                raw_xmls.append(res.data)
            elif res.res_type == TYPE_CLIP:
                c = parse_s4_clip_resource(res.instance, res.data)
                if c is not None and c.clip_name:
                    clips_by_name[c.clip_name.lower()] = c
                    short = c.clip_name.split(":")[-1].lower()
                    clips_by_short[short] = c

    ww_anims: List[WWAnimDef] = []
    for xb in raw_xmls:
        ww_anims.extend(parse_ww_xml(xb, stbl_all))

    # Fallback: clip-only `.package` without WW XML -> export each clip as 1P scene
    if not ww_anims and clips_by_name:
        log(f"[Sims4-WW] No WW XML found; exporting {len(clips_by_name)} standalone CLIPs as 1P scenes.")
        for cname, clip in sorted(clips_by_name.items()):
            short = clip.clip_name.split(":")[-1]
            ww_anims.append(
                WWAnimDef(
                    display_name=short,
                    author=pack_name,
                    category="TEASING",
                    locations=["FLOOR"],
                    tags=["sims4"],
                    loops=1,
                    actors=[WWActorDef(0, clip.clip_name, "TEASING", "BOTH", "NONE", [])],
                )
            )

    if max_scenes is not None and max_scenes > 0:
        ww_anims = ww_anims[:max_scenes]

    log(f"[Sims4-WW] Pack '{pack_name}': {len(pkg_files)} .package(s), {len(clips_by_name)} CLIPs, {len(ww_anims)} WW scenes.")

    new_manifest_clips: Dict[str, Dict[str, Any]] = {}
    generated_scenes: List[Tuple[str, Dict[str, Any]]] = []
    skipped = 0
    used_scene_ids: set[str] = set()
    pack_prefix = rt.sanitize_id(pack_name, "ww").lower()

    for anim_idx, anim in enumerate(ww_anims):
        # Resolve S4Clip for every actor
        actor_clips: List[S4Clip] = []
        missing = False
        for ac in anim.actors:
            key = ac.clip_name.lower()
            c = clips_by_name.get(key) or clips_by_short.get(key.split(":")[-1])
            if c is None or not c.rot_tracks:
                missing = True
                break
            actor_clips.append(c)
        if missing:
            skipped += 1
            continue

        # Shared duration across synchronized actors
        duration = max(0.033333, min(c.duration for c in actor_clips if c.duration > 0.0) if any(c.duration > 0.0 for c in actor_clips) else 1.0)
        num_intervals = max(1, int(round(duration * fps)))
        num_frames = num_intervals + 1
        sample_times = np.linspace(0.0, duration, num_frames, dtype=np.float64)

        # Evaluate every actor's FK in OStim space
        evals = [evaluate_s4_clip_to_ostim(c, sample_times) for c in actor_clips]

        # ONE shared group-level XY/Z alignment preserving exact inter-actor offsets
        furn = _ww_location_to_ostim_furniture(anim.locations)
        pelvis_list = [ev["pelvis_pos"] for ev in evals]
        support_list = [ev["support_pts"] for ev in evals]
        aligned_pelvis, _shift = rt.align_group_stage(
            pelvis_list,
            support_list,
            preserve_near_zero_floor=(furn == ""),
            target_floor_z=0.0,
        )

        # Unique scene ID & animation stem
        base_id = rt.sanitize_id(f"{pack_prefix}_{anim.display_name}", f"{pack_prefix}_{anim_idx}").lower()
        scene_id = base_id
        dup = 2
        while scene_id in used_scene_ids:
            scene_id = f"{base_id}_{dup}"
            dup += 1
        used_scene_ids.add(scene_id)

        # Write one `.oanim` v2 file per actor (`<scene_id>_0.oanim`, `<scene_id>_1.oanim`, ...)
        actor_entries: List[Dict[str, Any]] = []
        actor_sexes: List[Optional[str]] = []

        for slot_idx, (ac_def, ev, rp) in enumerate(zip(anim.actors, evals, aligned_pelvis)):
            stem = f"{scene_id}_{slot_idx}"
            out_oanim = os.path.join(anim_dir, f"{stem}.oanim")

            q_deltas = ev["q_deltas"]
            q_pelvis = q_deltas[:, 0, :]
            q_spine0 = q_deltas[:, 1, :]
            spine0_off = rt.compute_spine0_off(q_pelvis, q_spine0)

            meta = ow.write_oanim_v2(
                out_oanim,
                root_pos=rp,
                root_rot_delta=q_pelvis,
                spine0_off=spine0_off,
                q_deltas=q_deltas,
                slot_ids=ev["slot_ids"],
                duration=duration,
                fps=fps,
                is_looping=True,
                sky_pelvis_height_m=SIMS4_STANDING_HIP_HEIGHT_M,
            )
            ow.verify_oanim_file(out_oanim)
            meta["path"] = f"animations/{stem}.oanim"
            meta["pack"] = pack_name
            meta["sourceFormat"] = "sims4_ww"
            new_manifest_clips[stem] = meta

            sex = _ww_gender_to_ostim(ac_def.genders)
            actor_sexes.append(sex)
            a_entry: Dict[str, Any] = {
                "animationIndex": slot_idx,
                "scale": 1.0,
            }
            if sex:
                a_entry["intendedSex"] = sex
            if sex == "male":
                a_entry["sosBend"] = 4
            # Check if feet stay near ground
            min_z = float(np.percentile((ev["support_pts"][..., 2] + _shift[2]), 5.0))
            if min_z <= 0.12:
                a_entry["feetOnGround"] = True
            actor_entries.append(a_entry)

        actions = _ww_to_ostim_actions(anim, actor_sexes, valid_actions)
        tags = sorted(set(
            ["sims4", "wickedwhims", f"{len(actor_entries)}p", anim.category.lower()]
            + [t for t in anim.tags if t]
        ))

        scene_obj: Dict[str, Any] = {
            "name": f"[WW] {anim.display_name}",
            "modpack": pack_name,
            "length": round(duration, 4),
            "defaultSpeed": 1,
            "tags": tags,
            "speeds": [
                {"animation": scene_id, "playbackSpeed": 0.75, "displaySpeed": 0.75},
                {"animation": scene_id, "playbackSpeed": 1.0, "displaySpeed": 1.0},
                {"animation": scene_id, "playbackSpeed": 1.35, "displaySpeed": 1.35},
            ],
            "actors": actor_entries,
            "actions": actions,
            "navigations": [],
        }
        if furn:
            scene_obj["furniture"] = furn

        generated_scenes.append((scene_id, scene_obj))

    # Link consecutive scenes of the same (actor_count, furniture) with Next/Prev navigations
    groups: Dict[Tuple[int, str], List[int]] = {}
    for idx, (_sid, sobj) in enumerate(generated_scenes):
        k = (len(sobj["actors"]), str(sobj.get("furniture", "")))
        groups.setdefault(k, []).append(idx)
    for idxs in groups.values():
        if len(idxs) < 2:
            continue
        for pos_i, gi in enumerate(idxs):
            nxt = generated_scenes[idxs[(pos_i + 1) % len(idxs)]]
            prv = generated_scenes[idxs[(pos_i - 1) % len(idxs)]]
            navs = generated_scenes[gi][1]["navigations"]
            navs.append({"destination": nxt[0], "description": f"Next: {nxt[1]['name']}", "priority": 10})
            if len(idxs) > 2:
                navs.append({"destination": prv[0], "description": f"Prev: {prv[1]['name']}", "priority": 5})

    manifest_path = rt.merge_manifest_animations(out_dir_abs, new_manifest_clips)
    hub_info = rt.write_pack_scenes_and_hubs(
        out_dir_abs,
        pack_name,
        generated_scenes,
        link_to_ostim_hubs=link_to_hubs,
    )

    if bake_contacts_after:
        import bake_contacts as bc
        log("[Sims4-WW] Re-baking data/contact_tracks.bin...")
        bc.bake_dist(out_dir_abs, log=log)

    summary = {
        "pack_name": pack_name,
        "packages": len(pkg_files),
        "clips_written": len(new_manifest_clips),
        "scenes_written": len(generated_scenes),
        "scenes_skipped": skipped,
        "hubs_written": hub_info["hubs_written"],
        "manifest_path": manifest_path,
    }
    log(
        f"[Sims4-WW] Done: {summary['scenes_written']} scenes, {summary['clips_written']} .oanim clips "
        f"(skipped={skipped}), hubs={summary['hubs_written']}"
    )
    return summary


def main() -> None:
    ap = argparse.ArgumentParser(description="Convert Sims 4 WickedWhims .package files to OStimGTA.")
    ap.add_argument("inputs", nargs="+", help="One or more .package files or folders containing .package files")
    ap.add_argument("--out-dir", default=r"z:\PycharmProjects\GTA-mods\mod_OStim_GTA\dist\OStimGTA", help="OStimGTA output directory")
    ap.add_argument("--pack-name", default=None, help="OStim modpack name (default: derived from package filename)")
    ap.add_argument("--fps", type=float, default=ow.OANIM_TARGET_FPS, help="Target bake FPS (default: 30)")
    ap.add_argument("--max-scenes", type=int, default=None, help="Optional cap on scenes converted (for quick testing)")
    ap.add_argument("--no-hubs", action="store_true", help="Do not create or link hub JSONs")
    ap.add_argument("--bake-contacts", action="store_true", help="Re-bake data/contact_tracks.bin after conversion")
    args = ap.parse_args()

    convert_ww_packages(
        args.inputs,
        args.out_dir,
        pack_name=args.pack_name,
        fps=args.fps,
        max_scenes=args.max_scenes,
        link_to_hubs=not args.no_hubs,
        bake_contacts_after=args.bake_contacts,
    )


if __name__ == "__main__":
    main()
