#!/usr/bin/env python3
"""The built Windows programs import only DLLs every Windows edition has (a static import of a missing DLL stops the start:
0.16.17 to 0.16.22 imported Media Foundation, which N editions lack). A new DLL here needs that check first; one that can be
missing is delay-loaded instead (CMakeLists, src/ai/MfLoad.h).

    check_pe_imports.py PROGRAM.exe [...]   |   check_pe_imports.py --self-test
"""
import struct
import sys

ALLOWED = {
    "advapi32.dll", "bcrypt.dll", "bcryptprimitives.dll", "combase.dll", "dxgi.dll", "gdi32.dll", "imm32.dll",
    "kernel32.dll", "msvcp140.dll", "ntdll.dll", "ole32.dll", "oleaut32.dll", "setupapi.dll", "shell32.dll",
    "user32.dll", "vcruntime140.dll", "vcruntime140_1.dll", "version.dll", "winhttp.dll", "winmm.dll", "ws2_32.dll",
}
ALLOWED_PREFIXES = ("api-ms-win-core-", "api-ms-win-crt-")


def static_imports(data):
    """The DLL names in a PE32+ image's import table (delay imports are another table and not listed)."""
    if data[:2] != b"MZ":
        raise ValueError("not a Windows program")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("not a Windows program")
    sections = struct.unpack_from("<H", data, pe + 6)[0]
    optional_size = struct.unpack_from("<H", data, pe + 20)[0]
    optional = pe + 24
    if struct.unpack_from("<H", data, optional)[0] != 0x20B:
        raise ValueError("not a 64-bit program")
    table = [struct.unpack_from("<IIII", data, optional + optional_size + 40 * i + 8) for i in range(sections)]

    def offset(rva):
        for virtual_size, virtual_address, raw_size, raw_pointer in table:
            if virtual_address <= rva < virtual_address + max(virtual_size, raw_size):
                return rva - virtual_address + raw_pointer
        raise ValueError("address outside every section")

    rva = struct.unpack_from("<I", data, optional + 112 + 8)[0]
    names = []
    if rva:
        at = offset(rva)
        while True:
            name_rva = struct.unpack_from("<I", data, at + 12)[0]
            if not name_rva:
                break
            start = offset(name_rva)
            names.append(data[start:data.index(b"\0", start)].decode("ascii"))
            at += 20
    return names


def refused(names):
    return [n for n in names if n.lower() not in ALLOWED and not n.lower().startswith(ALLOWED_PREFIXES)]


def fake_program(names):
    """A minimal PE32+ image with these static imports, for the self-test."""
    data = bytearray(0x1000)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 0x40)
    data[0x40:0x44] = b"PE\0\0"
    struct.pack_into("<H", data, 0x46, 1)  # one section
    struct.pack_into("<H", data, 0x54, 240)  # optional header size
    optional = 0x58
    struct.pack_into("<H", data, optional, 0x20B)
    struct.pack_into("<I", data, optional + 120, 0x2000)  # import table
    struct.pack_into("<IIII", data, optional + 240 + 8, 0x800, 0x2000, 0x800, 0x400)
    at, text = 0x400, 0x400 + 20 * (len(names) + 1)
    for name in names:
        struct.pack_into("<I", data, at + 12, 0x2000 + text - 0x400)
        data[text:text + len(name)] = name.encode("ascii")
        at, text = at + 20, text + len(name) + 1
    return bytes(data)


def self_test():
    good = ["KERNEL32.dll", "api-ms-win-crt-heap-l1-1-0.dll", "ole32.dll"]
    bad = ["MFPlat.DLL", "MFReadWrite.dll"]
    assert static_imports(fake_program(good + bad)) == good + bad
    assert refused(static_imports(fake_program(good))) == []
    assert refused(static_imports(fake_program(good + bad))) == bad
    print("check_pe_imports self-test: ok")
    return 0


def main(paths):
    if paths == ["--self-test"]:
        return self_test()
    if not paths:
        print(__doc__)
        return 2
    failed = 0
    for path in paths:
        with open(path, "rb") as f:
            names = static_imports(f.read())
        wrong = refused(names) if names else ["(no imports read)"]
        if wrong:
            failed = 1
            print(f"check_pe_imports: {path}: static import not on the list: {', '.join(wrong)}")
        else:
            print(f"check_pe_imports: {path}: {len(names)} imports, ok")
    return failed


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
