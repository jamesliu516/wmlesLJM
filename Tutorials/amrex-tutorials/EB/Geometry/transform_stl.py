#!/usr/bin/env python3
"""Apply an affine transform to a binary STL file and write a new binary STL.

The transform is the same one AMReX applies to STL input:

    p' = p * scale + shift

so baking it into the file lets the geometry be used with
``eb2.stl_scale = 1`` and ``eb2.stl_center = 0 0 0``.

Usage:
    python transform_stl.py tangaroa.stl tangaroa_scaled.stl \
        --scale 1.0 --shift 0.100602 0.5 0.088586
"""
import argparse
import struct

import numpy as np


def read_binary_stl(path):
    with open(path, "rb") as f:
        header = f.read(80)
        n = struct.unpack("<I", f.read(4))[0]
        data = np.frombuffer(f.read(n * 50), dtype=np.uint8).reshape(n, 50)
    normals = data[:, 0:12].copy().view(np.float32).reshape(n, 3)
    tris = data[:, 12:48].copy().view(np.float32).reshape(n, 3, 3).astype(np.float64)
    attr = data[:, 48:50].copy()
    return header, normals, tris, attr


def write_binary_stl(path, header, normals, tris, attr):
    n = len(normals)
    out = bytearray(header[:80].ljust(80, b"\0"))
    out += struct.pack("<I", n)
    for i in range(n):
        out += struct.pack("<3f", *[float(x) for x in normals[i]])
        for v in tris[i]:
            out += struct.pack("<3f", *[float(x) for x in v])
        out += attr[i].tobytes()
    with open(path, "wb") as f:
        f.write(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("infile")
    ap.add_argument("outfile")
    ap.add_argument("--scale", type=float, default=1.0)
    ap.add_argument("--shift", type=float, nargs=3, default=[0.0, 0.0, 0.0])
    args = ap.parse_args()

    header, normals, tris, attr = read_binary_stl(args.infile)
    shift = np.asarray(args.shift, dtype=np.float64)
    out_tris = tris * args.scale + shift

    vin = tris.reshape(-1, 3)
    vout = out_tris.reshape(-1, 3)
    print(f"triangles : {len(tris)}")
    print("in  bbox  :", np.round(vin.min(0), 6), "..", np.round(vin.max(0), 6))
    print("out bbox  :", np.round(vout.min(0), 6), "..", np.round(vout.max(0), 6))
    print("transform : p' = p * %.6f + (%s)" % (args.scale, ", ".join("%.6f" % s for s in shift)))

    write_binary_stl(args.outfile, header, normals, out_tris, attr)
    print("written   :", args.outfile)


if __name__ == "__main__":
    main()
